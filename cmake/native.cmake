# Settings of the builds for Linux and macOS (docs/dev/linux-macos.md).

# What was linked from the compiler's own libraries goes into the program: it then asks the system only for the C
# library and the display, and starts on systems older than the one it was built on.
if(NOT APPLE AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  add_link_options(-static-libgcc -static-libstdc++)
endif()

# Symbols stay visible to the crash report's list of callers.
set(CMAKE_ENABLE_EXPORTS OFF)
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

# The sanitisers of the compiler, for the tests: -DEDIFON_SANITIZE=address,undefined
set(EDIFON_SANITIZE "" CACHE STRING "Sanitizers to build with, comma-separated (address, undefined, thread)")
if(EDIFON_SANITIZE)
  add_compile_options(-fsanitize=${EDIFON_SANITIZE} -fno-omit-frame-pointer -fno-sanitize-recover=all)
  add_link_options(-fsanitize=${EDIFON_SANITIZE})
endif()

# The window comes from SDL 2 (2.0.5 or newer): the system's, or with EDIFON_SDL2_SOURCE a source tree of it that is
# built along and linked in, for programs that are to run elsewhere.
set(EDIFON_SDL2_SOURCE "" CACHE PATH "Folder of an SDL 2 source tree to build and link statically")
option(EDIFON_BUILD_APP "Build the workstation (needs SDL 2); without it only edifon-cli and the tests" ON)
