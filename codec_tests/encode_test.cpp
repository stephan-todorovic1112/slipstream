#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <stdexcept>

#include "slipstream/codec/encoder.hpp"
#include "slipstream/messages/gcmd.hpp"

namespace TestHelpers {

    constexpr std::size_t BufferSize{64UZ};
    constexpr std::byte Sentinel{0xFF};

    template <typename... Args>
    consteval std::array<std::byte, sizeof...(Args)> ToBytes(Args... args) {
        if (((args > 0xFF || args < 0x00) || ...)) {
            throw std::out_of_range("Bytes must be in range 0x00 to 0xFF");
        }
        return {static_cast<std::byte>(args)...};
    }

}  // namespace TestHelpers

class CodecTest : public testing::Test {
protected:
    CodecTest() : view_(buffer_) { buffer_.fill(TestHelpers::Sentinel); }

    [[nodiscard]] std::span<const std::byte> Tail(const std::size_t offset) const {
        return view_.subspan(offset);
    }

    std::array<std::byte, TestHelpers::BufferSize> buffer_;
    std::span<std::byte, TestHelpers::BufferSize> view_;
};

// GCMD Message Tests

TEST_F(CodecTest, SerializesQuoteBody) {
    using namespace Slipstream;

    constexpr Messages::QuoteBody body{
        .symbol = {'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L'},
        .ts_ns = 0xA1'B2'C3'D4'E5'2A'3B'4C,
        .bid_qty = 0xAB'BC'CD'DE,
        .bid_px = 0x0F'31'42'F2'A5'B9'DF'CC,
        .ask_qty = 0x35'94'F8'4C,
        .ask_px = 0x0C'73'6A'BA'F8'AC'EE'DE,
    };

    const std::size_t bytesWritten = Codec::Encode(body, view_);

    constexpr std::size_t bytesExpected =
        Codec::Constants::FrameHeaderBytes + Codec::MsgTraits<Messages::QuoteBody>::body_len;
    ASSERT_EQ(bytesWritten, bytesExpected);

    // Little Endian Expected Bytes
    constexpr std::array<std::byte, bytesExpected> expectedBuffer =
        TestHelpers::ToBytes(0x2C, 0x00,  // body_len
                             0x01,        // msg_type (QUOTE)
                             0x01,        // version
                             'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L',  // symbol
                             0x4C, 0x3B, 0x2A, 0xE5, 0xD4, 0xC3, 0xB2, 0xA1,              // ts_ns
                             0xDE, 0xCD, 0xBC, 0xAB,                                      // bid_qty
                             0xcc, 0xDF, 0xB9, 0xA5, 0xF2, 0x42, 0x31, 0x0F,              // bid_px
                             0x4C, 0xF8, 0x94, 0x35,                                      // ask_qty
                             0xDE, 0xEE, 0xAC, 0xF8, 0xBA, 0x6A, 0x73, 0x0C               // ask_px
        );

    EXPECT_THAT(view_.first(bytesWritten), testing::ElementsAreArray(expectedBuffer));
    EXPECT_THAT(Tail(bytesWritten), testing::Each(TestHelpers::Sentinel));
}

