add_executable(
        replay_tests
        csv_line_test.cpp
        csv_parser_test.cpp
        schedule_test.cpp
        replay_test.cpp
)

target_link_libraries(
        replay_tests
        PRIVATE
        test_helpers
        GTest::gtest_main
        GTest::gmock
        slipstream_replay
        slipstream_options
)

gtest_discover_tests(replay_tests NO_PRETTY_VALUES)
