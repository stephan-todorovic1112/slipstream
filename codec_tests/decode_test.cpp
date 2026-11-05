#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <expected>
#include <span>
#include <variant>

#include "slipstream/codec/decoder.hpp"
#include "slipstream/codec/encoder.hpp"
#include "body_printers.hpp"
#include "wire_offsets.hpp"
#include "test_bodies.hpp"

namespace DecodeTestHelpers {

    constexpr std::size_t BufferSize{64};
    constexpr std::byte Sentinel{0xFF};

}

class DecodeTests : public testing::Test {
protected:

    DecodeTests() : encoded_view(buffer) {
        buffer.fill(DecodeTestHelpers::Sentinel);
    }
    std::array<std::byte, DecodeTestHelpers::BufferSize> buffer;
    std::span<std::byte, DecodeTestHelpers::BufferSize> encoded_view;

    std::size_t EncodeBody(const Slipstream::Messages::Body& body) {
        return std::visit([this](const auto& alternative) -> std::size_t {
            return Slipstream::Codec::Encode(alternative, this->encoded_view);
        }, body);
    }

};

class DecodeSuccessTest : public DecodeTests,
public testing::WithParamInterface<Slipstream::Messages::Body> {};

TEST_P(DecodeSuccessTest, RoundTripSuccess) {
    using namespace Slipstream;

    const std::size_t bytes_written = EncodeBody(GetParam());
    const std::span<const std::byte> decoded_view(buffer.data(), bytes_written);

    const std::expected<Messages::Body,Codec::DecodeError> result = Codec::Decode(decoded_view);

    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result.value(), GetParam());
}

INSTANTIATE_TEST_SUITE_P(AllBodies, DecodeSuccessTest, testing::Values(
    TestBodies::SampleQuoteBody,
    TestBodies::SampleTradeBody,
    TestBodies::SampleHeartbeatBody,
    TestBodies::SampleSessionControlBody,
    TestBodies::SampleNewOrderBody,
    TestBodies::SampleExecReportBody
    ));

// Failure Test

TEST_F(DecodeTests, RejectsMalformedMsgType) {
    using namespace Slipstream;

    constexpr Messages::HeartbeatBody body{
        .ts_ns = 0x9E'8D'7C'6B'5A'49'38'27,
    };

    const std::size_t bytes_written = Codec::Encode(body, encoded_view);

    buffer[WireOffsets::MsgTypeOffset] = std::byte{55};

    const std::span<const std::byte> decoded_view(buffer.data(), bytes_written);

    const std::expected<Messages::Body, Codec::DecodeError> result = Codec::Decode(decoded_view);

    ASSERT_FALSE(result.has_value());
    ASSERT_EQ(result.error(), Codec::DecodeError::MalformedMsgType);

}

TEST_F(DecodeTests, RejectsTypeLenMismatch) {
    using namespace Slipstream;

    constexpr Messages::HeartbeatBody body{
        .ts_ns = 0x9E'8D'7C'6B'5A'49'38'27,
    };

    const std::size_t bytes_written = Codec::Encode(body, encoded_view);

    buffer[WireOffsets::BodyLengthLowByteOffset] = std::byte{44};
    buffer[WireOffsets::BodyLengthHighByteOffset] = std::byte{00};

    const std::span<const std::byte> decoded_view(buffer.data(), bytes_written);

    const std::expected<Messages::Body, Codec::DecodeError> result = Codec::Decode(decoded_view);

    ASSERT_FALSE(result.has_value());
    ASSERT_EQ(result.error(), Codec::DecodeError::TypeLenMismatch);

}

TEST_F(DecodeTests, RejectsInvalidVersionNumber) {
    using namespace Slipstream;

    constexpr Messages::HeartbeatBody body{
        .ts_ns = 0x9E'8D'7C'6B'5A'49'38'27,
    };

    const std::size_t bytes_written = Codec::Encode(body, encoded_view);

    buffer[WireOffsets::VersionOffset] = std::byte{2};

    const std::span<const std::byte> decoded_view(buffer.data(), bytes_written);

    const std::expected<Messages::Body, Codec::DecodeError> result = Codec::Decode(decoded_view);

    ASSERT_FALSE(result.has_value());
    ASSERT_EQ(result.error(), Codec::DecodeError::InvalidVersionNumber);

}

TEST_F(DecodeTests, RejectsEnumByteOutOfRange) {
    using namespace Slipstream;

    constexpr Messages::TradeBody body{
        .symbol = {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l'},
        .ts_ns = 0xD7'C8'B9'AA'9B'8C'7D'5E,
        .qty = 0xF1'E2'D3'C4,
        .px = 0x4F'3E'2D'1C'0B'7A'59'48,
        .aggressor = Messages::Aggressor::Seller,
        .trade_id = 0x37'26'15'04'73'5F'4E'3D,
    };

    const std::size_t bytes_written = Codec::Encode(body, encoded_view);

    buffer[WireOffsets::TradeBodyAggressorOffset] = std::byte{'E'};

    const std::span<const std::byte> decoded_view(buffer.data(), bytes_written);

    const std::expected<Messages::Body, Codec::DecodeError> result = Codec::Decode(decoded_view);

    ASSERT_FALSE(result.has_value());
    ASSERT_EQ(result.error(), Codec::DecodeError::EnumByteOutOfRange);

}
