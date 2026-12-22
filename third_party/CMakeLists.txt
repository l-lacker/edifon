# Vendored third-party code. Versions and licences: third_party/README.md.

add_library(imgui STATIC
  imgui/imgui.cpp
  imgui/imgui_draw.cpp
  imgui/imgui_tables.cpp
  imgui/imgui_widgets.cpp
  imgui/imgui_demo.cpp
  "${CMAKE_SOURCE_DIR}/src/ui/config/imgui_hooks.cpp"
)
target_include_directories(imgui PUBLIC imgui imgui/backends "${CMAKE_SOURCE_DIR}/src/ui/config")
target_compile_definitions(imgui PUBLIC IMGUI_USER_CONFIG="edifon_imconfig.h")
if(WIN32)
  target_sources(imgui PRIVATE imgui/backends/imgui_impl_win32.cpp imgui/backends/imgui_impl_dx9.cpp)
  target_link_libraries(imgui PUBLIC d3d9 imm32)
  if(NOT MSVC)
    # no dwmapi: it does not exist on Windows XP, and the patched Win32 backend looks its functions up at run time
    target_link_libraries(imgui PUBLIC gdi32)
  endif()
elseif(NOT APPLE)
  # Small text is drawn by FreeType, which every Linux desktop has, with its hinting. macOS has dense displays instead.
  option(EDIFON_USE_FREETYPE "Draw text with FreeType" ON)
  if(EDIFON_USE_FREETYPE)
    find_package(Freetype REQUIRED)
    target_sources(imgui PRIVATE imgui/misc/freetype/imgui_freetype.cpp)
    target_link_libraries(imgui PRIVATE Freetype::Freetype)
    target_compile_definitions(imgui PUBLIC EDIFON_FREETYPE)
  endif()
endif()

add_library(stb INTERFACE)
target_include_directories(stb INTERFACE stb)

add_library(miniaudio INTERFACE)
target_include_directories(miniaudio INTERFACE miniaudio)

add_library(doctest INTERFACE)
target_include_directories(doctest INTERFACE doctest)

# FluidSynth, the synthesizer that plays plain MIDI tunes (LGPL-2.1-or-later). Its own CMake script looks for drivers and
# writes a configuration; here the configuration is fluidsynth/config.h and the list of files is every file that is there.
file(GLOB_RECURSE fluidsynth_sources "${CMAKE_CURRENT_SOURCE_DIR}/fluidsynth/src/*.c" "${CMAKE_CURRENT_SOURCE_DIR}/fluidsynth/src/*.cpp")
add_library(fluidsynth STATIC ${fluidsynth_sources} fluidsynth/edifon/fluid_dls_mpeg.c stb/stb_vorbis.c)
target_include_directories(fluidsynth
  PUBLIC fluidsynth/include
  PRIVATE fluidsynth fluidsynth/src fluidsynth/src/bindings fluidsynth/src/drivers fluidsynth/src/midi fluidsynth/src/rvoice fluidsynth/src/sfloader fluidsynth/src/synth fluidsynth/src/utils gcem/include minimp3)
target_compile_definitions(fluidsynth PUBLIC FLUIDSYNTH_NOT_A_DLL PRIVATE STB_VORBIS_NO_STDIO STB_VORBIS_NO_PUSHDATA_API)
if(MSVC)
  target_compile_options(fluidsynth PRIVATE /W0 $<$<COMPILE_LANGUAGE:CXX>:/constexpr:steps10000000>)
else()
  # the synthesizer is worth the compiler's full effort whatever the program is built with
  target_compile_options(fluidsynth PRIVATE -w -O3 $<$<COMPILE_LANGUAGE:C>:-std=gnu11>)
  set_source_files_properties(fluidsynth/src/rvoice/fluid_iir_filter_impl.cpp PROPERTIES COMPILE_OPTIONS "-fno-math-errno;-ffast-math")
endif()
