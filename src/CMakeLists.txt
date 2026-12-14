add_library(edifon_platform STATIC
  platform/win32_util.cpp
)
target_include_directories(edifon_platform PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(edifon_platform PRIVATE ${EDIFON_WARNINGS})

add_library(edifon_ui STATIC
  ui/font_gdi.cpp
  ui/theme.cpp
  ui/draw.cpp
  ui/widgets.cpp
  ui/icons.cpp
)
target_include_directories(edifon_ui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(edifon_ui PRIVATE ${EDIFON_WARNINGS})
target_link_libraries(edifon_ui PUBLIC imgui edifon_platform)

enable_language(RC)
add_executable(edifon WIN32
  app/main.cpp
  app/shell.cpp
  app/gallery.cpp
  app/edifon.rc
)
target_compile_options(edifon PRIVATE ${EDIFON_WARNINGS})
target_link_libraries(edifon PRIVATE edifon_ui stb shell32)
if(MSVC)
  # the manifest comes from the resource script, the same way for every compiler
  target_link_options(edifon PRIVATE /MANIFEST:NO)
endif()
