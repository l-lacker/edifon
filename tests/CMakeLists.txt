# One test program; every test file under tests/ is compiled into it.
file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h")
add_executable(edifon_tests ${sources})
target_include_directories(edifon_tests PRIVATE "${CMAKE_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(edifon_tests PRIVATE ${EDIFON_WARNINGS})
# edifon_app is the workstation without its main(): the parts of it that need no window (the document, the settings,
# the arithmetic of the editors) are tested as they are. Nothing has to be listed here when a new part is tested.
# version: the program-identity test reads the version resources itself (the engine loads version.dll at run time)
target_link_libraries(edifon_tests PRIVATE doctest edifon_app edifon_engine edifon_audio edifon_core edifon_ui edifon_platform version)
add_test(NAME unit COMMAND edifon_tests)
