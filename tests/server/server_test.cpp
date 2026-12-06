#include <gtest/gtest.h>

#include "slipstream/server/l1_book.hpp"
#include "slipstream/messages/gcmd.hpp"
#include "test_bodies.hpp"

namespace {

    [[nodiscard]] bool IsBookQuoteEqual(const Slipstream::Server::L1Data& l1_data,
        const Slipstream::Messages::QuoteBody& quote ) {

        return l1_data.bid_qty == quote.bid_qty &&
               l1_data.ask_qty == quote.ask_qty &&
               l1_data.bid_px == quote.bid_px &&
               l1_data.ask_px == quote.ask_px &&
               l1_data.ts_ns == quote.ts_ns;
    }
}

TEST(L1BookTests, InitialValueEmpty) {
    using namespace Slipstream::Server;

    L1Book l1_book{};

    const auto result = l1_book.Top();

    // Initial Value should be empty
    ASSERT_FALSE(result.has_value());
}

TEST(L1BookTests, ReturnsFirstValue) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    L1Book l1_book{};
    constexpr QuoteBody expected = TestBodies::SampleQuoteBody;

    l1_book.Update(expected);

    const auto result = l1_book.Top();
    ASSERT_TRUE(result.has_value());
    ASSERT_TRUE(IsBookQuoteEqual(result.value(), expected));

}

TEST(L1BookTests, ReturnsMostRecentValue) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    L1Book l1_book{};
    constexpr QuoteBody quote_1 = TestBodies::SampleQuoteBody;

    l1_book.Update(quote_1);

    // Change Relevant Fields for quote 2
    QuoteBody quote_2 = TestBodies::SampleQuoteBody;
    ++quote_2.bid_qty;
    ++quote_2.ask_qty;
    ++quote_2.bid_px;
    ++quote_2.ask_px;
    ++quote_2.ts_ns;

    l1_book.Update(quote_2);

    const auto result = l1_book.Top();
    ASSERT_TRUE(result.has_value());
    ASSERT_TRUE(IsBookQuoteEqual(result.value(), quote_2));

}
