
#include "slipstream/messages/gcmd.hpp"
#include "slipstream/server/session_state.hpp"


namespace {
    using Slipstream::Server::TryTransitionState;
    using enum Slipstream::Messages::SessionState;

    constexpr bool TestTransition(
        Slipstream::Messages::SessionState from,
        Slipstream::Messages::SessionState to,
        const bool expected_valid) {

        const auto original = from;
        const bool result = TryTransitionState(from, to);

        return result == expected_valid && from == (expected_valid ? to : original);
    }
}

static_assert(TestTransition(Open, Open,  false));
static_assert(TestTransition(Open, Halt,  true));
static_assert(TestTransition(Open, Close, true));

static_assert(TestTransition(Halt, Open,  true));
static_assert(TestTransition(Halt, Halt,  false));
static_assert(TestTransition(Halt, Close, true));

static_assert(TestTransition(Close, Open,  false));
static_assert(TestTransition(Close, Halt,  false));
static_assert(TestTransition(Close, Close, false));
