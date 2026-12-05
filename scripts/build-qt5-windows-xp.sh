#!/usr/bin/env bash
set -euo pipefail

qt_source=${1:?usage: build-qt5-windows-xp.sh SOURCE BUILD HOST_PREFIX TARGET_PREFIX WINPTHREADS_PREFIX}
qt_build=${2:?usage: build-qt5-windows-xp.sh SOURCE BUILD HOST_PREFIX TARGET_PREFIX WINPTHREADS_PREFIX}
qt_host_prefix=${3:?usage: build-qt5-windows-xp.sh SOURCE BUILD HOST_PREFIX TARGET_PREFIX WINPTHREADS_PREFIX}
qt_prefix=${4:?usage: build-qt5-windows-xp.sh SOURCE BUILD HOST_PREFIX TARGET_PREFIX WINPTHREADS_PREFIX}
qt_winpthread_prefix=${5:?usage: build-qt5-windows-xp.sh SOURCE BUILD HOST_PREFIX TARGET_PREFIX WINPTHREADS_PREFIX}

qt_source=$(realpath "$qt_source")
qt_build=$(realpath -m "$qt_build")
qt_host_prefix=$(realpath -m "$qt_host_prefix")
qt_prefix=$(realpath -m "$qt_prefix")
qt_winpthread_prefix=$(realpath "$qt_winpthread_prefix")

# Qt's Windows platform plugin loads Wintab32 when tablet events are enabled.
# mGBA does not consume tablet pressure/tilt events; keep the XP build free of
# that optional path while testing the reported menu/teardown crash. It can be
# re-enabled for a comparison build with MGBA_WINDOWS_XP_QT_TABLET_EVENTS=ON.
qt_tablet_events=${MGBA_WINDOWS_XP_QT_TABLET_EVENTS:-OFF}
case "$qt_tablet_events" in
	ON)
		qt_tablet_configure_args=()
		;;
	OFF)
		qt_tablet_configure_args=(-no-feature-tabletevent)
		;;
	*)
		echo "MGBA_WINDOWS_XP_QT_TABLET_EVENTS must be ON or OFF (got: $qt_tablet_events)." >&2
		exit 2
		;;
esac

if [[ ! -f "$qt_winpthread_prefix/lib/libwinpthread.a" ]]; then
	echo "XP-compatible libwinpthread.a was not found under $qt_winpthread_prefix/lib." >&2
	exit 1
fi

if [[ ! -x "$qt_source/configure" ]]; then
	echo "Qt source tree not found at $qt_source" >&2
	exit 1
fi

run_logged() {
	local title="$1"
	local log="$2"
	shift 2
	set +e
	"$@" 2>&1 | tee "$log"
	local status=${PIPESTATUS[0]}
	set -e
	if [[ "$status" -eq 0 ]]; then
		return 0
	fi
	echo "$title failed; relevant output follows:" >&2
	local details
	details=$(grep -Ei 'fatal error:|error:|undefined reference|collect2:|configuration error|could not find|cannot find|not found|unsupported|unknown option|no such file|failed' "$log" | tail -n 20 || true)
	if [[ -z "$details" ]]; then
		details=$(tail -n 20 "$log")
	fi
	printf '%s\n' "$details" >&2
	while IFS= read -r line; do
		line=${line//%/%25}
		line=${line//$'\r'/%0D}
		printf '::error title=%s detail::%s\n' "$title" "$line"
	done <<< "$details"
	return "$status"
}

# Keep both Qt and mGBA on MinGW's POSIX thread model. The win32 thread model
# emits Vista condition-variable and GetThreadId imports that XP cannot use.
qt_c_compiler=i686-w64-mingw32-gcc-posix
qt_cxx_compiler=i686-w64-mingw32-g++-posix
if ! command -v "$qt_c_compiler" >/dev/null || ! command -v "$qt_cxx_compiler" >/dev/null; then
	echo "The i686 MinGW-w64 POSIX-thread compilers are required." >&2
	exit 1
fi
compiler_info="$("$qt_cxx_compiler" -v 2>&1)"
if ! grep -q '^Thread model: posix$' <<< "$compiler_info"; then
	printf '%s\n' "$compiler_info" >&2
	echo "The selected MinGW-w64 compiler does not use the POSIX thread model." >&2
	exit 1
fi

# Qt 5.6 is the last Qt 5 line supported on Windows XP. Keep its MinGW target
# API and generated instructions at the same XP / Prescott baseline as mGBA.
qt_spec="$qt_source/mkspecs/win32-g++-xp"
rm -rf "$qt_spec"
cp -a "$qt_source/mkspecs/win32-g++" "$qt_spec"
cat >> "$qt_spec/qmake.conf" <<'EOF'

# Let the Windows SDK derive NTDDI_VERSION from _WIN32_WINNT consistently.
DEFINES += _WIN32_WINNT=0x0501 WINVER=0x0501
QMAKE_CC = i686-w64-mingw32-gcc-posix
QMAKE_CXX = i686-w64-mingw32-g++-posix
QMAKE_LINK = i686-w64-mingw32-g++-posix
QMAKE_LINK_C = i686-w64-mingw32-gcc-posix
QMAKE_CFLAGS += -march=prescott -mtune=prescott -mfpmath=sse
QMAKE_CXXFLAGS += -march=prescott -mtune=prescott -mfpmath=sse
EOF
printf 'QMAKE_LFLAGS += -L%s/lib\n' "$qt_winpthread_prefix" >> "$qt_spec/qmake.conf"

rm -rf "$qt_build" "$qt_host_prefix" "$qt_prefix"
mkdir -p "$qt_build" "$qt_host_prefix" "$qt_prefix"
cd "$qt_build"

run_logged "Qt configure" "$qt_build/configure.log" \
	"$qt_source/configure" \
	-opensource \
	-confirm-license \
	-release \
	-shared \
	-platform linux-g++ \
	-xplatform win32-g++-xp \
	-device-option CROSS_COMPILE=i686-w64-mingw32- \
	-prefix "$qt_prefix" \
	-hostprefix "$qt_host_prefix" \
	-qt-zlib \
	-qt-libpng \
	-qt-libjpeg \
	-qt-pcre \
	-qt-harfbuzz \
	-no-icu \
	-no-opengl \
	-no-openssl \
	-no-dbus \
	-nomake examples \
	-nomake tests \
	-no-warnings-are-errors \
	"${qt_tablet_configure_args[@]}"

if [[ "$qt_tablet_events" == OFF ]] && ! grep -qE '^# *define QT_NO_TABLETEVENT\b' "$qt_build/src/corelib/global/qconfig.h"; then
	echo "Qt configure did not disable tablet-event support as requested." >&2
	exit 1
fi

run_logged "Qt build" "$qt_build/build.log" make -j"${QT_BUILD_JOBS:-2}"
run_logged "Qt install" "$qt_build/install.log" make install

for required in \
	"$qt_host_prefix/bin/moc" \
	"$qt_host_prefix/bin/rcc" \
	"$qt_prefix/lib/cmake/Qt5/Qt5Config.cmake" \
	"$qt_prefix/bin/Qt5Core.dll" \
	"$qt_prefix/bin/Qt5Gui.dll" \
	"$qt_prefix/bin/Qt5Widgets.dll" \
	"$qt_prefix/bin/Qt5Network.dll" \
	"$qt_prefix/plugins/platforms/qwindows.dll"; do
	if [[ ! -f "$required" ]]; then
		echo "Qt 5.6.3 build is missing required output: $required" >&2
		exit 1
	fi
done

printf 'Qt 5.6.3 cross-build is installed at %s\n' "$qt_prefix"
