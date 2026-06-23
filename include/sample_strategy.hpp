#pragma once
#include "itch50_protocol.hpp"
#include <iostream>

namespace hft {

/**
 * @brief Concrete strategy satisfying the C++23 ItchMessageHandler concept.
 * Evaluates messages instantly leveraging strictly stack-allocated structural tracking counters.
 */
class SampleExecutionStrategy {
public:
    void on_system_event(const itch50::SystemEventMessage& s) noexcept {
        std::cout << "[SYSTEM] Event Code Evaluated: " << s.get_event_code() << "\n";
        total_system_events_++;
    }

    void on_add_order(const itch50::AddOrderMessage& a) noexcept {
        total_shares_added_ += a.get_shares();
        total_orders_++;
    }

    void on_order_executed(const itch50::OrderExecutedMessage& e) noexcept {
        total_shares_executed_ += e.get_executed_shares();
        total_executions_++;
    }

    void on_unknown_message(uint8_t type) noexcept {
        // Suppress silently for determinism
    }

    void print_metrics() const noexcept {
        std::cout << "=== HFT Strategy Hardware Metrics ===\n"
                  << "Total Orders Intercepted: " << total_orders_ << "\n"
                  << "Total Shares Requested: " << total_shares_added_ << "\n"
                  << "Total Order Executions: " << total_executions_ << "\n"
                  << "Total Shares Executed: " << total_shares_executed_ << "\n"
                  << "Total Admin/System Events: " << total_system_events_ << "\n";
    }

private:
    uint64_t total_orders_{0};
    uint64_t total_shares_added_{0};
    uint64_t total_executions_{0};
    uint64_t total_shares_executed_{0};
    uint64_t total_system_events_{0};
};

} // namespace hft
