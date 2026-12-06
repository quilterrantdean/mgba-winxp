# Qt's cross-compiled CMake package is installed under a temporary target root.
# Add that root ahead of the MinGW sysroot so find_package(Qt5) cannot select
# host (Linux) libraries or tools.
include("${CMAKE_CURRENT_LIST_DIR}/windows-xp-i686.cmake")

# CMake reloads the toolchain in compiler-identification try_compile calls;
# those nested calls do not need the Qt root, so add it only when supplied.
if(MGBA_WINDOWS_XP_QT_SYSROOT)
	set(CMAKE_FIND_ROOT_PATH "${MGBA_WINDOWS_XP_QT_SYSROOT};${CMAKE_FIND_ROOT_PATH}")
endif()
