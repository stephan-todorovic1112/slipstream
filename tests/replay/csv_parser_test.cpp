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

    class CsvParserTest : public testing::TestWithParam<CsvParserTestData> {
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

    TEST_P(CsvParserTest, ParseSuccessTests) {
        using namespace Slipstream;
        const auto& [csv_rows, results] = GetParam();

        std::string file_contents;

        for (const auto& rows : csv_rows) {
            file_contents.append(rows).append("\n");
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

    INSTANTIATE_TEST_SUITE_P(CsvParserSuccessCases, CsvParserTest, testing::Values(
    CsvParserTestData{
        .csv_rows = {
            "Timestamp,Type,Symbol,BidPrice,BidQty,AskPrice,AskQty,Price,Qty,Aggressor",
            "09:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,",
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
    },
    CsvParserTestData{
        .csv_rows = {
            "# Comment - 1",
            "# Comment - 2",
            "# Comment - 3",
            "# Comment - 4",
            "# Comment - 5",
            "Timestamp,Type,Symbol,BidPrice,BidQty,AskPrice,AskQty,Price,Qty,Aggressor",
            "09:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,",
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
                    .trade_id = 8,
                }
        }
    }
    ));

}
