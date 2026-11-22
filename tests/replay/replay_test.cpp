#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "csv_parser_helper.hpp"
#include "to_bytes.hpp"
#include "slipstream/replay/replay.hpp"

/*
 * Test 1:
 * Fake Sender
 * CSV Parser with fake data
 * start_time
 *
 */

namespace {

    // FrameHeader + QuoteBody: 09:30:00.003,Q,SYNTH3,87.37,55,87.49,50  (4 + 44 = 48 bytes)
    constexpr auto QuoteBytesEncoded = TestHelpers::ToBytes(
        // --- FrameHeader ---
        // body_len = 44
        0x2C, 0x00,
        // msg_type = Quote
        0x01,
        // version = 1
        0x01,
        // --- QuoteBody ---
        // symbol[12] = "SYNTH3"
        0x53, 0x59, 0x4E, 0x54, 0x48, 0x33, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        // ts_ns = 34200003000000
        0xC0, 0xB6, 0x07, 0xCF, 0x1A, 0x1F, 0x00, 0x00,
        // bid_qty = 55
        0x37, 0x00, 0x00, 0x00,
        // bid_px = 873700 (87.37)
        0xE4, 0x54, 0x0D, 0x00, 0x00, 0x00, 0x00, 0x00,
        // ask_qty = 50
        0x32, 0x00, 0x00, 0x00,
        // ask_px = 874900 (87.49)
        0x94, 0x59, 0x0D, 0x00, 0x00, 0x00, 0x00, 0x00
    );

    // FrameHeader + TradeBody: 09:30:00.003,T,SYNTH3,248.53,65,B  (4 + 41 = 45 bytes)
    constexpr auto TradeBytesEncoded = TestHelpers::ToBytes(
        // --- FrameHeader ---
        // body_len = 41
        0x29, 0x00,
        // msg_type = Trade
        0x02,
        // version = 1
        0x01,
        // --- TradeBody ---
        // symbol[12] = "SYNTH3"
        0x53, 0x59, 0x4E, 0x54, 0x48, 0x33, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        // ts_ns = 34200003000000
        0xC0, 0xB6, 0x07, 0xCF, 0x1A, 0x1F, 0x00, 0x00,
        // qty = 65
        0x41, 0x00, 0x00, 0x00,
        // px = 2485300 (248.53)
        0x34, 0xEC, 0x25, 0x00, 0x00, 0x00, 0x00, 0x00,
        // aggressor = Buyer ('B')
        0x42,
        // trade_id = 3
        0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    );

    struct ReplaySuccessTestData {
        std::string name;
        std::vector<std::string_view> csv_rows;
        std::span<const std::byte> expected_bytes;
        int expected_sends;
        bool send_quotes; // tell test to send quotes or trades
    };

    enum class MockSenderError : std::uint8_t {
        SomethingWentWrong = 0,
    };

    class MockSender {
        public:
        mutable std::vector<std::byte> encoded_data;
        mutable int num_sends{0};
        int fails_on_send{-1};

        std::optional<MockSenderError> Send(const std::span<const std::byte> data) const {
            if (++num_sends == fails_on_send) {
                return MockSenderError::SomethingWentWrong;
            };
            encoded_data.assign(data.begin(), data.end());
            return std::nullopt;
        }
        MockSender() = default;
        MockSender(int fail_on) : fails_on_send(fail_on) {}

    };

    class ReplaySuccessTest : public CsvParserTest, public testing::WithParamInterface<ReplaySuccessTestData>{};

    TEST_P(ReplaySuccessTest, ReplaySuccess) {
        using namespace Slipstream::Replay;

        auto [name,csv_rows, expected_bytes, expected_sends, send_quotes] = GetParam();

        // Write csv_rows to temp file and set up parser
        std::string file_contents;

        for (const auto& rows : csv_rows) {
            file_contents.append(rows);
        }

        ASSERT_NO_FATAL_FAILURE(WriteFile(file_contents));
        CSVParser parser(file_path.string());
        const auto init_error = parser.Initialize();
        ASSERT_FALSE(init_error.has_value());

        MockSender sender{};

        ReplayResult<MockSender> replay_result;
        if (send_quotes) {
            replay_result = Replay<Slipstream::Messages::QuoteBody>(parser, sender, std::chrono::steady_clock::now());
        } else {
            replay_result = Replay<Slipstream::Messages::TradeBody>(parser, sender, std::chrono::steady_clock::now());
        }

        // No Errors
        ASSERT_TRUE(replay_result.has_value());

        // Sent Correct Amount
        ASSERT_EQ(sender.num_sends, expected_sends);

        // Bytes Match
        EXPECT_THAT(sender.encoded_data, testing::ElementsAreArray(expected_bytes));

    }

