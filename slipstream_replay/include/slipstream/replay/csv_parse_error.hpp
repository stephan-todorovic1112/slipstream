#pragma once

#include <array>
#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>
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

    using CSVParseResult =
        std::expected<std::optional<std::variant<Messages::QuoteBody, Messages::TradeBody>>, CsvErrorResult>;

    using CsvLineView = std::array<std::string_view, ExpectedCsvFields>;
    using SplitLineErrorResult = std::expected<CsvLineView, CsvParseError>;
    using ParseQuoteResult = std::expected<Messages::QuoteBody, CsvParseError>;
    using ParseTradeResult = std::expected<Messages::TradeBody, CsvParseError>;

}  // namespace Slipstream::Replay
