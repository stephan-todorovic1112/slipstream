#pragma once


#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <optional>
#include <span>

#include "slipstream/codec/decode_error.hpp"
#include "slipstream/codec/decoder.hpp"
#include "slipstream/codec/frame_header.hpp"
#include "slipstream/codec/msg_traits.hpp"
#include "slipstream/messages/messages.hpp"

namespace Slipstream::Codec {

    static constexpr std::size_t FrameHeaderBodyLenBytes = sizeof(FrameHeader::body_len);
    static constexpr std::size_t MaxSizeMessageBody = MsgTraits<Messages::NewOrderBody>::body_len;
    static constexpr std::size_t MinimumSpaceNeeded = Constants::FrameHeaderBytes + MaxSizeMessageBody;
    static constexpr std::size_t DefaultCapacity = 4096;

    enum class FrameReadErrorResult : std::uint8_t {
        CorruptedBody = 0,
        CloseConnection = 1,
    };

    struct FrameReadError {
        FrameReadErrorResult result;
        std::optional<DecodeError> underlying_error;
    };

    using AccumulatorReadResult = std::expected<std::optional<Messages::Body>, FrameReadError>;

    template <std::size_t Capacity>
    concept ValidCapacity = (Capacity >= MinimumSpaceNeeded);

    template <std::size_t Capacity = DefaultCapacity>
    requires ValidCapacity<Capacity>
    class FrameAccumulator {
    private:
        std::array<std::byte, Capacity> buffer{};
        std::byte* read{buffer.data()};
        std::byte* write{buffer.data()};

        void Compact() {
            auto size = static_cast<std::size_t>(write - read);

            // No unconsumed bytes
            if (size == 0) {
                read = write = buffer.data();
                return;
            }

            std::memmove(buffer.data(), read, size);
            read = buffer.data();
            write = buffer.data() + size;
        }

        [[nodiscard]] std::size_t BytesRemaining() const noexcept {
            return static_cast<std::size_t>(buffer.data() + Capacity - write);
        }

        [[nodiscard]] std::uint16_t PeekBodyLength() const noexcept {
            std::uint16_t body_len;
            std::memcpy(&body_len, read, sizeof(body_len));
            return body_len;
        }

        [[nodiscard]] std::size_t Have() const noexcept {
            return static_cast<std::size_t>(write-read);
        }

        [[nodiscard]] static FrameReadError GetFrameError(const DecodeError& decode_error) noexcept {
            FrameReadError frame_read_error;
            switch (decode_error) {
                case DecodeError::EnumByteOutOfRange:
                    frame_read_error.result = FrameReadErrorResult::CorruptedBody;
                    break;
                case DecodeError::TypeLenMismatch:
                    [[fallthrough]];
                case DecodeError::InvalidVersionNumber:
                    [[fallthrough]];
                case DecodeError::MalformedMsgType:
                    [[fallthrough]];
                default:
                    frame_read_error.result = FrameReadErrorResult::CloseConnection;
                    break;
            }
            frame_read_error.underlying_error = decode_error;
            return frame_read_error;
        }

    public:
        FrameAccumulator() = default;
        FrameAccumulator(const FrameAccumulator&) = delete;
        FrameAccumulator(FrameAccumulator&&) = delete;
        FrameAccumulator& operator=(const FrameAccumulator&) = delete;
        FrameAccumulator& operator=(FrameAccumulator&&) = delete;

        [[nodiscard]] static constexpr std::size_t GetCapacity() noexcept { return Capacity; }

        [[nodiscard]] std::span<std::byte> GetFreeSpace() noexcept {
            if (const std::size_t space_remaining = BytesRemaining();
                space_remaining < MinimumSpaceNeeded) {
                Compact();
            }

            return {write, BytesRemaining()};
        }

        void SetBytesWritten(const std::size_t bytes_written) noexcept {
            assert(bytes_written <= BytesRemaining());
            write += bytes_written;
        }

        [[nodiscard]] AccumulatorReadResult GetFrame() noexcept {

            const std::size_t have = Have();
            if (have < FrameHeaderBodyLenBytes) {
                return std::nullopt;
            }

            const std::size_t body_len = PeekBodyLength();

            if (body_len > MaxSizeMessageBody) {
                return std::unexpected<FrameReadError>{
                    {
                        .result = FrameReadErrorResult::CloseConnection,
                        .underlying_error = std::nullopt,
                    }};
            }

            const std::size_t full_msg_size = Constants::FrameHeaderBytes + body_len;

            if (have < full_msg_size) {
                return std::nullopt;
            }

            const std::span<const std::byte> view{read, full_msg_size};

            const auto decoded = Decode(view);

            read += full_msg_size;

            if (read == write) {
                read = write = buffer.data();
            }

            if (!decoded.has_value()) {
                return std::unexpected{ GetFrameError(decoded.error())};
            }

            return decoded.value();

        }

    };

}
