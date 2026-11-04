#pragma once

#include <iomanip>
#include <iterator>
#include <ostream>
#include <string>
#include <string_view>

#include "slipstream/messages/gcmd.hpp"
#include "slipstream/messages/gcoe.hpp"



namespace Slipstream::Messages {

    // Enum Printers
    inline std::ostream& operator<<(std::ostream& os, Aggressor aggressor) {
        switch (aggressor) {
            case Aggressor::Buyer:   return os << "Buyer";
            case Aggressor::Seller:  return os << "Seller";
            case Aggressor::Unknown: return os << "Unknown";
        }
        return os << "Aggressor(" << std::to_string(static_cast<unsigned char>(aggressor)) << ")";
    }

    inline std::ostream& operator<<(std::ostream& os, SessionState session_state) {
        switch (session_state) {
            case SessionState::Open:  return os << "Open";
            case SessionState::Close: return os << "Close";
            case SessionState::Halt:  return os << "Halt";
        }

        return os << "SessionState(" << std::to_string(static_cast<unsigned>(session_state)) << ")";
    }

    inline std::ostream& operator<<(std::ostream& os, OrderStatus order_status) {
        switch (order_status) {
            case OrderStatus::Accepted: return os << "Accepted";
            case OrderStatus::Rejected: return os << "Rejected";
        }
        return os << "OrderStatus(" << std::to_string(static_cast<unsigned char>(order_status)) << ")";
    }

    inline std::ostream& operator<<(std::ostream& os, Side side) {
        switch (side) {
            case Side::Buy:  return os << "Buy";
            case Side::Sell: return os << "Sell";
        }
        return os << "Side(" << std::to_string(static_cast<unsigned char>(side)) << ")";
    }

    inline std::ostream& operator<<(std::ostream& os, ReportStatus report_status) {
        switch (report_status) {
            case ReportStatus::Ack:     return os << "Ack";
            case ReportStatus::Fill:    return os << "Fill";
            case ReportStatus::Partial: return os << "Partial";
            case ReportStatus::Reject:  return os << "Reject";
        }
        return os << "ReportStatus(" << std::to_string(static_cast<unsigned>(report_status)) << ")";
    }

    inline std::ostream& operator<<(std::ostream& os, ReasonCode reason_code) {
        switch (reason_code) {
            case ReasonCode::None:     return os << "None";
            case ReasonCode::Risk:     return os << "Risk";
            case ReasonCode::Price:    return os << "Price";
            case ReasonCode::Size:     return os << "Size";
            case ReasonCode::Throttle: return os << "Throttle";
        }
        return os << "ReasonCode(" << std::to_string(static_cast<unsigned>(reason_code)) << ")";
    }

    // Print To
    inline void PrintTo(const QuoteBody& quote_body, std::ostream* os) {
        *os << "Quote{symbol="<< std::setw(12) << std::string_view(quote_body.symbol,std::size(quote_body.symbol))
            << " ts_ns=" << std::setw(20) << quote_body.ts_ns
            << " bid_qty=" << std::setw(10) << quote_body.bid_qty
            << " bid_px=" << std::setw(20) << quote_body.bid_px
            << " ask_qty=" << std::setw(10) << quote_body.ask_qty
            << " ask_px=" << std::setw(20) << quote_body.ask_px
            << "}";
    }

    inline void PrintTo(const TradeBody& trade_body, std::ostream* os) {
        *os << "Trade{symbol=" << std::setw(12) << std::string_view(trade_body.symbol,std::size(trade_body.symbol))
            << " ts_ns="       << std::setw(20) << trade_body.ts_ns
            << " qty="         << std::setw(10) << trade_body.qty
            << " px="          << std::setw(20) << trade_body.px
            << " aggressor="   << std::setw(7)  << trade_body.aggressor
            << " trade_id="    << std::setw(20) << trade_body.trade_id
            << "}";
    }

    inline void PrintTo(const HeartbeatBody& heartbeat_body, std::ostream* os) {
        *os << "Heartbeat{ts_ns=" << std::setw(20) << heartbeat_body.ts_ns << "}";
    }

    inline void PrintTo(const NewOrderBody& new_order_body, std::ostream* os) {
        *os << "NewOrder{client_order_id=" << std::setw(20) << new_order_body.client_order_id
            << " symbol="                  << std::setw(12) << std::string_view(new_order_body.symbol,std::size(new_order_body.symbol))
            << " status="                  << std::setw(10) << new_order_body.status
            << " ts_ns="                   << std::setw(20) << new_order_body.ts_ns
            << " trade_id="                << std::setw(20) << new_order_body.trade_id
            << " side="                    << std::setw(6)  << new_order_body.side
            << " qty="                     << std::setw(10) << new_order_body.qty
            << " limit_px="                << std::setw(20) << new_order_body.limit_px
            << "}";
    }

    inline void PrintTo(const ExecReportBody& exec_report_body, std::ostream* os) {
        *os << "ExecReport{client_order_id=" << std::setw(20) << exec_report_body.client_order_id
            << " ts_ns="                     << std::setw(20) << exec_report_body.ts_ns
            << " status="                    << std::setw(10) << exec_report_body.status
            << " filled_qty="                << std::setw(10) << exec_report_body.filled_qty
            << " avg_px="                    << std::setw(20) << exec_report_body.avg_px
            << " reason_code="               << std::setw(12) << exec_report_body.reason_code
            << "}";
    }
}