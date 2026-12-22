# Toolchain for Edifon: one 32-bit x86 executable that loads on Windows XP SP3 and every later Windows.
#
# Compiler: MinGW-w64 GCC, i686, msvcrt.dll as the C runtime, posix thread model, DWARF-2 exceptions
# (the "mingw-builds" binaries, i686-<ver>-release-posix-dwarf-msvcrt-rt_v<N>). See docs/dev/toolchain.md for why
# this one, where it comes from and what has and has not been verified.
#
# Use:
#   cmake -G Ninja -B build -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw-i686.cmake
#
# The toolchain root (the folder that holds bin/g++.exe) comes from, in this order:
#   1. the cache variable EDIFON_MINGW_ROOT  (-DEDIFON_MINGW_ROOT=...)
#   2. the environment variable EDIFON_MINGW_ROOT
#   3. D:/GitHub/edifon-ref/toolchains/mingw-builds-16.2.0-posix-msvcrt/mingw32
#
# Options (cache variables):
#   EDIFON_SSE2=OFF   ON adds -msse2 -mfpmath=sse: reproducible double maths and faster float code, but the program
#                     then needs a CPU with SSE2 (Pentium 4 / Athlon 64 or later). OFF keeps plain i686 + x87 so
#                     that Pentium III and Athlon XP machines run it. The owner chose OFF for the shipped build;
#                     the preset mingw-i686-sse2 builds the other way so that the tests run both ways.
#
# The compatibility audit of the built programs is a ctest test, set up by cmake/compat_audit.cmake.

# On Linux and macOS the distribution's cross compiler does (Debian and Ubuntu: g++-mingw-w64-i686-posix). It is found on
# PATH unless EDIFON_MINGW_ROOT names a toolchain. The posix thread model is asked for first: see toolchain.md.
if(DEFINED EDIFON_MINGW_ROOT AND NOT EDIFON_MINGW_ROOT STREQUAL "")
  set(_edifon_root "${EDIFON_MINGW_ROOT}")
elseif(DEFINED ENV{EDIFON_MINGW_ROOT} AND NOT "$ENV{EDIFON_MINGW_ROOT}" STREQUAL "")
  set(_edifon_root "$ENV{EDIFON_MINGW_ROOT}")
elseif(CMAKE_HOST_WIN32)
  set(_edifon_root "D:/GitHub/edifon-ref/toolchains/mingw-builds-16.2.0-posix-msvcrt/mingw32")
else()
  set(_edifon_root "")
endif()
file(TO_CMAKE_PATH "${_edifon_root}" _edifon_root)
set(EDIFON_MINGW_ROOT "${_edifon_root}" CACHE PATH "MinGW-w64 i686 toolchain root (holds bin/g++.exe)")
set(EDIFON_SSE2 OFF CACHE BOOL "Require SSE2 and use it for floating point")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES EDIFON_MINGW_ROOT EDIFON_SSE2)

if(_edifon_root STREQUAL "")
  set(_edifon_prefix i686-w64-mingw32)
  find_program(EDIFON_MINGW_CC NAMES ${_edifon_prefix}-gcc-posix ${_edifon_prefix}-gcc)
  find_program(EDIFON_MINGW_CXX NAMES ${_edifon_prefix}-g++-posix ${_edifon_prefix}-g++)
  find_program(EDIFON_MINGW_RC NAMES ${_edifon_prefix}-windres)
  if(NOT EDIFON_MINGW_CC OR NOT EDIFON_MINGW_CXX OR NOT EDIFON_MINGW_RC)
    message(FATAL_ERROR "No ${_edifon_prefix} compiler on PATH. Install it (Debian, Ubuntu: g++-mingw-w64-i686-posix; "
                        "Homebrew: mingw-w64) or set EDIFON_MINGW_ROOT.")
  endif()
  set(CMAKE_C_COMPILER   "${EDIFON_MINGW_CC}")
  set(CMAKE_CXX_COMPILER "${EDIFON_MINGW_CXX}")
  set(CMAKE_RC_COMPILER  "${EDIFON_MINGW_RC}")
  set(CMAKE_FIND_ROOT_PATH "/usr/${_edifon_prefix}")
  set(CMAKE_SYSTEM_NAME Windows)
  set(CMAKE_SYSTEM_PROCESSOR x86)
  # ctest runs the programs through Wine when it is there
  find_program(EDIFON_WINE NAMES wine)
  if(EDIFON_WINE)
    set(CMAKE_CROSSCOMPILING_EMULATOR "${EDIFON_WINE}")
  endif()
