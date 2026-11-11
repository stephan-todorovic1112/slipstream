#pragma once
#include <cstddef>

namespace WireOffsets {

    // Frame Header Offsets
    inline constexpr std::size_t BodyLengthLowByteOffset = 0;
    inline constexpr std::size_t BodyLengthHighByteOffset = 1;
    inline constexpr std::size_t MsgTypeOffset = 2;
    inline constexpr std::size_t VersionOffset = 3;

    // Trade Body
    inline constexpr std::size_t TradeBodyAggressorOffset = 36;

    // Session Control Body
    inline constexpr std::size_t SessionControlBodySessionStateOffset = 12;

    // New Order Body
    inline constexpr std::size_t NewOrderBodyOrderStatusOffset = 24;
    inline constexpr std::size_t NewOrderBodySideOffset = 41;

    // Exec Report Body
    inline constexpr std::size_t ExecReportBodyReportStatusOffset = 20;
    inline constexpr std::size_t ExecReportBodyReasonCodeOffset = 33;

}
