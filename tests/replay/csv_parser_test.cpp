#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <variant>

#include "slipstream/replay/csv_parse_error.hpp"
#include "slipstream/replay/csv_parser.hpp"

namespace {

    struct CsvParserTestData {
        std::vector<std::string_view> csv_rows;
        std::vector<Slipstream::Replay::CSVParseResult> results;
    };

    class CsvParserTest : public testing::Test {
    protected:
        std::filesystem::path file_path;

        void SetUp() override {
            const auto* test_info = testing::UnitTest::GetInstance()->current_test_info();
            std::string file_name = std::string(test_info->test_suite_name()) + "_" + test_info->name() + ".csv";
            std::ranges::replace(file_name,'/', '_');
            file_path = std::filesystem::path(testing::TempDir()) / file_name;
        }

        void TearDown() override {
            std::error_code error;
            std::filesystem::remove(file_path, error);
        }

        void WriteFile(std::string_view text) const {
            std::ofstream out(file_path, std::ios::binary | std::ios::trunc);

            ASSERT_TRUE(out.is_open());

            out.write(text.data(), static_cast<std::streamsize>(text.size()));
            ASSERT_TRUE(out.good());
        }
    };

    class CsvParserSuccessTest : public CsvParserTest, public testing::WithParamInterface<CsvParserTestData> {};

    TEST_P(CsvParserSuccessTest, ParseSuccessTests) {
        using namespace Slipstream;
        const auto& [csv_rows, results] = GetParam();

        std::string file_contents;

        for (const auto& rows : csv_rows) {
            file_contents.append(rows);
        }

        ASSERT_NO_FATAL_FAILURE(WriteFile(file_contents));

        Replay::CSVParser parser(file_path.string());
        const auto init_error = parser.Initialize();
        ASSERT_FALSE(init_error.has_value());

        for (const auto& expected_result : results) {
            const auto parse_line_result = parser.ParseLine();
            ASSERT_TRUE(parse_line_result.has_value()); // Does not error

            const auto result_value = parse_line_result.value();
            ASSERT_TRUE(result_value.has_value()); // Not Null

            ASSERT_EQ(result_value.value(), expected_result);
        }

        // N+1 ParseLine -> Returns std::nullopt
        {
            const auto parse_line_result = parser.ParseLine();
            ASSERT_TRUE(parse_line_result.has_value()); // Does not error

            const auto result_value = parse_line_result.value();
            ASSERT_FALSE(result_value.has_value()); // Null
        }
    }

