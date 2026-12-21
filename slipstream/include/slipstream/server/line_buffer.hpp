#pragma once

#include <array>
#include <cstddef>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <expected>
#include <optional>
#include <print>
#include <string_view>
#include <unistd.h>
#include <utility>

#include "slipstream/messages/gcmd.hpp"

namespace Slipstream::Server {

    enum class LineParseError {
        ReadFailed = 1,
        EndOfFile = 2,
        UnknownCommand = 3,
        LineTooLong = 4,
    };

    [[nodiscard]] constexpr std::string_view describe(const LineParseError line_parse_error) noexcept {
        using enum LineParseError;

        switch (line_parse_error) {
            case ReadFailed:       return "read failed";
            case EndOfFile:        return "end of file";
            case UnknownCommand:   return "unknown command";
            case LineTooLong:      return "line too long";
        }
        return "unknown error";
    }

    inline void print_error(const LineParseError line_parse_error) {
        const auto code = std::to_underlying(line_parse_error);
        std::println(stderr,"Line Parse Error : {} (code {})", describe(line_parse_error), code);
    }

    using NextCommandResult = std::expected<std::optional<Messages::SessionState>, LineParseError>;

    class LineBuffer {
    private:
        std::array<char, 1024> buffer_{};
        std::size_t write_idx_{0};
        int input_fd_;

        [[nodiscard]] std::expected<Messages::SessionState, LineParseError> HandleCommand(const std::size_t end_idx) {
            using enum Messages::SessionState;

            const std::string_view buffer_view{buffer_.data(), end_idx};

            if (buffer_view == "OPEN") {
                return Open;
            }

            if (buffer_view == "HALT") {
                return Halt;
            }

            if (buffer_view == "CLOSE") {
                return Close;
            }

            return std::unexpected{LineParseError::UnknownCommand};
        }

    public:

        explicit LineBuffer(const int input_fd) :input_fd_{input_fd} {}
        LineBuffer(const LineBuffer&) = delete;
        LineBuffer& operator=(const LineBuffer&) = delete;
        LineBuffer(LineBuffer&&) = delete;
        LineBuffer& operator=(LineBuffer&&) = delete;

        [[nodiscard]] NextCommandResult NextCommand() {

            // Step 1: Scan from [0, write_idx)
            for (std::size_t i{0}; i < write_idx_; ++i) {

                if (buffer_[i] != '\n') {
                    continue;
                }

                // Step 2: Strip '\r' if we have windows style carriage returns '\r\n' before parsing command
                std::size_t end_idx = i;

                if (i > 0 && buffer_[i - 1] == '\r') {
                    end_idx = i - 1;
                }

                NextCommandResult result = HandleCommand(end_idx);

                const std::size_t num_bytes = write_idx_ - (i + 1);

                // Step 3: Memmove to the front and and update write index
                std::memmove(buffer_.data(), buffer_.data() + i + 1,  num_bytes);
                write_idx_ = num_bytes;
                return result;
            }

            // Scan completed without finding a New Line (reset)
            if (write_idx_ == buffer_.size()) {
                write_idx_ = 0;
                return std::unexpected{LineParseError::LineTooLong};
            }

            return std::nullopt;
        }

        [[nodiscard]] std::expected<void, LineParseError> Read() {

            const ssize_t n = read(input_fd_, buffer_.data() + write_idx_,buffer_.size() - write_idx_);

            if (n == 0) {
                return std::unexpected{LineParseError::EndOfFile};
            }

            if (n < 0) {
                // Retry or ??
                if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
                    return {};
                }

                 return std::unexpected{LineParseError::ReadFailed};
            }

            write_idx_ += static_cast<std::size_t>(n);

            return {};
        }
    };
}
