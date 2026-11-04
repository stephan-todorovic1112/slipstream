#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <expected>
#include <span>
#include <variant>

#include "slipstream/codec/decoder.hpp"
#include "slipstream/codec/encoder.hpp"
#include "body_printers.hpp"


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
};

TEST_F(DecodeTests, RoundTripQuoteBodyCorrect) {

    using namespace Slipstream;

    constexpr Messages::QuoteBody body{
        .symbol = {'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L'},
        .ts_ns = 0xA1'B2'C3'D4'E5'2A'3B'4C,
        .bid_qty = 0xAB'BC'CD'DE,
        .bid_px = 0x0F'31'42'F2'A5'B9'DF'CC,
        .ask_qty = 0x35'94'F8'4C,
        .ask_px = 0x0C'73'6A'BA'F8'AC'EE'DE,
    };

    const std::size_t bytes_written = Codec::Encode(body, encoded_view);

    const std::span<const std::byte> decoded_view(buffer.data(), bytes_written);

    const std::expected<Messages::Body,Codec::DecodeError> result = Codec::Decode(decoded_view);

    ASSERT_TRUE(result.has_value()); // Holds Expected

    const auto* value = std::get_if<Messages::QuoteBody>(&result.value());

    ASSERT_NE(value, nullptr);
    ASSERT_EQ(*value, body);

}

TEST_F(DecodeTests, RoundTripTradeBodyCorrect) {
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

    const std::span<const std::byte> decoded_view(buffer.data(), bytes_written);

    const std::expected<Messages::Body, Codec::DecodeError> result = Codec::Decode(decoded_view);

    ASSERT_TRUE(result.has_value());

    const auto* value = std::get_if<Messages::TradeBody>(&result.value());

    ASSERT_NE(value, nullptr);
    ASSERT_EQ(*value, body);
}

TEST_F(DecodeTests, RoundTripHeartbeatBodyCorrect) {
    using namespace Slipstream;

    constexpr Messages::HeartbeatBody body{
        .ts_ns = 0x9E'8D'7C'6B'5A'49'38'27,
    };

    const std::size_t bytes_written = Codec::Encode(body, encoded_view);

    const std::span<const std::byte> decoded_view(buffer.data(), bytes_written);

    const std::expected<Messages::Body, Codec::DecodeError> result = Codec::Decode(decoded_view);

    ASSERT_TRUE(result.has_value());

    const auto* value = std::get_if<Messages::HeartbeatBody>(&result.value());

    ASSERT_NE(value, nullptr);
    ASSERT_EQ(*value, body);
}

TEST_F(DecodeTests, RoundTripSessionControlBodyCorrect) {
    using namespace Slipstream;

    constexpr Messages::SessionControlBody body{
        .ts_ns = 0xC6'B5'A4'93'82'71'60'5F,
        .state = Messages::SessionState::Close,
    };

    const std::size_t bytes_written = Codec::Encode(body, encoded_view);

    const std::span<const std::byte> decoded_view(buffer.data(), bytes_written);

    const std::expected<Messages::Body, Codec::DecodeError> result = Codec::Decode(decoded_view);

    ASSERT_TRUE(result.has_value());

    const auto* value = std::get_if<Messages::SessionControlBody>(&result.value());

    ASSERT_NE(value, nullptr);
    ASSERT_EQ(*value, body);
}

TEST_F(DecodeTests, RoundTripNewOrderBodyCorrect) {
    using namespace Slipstream;

    constexpr Messages::NewOrderBody body{
        .client_order_id = 0x9A'8B'7C'6D'5E'3F'3A'2B,
        .symbol = {'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X'},
        .status = Messages::OrderStatus::Accepted,
        .ts_ns = 0xE1'D2'C3'B4'A5'96'87'78,
        .trade_id = 0x7E'6F'60'5F'1D'2E'3D'4C,
        .side = Messages::Side::Buy,
        .qty = 0xF4'E3'D4'C5,
        .limit_px = 0x13'24'35'06'17'28'39'4A,
    };

    const std::size_t bytes_written = Codec::Encode(body, encoded_view);

    const std::span<const std::byte> decoded_view(buffer.data(), bytes_written);

    const std::expected<Messages::Body, Codec::DecodeError> result = Codec::Decode(decoded_view);

    ASSERT_TRUE(result.has_value());

    const auto* value = std::get_if<Messages::NewOrderBody>(&result.value());

    ASSERT_NE(value, nullptr);
    ASSERT_EQ(*value, body);

}

TEST_F(DecodeTests, RoundTripExecReportBodyCorrect) {
    using namespace Slipstream;
    constexpr Messages::ExecReportBody body{
        .client_order_id = 0xA7'96'85'74'63'52'41'30,
        .ts_ns = 0xEF'DE'CD'BC'AB'9A'89'78,
        .status = Messages::ReportStatus::Reject,
        .filled_qty = 0xF6'E5'D4'C3,
        .avg_px = 0x6F'5E'4D'3C'2B'1A'09'18,
        .reason_code = Messages::ReasonCode::Throttle,
    };

    const std::size_t bytes_written = Codec::Encode(body, encoded_view);

    const std::span<const std::byte> decoded_view(buffer.data(), bytes_written);

    const std::expected<Messages::Body, Codec::DecodeError> result = Codec::Decode(decoded_view);

    ASSERT_TRUE(result.has_value());

    const auto* value = std::get_if<Messages::ExecReportBody>(&result.value());

    ASSERT_NE(value, nullptr);
    ASSERT_EQ(*value, body);
}