else()
  if(NOT EXISTS "${_edifon_root}/bin/g++.exe")
    message(FATAL_ERROR "EDIFON_MINGW_ROOT='${_edifon_root}' has no bin/g++.exe. "
                        "Unpack the toolchain as described in docs/dev/toolchain.md or set EDIFON_MINGW_ROOT.")
  endif()
  set(CMAKE_C_COMPILER   "${_edifon_root}/bin/gcc.exe")
  set(CMAKE_CXX_COMPILER "${_edifon_root}/bin/g++.exe")
  set(CMAKE_RC_COMPILER  "${_edifon_root}/bin/windres.exe")
  set(CMAKE_FIND_ROOT_PATH "${_edifon_root}" "${_edifon_root}/i686-w64-mingw32")
endif()

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Compile flags.
#  -march=i686           the compiler's default (measured); written out so that nobody raises it by accident.
#  _WIN32_WINNT, WINVER  0x0501 = Windows XP. The MinGW-w64 headers default to 0x0A00 (measured), which declares
#                        Vista+ functions so that code can import them without a compile error. With 0x0501 most
#                        of them are not declared and a direct call fails to compile; run-time lookups stay possible.
#  NTDDI_VERSION         Windows XP SP3.
set(_edifon_cflags "-march=i686 -mtune=generic -D_WIN32_WINNT=0x0501 -DWINVER=0x0501 -DNTDDI_VERSION=0x05010300")
if(EDIFON_SSE2)
  # -fno-tree-vectorize -fno-tree-slp-vectorize: GCC 16 places thread_local variables in the native .tls section and
  # assumes 16-byte alignment for large ones, but the Windows loader allocates each thread's TLS block with only
  # 8-byte alignment. Auto-vectorised code then stores with movaps to a misaligned address and crashes (measured:
  # doctest's thread_local objects, and a small repro; see docs/dev/toolchain.md). Scalar SSE maths is unaffected.
  # -mstackrealign: Windows hands callbacks (thread start, window procedure, audio callback) a stack aligned to only
  # 4 bytes; realigning keeps any 16-byte stack spill safe.
  string(APPEND _edifon_cflags " -msse2 -mfpmath=sse -fno-tree-vectorize -fno-tree-slp-vectorize -mstackrealign")
endif()
set(CMAKE_C_FLAGS_INIT   "${_edifon_cflags}")
set(CMAKE_CXX_FLAGS_INIT "${_edifon_cflags}")
set(CMAKE_RC_FLAGS_INIT  "-D_WIN32_WINNT=0x0501 -DWINVER=0x0501")

# Link flags.
#  -static -static-libgcc -static-libstdc++   no libgcc_s / libstdc++ / libwinpthread DLLs: the only C runtime DLL
#                                             is the system msvcrt.dll.
#  subsystem and OS version 5.01              the XP loader refuses images that say 6.0. ld's own default is 4.00
#                                             (measured); 5.01 states the real minimum.
set(_edifon_ldflags "-static -static-libgcc -static-libstdc++ -Wl,--major-subsystem-version,5 -Wl,--minor-subsystem-version,1 -Wl,--major-os-version,5 -Wl,--minor-os-version,1")
set(CMAKE_EXE_LINKER_FLAGS_INIT    "${_edifon_ldflags}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${_edifon_ldflags}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${_edifon_ldflags}")
