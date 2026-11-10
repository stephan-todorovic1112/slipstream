include(FetchContent)
FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.zip
)
FetchContent_MakeAvailable(googletest)

include(GoogleTest)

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
        GTest::gtest_main
        GTest::gmock
        slipstream_codec
        slipstream_options
)

gtest_discover_tests(codec_tests)
