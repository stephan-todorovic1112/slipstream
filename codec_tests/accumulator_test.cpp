#include <gtest/gtest.h>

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
    std::size_t EncodeBody(const Slipstream::Messages::Body& msg_body, std::span<std::byte, Size> buffer) {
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

    const std::size_t bytes_written = EncodeBody(GetParam(), msg_body_view);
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

INSTANTIATE_TEST_SUITE_P(AllBodies, AccumulatorTest, testing::Values(
    TestBodies::SampleQuoteBody,
    TestBodies::SampleTradeBody,
    TestBodies::SampleHeartbeatBody,
    TestBodies::SampleSessionControlBody,
    TestBodies::SampleNewOrderBody,
    TestBodies::SampleExecReportBody
    ));

