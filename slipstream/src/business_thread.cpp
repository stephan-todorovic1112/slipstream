
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <string>
#include <variant>

#include "slipstream/server/business_thread.hpp"

namespace Slipstream::Server {

    namespace {
        // Message symbol is not null terminated, so we must compare with
        // strnlen with sizeof(symbol) so no more than 12 bytes are read
        // otherwise strnlen would scan until it finds null-terminator (never if all 12 are used)
        bool IsSymbolMatch(const MarketEvent& market_event, std::string_view expected) {
            return std::visit([expected](const auto& alt) ->bool {
                return std::string_view{alt.symbol, strnlen(alt.symbol, sizeof(alt.symbol))} == expected;
            }, market_event);
        }
    }

    int RunBusinessHandler(Concurrency::SPSCQueue<MarketEvent>& queue, const std::string_view symbol) {

        while (true) {

            MarketEvent market_event;
            while (!queue.pop(market_event)) {}

            // Skip it if it's not the ticker we are interested in
            if (!IsSymbolMatch(market_event, symbol)) {
                continue;
            }

            // Print for now
            std::cout << std::visit([](const auto& alternative) {
                return alternative.ts_ns;
            },market_event) << "\n";

        }

        return EXIT_SUCCESS;
    }
}
