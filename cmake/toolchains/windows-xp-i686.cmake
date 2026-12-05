# Cross toolchain for 32-bit Windows executables using Debian/Ubuntu MinGW-w64.
# The project option MGBA_WINDOWS_XP supplies the XP API and Prescott ISA flags.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR i686)

# Use the POSIX thread-model runtime: the MinGW win32 thread model imports
# Vista condition-variable APIs and GetThreadId, which are unavailable on XP.
set(CMAKE_C_COMPILER i686-w64-mingw32-gcc-posix)
set(CMAKE_CXX_COMPILER i686-w64-mingw32-g++-posix)
find_program(CMAKE_RC_COMPILER NAMES i686-w64-mingw32-windres)
if(NOT CMAKE_RC_COMPILER)
	message(FATAL_ERROR "i686-w64-mingw32-windres was not found; install binutils-mingw-w64-i686")
endif()
set(WINDRES "${CMAKE_RC_COMPILER}" CACHE FILEPATH "MinGW resource compiler")

set(CMAKE_FIND_ROOT_PATH /usr/i686-w64-mingw32)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Never let pkg-config accidentally select host (Linux/x86_64) libraries.
set(ENV{PKG_CONFIG_SYSROOT_DIR} "/usr/i686-w64-mingw32")
set(ENV{PKG_CONFIG_LIBDIR} "/usr/i686-w64-mingw32/lib/pkgconfig:/usr/i686-w64-mingw32/share/pkgconfig")
