# SPDX-License-Identifier: GPL-3.0-or-later
# CMake Cross-Compilation Toolchain for Raspberry Pi 64-bit (aarch64 / Debian Bookworm+ multiarch)
# Produces glibc 2.36+ ARM64 binaries compatible with Raspberry Pi OS Bookworm (12) and Trixie (13)
# across Pi 3B+, Pi 4, Pi 5, Pi Zero 2 W, CM4, and CM5.

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_LIBRARY_ARCHITECTURE aarch64-linux-gnu)

set(CMAKE_C_COMPILER aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-linux-gnu-g++)
set(CMAKE_AR aarch64-linux-gnu-ar CACHE FILEPATH "" FORCE)
set(CMAKE_RANLIB aarch64-linux-gnu-ranlib CACHE FILEPATH "" FORCE)
set(CMAKE_STRIP aarch64-linux-gnu-strip CACHE FILEPATH "" FORCE)

set(PKG_CONFIG_EXECUTABLE /usr/bin/aarch64-linux-gnu-pkg-config CACHE FILEPATH "" FORCE)
set(ENV{PKG_CONFIG_LIBDIR} "/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig")
set(ENV{PKG_CONFIG_PATH} "")

set(CMAKE_PREFIX_PATH "/usr/lib/aarch64-linux-gnu;/usr/aarch64-linux-gnu")
set(CMAKE_FIND_ROOT_PATH "/usr/aarch64-linux-gnu")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY BOTH)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE BOTH)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE BOTH)

# Allow CMake post-build helpers (JUCE VST3 moduleinfo generator) and tests to execute on x86_64 hosts
if(EXISTS "/usr/bin/qemu-aarch64-static")
    set(CMAKE_CROSSCOMPILING_EMULATOR "/usr/bin/qemu-aarch64-static")
endif()
