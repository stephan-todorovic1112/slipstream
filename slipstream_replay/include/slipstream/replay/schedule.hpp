#pragma once

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <print>
#include <string_view>
#include <utility>

namespace Slipstream::Replay {

    enum class SchedulerError : std::uint8_t {
        TimestampOutOfOrder = 0,
    };

    [[nodiscard]] constexpr std::string_view describe(const SchedulerError schedule_error) noexcept {
        using enum SchedulerError;
        switch (schedule_error) {
            case TimestampOutOfOrder: return "timestamp earlier than first event";
        }
        return "unknown error";
    }

    inline void print_error(const SchedulerError schedule_error) {
        const auto code = std::to_underlying(schedule_error);
        std::println(stderr, "Scheduler Error: {} (code {})", describe(schedule_error),code);
    }

    using SchedulerResult = std::expected<std::chrono::nanoseconds, SchedulerError>;

    [[nodiscard]] inline SchedulerResult ScheduleMessage(const std::uint64_t ts_ns, const std::uint64_t t0) {
        if (ts_ns < t0) {
            return std::unexpected{SchedulerError::TimestampOutOfOrder};
        }

        return std::chrono::nanoseconds{ts_ns - t0};
    }

    inline void Wait(const std::chrono::time_point<std::chrono::steady_clock> start,
                     const std::chrono::nanoseconds offset) {
        const auto target_time = start + offset;
        while (std::chrono::steady_clock::now() < target_time) {
        }
    }
}  // namespace Slipstream::Replay
