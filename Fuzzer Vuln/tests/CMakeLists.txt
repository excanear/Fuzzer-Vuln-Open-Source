add_executable(unit_tests unit_tests.cpp)
target_link_libraries(unit_tests engine)
add_test(NAME unit_tests COMMAND unit_tests)
