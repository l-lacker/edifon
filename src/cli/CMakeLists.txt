file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h")
if(NOT WIN32)
  add_executable(edifon-cli ${sources})
  target_include_directories(edifon-cli PRIVATE "${CMAKE_SOURCE_DIR}/src")
  target_compile_options(edifon-cli PRIVATE ${EDIFON_WARNINGS})
  target_link_libraries(edifon-cli PRIVATE edifon_engine edifon_audio edifon_core edifon_platform)
  return()
endif()
enable_language(RC)
add_executable(edifon-cli ${sources} edifon-cli.rc)
# The resource compiler's own includes and the files a resource script names (manifest, icon) are not tracked as
# dependencies, so a new version number or manifest would leave the old one in the program: name them here.
set_source_files_properties(edifon-cli.rc PROPERTIES OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/src/core/version.h;${CMAKE_SOURCE_DIR}/src/core/version.rc;${CMAKE_CURRENT_SOURCE_DIR}/edifon-cli.exe.manifest;${CMAKE_SOURCE_DIR}/src/app/edifon.ico")
if(MSVC)
  # the manifest comes from the resource script, the same way for every compiler
  target_link_options(edifon-cli PRIVATE /MANIFEST:NO)
endif()
target_include_directories(edifon-cli PRIVATE "${CMAKE_SOURCE_DIR}/src")
target_compile_options(edifon-cli PRIVATE ${EDIFON_WARNINGS})
target_link_libraries(edifon-cli PRIVATE edifon_engine edifon_audio edifon_core edifon_platform shell32)
