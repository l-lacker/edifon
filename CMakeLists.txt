cmake_minimum_required(VERSION 3.20)
project(Edifon VERSION 0.1.0 LANGUAGES C CXX)

# The Yamaha emulator DLLs are 32-bit x86, and one 32-bit program runs on every Windows from XP on.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "Edifon builds as a 32-bit x86 program only (see docs/dev/building.md).")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# Windows XP SP3 is the API level the sources may assume; anything newer is looked up at run time.
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE _WIN32_WINNT=0x0501 WINVER=0x0501 _WIN32_IE=0x0600)

if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  add_compile_options(/utf-8 /permissive- /Zc:__cplusplus /EHsc)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
  set(EDIFON_WARNINGS /W4 /wd4100 /wd4505)
else()
  add_compile_options(-finput-charset=UTF-8 -fexec-charset=UTF-8)
  add_link_options(-static -static-libgcc -static-libstdc++)
  set(EDIFON_WARNINGS -Wall -Wextra -Wno-unused-parameter)
endif()

add_subdirectory(third_party)
add_subdirectory(src)

option(EDIFON_BUILD_TESTS "Build the unit tests" ON)
if(EDIFON_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

# The XP-capable build lists its programs for packaging and checks every one of them against XP's and Windows 7's
# system DLLs (docs/dev/toolchain.md).
if(NOT MSVC)
  include(cmake/compat_audit.cmake)
  edifon_write_program_list()
  if(EDIFON_BUILD_TESTS)
    edifon_add_compat_audit_test()
  endif()
endif()
