#pragma once

#include <array>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <optional>
#include <print>
#include <string_view>
#include <utility>
#include <variant>

#include "slipstream/messages/gcmd.hpp"

namespace Slipstream::Replay {

    inline constexpr int ExpectedCommaCount = 9;
    inline constexpr int ExpectedCsvFields = 10;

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

        bool operator==(const CsvErrorResult&) const = default;
    };

    [[nodiscard]] constexpr std::string_view describe(const CsvParseError csv_parse_error) noexcept {
        using enum CsvParseError;
        switch (csv_parse_error) {
            case FailedOnOpen:           return "could not open file";
            case HeaderNotFound:         return "header row missing or malformed";
            case InvalidCommaCount:      return "wrong number of columns";
            case InvalidMessageType:     return "unknown message type";
            case InvalidTimestampFormat: return "invalid timestamp";
            case InvalidSymbol:          return "invalid symbol";
            case QuoteInvalidBidPrice:   return "quote has invalid bid price";
            case QuoteInvalidBidQty:     return "quote has invalid bid quantity";
            case QuoteInvalidAskPrice:   return "quote has invalid ask price";
            case QuoteInvalidAskQty:     return "quote has invalid ask quantity";
            case TradeInvalidPrice:      return "trade has invalid price";
            case TradeInvalidQty:        return "trade has invalid quantity";
            case TradeInvalidAggressor:  return "trade has invalid aggressor side";
            case SomethingWentWrong:     return "unexpected internal error";
        }
        return "unknown error";  // only reached if the value isn't a named enumerator
    }

    inline void print_error(const CsvErrorResult& error_result) {
        const auto code = std::to_underlying(error_result.parse_error);
        const bool is_file_level = error_result.parse_error == CsvParseError::FailedOnOpen
                                    || error_result.parse_error == CsvParseError::HeaderNotFound;

        if (is_file_level) {
            std::println(stderr,"CSV Error: {} (code {})", describe(error_result.parse_error), code);
        } else {
            std::println(stderr,"CSV error on line {}: {} (code {})",
                error_result.line_number, describe(error_result.parse_error), code);
        }
    }

    using CSVParseResult =
        std::expected<std::optional<std::variant<Messages::QuoteBody, Messages::TradeBody>>, CsvErrorResult>;

    using CsvLineView = std::array<std::string_view, ExpectedCsvFields>;
    using SplitLineErrorResult = std::expected<CsvLineView, CsvParseError>;
    using ParseQuoteResult = std::expected<Messages::QuoteBody, CsvParseError>;
    using ParseTradeResult = std::expected<Messages::TradeBody, CsvParseError>;

}  // namespace Slipstream::Replay
