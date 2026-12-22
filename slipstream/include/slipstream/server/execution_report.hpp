#pragma once

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>

#include "slipstream/server/session_stats.hpp"
#include "slipstream/server/strategy.hpp"
#include "slipstream/server/latency_recorder.hpp"



namespace Slipstream::Server {

    // Integer Division to avoid truncation (Round half away from 0)
    constexpr std::int64_t DivideRoundHalfAway(const std::int64_t num, const std::int64_t den) {
        // If signs match -> positive result -> push numerator up by den/2
        // If signs vary  -> negative result -> push numerator down by den/2
        return ((num < 0) == (den < 0))
            ? ((num + (den / 2)) / den)
            : ((num - (den / 2)) / den);
    }

    constexpr std::optional<std::int64_t> AddWithOverflowCheck(const std::int64_t lhs, const std::int64_t rhs) {
        assert(rhs >= 0);
        if (lhs <= std::numeric_limits<std::int64_t>::max() - rhs) {
            return lhs + rhs;
        }
        return std::nullopt;
    }

    std::string FormatFixedPoint(std::int64_t fixed_point, std::size_t decimal_places);

    void PrintExecutionReport(
        const Strategy& strategy,
        const SessionStats& session_stats,
        const std::optional<LatencyRecorder::PercentileData>& percentile_data);

}
