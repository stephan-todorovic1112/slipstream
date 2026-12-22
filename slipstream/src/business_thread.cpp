
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdlib>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <print>
#include <optional>
#include <stop_token>
#include <type_traits>
#include <variant>

#include "slipstream/concurrency/spsc_queue.hpp"
#include "slipstream/messages/gcmd.hpp"
#include "slipstream/messages/gcoe.hpp"
#include "slipstream/messages/symbol.hpp"
#include "slipstream/server/market_event.hpp"
#include "slipstream/server/l1_book.hpp"
#include "slipstream/server/rolling_vwap.hpp"
#include "slipstream/server/window_payloads.hpp"
#include "slipstream/server/rolling_window.hpp"
#include "slipstream/server/vwap_constants.hpp"
#include "slipstream/server/business_thread.hpp"
#include "slipstream/server/scope_exit.hpp"
#include "slipstream/server/thread_channels.hpp"
#include "slipstream/server/strategy.hpp"
#include "slipstream/server/decision_engine.hpp"
#include "slipstream/server/session_stats.hpp"

namespace Slipstream::Server {

    namespace {

        std::uint64_t GetCurrentTimeNs() {
            return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch()
                ).count());
        }

        // Bid / Ask price and quantity must be > 0 and <= Max
        [[nodiscard]] bool IsQuoteValid(const Messages::QuoteBody& quote) {
            return quote.bid_px > 0 && quote.ask_px > 0
                    && quote.bid_px <= Constants::MaxPrice && quote.ask_px <= Constants::MaxPrice
                    && quote.bid_qty > 0 && quote.ask_qty > 0
                    && quote.bid_qty <= Constants::MaxQuantity && quote.ask_qty <= Constants::MaxQuantity;
        }

        // Price / Qty must be > 0 and <= Max
        [[nodiscard]] bool IsTradeValid(const Messages::TradeBody& trade) {
            return trade.px > 0 && trade.px <= Constants::MaxPrice
                    && trade.qty >0 && trade.qty <= Constants::MaxQuantity;
        }

        [[nodiscard]] std::optional<Messages::Side> MapAggressorToSide(const Messages::Aggressor aggressor) {
            using namespace Messages;
            switch (aggressor) {
                case Aggressor::Buyer:
                    return Side::Buy;
                case Aggressor::Seller:
                    return Side::Sell;
                case Aggressor::Unknown:
                default:
                    return std::nullopt;
            }
        }

        [[nodiscard]] OrderEvent CreateOrderEvent(
            const Strategy& strategy,
            const Messages::TradeBody& trade,
            const Messages::Side side,
            const std::int64_t arrived_at_ns,
            EngineState& engine_state)
        {
            using namespace Slipstream::Messages;

            OrderEvent order_event{};
            order_event.arrived_at_ns = arrived_at_ns;
            auto& new_order_body = order_event.order;

            new_order_body.client_order_id = ++engine_state.client_order_id_counter;
            std::memcpy(&new_order_body.symbol, &trade.symbol, strnlen(trade.symbol, sizeof(trade.symbol)));
            new_order_body.status =  DecideOrderStatus(strategy, trade, engine_state, arrived_at_ns);
            new_order_body.ts_ns = GetCurrentTimeNs();
            new_order_body.trade_id = trade.trade_id;
            new_order_body.side = side;
            new_order_body.qty = trade.qty;
            new_order_body.limit_px = trade.px;

            return order_event;
        }

        [[nodiscard]] bool HandleMarketEvent(
            ThreadChannels& thread_channels,
            const Strategy& strategy,
            EngineState& engine_state,
            SessionStats& session_stats,
            const MarketEvent& event_data)
        {

            const std::int64_t arrived_at_ns = event_data.arrived_at_ns;

            return std::visit([&](const auto& alt) -> bool  {
                using TEvent = std::remove_cvref_t<decltype(alt)>;

                if constexpr (std::is_same_v<TEvent, Messages::QuoteBody>) {

                    // Invalid Quote dropped
                    if (!IsQuoteValid(alt)) {
                        return true;
                    }

                    if (engine_state.is_first_quote) {
                        engine_state.is_first_quote = false;
                        engine_state.first_quote_arrived_at_ns = arrived_at_ns;
                    }

                    // Full window has elapsed when we have exceeded first quote arrival time + window_ms
                    if (!engine_state.has_full_window_elapsed) {
                        engine_state.has_full_window_elapsed =
                            arrived_at_ns - engine_state.first_quote_arrived_at_ns >= engine_state.window_ns;
                    }

                    if (const bool update_succeeded = UpdateQuoteStats(session_stats, alt); !update_succeeded) {
                        return false;
                    }

                    engine_state.l1_book.Update(alt);
                    auto insert_result = engine_state.rolling_vwap.Insert(alt,arrived_at_ns);
                    if (!insert_result) {
                        std::println(stderr, "Insert to Rolling Vwap failed, buffer is full. "
                                             "Triggering Quote : {} at timestamp: {}, server shutting down.",
                                             Messages::FormatSymbol(alt.symbol), alt.ts_ns );
                    }

                    return insert_result;

                } else if constexpr (std::is_same_v<TEvent, Messages::TradeBody>) {
                    // Invalid Trade dropped
                    if (!IsTradeValid(alt)) {
                        return true;
                    }

                    if (const bool inserted = engine_state.trade_window.Insert({alt.qty} ,arrived_at_ns); !inserted) {
                        std::println(stderr, "Insert to Trade Window failed, buffer is full. "
                            "Triggering Trade : {} with Id {} at timestamp : {}, server shutting down",
                            Messages::FormatSymbol(alt.symbol), alt.trade_id, alt.ts_ns);
                        return false;
                    }

                    // Take a snapshot for execution report participation cap
                    if (const auto window_quoted_qty = engine_state.rolling_vwap.GetTotalQty(arrived_at_ns); window_quoted_qty.has_value()) {
                        session_stats.window_quoted_qty = window_quoted_qty.value();
                    } else {
                        session_stats.window_quoted_qty = 0;
                    }

                    const auto window_traded_qty = engine_state.trade_window.GetWindowTotal(arrived_at_ns);
                    assert(window_traded_qty.has_value());
                    session_stats.window_traded_qty = window_traded_qty.value().qty;

                    if (engine_state.session_state == Messages::SessionState::Halt) {
                        ++session_stats.halted_trade_counter;
                        return true;
                    }

                    // For invalid Aggressor don't generate NewOrder but keep in window.
                    const auto mapped_side = MapAggressorToSide(alt.aggressor);
                    if (!mapped_side.has_value()) {
                        HandleUnknownAggressor(session_stats);
                        return true;
                    }

                    const auto order_event = CreateOrderEvent(strategy, alt, mapped_side.value(), arrived_at_ns, engine_state);

                    if (const bool update_succeeded = UpdateTradeStats(session_stats, order_event.order); !update_succeeded) {
                        return false;
                    }

                    // Loop while the consumer is still alive and the push failed (full queue)
                    bool push_succeeded = thread_channels.order_queue.push(order_event);

                    while (thread_channels.network_alive.load(std::memory_order_acquire) && !push_succeeded) {
                        push_succeeded = thread_channels.order_queue.push(order_event);
                    }

                    return push_succeeded;
                }

                return false;
            }, event_data.event);
        }

        enum class ProcessMarketDateOutcome : std::uint8_t {\
            Processed = 1,
            Empty = 2,
            Failed = 3,
        };

        [[nodiscard]] ProcessMarketDateOutcome ProcessMarketData(
            ThreadChannels& thread_channels,
            const Strategy& strategy,
            EngineState& engine_state,
            SessionStats& session_stats)
        {
            using enum ProcessMarketDateOutcome;

            MarketEvent market_data;
            if (!thread_channels.market_event_queue.pop(market_data)) {
                return Empty;
            }

            if (const auto* session_state_result = std::get_if<Messages::SessionState>(&market_data.event);
                session_state_result != nullptr)
            {
                engine_state.session_state = *session_state_result;
                return Processed;
            }

            // Skip it if it's not the ticker we are interested in
            if (!IsSymbolMatch(market_data.event, strategy.symbol)) {
                return Processed;
            }

            if (const bool succeeded = HandleMarketEvent(thread_channels, strategy ,engine_state,session_stats, market_data); !succeeded)
            {
                return Failed; // Failure
            }

            return Processed;
        }


    }

    int RunBusinessHandler(ThreadChannels& thread_channels, const Strategy& strategy, SessionStats& session_stats)
    {
        using enum ProcessMarketDateOutcome;

        const std::int64_t window_ns = Constants::CalculateWindowNs(strategy.vwap_window_ms);
        const std::size_t buffer_capacity = Constants::CalculateBufferCapacity(strategy.vwap_window_ms);

        auto& stop_source = thread_channels.stop_source;
        auto& business_alive = thread_channels.business_alive;

        auto on_exit = [&stop_source, &business_alive] noexcept {
            stop_source.request_stop();
            business_alive.store(false, std::memory_order_release);
        };

        ScopeExit scope_exit_guard{on_exit};

        EngineState engine_state{
            .rolling_vwap = RollingVwap{buffer_capacity,window_ns},
            .trade_window = RollingWindow<TradePayload>{buffer_capacity,window_ns},
            .l1_book = L1Book{},
            .window_ns = window_ns,
        };

        const std::stop_token stoken = stop_source.get_token();

        while (true) {

            // Check if a stop was requested first, then drain the queue (if we check after new items may have been pushed)
            if (stop_source.stop_requested()) {

                while (true) {

                    // Keep going until Queue is Empty or Fails
                    switch (ProcessMarketData(thread_channels, strategy, engine_state, session_stats))
                    {
                        case Processed:
                            break;
                        case Empty:
                            return EXIT_SUCCESS;
                        case Failed:
                            return EXIT_FAILURE;
                    }
                }
                break;
            }

            if (const auto outcome = ProcessMarketData(thread_channels, strategy, engine_state, session_stats); outcome == Failed)
            {
                return EXIT_FAILURE;
            }

        }

        return EXIT_SUCCESS;
    }
}
