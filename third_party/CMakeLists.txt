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
