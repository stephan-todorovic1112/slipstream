add_executable(
        concurrency_tests
        concurrency_test.cpp
)

target_link_libraries(
        concurrency_tests
        PRIVATE
        GTest::gtest_main
        GTest::gmock
        slipstream_concurrency
        slipstream_options
)

gtest_discover_tests(concurrency_tests)
