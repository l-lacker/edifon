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
#                     that Pentium III and Athlon XP machines run it. Owner decision; see the doc.
#   EDIFON_PYTHON     Python used by edifon_compat_audit() (default: the edifon-ref venv, else python on PATH).
#
# A target gets the post-build import audit with
#   edifon_compat_audit(<target>)
# (defined at the end of this file). It fails the build when the executable imports anything that Windows XP SP3
# or Windows 7 SP1 does not export, depends on a runtime DLL, or has a subsystem version above 5.01.

if(DEFINED EDIFON_MINGW_ROOT AND NOT EDIFON_MINGW_ROOT STREQUAL "")
  set(_edifon_root "${EDIFON_MINGW_ROOT}")
elseif(DEFINED ENV{EDIFON_MINGW_ROOT} AND NOT "$ENV{EDIFON_MINGW_ROOT}" STREQUAL "")
  set(_edifon_root "$ENV{EDIFON_MINGW_ROOT}")
else()
  set(_edifon_root "D:/GitHub/edifon-ref/toolchains/mingw-builds-16.2.0-posix-msvcrt/mingw32")
endif()
file(TO_CMAKE_PATH "${_edifon_root}" _edifon_root)
set(EDIFON_MINGW_ROOT "${_edifon_root}" CACHE PATH "MinGW-w64 i686 toolchain root (holds bin/g++.exe)")
set(EDIFON_SSE2 OFF CACHE BOOL "Require SSE2 and use it for floating point")
# try_compile projects get the same values.
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES EDIFON_MINGW_ROOT EDIFON_SSE2)

if(NOT EXISTS "${_edifon_root}/bin/g++.exe")
  message(FATAL_ERROR "EDIFON_MINGW_ROOT='${_edifon_root}' has no bin/g++.exe. "
                      "Unpack the toolchain as described in docs/dev/toolchain.md or set EDIFON_MINGW_ROOT.")
endif()

# Host and target are both Windows, so this is not a cross build: test executables run here directly.
set(CMAKE_C_COMPILER   "${_edifon_root}/bin/gcc.exe")
set(CMAKE_CXX_COMPILER "${_edifon_root}/bin/g++.exe")
set(CMAKE_RC_COMPILER  "${_edifon_root}/bin/windres.exe")

# Libraries and headers come only from this toolchain, never from another MinGW on PATH (C:/mingw64 is x86_64 UCRT).
set(CMAKE_FIND_ROOT_PATH "${_edifon_root}" "${_edifon_root}/i686-w64-mingw32")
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
  # doctest's thread_local objects, and a 5-line repro, in docs/dev/toolchain.md). Scalar SSE maths is unaffected.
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

# Post-build compatibility audit (tools/compat/audit.py).
get_filename_component(_edifon_repo "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(EDIFON_COMPAT_AUDIT_SCRIPT "${_edifon_repo}/tools/compat/audit.py" CACHE FILEPATH "Compatibility audit script")
if(NOT DEFINED EDIFON_PYTHON)
  if(EXISTS "D:/GitHub/edifon-ref/tools/venv/Scripts/python.exe")
    set(EDIFON_PYTHON "D:/GitHub/edifon-ref/tools/venv/Scripts/python.exe" CACHE FILEPATH "Python with pefile")
  else()
    set(EDIFON_PYTHON "python" CACHE FILEPATH "Python with pefile")
  endif()
endif()

if(NOT COMMAND edifon_compat_audit)
  # edifon_compat_audit(<target> [BASELINES xp-sp3 win7-sp1])
  # Runs the audit after every link of <target>. A violation fails the build step, so the target stays out of date
  # and is linked and audited again on the next build.
  function(edifon_compat_audit target)
    cmake_parse_arguments(ARG "" "" "BASELINES" ${ARGN})
    if(NOT ARG_BASELINES)
      set(ARG_BASELINES xp-sp3 win7-sp1)
    endif()
    set(_b "")
    foreach(b IN LISTS ARG_BASELINES)
      list(APPEND _b --baseline ${b})
    endforeach()
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND "${EDIFON_PYTHON}" -I "${EDIFON_COMPAT_AUDIT_SCRIPT}" ${_b} "$<TARGET_FILE:${target}>"
      COMMENT "Compatibility audit of ${target} (${ARG_BASELINES})"
      VERBATIM)
  endfunction()
endif()
