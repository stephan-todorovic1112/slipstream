#include <gtest/gtest.h>
#include <stdexcept>
#include "GCMD/gcmd_msg.hpp"
#include "Encoder/encoder.hpp"
#include "gmock/gmock-matchers.h"

namespace TestHelpers {

    constexpr std::size_t BUFFER_SIZE {64UZ};
    constexpr std::byte SENTINEL {0xFF};

    template <typename... Args>
    consteval std::array<std::byte, sizeof...(Args)> ToBytes(Args... args) {
        if (((args > 0xFF || args < 0x00) || ...)) {
            throw std::out_of_range("Bytes must be in range 0x00 to 0xFF");
        }
        return {static_cast<std::byte>(args)...};
    }

}

class CodecTest : public testing::Test {
protected:
    CodecTest() : view_(buffer_) {
        buffer_.fill(TestHelpers::SENTINEL);
    }

    [[nodiscard]] std::span<const std::byte> Tail(const std::size_t offset) const {
        return view_.subspan(offset);
    }

    std::array<std::byte, TestHelpers::BUFFER_SIZE> buffer_;
    std::span<std::byte, TestHelpers::BUFFER_SIZE> view_;

};

TEST_F(CodecTest, SerializesQuoteBody) {

    QuoteBody body {
        .symbol = {'A','B','C','D','E','F','G','H','I','J','K','L'},
        .ts_ns = 0xA1'B2'C3'D4'E5'2A'3B'4C,
        .bid_qty = 0xAB'BC'CD'DE,
        .bid_px = 0x0F'31'42'F2'A5'B9'DF'CC,
        .ask_qty = 0x35'94'F8'4C,
        .ask_px = 0x0C'73'6A'BA'F8'AC'EE'DE,
    };

    const std::size_t bytesWritten = Codec::Encode(body, view_);

    constexpr std::size_t bytesExpected = CodecConstants::FrameHeaderBytes + msg_traits<QuoteBody>::body_len;
    ASSERT_EQ(bytesWritten, bytesExpected);

    // Little Endian Expected Bytes
    constexpr std::array<std::byte, bytesExpected> expectedBuffer = TestHelpers::ToBytes(
        0x2C, 0x00,                                          // body_len
        0x01,                                                // msg_type
        0x01,                                                // version
        'A','B','C','D','E','F','G','H','I','J','K','L',     // symbol
        0x4C, 0x3B, 0x2A, 0xE5, 0xD4 , 0xC3 , 0xB2 , 0xA1,   // ts_ns
        0xDE, 0xCD, 0xBC, 0xAB,                              // bid_qty
        0xcc, 0xDF, 0xB9, 0xA5, 0xF2,0x42, 0x31, 0x0F,       // bid_px
        0x4C, 0xF8, 0x94, 0x35,                              // ask_qty
        0xDE, 0xEE, 0xAC, 0xF8, 0xBA, 0x6A, 0x73, 0x0C       // ask_px
        );

    EXPECT_THAT(view_.first(bytesWritten), testing::ElementsAreArray(expectedBuffer));
    EXPECT_THAT(Tail(bytesExpected), testing::Each(TestHelpers::SENTINEL));
}

TEST_F(CodecTest, SerializesNewOrderBody) {
    NewOrderBody body {
        .client_order_id = 0x9A'8B'7C'6D'5E'3F'3A'2B,
        .symbol = {'M','N','O','P','Q','R','S','T','U','V','W','X'},
        .status = OrderStatus::ACCEPTED,
        .ts_ns = 0xE1'D2'C3'B4'A5'96'87'78,
        .trade_id = 0x7E'6F'60'5F'1D'2E'3D'4C,
        .side = Side::BUY,
        .qty = 0xF4'E3'D4'C5,
        .limit_px = 0x13'24'35'06'17'28'39'4A,
    };

    const size_t bytesWritten = Codec::Encode(body, view_);
    constexpr size_t bytesExpected = CodecConstants::FrameHeaderBytes + msg_traits<NewOrderBody>::body_len;

    ASSERT_EQ(bytesWritten, bytesExpected);

    constexpr std::array<std::byte, bytesExpected> expectedBuffer = TestHelpers::ToBytes(
        0x32, 0x00,                                          // body_len
        0x0A,                                                // msg_type
        0x01,                                                // version
        0x2B, 0x3A, 0x3F, 0x5E, 0x6D, 0x7C, 0x8B, 0x9A,      // client_order_id
        'M','N','O','P','Q','R','S','T','U','V','W','X',     // symbol
        'A',                                                 // status
        0x78, 0x87, 0x96, 0xA5, 0xB4, 0xC3, 0xD2, 0xE1,      // ts_ns
        0x4C, 0x3D, 0x2E, 0x1D, 0x5F, 0x60, 0x6F, 0x7E,      // trade_id
        'B',                                                 // side
        0xC5, 0xD4, 0xE3, 0xF4,                              // qty
        0x4A, 0x39, 0x28, 0x17, 0x06, 0x35, 0x24, 0x13       // limit_px
        );

    EXPECT_THAT(view_.first(bytesWritten), testing::ElementsAreArray(expectedBuffer));
    EXPECT_THAT(Tail(bytesExpected), testing::Each(TestHelpers::SENTINEL));
}