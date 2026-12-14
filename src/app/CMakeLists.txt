# The workstation is a library (everything but main) and a small executable around it, so that the tests can link
# the library and reach any part of the application that needs no window.
enable_language(RC)
file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h")
list(FILTER sources EXCLUDE REGEX "/app/main\\.cpp$")
add_library(edifon_app STATIC ${sources})
target_include_directories(edifon_app PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_compile_options(edifon_app PRIVATE ${EDIFON_WARNINGS})
target_link_libraries(edifon_app PUBLIC edifon_ui edifon_audio edifon_engine edifon_core edifon_platform stb)

add_executable(edifon WIN32 main.cpp edifon.rc)
target_include_directories(edifon PRIVATE "${CMAKE_SOURCE_DIR}/src")
target_compile_options(edifon PRIVATE ${EDIFON_WARNINGS})
target_link_libraries(edifon PRIVATE edifon_app)
if(MSVC)
  # the manifest comes from the resource script, the same way for every compiler
  target_link_options(edifon PRIVATE /MANIFEST:NO)
endif()
