# The workstation on Linux and macOS (included by src/app/CMakeLists.txt).
if(EDIFON_SDL2_SOURCE)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST OFF CACHE BOOL "" FORCE)
  add_subdirectory("${EDIFON_SDL2_SOURCE}" "${CMAKE_BINARY_DIR}/sdl2" EXCLUDE_FROM_ALL)
  set(EDIFON_SDL2 SDL2::SDL2-static)
else()
  find_package(SDL2 REQUIRED CONFIG)
  set(EDIFON_SDL2 SDL2::SDL2)
endif()
find_package(OpenGL REQUIRED)

# the icon file inside the program, as src/app/CMakeLists.txt does with the help pages
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/edifon.ico" icon_hex HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," icon_bytes "${icon_hex}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/icon_data.cpp" CONTENT
  "// Generated from src/app/edifon.ico. Do not edit.\n#include \"app/sdl/icon_data.h\"\n\nnamespace edifon::app {\nconst unsigned char kIconFile[] = {${icon_bytes}};\nconst unsigned kIconFileSize = sizeof kIconFile;\n}\n" @ONLY)

set(imgui_dir "${CMAKE_SOURCE_DIR}/third_party/imgui")
add_library(imgui_sdl STATIC "${imgui_dir}/backends/imgui_impl_sdl2.cpp" "${imgui_dir}/backends/imgui_impl_opengl2.cpp")
target_link_libraries(imgui_sdl PUBLIC imgui ${EDIFON_SDL2} OpenGL::GL)

add_executable(edifon sdl/main.cpp sdl/desktop.cpp "${CMAKE_CURRENT_BINARY_DIR}/icon_data.cpp")
target_include_directories(edifon PRIVATE "${CMAKE_SOURCE_DIR}/src")
target_compile_options(edifon PRIVATE ${EDIFON_WARNINGS})
target_link_libraries(edifon PRIVATE edifon_app imgui_sdl)