TEST_F(CodecTest, SerializesTradeBody) {
    using namespace Slipstream;
    constexpr Messages::TradeBody body{
        .symbol = {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l'},
        .ts_ns = 0xD7'C8'B9'AA'9B'8C'7D'5E,
        .qty = 0xF1'E2'D3'C4,
        .px = 0x4F'3E'2D'1C'0B'7A'59'48,
        .aggressor = Messages::Aggressor::Seller,
        .trade_id = 0x37'26'15'04'73'5F'4E'3D,
    };

    const std::size_t bytesWritten = Codec::Encode(body, view_);
    constexpr std::size_t bytesExpected =
        Codec::Constants::FrameHeaderBytes + Codec::MsgTraits<Messages::TradeBody>::body_len;
    ASSERT_EQ(bytesWritten, bytesExpected);

    constexpr std::array<std::byte, bytesExpected> expectedBuffer =
        TestHelpers::ToBytes(0x29, 0x00,  // body_len
                             0x02,        // msg_type (TRADE)
                             0x01,        // version
                             'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l',  // symbol
                             0x5E, 0x7D, 0x8C, 0x9B, 0xAA, 0xB9, 0xC8, 0xD7,              // ts_ns
                             0xC4, 0xD3, 0xE2, 0xF1,                                      // qty
                             0x48, 0x59, 0x7A, 0x0B, 0x1C, 0x2D, 0x3E, 0x4F,              // px
                             'S',                                            // aggressor
                             0x3D, 0x4E, 0x5F, 0x73, 0x04, 0x15, 0x26, 0x37  // id
        );

    EXPECT_THAT(view_.first(bytesWritten), testing::ElementsAreArray(expectedBuffer));
    EXPECT_THAT(Tail(bytesWritten), testing::Each(TestHelpers::Sentinel));
}

TEST_F(CodecTest, SerializesHeartbeatBody) {
    using namespace Slipstream;
    constexpr Messages::HeartbeatBody body{
        .ts_ns = 0x9E'8D'7C'6B'5A'49'38'27,
    };

    constexpr std::size_t bytesExpected =
        Codec::Constants::FrameHeaderBytes + Codec::MsgTraits<Messages::HeartbeatBody>::body_len;
    const std::size_t bytesWritten = Codec::Encode(body, view_);

    ASSERT_EQ(bytesWritten, bytesExpected);

    constexpr std::array<std::byte, bytesExpected> expectedBuffer =
        TestHelpers::ToBytes(0x08, 0x00,                                     // body_len
                             0x03,                                           // msg_type (HEARTBEAT)
                             0x01,                                           // version
                             0x27, 0x38, 0x49, 0x5A, 0x6B, 0x7C, 0x8D, 0x9E  // ts_ns
        );

    EXPECT_THAT(view_.first(bytesWritten), testing::ElementsAreArray(expectedBuffer));
    EXPECT_THAT(Tail(bytesWritten), testing::Each(TestHelpers::Sentinel));
}

TEST_F(CodecTest, SerializesSessionControlBody) {
    using namespace Slipstream;
    constexpr Messages::SessionControlBody body{
        .ts_ns = 0xC6'B5'A4'93'82'71'60'5F,
        .state = Messages::SessionState::Close,
    };

    constexpr std::size_t bytesExpected = Codec::Constants::FrameHeaderBytes +
                                          Codec::MsgTraits<Messages::SessionControlBody>::body_len;
    const std::size_t bytesWritten = Codec::Encode(body, view_);

    ASSERT_EQ(bytesWritten, bytesExpected);

    constexpr std::array<std::byte, bytesExpected> expectedBuffer =
        TestHelpers::ToBytes(0x09, 0x00,  // body_len
                             0x04,        // msg_type (SESSION_CONTROL)
                             0x01,        // version
                             0x5F, 0x60, 0x71, 0x82, 0x93, 0xA4, 0xB5, 0xC6,  // ts_ns
                             0x02                                             // state (CLOSE)
        );

    EXPECT_THAT(view_.first(bytesWritten), testing::ElementsAreArray(expectedBuffer));
    EXPECT_THAT(Tail(bytesWritten), testing::Each(TestHelpers::Sentinel));
}

// GCOE Message Tests

TEST_F(CodecTest, SerializesNewOrderBody) {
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

    const size_t bytesWritten = Codec::Encode(body, view_);
    constexpr size_t bytesExpected =
        Codec::Constants::FrameHeaderBytes + Codec::MsgTraits<Messages::NewOrderBody>::body_len;

    ASSERT_EQ(bytesWritten, bytesExpected);

    constexpr std::array<std::byte, bytesExpected> expectedBuffer =
        TestHelpers::ToBytes(0x32, 0x00,  // body_len
                             0x0A,        // msg_type (NEW_ORDER)
                             0x01,        // version
                             0x2B, 0x3A, 0x3F, 0x5E, 0x6D, 0x7C, 0x8B, 0x9A,  // client_order_id
                             'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X',  // symbol
                             'A',                                                         // status
                             0x78, 0x87, 0x96, 0xA5, 0xB4, 0xC3, 0xD2, 0xE1,              // ts_ns
                             0x4C, 0x3D, 0x2E, 0x1D, 0x5F, 0x60, 0x6F, 0x7E,  // trade_id
                             'B',                                             // side
                             0xC5, 0xD4, 0xE3, 0xF4,                          // qty
                             0x4A, 0x39, 0x28, 0x17, 0x06, 0x35, 0x24, 0x13   // limit_px
        );

    EXPECT_THAT(view_.first(bytesWritten), testing::ElementsAreArray(expectedBuffer));
    EXPECT_THAT(Tail(bytesWritten), testing::Each(TestHelpers::Sentinel));
}

TEST_F(CodecTest, SerializesExecReportBody) {
    using namespace Slipstream;

    constexpr Messages::ExecReportBody body{
        .client_order_id = 0xA7'96'85'74'63'52'41'30,
        .ts_ns = 0xEF'DE'CD'BC'AB'9A'89'78,
        .status = Messages::ReportStatus::Reject,
        .filled_qty = 0xF6'E5'D4'C3,
        .avg_px = 0x6F'5E'4D'3C'2B'1A'09'18,
        .reason_code = Messages::ReasonCode::Throttle,
    };

    constexpr std::size_t bytesExpected =
        Codec::Constants::FrameHeaderBytes + Codec::MsgTraits<Messages::ExecReportBody>::body_len;
    const std::size_t bytesWritten = Codec::Encode(body, view_);

    ASSERT_EQ(bytesWritten, bytesExpected);

    constexpr std::array<std::byte, bytesExpected> expectedBuffer =
        TestHelpers::ToBytes(0x1E, 0x00,  // body_len
                             0x0B,        // msg_type (EXEC_REPORT)
                             0x01,        // version
                             0x30, 0x41, 0x52, 0x63, 0x74, 0x85, 0x96, 0xA7,  // client_order_id
                             0x78, 0x89, 0x9A, 0xAB, 0xBC, 0xCD, 0xDE, 0xEF,  // ts_ns
                             0x03,                                            // status (REJECT)
                             0xC3, 0xD4, 0xE5, 0xF6,                          // filled_qty
                             0x18, 0x09, 0x1A, 0x2B, 0x3C, 0x4D, 0x5E, 0x6F,  // avg_px
                             0x04  // reason_code (THROTTLE)
        );

    EXPECT_THAT(view_.first(bytesExpected), testing::ElementsAreArray(expectedBuffer));
    EXPECT_THAT(Tail(bytesWritten), testing::Each(TestHelpers::Sentinel));
}
