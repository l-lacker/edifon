# One test program; every test file under tests/ is compiled into it.
file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h")
add_executable(edifon_tests ${sources})
target_include_directories(edifon_tests PRIVATE "${CMAKE_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(edifon_tests PRIVATE ${EDIFON_WARNINGS})
target_link_libraries(edifon_tests PRIVATE doctest edifon_engine edifon_audio edifon_core edifon_ui edifon_platform)
add_test(NAME unit COMMAND edifon_tests)
