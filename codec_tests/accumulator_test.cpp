#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <span>
#include <variant>

#include "test_bodies.hpp"
#include "slipstream/codec/encoder.hpp"
#include "slipstream/codec/frame_accumulator.hpp"
#include "slipstream/codec/frame_header.hpp"
#include "slipstream/codec/msg_traits.hpp"


class AccumulatorTest : public testing::TestWithParam<Slipstream::Messages::Body> {
protected:
    Slipstream::Codec::FrameAccumulator<> accumulator;
    static constexpr std::size_t accumulator_capacity = decltype(accumulator)::GetCapacity();

    template<std::size_t Size>
    requires (Size != std::dynamic_extent
        && Size >= Slipstream::Codec::Constants::FrameHeaderBytes + Slipstream::Codec::MaxSizeMessageBody)
    std::size_t EncodeBodyWithBuffer(const Slipstream::Messages::Body& msg_body, std::span<std::byte, Size> buffer) {
        return std::visit([&buffer](const auto& alternative) {
            return Slipstream::Codec::Encode(alternative, buffer);
        }, msg_body);
    }

};

TEST_P(AccumulatorTest, FullFrameSuccess) {
    using namespace Slipstream;
    constexpr std::size_t MsgSize = Codec::Constants::FrameHeaderBytes + Codec::MaxSizeMessageBody;

    std::span<std::byte> buffer = accumulator.GetFreeSpace();

    const std::span<std::byte, MsgSize> msg_body_view = buffer.subspan<0, MsgSize>();

    const std::size_t bytes_written = EncodeBodyWithBuffer(GetParam(), msg_body_view);
    accumulator.SetBytesWritten(bytes_written);

    const auto result = accumulator.GetFrame();
    ASSERT_TRUE(result.has_value());  // not std::unexpected

    const auto body = result.value();
    ASSERT_TRUE(body.has_value()); // not std::nullopt

    ASSERT_EQ(GetParam(), body.value());

    // After Writing / Reading a Frame there should be no Frames left in the accumulator's buffer
    // We assert that GetFrame() does not result in an error AND returns std::nullopt
    auto next_frame = accumulator.GetFrame();
    ASSERT_TRUE(next_frame.has_value());
    ASSERT_EQ(next_frame.value(), std::nullopt);

    // After reading a full frame the accumulator should have consumed that frame
    // with nothing left in the accumulator. This should result in resetting the
    // read / write ptrs in the buffer to the beginning.
    ASSERT_EQ(accumulator_capacity, accumulator.GetFreeSpace().size());

}

TEST_P(AccumulatorTest, OneByteChunksSuccess) {
    using namespace Slipstream;

    // Write the MsgBody into temp buffer, so we can copy one byte at a time
    constexpr std::size_t MsgSize = Codec::Constants::FrameHeaderBytes + Codec::MaxSizeMessageBody;
    std::array<std::byte, MsgSize> temp_buffer{};
    const std::span temp_view = temp_buffer;
    const std::size_t total_msg_size = EncodeBodyWithBuffer(GetParam(), temp_view);

    // Write one byte at a time into accumulator buffer
    std::size_t offset{0UZ};
    for (; offset < total_msg_size - 1; ++offset) {
        std::span<std::byte> buffer = accumulator.GetFreeSpace();
        buffer[0] = temp_buffer[offset];
        accumulator.SetBytesWritten(1);
        auto result = accumulator.GetFrame();
        ASSERT_TRUE(result.has_value()); // does not error
        ASSERT_EQ(result.value(), std::nullopt); // Is std::nullopt since we dont have full frame
    }
    // Write Last Byte
    std::span<std::byte> buffer = accumulator.GetFreeSpace();
    buffer[0] = temp_buffer[offset];
    accumulator.SetBytesWritten(1);

    // Check for No Error
    auto result = accumulator.GetFrame();
    ASSERT_TRUE(result.has_value());

    // Check for Not Null AND the body is equal to the parameter
    const auto body = result.value();
    ASSERT_TRUE(body.has_value());
    ASSERT_EQ(body.value(), GetParam());

    // Calling GetFrame() again should return nullopt
    auto next_frame = accumulator.GetFrame();
    ASSERT_TRUE(next_frame.has_value());
    ASSERT_EQ(next_frame.value(), std::nullopt);

    // Buffer read / write reset to 0
    ASSERT_EQ(accumulator_capacity, accumulator.GetFreeSpace().size());
}

INSTANTIATE_TEST_SUITE_P(AllBodies, AccumulatorTest, testing::Values(
    TestBodies::SampleQuoteBody,
    TestBodies::SampleTradeBody,
    TestBodies::SampleHeartbeatBody,
    TestBodies::SampleSessionControlBody,
    TestBodies::SampleNewOrderBody,
    TestBodies::SampleExecReportBody
    ));

TEST_F(AccumulatorTest, MultiFrameWriteSuccess) {
    using namespace Slipstream;

    constexpr Messages::Body body_1 = TestBodies::SampleQuoteBody;
    constexpr Messages::Body body_2 = TestBodies::SampleTradeBody;

    constexpr std::size_t view_size = Codec::Constants::FrameHeaderBytes
    + Codec::MaxSizeMessageBody;

    // Simulate one recv() call with two messages
    const auto buffer = accumulator.GetFreeSpace();
    const std::size_t bytes_written_1 = EncodeBodyWithBuffer(body_1,
        buffer.subspan<0, view_size>());

    const std::size_t bytes_written_2 = EncodeBodyWithBuffer(body_2,
        buffer.subspan(bytes_written_1).first<view_size>());

    accumulator.SetBytesWritten(bytes_written_1 + bytes_written_2);

    const auto result_1 = accumulator.GetFrame();
    const auto result_2 = accumulator.GetFrame();
    const auto result_3 = accumulator.GetFrame();

    // Assert No Errors from Decoding
    ASSERT_TRUE(result_1.has_value());
    ASSERT_TRUE(result_2.has_value());
    ASSERT_TRUE(result_3.has_value());

    // Assert Result 1/2 is not null AND matches body_1 / body_2
    const auto result_1_body = result_1.value();
    const auto result_2_body = result_2.value();
    ASSERT_TRUE(result_1_body.has_value());
    ASSERT_EQ(result_1_body.value(), body_1);
    ASSERT_TRUE(result_2_body.has_value());
    ASSERT_EQ(result_2_body.value(), body_2);
    ASSERT_EQ(result_3.value(), std::nullopt);

    // Assert Full Capacity
    ASSERT_EQ(accumulator_capacity, accumulator.GetFreeSpace().size());
}
