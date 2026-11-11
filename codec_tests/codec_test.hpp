#pragma once
#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <span>
#include <variant>

#include "slipstream/codec/encoder.hpp"
#include "slipstream/messages/messages.hpp"

namespace CodecTestHelpers {

    inline constexpr std::size_t BufferSize{64UZ};
    inline constexpr std::byte Sentinel{0xFF};

}

class CodecTest : public testing::Test {
protected:
    CodecTest() : view(buffer) {
        buffer.fill(CodecTestHelpers::Sentinel);
    }

    [[nodiscard]] std::span<const std::byte> Tail(const std::size_t offset) const {
        return view.subspan(offset);
    }

    std::size_t EncodeBody(const Slipstream::Messages::Body& body) {
        return std::visit([this](const auto& alternative) -> std::size_t {
            return Slipstream::Codec::Encode(alternative, this->view);
        }, body);
    }

    std::array<std::byte, CodecTestHelpers::BufferSize> buffer;
    std::span<std::byte, CodecTestHelpers::BufferSize> view;
};
