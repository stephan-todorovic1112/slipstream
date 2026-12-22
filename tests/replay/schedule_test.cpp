
#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>

#include "slipstream/replay/schedule.hpp"

namespace {

    constexpr std::uint64_t NineThirtyAmNsSinceMidnight = 34'200'000'000'000;
    constexpr std::uint64_t TenThirtyAmNsSinceMidnight = 37'800'000'000'000;
    constexpr std::uint64_t DefaultSpeed = 1;

    struct ReplayScheduleTestData {
        std::uint64_t ts_ns;
        std::uint64_t t0;
        std::uint64_t speed;
        std::chrono::nanoseconds expected_result;
    };

    class ReplayScheduleTest : public testing::TestWithParam<ReplayScheduleTestData> {};

    TEST(ReplayTest, ScheduleFailureTests) {
        using namespace Slipstream;

        constexpr std::uint64_t t0 = 34'200'003'000'000;
        constexpr std::uint64_t ts_ns = 11'200'003'000'000;


        const auto result = Replay::ScheduleMessage(ts_ns, t0,DefaultSpeed);
        ASSERT_FALSE(result.has_value());

        const auto error = result.error();
        ASSERT_EQ(error, Replay::SchedulerError::TimestampOutOfOrder);
    }

    TEST(ReplayTest, ScheduleTwoRowsSameDeltaSuccess) {
        using namespace Slipstream;

        constexpr std::uint64_t t0 = NineThirtyAmNsSinceMidnight;
        constexpr std::uint64_t ts_ns_1 = 34'200'250'000'000;
        constexpr std::uint64_t ts_ns_2 = ts_ns_1;
        constexpr auto expected = std::chrono::nanoseconds{250'000'000};

        const auto result1 = Replay::ScheduleMessage(ts_ns_1, t0,DefaultSpeed);
        ASSERT_TRUE(result1.has_value());

        const auto result2 = Replay::ScheduleMessage(ts_ns_2, t0,DefaultSpeed);
        ASSERT_TRUE(result2.has_value());

        ASSERT_EQ(result1.value(), expected);
        ASSERT_EQ(result2.value(), expected);
    }

    TEST_P(ReplayScheduleTest, ScheduleSuccessTests) {
        using namespace Slipstream;

        const auto [ts_ns, t0,speed,  expected_result] = GetParam();

        const auto result = Replay::ScheduleMessage(ts_ns, t0,speed);
        ASSERT_TRUE(result.has_value());

        ASSERT_EQ(result.value(), expected_result);
    }

    INSTANTIATE_TEST_SUITE_P(ScheduleSuccessTests, ReplayScheduleTest, testing::Values(
    // ts_ns == t0 -> returns 0 nanos
    ReplayScheduleTestData {
        .ts_ns = NineThirtyAmNsSinceMidnight,
        .t0 = NineThirtyAmNsSinceMidnight,
        .speed = DefaultSpeed,
        .expected_result = std::chrono::nanoseconds{0},
    },
    ReplayScheduleTestData {
        .ts_ns = 34'200'250'000'000,
        .t0 = NineThirtyAmNsSinceMidnight,
        .speed = DefaultSpeed,
        .expected_result = std::chrono::nanoseconds{250'000'000},
    },
    ReplayScheduleTestData {
        .ts_ns = TenThirtyAmNsSinceMidnight,
        .t0 = NineThirtyAmNsSinceMidnight,
        .speed = DefaultSpeed,
        .expected_result = std::chrono::nanoseconds{ 3'600'000'000'000 },
    },
    ReplayScheduleTestData {
        .ts_ns = TenThirtyAmNsSinceMidnight + 60,
        .t0 = TenThirtyAmNsSinceMidnight,
        .speed = 60,
        .expected_result = std::chrono::nanoseconds{ 1 },
    }
    ));

    TEST(WaitSuccessTest, ElapsedTimeGreaterThanOffset) {

        const auto offset = std::chrono::nanoseconds{250'000'000};
        const auto timestamp = std::chrono::steady_clock::now();
        Slipstream::Replay::Wait(timestamp, offset);

        ASSERT_GE(std::chrono::steady_clock::now(), timestamp + offset);
    }

}
