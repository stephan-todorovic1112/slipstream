#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>

#include "slipstream/server/latency_recorder.hpp"


// Percentile Tests
TEST(LatencyRecorder, EmptyReturnsNull) {
    using namespace Slipstream::Server;

    LatencyRecorder latency_recorder{1};

    const auto res = latency_recorder.Percentiles();

    ASSERT_TRUE(!res.has_value());
}

TEST(LatencyRecorder, OneSample) {
    using namespace Slipstream::Server;

    LatencyRecorder latency_recorder{1};
    constexpr std::int64_t single_sample{30};

    constexpr LatencyRecorder::PercentileData expected{
        .p50 = single_sample,
        .p99 = single_sample,
        .p999 = single_sample,
        .sample_size = 1UZ,
        .dropped_count = 0UZ,
    };


    latency_recorder.Insert(single_sample);

    const auto res = latency_recorder.Percentiles();

    ASSERT_TRUE(res.has_value());

    const auto& values = res.value();

    ASSERT_EQ(values, expected);
}

TEST(LatencyRecorder, OneThousandInsertedOutOfOrder) {
    using namespace Slipstream::Server;

    LatencyRecorder latency_recorder{1000};

    constexpr LatencyRecorder::PercentileData expected{
        .p50 = 500,
        .p99 = 990,
        .p999 = 999,
        .sample_size = 1000UZ,
        .dropped_count = 0UZ,
    };

    for (std::int64_t i{1000}; i >= 1; --i) {
        latency_recorder.Insert(i);
    }

    const auto res = latency_recorder.Percentiles();

    ASSERT_TRUE(res.has_value());

    const auto& values = res.value();

    ASSERT_EQ(values, expected);
}

TEST(LatencyRecorder, OneTenInsertedOutOfOrder) {
    using namespace Slipstream::Server;

    LatencyRecorder latency_recorder{10};

    constexpr LatencyRecorder::PercentileData expected{
        .p50 = 5,
        .p99 = 10,
        .p999 = 10,
        .sample_size = 10UZ,
        .dropped_count = 0UZ,
    };

    for (std::int64_t i{10}; i >= 1; --i) {
        latency_recorder.Insert(i);
    }

    const auto res = latency_recorder.Percentiles();

    ASSERT_TRUE(res.has_value());

    const auto& values = res.value();

    ASSERT_EQ(values, expected);
}

// Capacity Tests


TEST(LatencyRecorder, InsertCapacityZeroDroppedCount) {
    using namespace Slipstream::Server;

    LatencyRecorder latency_recorder{3};

    constexpr std::size_t expected_sample_size{3UZ};
    constexpr std::size_t dropped_count{0UZ};

    for (std::int64_t i{3}; i >= 1; --i) {
        latency_recorder.Insert(i);
    }

    const auto res = latency_recorder.Percentiles();

    ASSERT_TRUE(res.has_value());

    const auto& values = res.value();

    ASSERT_EQ(values.sample_size, expected_sample_size);
    ASSERT_EQ(values.dropped_count, dropped_count);
}

TEST(LatencyRecorder, InsertOverCapacityDrops) {
    using namespace Slipstream::Server;

    LatencyRecorder latency_recorder{3};

    constexpr LatencyRecorder::PercentileData expected{
        .p50 = 4,
        .p99 = 5,
        .p999 = 5,
        .sample_size = 3UZ,
        .dropped_count = 2UZ,
    };


    for (std::int64_t i{5}; i >= 1; --i) {
        latency_recorder.Insert(i);
    }

    const auto res = latency_recorder.Percentiles();

    ASSERT_TRUE(res.has_value());

    const auto& values = res.value();

    ASSERT_EQ(values, expected);
}

