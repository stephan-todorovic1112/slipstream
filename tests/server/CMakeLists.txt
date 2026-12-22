add_executable(
        server_tests
        server_test.cpp
        decision_engine_test.cpp
        session_stats_test.cpp
        execution_report_test.cpp
        line_buffer_test.cpp
        session_state_test.cpp
        latency_recorder_test.cpp
)

target_link_libraries(
        server_tests
        PRIVATE
        GTest::gtest_main
        GTest::gmock
        test_helpers
        slipstream_server
        slipstream_options
)

gtest_discover_tests(server_tests)
