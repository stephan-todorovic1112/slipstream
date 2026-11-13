#pragma once

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <limits>
#include <optional>
#include <ranges>
#include <regex>
#include <string>
#include <string_view>
#include <system_error>
#include <variant>

#include "slipstream/codec/fixed_point.hpp"
#include "slipstream/messages/gcmd.hpp"



namespace Slipstream::Replay {

    namespace detail {
        inline constexpr std::uint64_t SecondsPerHour = 3600;
        inline constexpr std::uint64_t SecondsPerMinute = 60;
        inline constexpr std::uint64_t NsPerSecond = 1'000'000'000ULL;
        inline constexpr std::size_t FractionalSecondStart = 9;

        inline bool IsValidTimestamp(const std::string_view sv) noexcept {
            static const std::regex pattern(R"(^([01]\d|2[0-3]):[0-5]\d:[0-5]\d\.\d{3,6}$)");
            return std::regex_match(sv.begin(), sv.end(), pattern);
        }

        // For parsing Timestamp in format [HH:mm:ss.fff]
        constexpr std::optional<::uint64_t> ParseTimeNanoseconds(const std::string_view text) {

            if (!IsValidTimestamp(text)) {
                return std::nullopt;
            }

            auto parse_two_digit = [&](const std::size_t position) -> std::uint64_t {
                const int tens = text[position] - '0';
                const int ones = text[position + 1] - '0';
                return static_cast<std::uint64_t>((tens * 10) + ones);
            };

            // HH -> 0, mm -> 3, ss -> 6
            const std::uint64_t hours = parse_two_digit(0);
            const std::uint64_t minutes = parse_two_digit(3);
            const std::uint64_t seconds = parse_two_digit(6);

            std::uint64_t milliseconds{0};
            std::size_t digits_read{0};

            // Loop from the start of the Fractional component [.fff] up to either size of text
            // or a maximum of 9 digits (max value of nanoseconds is 999,999,999)
            for (std::size_t index = FractionalSecondStart; index < text.size() && digits_read < 9; ++index) {
                milliseconds = (milliseconds * 10) + static_cast<std::uint64_t>(text[index] - '0');
                ++digits_read;
            }

            // Convert accumulated milliseconds to nanos based on digits read
            milliseconds *= static_cast<std::uint64_t>(Codec::Pow(10,9 - digits_read));

            const std::uint64_t total_seconds = (hours * SecondsPerHour) + (minutes * SecondsPerMinute) + seconds;
            return (total_seconds * NsPerSecond) + milliseconds;
        }

        constexpr std::expected<std::uint32_t, std::errc> ParseAsUInt32(const std::string_view text) noexcept {
            std::uint32_t value;
            auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(),value);

            // std::from_chars reports success if any valid chars are read (ex: "123abc")
            // Must verify ptr == end AND non-zero error code
            if (ptr != text.end() || ec != std::errc{}) {
                auto error_code = (ec == std::errc{}) ? std::errc::invalid_argument : ec;
                return  std::unexpected{ error_code};
            }

