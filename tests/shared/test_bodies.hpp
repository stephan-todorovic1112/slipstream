#pragma once
#include "slipstream/messages/gcmd.hpp"
#include "slipstream/messages/gcoe.hpp"

/*
 * Do not modify these test bodies, encode_test.cpp rely on these
 * exact byte values for comparison.
 */
namespace TestBodies {

    inline constexpr Slipstream::Messages::QuoteBody SampleQuoteBody{
        .symbol = {'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L'},
        .ts_ns = 0xA1'B2'C3'D4'E5'2A'3B'4C,
        .bid_qty = 0xAB'BC'CD'DE,
        .bid_px = 0x0F'31'42'F2'A5'B9'DF'CC,
        .ask_qty = 0x35'94'F8'4C,
        .ask_px = 0x0C'73'6A'BA'F8'AC'EE'DE,
    };

    inline constexpr Slipstream::Messages::TradeBody SampleTradeBody{
        .symbol = {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l'},
        .ts_ns = 0xD7'C8'B9'AA'9B'8C'7D'5E,
        .qty = 0xF1'E2'D3'C4,
        .px = 0x4F'3E'2D'1C'0B'7A'59'48,
        .aggressor = Slipstream::Messages::Aggressor::Seller,
        .trade_id = 0x37'26'15'04'73'5F'4E'3D,
    };

    inline constexpr Slipstream::Messages::HeartbeatBody SampleHeartbeatBody{
        .ts_ns = 0x9E'8D'7C'6B'5A'49'38'27,
    };

    inline constexpr Slipstream::Messages::SessionControlBody SampleSessionControlBody{
        .ts_ns = 0xC6'B5'A4'93'82'71'60'5F,
        .state = Slipstream::Messages::SessionState::Close,
    };

    inline constexpr Slipstream::Messages::NewOrderBody SampleNewOrderBody{
        .client_order_id = 0x9A'8B'7C'6D'5E'3F'3A'2B,
        .symbol = {'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X'},
        .status = Slipstream::Messages::OrderStatus::Accepted,
        .ts_ns = 0xE1'D2'C3'B4'A5'96'87'78,
        .trade_id = 0x7E'6F'60'5F'1D'2E'3D'4C,
        .side = Slipstream::Messages::Side::Buy,
        .qty = 0xF4'E3'D4'C5,
        .limit_px = 0x13'24'35'06'17'28'39'4A,
    };

    inline constexpr Slipstream::Messages::ExecReportBody SampleExecReportBody{
        .client_order_id = 0xA7'96'85'74'63'52'41'30,
        .ts_ns = 0xEF'DE'CD'BC'AB'9A'89'78,
        .status = Slipstream::Messages::ReportStatus::Reject,
        .filled_qty = 0xF6'E5'D4'C3,
        .avg_px = 0x6F'5E'4D'3C'2B'1A'09'18,
        .reason_code = Slipstream::Messages::ReasonCode::Throttle,
    };

}  // namespace TestBodies
