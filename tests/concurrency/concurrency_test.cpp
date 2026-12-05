#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <future>
#include <ranges>
#include <thread>
#include <vector>

#include "slipstream/concurrency/spsc_queue.hpp"

// Single threaded

// Queue Empty
TEST(SingleThreadedSPSC, PopOnEmptyReturnsFalse) {
    using namespace Slipstream::Concurrency;

    SPSCQueue<int> spsc_queue{};
    int value{0};
    const bool result = spsc_queue.pop(value);

    ASSERT_FALSE(result);
    ASSERT_EQ(value, 0);
}

// Queue Full

TEST(SingleThreadedSPSC, PushOnFullReturnsFalse) {
    using namespace Slipstream::Concurrency;

    // One slot unused to check for Full so Capacity = 3 lets us push 2 max
    SPSCQueue<int,3> spsc_queue{};
    const bool push_result_1 = spsc_queue.push(1);
    const bool push_result_2 = spsc_queue.push(2);
    const bool push_result_3 = spsc_queue.push(3);

    ASSERT_TRUE(push_result_1);
    ASSERT_TRUE(push_result_2);
    ASSERT_FALSE(push_result_3);
}

// Wrap Around

TEST(SingleThreadedSPSC, WrapAroundSucceeds) {
    using namespace Slipstream::Concurrency;

    // Capacity 3 = 2 Elements (1 unused)
    SPSCQueue<int,3> spsc_queue{};
    int item_1{1};
    int item_2{2};
    const bool push_result_1 = spsc_queue.push(item_1);
    const bool push_result_2 = spsc_queue.push(item_2);

    ASSERT_TRUE(push_result_1);
    ASSERT_TRUE(push_result_2);

    int value{0};
    const bool pop_result = spsc_queue.pop(value);
    ASSERT_TRUE(pop_result);
    ASSERT_EQ(value, item_1);

    // Third Push on Capacity = 2 after 2 pushes 1 pop should succeed
    const bool push_result_3 = spsc_queue.push(3);
    ASSERT_TRUE(push_result_3);
}

namespace {

    template <size_t N>
    requires (N >= 2)
    void RunProducer(Slipstream::Concurrency::SPSCQueue<int,N> &queue, const std::size_t iterations) {
        using namespace Slipstream::Concurrency;
        const auto max_iterations = static_cast<std::int64_t>(iterations);

        for (int i{0}; i < max_iterations; ++i) {
            while (!queue.push(i)) {}
        }

    }

    template <size_t N>
    requires (N >= 2)
    std::vector<int> RunConsumer(Slipstream::Concurrency::SPSCQueue<int,N> &queue, const std::size_t iterations) {
        using namespace Slipstream::Concurrency;
        std::vector result(iterations,0);
        for (size_t i{0UZ}; i < iterations; ++i) {
            while (!queue.pop(result[i])) {}
        }

        return result;
    }
}

// Multi-threaded
TEST(MultiThreadedSPSC, MillionItemQueueCorrectNess) {
    using namespace Slipstream::Concurrency;

    constexpr int iterations{1'000'000};
    SPSCQueue<int> spsc{};
    constexpr std::size_t capacity = spsc.GetCapacity();

    std::jthread producer(RunProducer<capacity>, std::ref(spsc), iterations);

    std::packaged_task consumer_task(RunConsumer<capacity>);
    std::future<std::vector<int>> consumer_future = consumer_task.get_future();
    std::jthread consumer(std::move(consumer_task), std::ref(spsc), iterations);


    const auto consumer_result = consumer_future.get();
    const auto expected_result = std::views::iota(0,iterations) | std::ranges::to<std::vector<int>>();

    EXPECT_THAT(consumer_result, testing::ElementsAreArray(expected_result));


}
