# Qt's cross-compiled CMake package is installed under a temporary target root.
# Add that root ahead of the MinGW sysroot so find_package(Qt5) cannot select
# host (Linux) libraries or tools.
include("${CMAKE_CURRENT_LIST_DIR}/windows-xp-i686.cmake")

if(NOT MGBA_WINDOWS_XP_QT_SYSROOT)
	message(FATAL_ERROR "Set MGBA_WINDOWS_XP_QT_SYSROOT to the Qt target install root")
endif()

set(CMAKE_FIND_ROOT_PATH "${MGBA_WINDOWS_XP_QT_SYSROOT};${CMAKE_FIND_ROOT_PATH}")
