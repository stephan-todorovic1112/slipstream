#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>

#include "slipstream/server/rolling_vwap.hpp"

namespace Slipstream::Server::Constants {

    inline constexpr std::int64_t NanosecondsPerMillisecond = 1'000'000;

    // Max Price is $10,000, in fixed point this is x10,000 --> 100,000,000
    inline constexpr std::int64_t MaxPrice = 100'000'000;
    inline constexpr std::int64_t MaxQuantity = 10'000;

    // Measured from synthetic data as max of  (quote / ms) of all symols
    inline constexpr std::int64_t PeakRate = 3;

    // Headroom is chosen to protect from bursts, we want to handle twice the measured peak rate
    inline constexpr std::int64_t Headroom = 2;

    // The maximum budget for the size of our RollingVwap's Ring Buffer
    inline constexpr std::int64_t BudgetBytes = 67'108'864; // 64 MiB
    
    /*
     * Based on Market data if we estimate a PeakRate and a supported Headroom we want to give our Ring Buffer
     * the capacity requirements based on the CLI Argument of --vwap-window-ms (W) would be:
     *
     * Capacity = Headroom * PeakRate * ( W + 1)  // (a window of size W spans W+1 distinct ms)
     *
     * Using the above constants this gives:
     *
     * Capacity = 2 * 3 * (W + 1) = 6W + 6 -> Roughly 6W
     *
     * If we cap our budget to 64 MiB then the max W would be:
     *
     * max_W = Budget / (SlotSize * PeakRate * Headroom) - 1
     *
     */

    inline constexpr std::int64_t MaxWindowMs = BudgetBytes / (ExpectedSlotSize * PeakRate * Headroom) - 1;

    inline constexpr std::int64_t MaxCapacity = Headroom * PeakRate * (MaxWindowMs + 1);

    // Bounds worse case product_total = sum(bid_px * bid_qty + ask_px * ask_qty) from all MaxCapacity Slots
    static_assert(MaxCapacity * MaxPrice * MaxQuantity *2 <= std::numeric_limits<std::int64_t>::max());

    [[nodiscard]] inline std::size_t CalculateBufferCapacity(const std::int64_t window_ms) {
        return static_cast<std::size_t>(Headroom * PeakRate * (window_ms + 1));
    }

    [[nodiscard]] inline std::int64_t CalculateWindowNs(const std::int64_t window_ms) {
        return window_ms * NanosecondsPerMillisecond;
    }

}
