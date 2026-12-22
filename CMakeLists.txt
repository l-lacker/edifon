cmake_minimum_required(VERSION 3.20)

# The version is written once, in src/core/version.h.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/src/core/version.h" _edifon_version_lines REGEX "^#define EDIFON_VERSION_(MAJOR|MINOR|PATCH) ")
foreach(_part MAJOR MINOR PATCH)
  string(REGEX MATCH "EDIFON_VERSION_${_part} ([0-9]+)" _match "${_edifon_version_lines}")
  set(_edifon_${_part} "${CMAKE_MATCH_1}")
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/core/version.h")
project(Edifon VERSION ${_edifon_MAJOR}.${_edifon_MINOR}.${_edifon_PATCH} LANGUAGES C CXX)

# The Yamaha emulator DLLs are 32-bit x86, and one 32-bit program runs on every Windows from XP on. Linux and macOS get
# native programs of any word size; there the DLLs stay in the Windows engine host, which Wine runs.
if(WIN32 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "Edifon for Windows builds as a 32-bit x86 program only (see docs/dev/building.md).")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if(WIN32)
  # Windows XP SP3 is the API level the sources may assume; anything newer is looked up at run time.
  add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE _WIN32_WINNT=0x0501 WINVER=0x0501 _WIN32_IE=0x0600)
else()
  include(cmake/native.cmake)
endif()

if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  add_compile_options(/utf-8 /permissive- /Zc:__cplusplus /EHsc)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
  set(EDIFON_WARNINGS /W4 /wd4100 /wd4505)
elseif(WIN32)
  add_compile_options(-finput-charset=UTF-8 -fexec-charset=UTF-8)
  add_link_options(-static -static-libgcc -static-libstdc++)
  set(EDIFON_WARNINGS -Wall -Wextra -Wno-unused-parameter)
else()
  set(EDIFON_WARNINGS -Wall -Wextra -Wno-unused-parameter)
endif()

add_subdirectory(third_party)
add_subdirectory(src)

option(EDIFON_BUILD_TESTS "Build the unit tests" ON)
if(EDIFON_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(NOT WIN32)
  include(cmake/install.cmake)
endif()

# The XP-capable build lists its programs for packaging and checks every one of them against XP's and Windows 7's
# system DLLs (docs/dev/toolchain.md).
if(WIN32 AND NOT MSVC)
  include(cmake/compat_audit.cmake)
  edifon_write_program_list()
  if(EDIFON_BUILD_TESTS)
    edifon_add_compat_audit_test()
  endif()
endif()
