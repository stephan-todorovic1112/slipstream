add_executable(
        codec_tests
        encode_test.cpp
        msg_assertion_test.cpp
        decode_test.cpp
        accumulator_test.cpp
        fixed_point_test.cpp
)

target_link_libraries(
        codec_tests
        PRIVATE
        test_helpers
        GTest::gtest_main
        GTest::gmock
        slipstream_codec
        slipstream_options
)

gtest_discover_tests(codec_tests NO_PRETTY_VALUES)
