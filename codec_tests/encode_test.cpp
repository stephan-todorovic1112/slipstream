#include <gtest/gtest.h>
#include <stdexcept>
#include "GCMD/gcmd_msg.hpp"
#include "Encoder/encoder.hpp"
#include "gmock/gmock-matchers.h"

namespace TestHelpers {

    template <typename... Args>
    consteval std::array<std::byte, sizeof...(Args)> ToBytes(Args... args) {
        if (((args > 0xFF || args < 0x00) || ...)) {
            throw std::out_of_range("Bytes must be in range 0x00 to 0xFF");
        }
        return {static_cast<std::byte>(args)...};
    }
}

TEST(EncodeTest, SerializesQuoteBody) {

    QuoteBody body {
        .symbol = {'A','B','C','D','E','F','G','H','I','J','K','L'},
        .ts_ns = 0xA1'B2'C3'D4'E5'2A'3B'4C,
        .bid_qty = 0xAB'BC'CD'DE,
        .bid_px = 0x0F'31'42'F2'A5'B9'DF'CC,
        .ask_qty = 0x35'94'F8'4C,
        .ask_px = 0x0C'73'6A'BA'F8'AC'EE'DE,
    };

    constexpr std::byte sentinel {0xFF};

    std::array<std::byte, 64> buffer;
    buffer.fill(sentinel);

    std::span buffer_view {buffer};

    const std::size_t bytesWritten = Codec::Encode(body, buffer_view);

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

    EXPECT_THAT(buffer_view.first(bytesWritten), testing::ElementsAreArray(expectedBuffer));
}