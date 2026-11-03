#include "msg_traits.hpp"
#include <type_traits>

namespace MsgBodyAssertions {
    static_assert(IsValidBody<QuoteBody>);
    static_assert(IsValidBody<TradeBody>);
    static_assert(IsValidBody<HeartbeatBody>);
    static_assert(IsValidBody<SessionControlBody>);
    static_assert(IsValidBody<NewOrderBody>);
    static_assert(IsValidBody<ExecReportBody>);

    static_assert(!IsValidBody<int>);

    static_assert(std::is_trivially_copyable_v<QuoteBody>);
    static_assert(std::is_trivially_copyable_v<TradeBody>);
    static_assert(std::is_trivially_copyable_v<HeartbeatBody>);
    static_assert(std::is_trivially_copyable_v<SessionControlBody>);
    static_assert(std::is_trivially_copyable_v<NewOrderBody>);
    static_assert(std::is_trivially_copyable_v<ExecReportBody>);

}