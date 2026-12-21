#pragma once

#include <array>
#include <cstdio>
#include <cassert>
#include <print>
#include <utility>

#include "slipstream/messages/gcmd.hpp"

namespace Slipstream::Server {

    [[nodiscard]] constexpr bool TryTransitionState(Messages::SessionState& from, Messages::SessionState to) {
        using enum Messages::SessionState;
        using Messages::SessionStateCount;

        assert(std::to_underlying(from) < SessionStateCount);
        assert(std::to_underlying(to) < SessionStateCount);

        static constexpr std::array<std::array<bool,SessionStateCount>,SessionStateCount> transitions{{
            // To: Open, Halt, Close
            { false, true, true},  // Open
            {true, false, true},   // Halt
            {false, false, false}, // Close
        }};

        if (!transitions[std::to_underlying(from)][std::to_underlying(to)]) {
            if !consteval {
                std::println(stderr, "Invalid Session State Transition from {} to {} attempted", describe(from),describe(to));
            }
            return false;
        }

        if !consteval {
            std::println("Transitioning Session State from {} to {}", describe(from), describe(to));
        }

        from = to;
        return true;
    }
}
