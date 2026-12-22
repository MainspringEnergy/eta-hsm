enable_testing()
include(GoogleTest)

add_executable(hello_test
        hello_test.cpp
)
target_link_libraries(hello_test
        GTest::gtest_main
)
gtest_discover_tests(hello_test)

add_executable(clear_timers_on_exit_test
        clear_timers_on_exit_test.cpp
)
target_link_libraries(clear_timers_on_exit_test
        GTest::gtest_main
)
gtest_discover_tests(clear_timers_on_exit_test)
