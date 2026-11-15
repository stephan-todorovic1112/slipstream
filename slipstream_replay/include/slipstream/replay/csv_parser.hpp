#pragma once

#include <expected>
#include <fstream>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

#include "slipstream/replay/csv_line.hpp"
#include "slipstream/replay/csv_parse_error.hpp"

namespace Slipstream::Replay {

    class CSVParser {
    private:
        static constexpr std::string_view ExpectedHeader =
            "Timestamp,Type,Symbol,BidPrice,BidQty,AskPrice,AskQty,Price,Qty,Aggressor";

        int line_number{0};
        std::ifstream file;

        [[nodiscard]] bool IsOpen() const noexcept { return file.is_open(); }

        static void TryDropWindowsCarriageReturn(std::string& line) noexcept {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
        }

    public:
        explicit CSVParser(const std::string& file_path) : file{file_path} {};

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

                    // Non-Header / Non-Comment Line Found
                    return CsvErrorResult{
                        .line_number = line_number,
                        .parse_error = CsvParseError::HeaderNotFound,
                    };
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
                return std::unexpected{CsvErrorResult{
                    .line_number = line_number,
                    .parse_error = parsed_line.error(),
                }};
            }

            // Check Msg Type: Header Index 1
            const std::string_view msg_type_field = parsed_line.value()[MsgTypeIndex];

            // Must be 1 character AND either Q = Quote or T = Trade
            if (msg_type_field.size() != 1) {
                return std::unexpected{CsvErrorResult{
                    .line_number = line_number,
                    .parse_error = CsvParseError::InvalidMessageType,
                }};
            }

            switch (msg_type_field.front()) {
                case 'Q': {
                    ParseQuoteResult res = ParseAsQuote(parsed_line.value());
                    if (!res.has_value()) {
                        return std::unexpected{CsvErrorResult{
                            .line_number = line_number,
                            .parse_error = res.error(),
                        }};
                    }
                    return res.value();
                }
                case 'T': {
                    // Use Line Number as unique Trade Identifier
                    ParseTradeResult res = ParseAsTrade(parsed_line.value(), line_number);
                    if (!res.has_value()) {
                        return std::unexpected{CsvErrorResult{
                            .line_number = line_number,
                            .parse_error = res.error(),
                        }};
                    }
                    return res.value();
                }
                default:
                    return std::unexpected{CsvErrorResult{
                        .line_number = line_number,
                        .parse_error = CsvParseError::InvalidMessageType,
                    }};
            }
        };
    };

}  // namespace Slipstream::Replay
