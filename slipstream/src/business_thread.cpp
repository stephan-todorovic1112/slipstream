
#include <cstdlib>
#include <iostream>
#include <variant>

#include "slipstream/server/business_thread.hpp"

namespace Slipstream::Server {

    int RunBusinessHandler(Concurrency::SPSCQueue<MarketEvent>& queue) {

        while (true) {

            MarketEvent market_event;
            while (!queue.pop(market_event)) {}

            // Print for now
            std::cout << std::visit([](const auto& alternative) {
                return alternative.ts_ns;
            },market_event) << "\n";

        }

        return EXIT_SUCCESS;
    }
}