    INSTANTIATE_TEST_SUITE_P(CsvParserSuccessCases, CsvParserSuccessTest, testing::Values(
    CsvParserTestData{
        .csv_rows = {
            "Timestamp,Type,Symbol,BidPrice,BidQty,AskPrice,AskQty,Price,Qty,Aggressor\n",
            "09:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,\n",
            "09:30:00.003,T,SYNTH3,,,,,248.53,65,B\n",
        },
        .results = {
                Slipstream::Messages::QuoteBody
                {
                    .symbol = {'S', 'Y', 'N', 'T', 'H', '3'},
                    .ts_ns = 34'200'003'000'000,
                    .bid_qty = 55,
                    .bid_px = 873700,
                    .ask_qty = 50,
                    .ask_px = 874900,
                },
            Slipstream::Messages::TradeBody
                {
                    .symbol = {'S','Y','N','T','H','3'},
                    .ts_ns = 34'200'003'000'000,
                    .qty = 65,
                    .px = 2485300,
                    .aggressor = Slipstream::Messages::Aggressor::Buyer,
                    .trade_id = 3, // <-- Line Number 3
                },
        }
    },
    CsvParserTestData{
        .csv_rows = {
            "# Comment - 1\n",
            "# Comment - 2\n",
            "# Comment - 3\n",
            "# Comment - 4\n",
            "# Comment - 5\n",
            "Timestamp,Type,Symbol,BidPrice,BidQty,AskPrice,AskQty,Price,Qty,Aggressor\n",
            "09:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,\n",
            "09:30:00.003,T,SYNTH3,,,,,248.53,65,B\n",
        },
        .results = {
                Slipstream::Messages::QuoteBody
                {
                    .symbol = {'S', 'Y', 'N', 'T', 'H', '3'},
                    .ts_ns = 34'200'003'000'000,
                    .bid_qty = 55,
                    .bid_px = 873700,
                    .ask_qty = 50,
                    .ask_px = 874900,
                },
            Slipstream::Messages::TradeBody
                {
                    .symbol = {'S','Y','N','T','H','3'},
                    .ts_ns = 34'200'003'000'000,
                    .qty = 65,
                    .px = 2485300,
                    .aggressor = Slipstream::Messages::Aggressor::Buyer,
                    .trade_id = 8,
                }
        }
    },
    CsvParserTestData{
        .csv_rows = {
            "Timestamp,Type,Symbol,BidPrice,BidQty,AskPrice,AskQty,Price,Qty,Aggressor\r\n",
            "09:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,\r\n",
            "09:30:00.003,T,SYNTH3,,,,,248.53,65,B\r\n",
        },
        .results = {
                Slipstream::Messages::QuoteBody
                {
                    .symbol = {'S', 'Y', 'N', 'T', 'H', '3'},
                    .ts_ns = 34'200'003'000'000,
                    .bid_qty = 55,
                    .bid_px = 873700,
                    .ask_qty = 50,
                    .ask_px = 874900,
                },
            Slipstream::Messages::TradeBody
                {
                    .symbol = {'S','Y','N','T','H','3'},
                    .ts_ns = 34'200'003'000'000,
                    .qty = 65,
                    .px = 2485300,
                    .aggressor = Slipstream::Messages::Aggressor::Buyer,
                    .trade_id = 3, // <-- Line Number 3
                },
        }
    },
    CsvParserTestData{
        .csv_rows = {
            "Timestamp,Type,Symbol,BidPrice,BidQty,AskPrice,AskQty,Price,Qty,Aggressor\n",
            "09:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,\n",
            "09:30:00.003,T,SYNTH3,,,,,248.53,65,B",
        },
        .results = {
                Slipstream::Messages::QuoteBody
                {
                    .symbol = {'S', 'Y', 'N', 'T', 'H', '3'},
                    .ts_ns = 34'200'003'000'000,
                    .bid_qty = 55,
                    .bid_px = 873700,
                    .ask_qty = 50,
                    .ask_px = 874900,
                },
            Slipstream::Messages::TradeBody
                {
                    .symbol = {'S','Y','N','T','H','3'},
                    .ts_ns = 34'200'003'000'000,
                    .qty = 65,
                    .px = 2485300,
                    .aggressor = Slipstream::Messages::Aggressor::Buyer,
                    .trade_id = 3, // <-- Line Number 3
                },
        }
    }
    ));

    // Failure Tests

    TEST_F(CsvParserTest, NonExistentFileReturnsFailOnOpen) {
        using namespace Slipstream;

        Replay::CSVParser parser("/invalid/file/path.csv");
        const auto init_error = parser.Initialize();
        ASSERT_TRUE(init_error.has_value());

        constexpr Replay::CsvErrorResult expected_error = {
            .line_number = 0,
            .parse_error = Replay::CsvParseError::FailedOnOpen,
        };

        const auto [line_number, parse_error] = init_error.value();

        ASSERT_EQ(line_number, expected_error.line_number);
        ASSERT_EQ(parse_error, expected_error.parse_error);
    }

    TEST_F(CsvParserTest, EmptyFileReturnsHeaderNotFound) {
        using namespace Slipstream;

        std::string file_contents{""};

        ASSERT_NO_FATAL_FAILURE(WriteFile(file_contents));

        Replay::CSVParser parser(file_path.string());
        const auto init_error = parser.Initialize();
        ASSERT_TRUE(init_error.has_value());

        constexpr Replay::CsvErrorResult expected_error = {
            .line_number = 1,
            .parse_error = Replay::CsvParseError::HeaderNotFound,
        };

        const auto [line_number, parse_error] = init_error.value();

        ASSERT_EQ(line_number, expected_error.line_number);
        ASSERT_EQ(parse_error, expected_error.parse_error);
    }

    struct CsvParserFailureTestData {
        std::vector<std::string_view> csv_rows;
        Slipstream::Replay::CsvErrorResult expected_error;
    };

    class CsvParserFailureTest : public CsvParserTest, public testing::WithParamInterface<CsvParserFailureTestData> {};

