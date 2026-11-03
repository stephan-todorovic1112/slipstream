#include <type_traits>

#include "slipstream/codec/msg_traits.hpp"

namespace MsgBodyAssertions {
    using namespace Slipstream;

    static_assert(Codec::IsValidBody<Messages::QuoteBody>);
    static_assert(Codec::IsValidBody<Messages::TradeBody>);
    static_assert(Codec::IsValidBody<Messages::HeartbeatBody>);
    static_assert(Codec::IsValidBody<Messages::SessionControlBody>);
    static_assert(Codec::IsValidBody<Messages::NewOrderBody>);
    static_assert(Codec::IsValidBody<Messages::ExecReportBody>);

    static_assert(!Codec::IsValidBody<int>);

    static_assert(std::is_trivially_copyable_v<Messages::QuoteBody>);
    static_assert(std::is_trivially_copyable_v<Messages::TradeBody>);
    static_assert(std::is_trivially_copyable_v<Messages::HeartbeatBody>);
    static_assert(std::is_trivially_copyable_v<Messages::SessionControlBody>);
    static_assert(std::is_trivially_copyable_v<Messages::NewOrderBody>);
    static_assert(std::is_trivially_copyable_v<Messages::ExecReportBody>);

}  // namespace MsgBodyAssertions
