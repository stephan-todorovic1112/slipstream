#pragma once

#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <print>
#include <string_view>
#include <stop_token>
#include <thread>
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

    [[nodiscard]] inline SchedulerResult ScheduleMessage(
        const std::uint64_t ts_ns,
        const std::uint64_t t0,
        const std::uint64_t speed) {
        if (ts_ns < t0) {
            return std::unexpected{SchedulerError::TimestampOutOfOrder};
        }
        assert(speed > 0);

        // CLI Arg Speed to decrease end-to-end simulation time
        return std::chrono::nanoseconds{(ts_ns - t0) / speed};
    }

    inline void Wait(
        const std::chrono::time_point<std::chrono::steady_clock> start,
        const std::chrono::nanoseconds offset,
        const std::stop_token& stoken = std::stop_token{}
        )
    {
        thread_local std::mutex local_mutex;
        thread_local std::condition_variable_any cv;
        const auto target_time = start + offset;

        // Using condition_variable_any to wake up when stop is requested via CLOSE Session Control message
        std::unique_lock local_lock(local_mutex);
        cv.wait_until(local_lock, stoken, target_time, []{ return false; });
    }
}  // namespace Slipstream::Replay
