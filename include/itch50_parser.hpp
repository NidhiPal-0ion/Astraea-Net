#pragma once
#include "itch50_protocol.hpp"
#include <concepts>
#include <cstdint>
#include <cstddef>

namespace hft::itch50 {

/**
 * C++23 Concept defining a valid downstream strategy handler for ITCH events.
 * This completely eliminates virtual table overhead (vptrs) by enforcing contract at compile time.
 */
template <typename T>
concept ItchMessageHandler = requires(T handler, const SystemEventMessage& s, const AddOrderMessage& a, const OrderExecutedMessage& e) {
    { handler.on_system_event(s) } -> std::same_as<void>;
    { handler.on_add_order(a) } -> std::same_as<void>;
    { handler.on_order_executed(e) } -> std::same_as<void>;
    { handler.on_unknown_message(std::declval<uint8_t>()) } -> std::same_as<void>;
};

/**
 * Ultra-low latency protocol dispatcher utilizing compile-time concepts.
 */
template <ItchMessageHandler Handler>
class Itch50Parser {
public:
    explicit Itch50Parser(Handler& handler) noexcept : handler_(handler) {}

    // In HFT, inline dispatching is critical. Marked inline explicitly.
    inline void parse_packet(const uint8_t* buffer, size_t length) noexcept {
        if (length == 0) return;

        // Peak at the first byte indicating the message type. 
        // Assumes stripping of Ethernet/IP/UDP and any wrapping MoldUDP64 block sizes are already completed.
        uint8_t msg_type = buffer[0];

        switch (msg_type) {
            case 'A': // Add Order Message (Optimized for frequent path)
                if (length >= sizeof(AddOrderMessage)) {
                    handler_.on_add_order(*reinterpret_cast<const AddOrderMessage*>(buffer));
                }
                break;
            case 'E': // Order Executed Message
                if (length >= sizeof(OrderExecutedMessage)) {
                    handler_.on_order_executed(*reinterpret_cast<const OrderExecutedMessage*>(buffer));
                }
                break;
            case 'S': // System Event Message
                if (length >= sizeof(SystemEventMessage)) {
                    handler_.on_system_event(*reinterpret_cast<const SystemEventMessage*>(buffer));
                }
                break;
            default:
                handler_.on_unknown_message(msg_type);
                break;
        }
    }

private:
    Handler& handler_;
};

} // namespace hft::itch50
