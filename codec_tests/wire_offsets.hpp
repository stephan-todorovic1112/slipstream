#pragma once
#include <cstddef>

namespace WireOffsets {

    // Frame Header Offsets
    constexpr std::size_t BodyLengthLowByteOffset = 0;
    constexpr std::size_t BodyLengthHighByteOffset = 1;
    constexpr std::size_t MsgTypeOffset = 2;
    constexpr std::size_t VersionOffset = 3;

    // Trade Body
    constexpr std::size_t TradeBodyAggressorOffset = 36;

    // Session Control Body
    constexpr std::size_t SessionControlBodySessionStateOffset = 12;

    // New Order Body
    constexpr std::size_t NewOrderBodyOrderStatusOffset = 24;
    constexpr std::size_t NewOrderBodySideOffset = 41;

    // Exec Report Body
    constexpr std::size_t ExecReportBodyReportStatusOffset = 20;
    constexpr std::size_t ExecReportBodyReasonCodeOffset = 33;

}