    TEST_P(CsvParserFailureTest, CsvParseFailsInvalidInput) {
        using namespace Slipstream;
        const auto [csv_rows, expected_error] = GetParam();

        std::string file_contents;

        for (const auto& row : csv_rows) {
            file_contents.append(row);
        }

        ASSERT_NO_FATAL_FAILURE(WriteFile(file_contents));

        Replay::CSVParser parser(file_path.string());
        const auto init_error = parser.Initialize();
        ASSERT_TRUE(init_error.has_value());

        const auto [line_number, parse_error] = init_error.value();
        ASSERT_EQ(line_number, expected_error.line_number);
        ASSERT_EQ(parse_error, expected_error.parse_error);
    }

    INSTANTIATE_TEST_SUITE_P(CsvParserFailureCases, CsvParserFailureTest, testing::Values(
    CsvParserFailureTestData{
        .csv_rows = {
            "# Comment - 1\n",
            "# Comment - 2\n",
            "# Comment - 3\n",
            "# Comment - 4\n",
            "# Comment - 5\n",
            "INVALID_HEADER\n",
            "09:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,\n",
            "09:30:00.003,T,SYNTH3,,,,,248.53,65,B\n",
        },
        .expected_error = {
                .line_number = 6,
                .parse_error = Slipstream::Replay::CsvParseError::HeaderNotFound
        }
    }
    ));

    TEST_F(CsvParserFailureTest, ValidFileWithBadDataRowFails) {
        using namespace Slipstream;

        const std::vector<std::string_view> csv_rows = {
            "# Comment - 1\n",
            "# Comment - 2\n",
            "# Comment - 3\n",
            "# Comment - 4\n",
            "# Comment - 5\n",
            "Timestamp,Type,Symbol,BidPrice,BidQty,AskPrice,AskQty,Price,Qty,Aggressor\n",
            "09:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,\n", // Line = 7
            "BAD_ROW\n", // Line = 8
            "09:30:00.003,TOO_LONG,SYNTH3,87.37,55,87.49,50,,,\n", // Line 9
            "09:30:00.003,X,SYNTH3,87.37,55,87.49,50,,,\n", // Line 10
        };

        constexpr Replay::CSVParseResult expected_quote_body = Messages::QuoteBody{
            .symbol = {'S', 'Y', 'N', 'T', 'H', '3'},
            .ts_ns = 34'200'003'000'000,
            .bid_qty = 55,
            .bid_px = 873700,
            .ask_qty = 50,
            .ask_px = 874900,
        };

        std::string file_contents;
        for (const auto& row : csv_rows) {
            file_contents.append(row);
        }

        ASSERT_NO_FATAL_FAILURE(WriteFile(file_contents));

        Replay::CSVParser parser(file_path.string());
        const auto init_error = parser.Initialize();
        ASSERT_FALSE(init_error.has_value());

        // First Valid Row Succeeds (Line = 7)
        {
            const auto parse_line_result = parser.ParseLine();
            ASSERT_TRUE(parse_line_result.has_value()); // Does not error

            const auto result_value = parse_line_result.value();
            ASSERT_TRUE(result_value.has_value()); // Not Null

            ASSERT_EQ(result_value.value(), expected_quote_body);
        }

        // Invalid Row Fails (Line = 8)
        {
            const auto parse_line_result = parser.ParseLine();
            ASSERT_FALSE(parse_line_result.has_value());

            const auto [line_number, parse_error] = parse_line_result.error();
            ASSERT_EQ(line_number, 8);
            ASSERT_EQ(parse_error, Replay::CsvParseError::InvalidCommaCount);
        }

        //MsgType Too Long Row Fails (Line = 9)
        {
            const auto parse_line_result = parser.ParseLine();
            ASSERT_FALSE(parse_line_result.has_value());

            const auto [line_number, parse_error] = parse_line_result.error();
            ASSERT_EQ(line_number, 9);
            ASSERT_EQ(parse_error, Replay::CsvParseError::InvalidMessageType);
        }

        // Invalid Msg Type (1 char) Row Fails (Line = 10)
        {
            const auto parse_line_result = parser.ParseLine();
            ASSERT_FALSE(parse_line_result.has_value());

            const auto [line_number, parse_error] = parse_line_result.error();
            ASSERT_EQ(line_number, 10);
            ASSERT_EQ(parse_error, Replay::CsvParseError::InvalidMessageType);
        }

    }

}
