add_executable(
        net_tests
        tcp_connection_test.cpp
)

target_link_libraries(
        net_tests
        PRIVATE
        GTest::gtest_main
        GTest::gmock
        slipstream_net
)

gtest_discover_tests(net_tests)
