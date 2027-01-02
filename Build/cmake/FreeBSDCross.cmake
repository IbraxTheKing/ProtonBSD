# Cross-compilation for FreeBSD amd64 from another system, with Clang and LLD.
# FREEBSD_SYSROOT: an extracted FreeBSD base system (base.txz, or the official
# freebsd-toolchain container image) that also holds the three header-only
# dependencies under usr/local/include.
set(CMAKE_SYSTEM_NAME FreeBSD)
set(CMAKE_SYSTEM_PROCESSOR amd64)

list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES FREEBSD_SYSROOT)
if(NOT FREEBSD_SYSROOT)
    message(FATAL_ERROR "Set -DFREEBSD_SYSROOT=<FreeBSD base system>")
endif()
file(STRINGS "${FREEBSD_SYSROOT}/usr/include/sys/param.h" version_line
     REGEX "^#define[ \t]+__FreeBSD_version[ \t]+[0-9]+")
string(REGEX MATCH "([0-9]+)[0-9][0-9][0-9][0-9][0-9]([^0-9]|$)" matched "${version_line}")
set(target "x86_64-unknown-freebsd${CMAKE_MATCH_1}")

set(CMAKE_SYSROOT "${FREEBSD_SYSROOT}")
if(NOT CMAKE_CXX_COMPILER)
    set(CMAKE_CXX_COMPILER clang++) # the libc++ of FreeBSD 15 needs Clang 19 or later
endif()
set(CMAKE_CXX_COMPILER_TARGET "${target}")
set(CMAKE_CXX_FLAGS_INIT "-stdlib=libc++")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-fuse-ld=lld")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