            return value;

        }


    }

    inline constexpr int ExpectedCommaCount = 9;
    inline constexpr int ExpectedCsvFields = 10;

    inline constexpr std::size_t TimestampIndex = 0;
    inline constexpr std::size_t MsgTypeIndex = 1;
    inline constexpr std::size_t SymbolIndex = 2;
    inline constexpr std::size_t QuoteBidPriceIndex = 3;
    inline constexpr std::size_t QuoteBidQtyIndex = 4;
    inline constexpr std::size_t QuoteAskPriceIndex = 5;
    inline constexpr std::size_t QuoteAskQtyIndex = 6;
    inline constexpr std::size_t TradePriceIndex = 7;
    inline constexpr std::size_t TradeQtyIndex = 8;
    inline constexpr std::size_t TradeAggressorIndex = 9;

    enum class CsvParseError : std::uint8_t {
        // File Errors
        FailedOnOpen = 0,
        HeaderNotFound = 1,

        // Line Errors
        InvalidCommaCount = 2,
        InvalidMessageType = 3,

        // Shared Column Errors
        InvalidTimestampFormat = 4,
        InvalidSymbol = 5,

        // Quote Parse Errors
        QuoteInvalidBidPrice = 6,
        QuoteInvalidBidQty = 7,
        QuoteInvalidAskPrice = 8,
        QuoteInvalidAskQty = 9,

        // TradeParseErrors
        TradeInvalidPrice = 10,
        TradeInvalidQty = 11,
        TradeInvalidAggressor = 12,

        // Catch All
        SomethingWentWrong = 100,
    };

    struct CsvErrorResult {
        int line_number;
        CsvParseError parse_error;
    };

    using CSVParseResult = std::expected<
        std::optional<std::variant<Messages::QuoteBody, Messages::TradeBody>>,
        CsvErrorResult
    >;

    using CsvLineView = std::array<std::string_view, ExpectedCsvFields>;
    using SplitLineErrorResult = std::expected<CsvLineView, CsvParseError>;
    using ParseQuoteResult = std::expected<Messages::QuoteBody, CsvParseError>;
    using ParseTradeResult = std::expected<Messages::TradeBody, CsvParseError>;

    [[nodiscard]] inline SplitLineErrorResult SplitLine(std::string_view line) {
        std::array<std::string_view, ExpectedCsvFields> parsed_line;
        std::size_t field_index{0};
        for (const auto field : std::views::split(line, ',')) {
            if (field_index >= parsed_line.size()) { return std::unexpected{ CsvParseError::InvalidCommaCount }; }
            parsed_line[field_index] = std::string_view(field);
            ++field_index;
        }
        // Number of commas is equal to number of fields minus one (since commas come between fields)
        if (field_index - 1 != ExpectedCommaCount) {
            return std::unexpected{ CsvParseError::InvalidCommaCount };
        }

        return parsed_line;
    }

    class CSVParser {
    private:
        static constexpr std::string_view ExpectedHeader = "Timestamp,Type,Symbol,BidPrice,BidQty,AskPrice,AskQty,Price,Qty,Aggressor";

        int line_number{0};
        std::ifstream file;

        [[nodiscard]] bool IsOpen() const noexcept { return file.is_open(); }
        [[nodiscard]] static std::string GetCsvParseErrorMessage(const CsvParseError error) noexcept {
            switch (error) {
                case CsvParseError::InvalidCommaCount:
                    return "Invalid Comma Count";
                default:
                    return "Something went wrong";
            }
        }

        [[nodiscard]] ParseTradeResult ParseAsTrade(const CsvLineView& csv_line, const int trade_id) const noexcept {
            Messages::TradeBody trade_body{};

            // Timestamp
            const auto parsed_ts_ns = detail::ParseTimeNanoseconds(csv_line[TimestampIndex]);
            if (!parsed_ts_ns.has_value()) {
                return std::unexpected{ CsvParseError::InvalidTimestampFormat };
            }
            trade_body.ts_ns = parsed_ts_ns.value();

            // Symbol
            const std::size_t symbol_size = csv_line[SymbolIndex].size();
            if (symbol_size == 0 || symbol_size > std::size(trade_body.symbol)) {
                return std::unexpected{CsvParseError::InvalidSymbol };
            }
            csv_line[SymbolIndex].copy(trade_body.symbol,symbol_size);

            // Price
            const auto parsed_price_result = Codec::ParseFixedPoint(csv_line[TradePriceIndex]);
            if (!parsed_price_result.has_value()) {
                return std::unexpected{ CsvParseError::TradeInvalidPrice };
            }
            trade_body.px = parsed_price_result.value();

            // Qty
            const auto parsed_qty_result = detail::ParseAsUInt32(csv_line[TradeQtyIndex]);
            if (!parsed_qty_result.has_value()) {
                return std::unexpected{ CsvParseError::TradeInvalidQty };
            }
            trade_body.qty = parsed_qty_result.value();

            // Aggressor
            const std::size_t aggressor_size = csv_line[TradeAggressorIndex].size();
            if (aggressor_size != 1) {
                return std::unexpected{ CsvParseError::TradeInvalidAggressor };
            }

            switch (csv_line[TradeAggressorIndex].front()) {
                case 'B':
                    trade_body.aggressor = Messages::Aggressor::Buyer;
                    break;
                case 'S':
                    trade_body.aggressor = Messages::Aggressor::Seller;
                    break;
                case '?':
                    trade_body.aggressor = Messages::Aggressor::Unknown;
                    break;
                default:
                    return std::unexpected{ CsvParseError::TradeInvalidAggressor };
            }

            trade_body.trade_id = trade_id;
            return trade_body;
        }

        [[nodiscard]] ParseQuoteResult ParseAsQuote(const CsvLineView& csv_line) const noexcept {
            Messages::QuoteBody quote_body{};

            // Ts
            const auto parsed_ts_ns = detail::ParseTimeNanoseconds(csv_line[TimestampIndex]);
            if (!parsed_ts_ns.has_value()) {
                return std::unexpected{ CsvParseError::InvalidTimestampFormat };
            }
            quote_body.ts_ns = parsed_ts_ns.value();

            // Symbol
            const std::size_t symbol_size = csv_line[SymbolIndex].size();
            if (symbol_size == 0 || symbol_size > std::size(quote_body.symbol)) {
                return std::unexpected{CsvParseError::InvalidSymbol };
            }
            csv_line[SymbolIndex].copy(quote_body.symbol,symbol_size);

            // Bid Price
            const auto bid_price_result = Codec::ParseFixedPoint(csv_line[QuoteBidPriceIndex]);
            if (!bid_price_result.has_value()) {
                return std::unexpected{ CsvParseError::QuoteInvalidBidPrice };
            }
            quote_body.bid_px = bid_price_result.value();

            const auto bid_qty_result = detail::ParseAsUInt32(csv_line[QuoteBidQtyIndex]);
            if (!bid_qty_result.has_value()) {
                return std::unexpected{ CsvParseError::QuoteInvalidBidQty };

            }
            quote_body.bid_qty = bid_qty_result.value();

            // Ask Price
            const auto ask_price_result = Codec::ParseFixedPoint(csv_line[QuoteAskPriceIndex]);
            if (!ask_price_result.has_value()) {
                return std::unexpected{ CsvParseError::QuoteInvalidAskPrice };
            }
            quote_body.ask_px = ask_price_result.value();

            const auto ask_qty_result = detail::ParseAsUInt32(csv_line[QuoteAskQtyIndex]);
            if (!ask_qty_result.has_value()) {
                return std::unexpected{ CsvParseError::QuoteInvalidAskQty };
            }
            quote_body.ask_qty = ask_qty_result.value();

            return quote_body;
        }

        static void TryDropWindowsCarriageReturn(std::string& line) noexcept {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
        }

    public:
        explicit CSVParser(const std::string& file_path) : file {file_path} {};



        std::optional<CsvErrorResult> Initialize() noexcept {
            if (!IsOpen()) {
                return CsvErrorResult{
                    .line_number = line_number,
                    .parse_error = CsvParseError::FailedOnOpen,
                };
            }

            std::string line;
            bool header_found = false;

            while (file.good()) {
                ++line_number;
                // Ignore all Comment Lines
                if (file.peek() == '#') {
                    file.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
                    continue;
                }

                // Check to see if Non-Comment Line matches the expected header
                if (std::getline(file, line)) {

                    TryDropWindowsCarriageReturn(line);

                    if (line == ExpectedHeader) {
                        header_found = true;
                        break;
                    }
                }
            }

            if (!header_found) {
                return CsvErrorResult{
                    .line_number = line_number,
                    .parse_error = CsvParseError::HeaderNotFound,
                };
            }

            return std::nullopt;
        }

        [[nodiscard]] CSVParseResult ParseLine() noexcept {

            std::string line;
            ++line_number;

            // Case 1: Last line in the file -> return nullopt
            if (!std::getline(file, line)) {
                return std::nullopt;
            };

            TryDropWindowsCarriageReturn(line);

            // Case 2: Invalid number of commas Quotes = 9, Trades = 10
            SplitLineErrorResult parsed_line = SplitLine(line);

            if (!parsed_line.has_value()) {
                return std::unexpected{
                    CsvErrorResult{
                        .line_number = line_number,
                        .parse_error = parsed_line.error(),
                    }
                };
            }

            // Check Msg Type: Header Index 1
            const std::string_view msg_type_field = parsed_line.value()[MsgTypeIndex];

            // Must be 1 character AND either Q = Quote or T = Trade
            if (msg_type_field.size() != 1) {
                return std::unexpected{
                    CsvErrorResult{
                        .line_number = line_number,
                        .parse_error = CsvParseError::InvalidMessageType,
                    }
                };
            }

            switch (msg_type_field.front()) {
                case 'Q':
                {
                    ParseQuoteResult res = ParseAsQuote(parsed_line.value());
                    if (!res.has_value()) {
                        return std::unexpected{
                            CsvErrorResult{
                                .line_number = line_number,
                                .parse_error = res.error(),
                            }
                        };
                    }
                    return res.value();
                }
                case 'T':
                {
                    // Use Line Number as unique Trade Identifier
                    ParseTradeResult res = ParseAsTrade(parsed_line.value(), line_number);
                    if (!res.has_value()) {
                        return std::unexpected{
                            CsvErrorResult{
                                .line_number = line_number,
                                .parse_error = res.error(),
                            }
                        };
                    }
                    return res.value();
                }
                default:
                    return std::unexpected{
                        CsvErrorResult{
                            .line_number = line_number,
                            .parse_error = CsvParseError::InvalidMessageType,
                        }
                    };
            }
        };
    };


}
