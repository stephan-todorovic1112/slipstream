#pragma once

#include <concepts>
#include <functional>
#include <type_traits>

namespace Slipstream::Server {

    template <typename TFunc>
    requires std::invocable<TFunc> && std::is_nothrow_invocable_v<TFunc>
    class ScopeExit {
    private:
        TFunc exit_function_;
    public:

        [[nodiscard]] explicit ScopeExit(TFunc func) : exit_function_(func) {}

        ScopeExit(const ScopeExit&) = delete;
        ScopeExit& operator=(const ScopeExit&) = delete;
        ScopeExit(ScopeExit&&) = delete;
        ScopeExit& operator=(ScopeExit&&) = delete;

        ~ScopeExit() {
            std::invoke(exit_function_);
        }
    };

}
