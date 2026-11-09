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
#include "wire_offsets.hpp"

template <typename T>
class AccumulatorTest : public testing::TestWithParam<T> {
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

using AccumulatorBodiesTest = AccumulatorTest<Slipstream::Messages::Body>;

TEST_P(AccumulatorBodiesTest, FullFrameSuccess) {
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

TEST_P(AccumulatorBodiesTest, OneByteChunksSuccess) {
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

INSTANTIATE_TEST_SUITE_P(AllBodies, AccumulatorBodiesTest, testing::Values(
    TestBodies::SampleQuoteBody,
    TestBodies::SampleTradeBody,
    TestBodies::SampleHeartbeatBody,
    TestBodies::SampleSessionControlBody,
    TestBodies::SampleNewOrderBody,
    TestBodies::SampleExecReportBody
    ));

TEST_F(AccumulatorBodiesTest, MultiFrameWriteSuccess) {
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

TEST_F(AccumulatorBodiesTest, DropCorruptedContinueValidSuccess) {
    using namespace Slipstream;

    constexpr Messages::Body body_1 = TestBodies::SampleTradeBody;
    constexpr Messages::Body body_2 = TestBodies::SampleExecReportBody;

    constexpr std::size_t view_size = Codec::Constants::FrameHeaderBytes
    + Codec::MaxSizeMessageBody;

    // Simulate one recv() call with two messages
    const auto buffer = accumulator.GetFreeSpace();
    const std::size_t bytes_written_1 = EncodeBodyWithBuffer(body_1,
        buffer.subspan<0, view_size>());

    // Corrupt Enum Byte of body_1
    buffer[WireOffsets::TradeBodyAggressorOffset] = std::byte{'E'};

    const std::size_t bytes_written_2 = EncodeBodyWithBuffer(body_2,
        buffer.subspan(bytes_written_1).first<view_size>());

    accumulator.SetBytesWritten(bytes_written_1 + bytes_written_2);

    // First Result should come back as FrameReadError with CorruptedBody / EnumByteOutOfRange
    const auto result_1 = accumulator.GetFrame();
    ASSERT_FALSE(result_1.has_value());

    const auto [frame_read_error, underlying_error] = result_1.error();
    ASSERT_EQ(frame_read_error, Codec::FrameReadErrorResult::CorruptedBody);
    ASSERT_EQ(underlying_error, Codec::DecodeError::EnumByteOutOfRange);

    // Second Body should be valid (no error) and match body_2 (not null)
    const auto result_2 = accumulator.GetFrame();
    ASSERT_TRUE(result_2.has_value());
    const auto result_2_body = result_2.value();
    ASSERT_TRUE(result_2_body.has_value());
    ASSERT_EQ(result_2_body.value(), body_2);

    const auto result_3 = accumulator.GetFrame();
    ASSERT_TRUE(result_3.has_value());

    // Third call to GetFrame() should come back nullopt with no error
    ASSERT_EQ(result_3.value(), std::nullopt);

    // Assert Full Capacity
    ASSERT_EQ(accumulator_capacity, accumulator.GetFreeSpace().size());
}

TEST_F(AccumulatorBodiesTest, EmptyAccumulatorReturnsNullAndFullCapacity) {
    using namespace Slipstream;

    const auto result = accumulator.GetFrame();
    ASSERT_TRUE(result.has_value());

    const auto value = result.value();
    ASSERT_EQ(value, std::nullopt);

    ASSERT_EQ(accumulator_capacity, accumulator.GetFreeSpace().size());
}

// Error Tests

TEST_F(AccumulatorBodiesTest, CorruptedBodyLengthFails) {
    using namespace Slipstream;

    constexpr Messages::Body quote_body = TestBodies::SampleQuoteBody;

    const auto buffer = accumulator.GetFreeSpace();
    const std::size_t bytes_written = EncodeBodyWithBuffer(quote_body,
        buffer.subspan<0,Codec::MinimumSpaceNeeded>());

    // Corrupt Body Length to be MaxSizeMessageBody(50) + 1 = 51 = 0x33
    buffer[WireOffsets::BodyLengthLowByteOffset] = std::byte{0x33};
    buffer[WireOffsets::BodyLengthHighByteOffset] = std::byte{0x00};

    accumulator.SetBytesWritten(bytes_written);

    auto result = accumulator.GetFrame();

    // Assert that result contains an error
    ASSERT_FALSE(result.has_value());

    const auto [frame_read_result, underlying_error] = result.error();
    ASSERT_EQ(frame_read_result, Codec::FrameReadErrorResult::CloseConnection);
    ASSERT_EQ(underlying_error, std::nullopt);

}

TEST_F(AccumulatorBodiesTest, CorruptedVersionNumberFails) {
    using namespace Slipstream;

    constexpr Messages::Body trade_body = TestBodies::SampleTradeBody;

    const auto buffer = accumulator.GetFreeSpace();
    const std::size_t bytes_written = EncodeBodyWithBuffer(trade_body,buffer.subspan<0,Codec::MinimumSpaceNeeded>());

    // Corrupt Version Number to be 2
    buffer[WireOffsets::VersionOffset] = std::byte{0x02};

    accumulator.SetBytesWritten(bytes_written);

    const auto result = accumulator.GetFrame();

    // Assert Result Contains an error
    ASSERT_FALSE(result.has_value());

    const auto [frame_read_error, underlying_error] = result.error();

    ASSERT_EQ(frame_read_error, Codec::FrameReadErrorResult::CloseConnection);
    ASSERT_EQ(underlying_error, Codec::DecodeError::InvalidVersionNumber);

}

TEST_F(AccumulatorBodiesTest, CorruptedMsgTypeFails) {
    using namespace Slipstream;

    constexpr Messages::Body heartbeat_body = TestBodies::SampleHeartbeatBody;

    const auto buffer = accumulator.GetFreeSpace();
    const std::size_t bytes_written = EncodeBodyWithBuffer(heartbeat_body,buffer.subspan<0,Codec::MinimumSpaceNeeded>());

    // Corrupt Message Type to be 12 (max is 11 for ExecReport)
    buffer[WireOffsets::MsgTypeOffset] = std::byte{0x0C};

    accumulator.SetBytesWritten(bytes_written);

    const auto result = accumulator.GetFrame();

    // Assert Result Contains an error
    ASSERT_FALSE(result.has_value());

    const auto [frame_read_error, underlying_error] = result.error();

    ASSERT_EQ(frame_read_error, Codec::FrameReadErrorResult::CloseConnection);
    ASSERT_EQ(underlying_error, Codec::DecodeError::MalformedMsgType);

}

TEST_F(AccumulatorBodiesTest, BodyLenMsgTypeMismatchFails) {
    using namespace Slipstream;

    constexpr Messages::Body session_control_body = TestBodies::SampleSessionControlBody;

    const auto buffer = accumulator.GetFreeSpace();
    const std::size_t bytes_written = EncodeBodyWithBuffer(session_control_body,buffer.subspan<0,Codec::MinimumSpaceNeeded>());

    // Corrupt Body Len of frame header to be smaller than MsgTraits<SessionControlBody>::body_len
    buffer[WireOffsets::BodyLengthLowByteOffset] = std::byte{0x08};
    buffer[WireOffsets::BodyLengthHighByteOffset] = std::byte{0x00};

    accumulator.SetBytesWritten(bytes_written);

    const auto result = accumulator.GetFrame();

    // Assert Result Contains an error
    ASSERT_FALSE(result.has_value());

    const auto [frame_read_error, underlying_error] = result.error();

    ASSERT_EQ(frame_read_error, Codec::FrameReadErrorResult::CloseConnection);
    ASSERT_EQ(underlying_error, Codec::DecodeError::TypeLenMismatch);

}

struct FrameAccumulatorRejectData {
    Slipstream::Messages::Body body;
    std::size_t offset;
    std::byte bad_byte;
    Slipstream::Codec::FrameReadError expected_result;
};

using AccumulatorEnumFailureTest = AccumulatorTest<FrameAccumulatorRejectData>;

TEST_P(AccumulatorEnumFailureTest, CorruptedEnumByteFailsCleanSucceeds) {
    using namespace Slipstream;

    auto [body, offset, bad_byte, expected_result] = GetParam();

    auto buffer = accumulator.GetFreeSpace();
    const std::size_t bytes_written = EncodeBodyWithBuffer(body,buffer.subspan<0,Codec::MinimumSpaceNeeded>());

    buffer[offset] = bad_byte;

    accumulator.SetBytesWritten(bytes_written);

    const auto result = accumulator.GetFrame();
    ASSERT_FALSE(result.has_value());

    const auto [frame_read_error, underlying_error] = result.error();
    ASSERT_EQ(frame_read_error, expected_result.result);
    ASSERT_EQ(underlying_error, expected_result.underlying_error);
}

constexpr Slipstream::Codec::FrameReadError ExpectedAccumulatorCorruptedEnumResult {
    .result = Slipstream::Codec::FrameReadErrorResult::CorruptedBody,
    .underlying_error = Slipstream::Codec::DecodeError::EnumByteOutOfRange,
};

INSTANTIATE_TEST_SUITE_P(AllAccumulatorEnumCorruption, AccumulatorEnumFailureTest, testing::Values(
FrameAccumulatorRejectData{
    .body = TestBodies::SampleTradeBody,
    .offset = WireOffsets::TradeBodyAggressorOffset,
    .bad_byte = std::byte{'E'},
    .expected_result = ExpectedAccumulatorCorruptedEnumResult,
},
FrameAccumulatorRejectData{
    .body = TestBodies::SampleSessionControlBody,
    .offset = WireOffsets::SessionControlBodySessionStateOffset,
    .bad_byte = std::byte{3},
    .expected_result = ExpectedAccumulatorCorruptedEnumResult
},
FrameAccumulatorRejectData{
    .body = TestBodies::SampleNewOrderBody,
    .offset = WireOffsets::NewOrderBodyOrderStatusOffset,
    .bad_byte = std::byte{'C'},
    .expected_result = ExpectedAccumulatorCorruptedEnumResult
},
FrameAccumulatorRejectData{
    .body = TestBodies::SampleNewOrderBody,
    .offset = WireOffsets::NewOrderBodySideOffset,
    .bad_byte = std::byte{'X'},
    .expected_result = ExpectedAccumulatorCorruptedEnumResult
},
FrameAccumulatorRejectData{
    .body = TestBodies::SampleExecReportBody,
    .offset = WireOffsets::ExecReportBodyReportStatusOffset,
    .bad_byte = std::byte{4},
    .expected_result = ExpectedAccumulatorCorruptedEnumResult
},
FrameAccumulatorRejectData{
    .body = TestBodies::SampleExecReportBody,
    .offset = WireOffsets::ExecReportBodyReasonCodeOffset,
    .bad_byte = std::byte{5},
    .expected_result = ExpectedAccumulatorCorruptedEnumResult
}
));
