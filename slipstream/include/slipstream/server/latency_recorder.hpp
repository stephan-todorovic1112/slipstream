#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <vector>

namespace Slipstream::Server {

    // 8 MB
    constexpr std::size_t DefaultLatencyRecorderBufferSize = 1'048'576;

    class LatencyRecorder {
    private:
        std::vector<std::int64_t> latencies;
        std::size_t write_idx{0};
        std::size_t dropped_count{0};
    public:

        struct PercentileData {
            std::int64_t p50;
            std::int64_t p99;
            std::int64_t p999;
            std::size_t sample_size;
            std::size_t dropped_count;

            bool operator==(const PercentileData& other) const = default;
        };

        explicit LatencyRecorder(const std::size_t capacity = DefaultLatencyRecorderBufferSize)
        : latencies(capacity) {}

        LatencyRecorder(const LatencyRecorder&) = delete;
        LatencyRecorder& operator=(const LatencyRecorder&) = delete;

        void Insert(const std::int64_t duration) noexcept {

            // Start Dropping when we reach capacity
            if (write_idx == latencies.size()) {
                ++dropped_count;
                return;
            }

            latencies[write_idx++] = duration;

        }

        std::optional<PercentileData> Percentiles() noexcept {

            if (write_idx == 0) {
                return std::nullopt;
            }

            std::ranges::sort(latencies | std::views::take(write_idx));

            auto get_percentile_idx = [this](const std::size_t per_thousand) noexcept {
                assert(write_idx > 0 && per_thousand >= 1 && per_thousand <= 1000);
                return ((write_idx * per_thousand + 999) / 1000) - 1;
            };

            PercentileData pd{
                .p50 = latencies[get_percentile_idx(500)],
                .p99 = latencies[get_percentile_idx(990)],
                .p999 = latencies[get_percentile_idx(999)],
                .sample_size = write_idx,
                .dropped_count = dropped_count,
            };

            return pd;
        }

        std::size_t SampleCount() const noexcept { return write_idx; }
        std::size_t DroppedCount() const noexcept { return dropped_count; }

    };
}