    INSTANTIATE_TEST_SUITE_P(ReplaySuccessCases, ReplaySuccessTest, testing::Values(
    ReplaySuccessTestData{
        .name = "SendsQuoteOnly",
        .csv_rows = {
            "Timestamp,Type,Symbol,BidPrice,BidQty,AskPrice,AskQty,Price,Qty,Aggressor\n",
            "09:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,\n",
            "09:30:00.003,T,SYNTH3,,,,,248.53,65,B\n",
        },
        .expected_bytes = QuoteBytesEncoded,
        .expected_sends = 1,
        .send_quotes = true,
    },
    ReplaySuccessTestData{
        .name = "SendsTradeOnly",
        .csv_rows = {
            "Timestamp,Type,Symbol,BidPrice,BidQty,AskPrice,AskQty,Price,Qty,Aggressor\n",
            "09:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,\n",
            "09:30:00.003,T,SYNTH3,,,,,248.53,65,B\n",
        },
        .expected_bytes = TradeBytesEncoded, // trade_id is row number so this must be = 3
        .expected_sends = 1,
        .send_quotes = false,
    }
    ),
    [](const testing::TestParamInfo<ReplaySuccessTestData>& param_info) {
        return param_info.param.name;
    }
    );

    struct ReplayFailureTestData {
        std::string name;
        std::vector<std::string_view> csv_rows;
        int expected_sends;
        Slipstream::Replay::ReplayResult<MockSender>::error_type replay_result;
        bool send_quotes; // tell test to send quotes or trades
        int send_fail_at{-1}; // -1 = Never fail to send
    };

    class ReplayFailureTest : public CsvParserTest, public testing::WithParamInterface<ReplayFailureTestData>{};

    TEST_P(ReplayFailureTest, ReplayFailure) {
        using namespace Slipstream::Replay;

        auto param = GetParam();

        // Write csv_rows to temp file and set up parser
        std::string file_contents;

        for (const auto& rows : param.csv_rows) {
            file_contents.append(rows);
        }

        ASSERT_NO_FATAL_FAILURE(WriteFile(file_contents));
        CSVParser parser(file_path.string());
        const auto init_error = parser.Initialize();
        ASSERT_FALSE(init_error.has_value());

        MockSender sender{param.send_fail_at};

        ReplayResult<MockSender> replay_result;
        if (param.send_quotes) {
            replay_result = Replay<Slipstream::Messages::QuoteBody>(parser, sender, std::chrono::steady_clock::now());
        } else {
            replay_result = Replay<Slipstream::Messages::TradeBody>(parser, sender, std::chrono::steady_clock::now());
        }

        // Should Error
        ASSERT_FALSE(replay_result.has_value());

        ASSERT_EQ(sender.num_sends, param.expected_sends);

        const auto replay_error = replay_result.error();
        ASSERT_EQ(param.replay_result, replay_error);


    }

    INSTANTIATE_TEST_SUITE_P(ReplayFailureCases, ReplayFailureTest, testing::Values(
    ReplayFailureTestData{
        .name = "FailsInvalidCommaCount",
        .csv_rows = {
            "Timestamp,Type,Symbol,BidPrice,BidQty,AskPrice,AskQty,Price,Qty,Aggressor\n",
            "09:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,\n",
            "BAD_ROW\n",
        },
        .expected_sends = 1,
        .replay_result = Slipstream::Replay::CsvErrorResult{
            .line_number = 3,
            .parse_error = Slipstream::Replay::CsvParseError::InvalidCommaCount,
        },
        .send_quotes = true,
    },
    ReplayFailureTestData{
        .name = "FailsWithTimestampOutOfOrder",
        .csv_rows = {
            "Timestamp,Type,Symbol,BidPrice,BidQty,AskPrice,AskQty,Price,Qty,Aggressor\n",
            "10:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,\n",
            "09:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,\n", // Earlier
        },
        .expected_sends = 1,
        .replay_result = Slipstream::Replay::SchedulerError::TimestampOutOfOrder,
        .send_quotes = true,
    },
    ReplayFailureTestData{
        .name = "FailsWithTimestampOutOfOrderOtherType",
        .csv_rows = {
            "Timestamp,Type,Symbol,BidPrice,BidQty,AskPrice,AskQty,Price,Qty,Aggressor\n",
            "10:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,\n", // t0 is read from row 1
            "09:30:00.003,T,SYNTH3,,,,,248.53,65,B\n", // Earlier Trade
        },
        .expected_sends = 0,
        .replay_result = Slipstream::Replay::SchedulerError::TimestampOutOfOrder,
        .send_quotes = false,
    },
    ReplayFailureTestData{
        .name = "FailsAtSendOne",
        .csv_rows = {
            "Timestamp,Type,Symbol,BidPrice,BidQty,AskPrice,AskQty,Price,Qty,Aggressor\n",
            "09:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,\n",
            "09:30:00.004,Q,SYNTH3,87.37,55,87.49,50,,,\n",
        },
        .expected_sends = 1,
        .replay_result = MockSenderError::SomethingWentWrong,
        .send_quotes = true,
        .send_fail_at = 1
    }
    ),
    [](const testing::TestParamInfo<ReplayFailureTestData>& param_info) {
        return param_info.param.name;
    }
    );


}
