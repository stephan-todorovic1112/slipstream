#pragma once
#include "GCMD/gcmd_msg.hpp"
#include "GCOE/gcoe_msg.hpp"
#include "decode_error.hpp"
#include <variant>
#include <expected>
#include <span>

namespace Codec {
    using Body = std::variant<
        QuoteBody,
        TradeBody,
        HeartbeatBody,
        SessionControlBody,
        NewOrderBody,
        ExecReportBody
    >;

    [[nodiscard]] std::expected<Body, DecodeError> Decode(std::span<const std::byte> buffer);
}
