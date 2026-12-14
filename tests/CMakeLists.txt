add_executable(edifon_tests
  test_main.cpp
  test_platform.cpp
)
target_compile_options(edifon_tests PRIVATE ${EDIFON_WARNINGS})
target_link_libraries(edifon_tests PRIVATE doctest edifon_platform)
add_test(NAME unit COMMAND edifon_tests)
