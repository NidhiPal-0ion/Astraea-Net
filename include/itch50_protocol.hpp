#pragma once
#include <cstdint>
#include <bit>
#include <string_view>
#include <type_traits>
#include "fixed_point.hpp"

namespace hft::itch50 {

// Ensure zero padding by compiler to accurately overlay structures onto the network byte buffer.
#pragma pack(push, 1)

/**
 * Standard ITCH 5.0 Header included across all payload definitions
 */
struct MessageHeader {
    uint8_t type;
    uint16_t stock_locate;
    uint16_t tracking_number;
    uint8_t timestamp[6]; // 48-bit integer for nanosecond precision

    [[nodiscard]] uint16_t get_stock_locate() const noexcept {
        return std::byteswap(stock_locate);
    }

    [[nodiscard]] uint16_t get_tracking_number() const noexcept {
        return std::byteswap(tracking_number);
    }

    [[nodiscard]] uint64_t get_timestamp() const noexcept {
        // Fast reconstruct of 48-bit Big-Endian network bytes
        uint64_t ts = 0;
        ts |= (static_cast<uint64_t>(timestamp[0]) << 40);
        ts |= (static_cast<uint64_t>(timestamp[1]) << 32);
        ts |= (static_cast<uint64_t>(timestamp[2]) << 24);
        ts |= (static_cast<uint64_t>(timestamp[3]) << 16);
        ts |= (static_cast<uint64_t>(timestamp[4]) << 8);
        ts |= (static_cast<uint64_t>(timestamp[5]));
        return ts;
    }
};

/**
 * 'S' - System Event Message
 */
struct SystemEventMessage {
    MessageHeader header;
    char event_code;

    [[nodiscard]] char get_event_code() const noexcept {
        return event_code;
    }
};
static_assert(sizeof(SystemEventMessage) == 12, "SystemEventMessage size must be exactly 12 bytes");
static_assert(std::is_trivially_copyable_v<SystemEventMessage>);
static_assert(std::is_standard_layout_v<SystemEventMessage>);


/**
 * 'A' - Add Order Message (No Attribution)
 */
struct AddOrderMessage {
    MessageHeader header;
    uint64_t order_reference_number;
    char buy_sell_indicator;
    uint32_t shares;
    char stock[8];
    uint32_t price;

    [[nodiscard]] uint64_t get_order_reference_number() const noexcept {
        return std::byteswap(order_reference_number);
    }

    [[nodiscard]] char get_buy_sell_indicator() const noexcept {
        return buy_sell_indicator;
    }

    [[nodiscard]] uint32_t get_shares() const noexcept {
        return std::byteswap(shares);
    }

    // Zero-allocation string view directly overlaid onto the UDP payload
    [[nodiscard]] std::string_view get_stock() const noexcept {
        return std::string_view(stock, 8);
    }

    // Wrap dynamically swapped big-endian integer into our safe FixedPoint wrapper
    [[nodiscard]] Price4 get_price() const noexcept {
        return Price4(std::byteswap(price));
    }
};
static_assert(sizeof(AddOrderMessage) == 36, "AddOrderMessage size must be exactly 36 bytes");
static_assert(std::is_trivially_copyable_v<AddOrderMessage>);
static_assert(std::is_standard_layout_v<AddOrderMessage>);


/**
 * 'E' - Order Executed Message
 */
struct OrderExecutedMessage {
    MessageHeader header;
    uint64_t order_reference_number;
    uint32_t executed_shares;
    uint64_t match_number;

    [[nodiscard]] uint64_t get_order_reference_number() const noexcept {
        return std::byteswap(order_reference_number);
    }

    [[nodiscard]] uint32_t get_executed_shares() const noexcept {
        return std::byteswap(executed_shares);
    }

    [[nodiscard]] uint64_t get_match_number() const noexcept {
        return std::byteswap(match_number);
    }
};
static_assert(sizeof(OrderExecutedMessage) == 31, "OrderExecutedMessage size must be exactly 31 bytes");
static_assert(std::is_trivially_copyable_v<OrderExecutedMessage>);
static_assert(std::is_standard_layout_v<OrderExecutedMessage>);

#pragma pack(pop)

} // namespace hft::itch50
