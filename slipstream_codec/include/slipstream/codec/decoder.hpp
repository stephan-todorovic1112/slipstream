#pragma once
#include <cstddef>
#include <expected>
#include <span>

#include "slipstream/codec/decode_error.hpp"
#include "slipstream/messages/messages.hpp"

namespace Slipstream::Codec {

    [[nodiscard]] std::expected<Messages::Body, DecodeError> Decode(
        std::span<const std::byte> buffer);

}
