#pragma once
#include "itch50_protocol.hpp"
#include <vector>
#include <cstring>
#include <bit>

namespace hft {

/**
 * @brief High-throughput, strictly formatted mock data generator for NASDAQ ITCH 5.0.
 * Synthesizes consecutive wire-formatted messages directly into a contiguous heap buffer.
 * Used exclusively for benchmarking the zero-copy parse path without physical hardware overhead.
 */
class MarketSimulator {
public:
    static std::vector<uint8_t> generate_burst(size_t num_messages) {
        // Pre-allocate buffer to prevent reallocation overhead during synthesis
        // Average msg size across A, E, S is ~30 bytes
        std::vector<uint8_t> buffer;
        buffer.reserve(num_messages * 36); 

        for (size_t i = 0; i < num_messages; ++i) {
            // Distribute message types: 10% System, 45% Add, 45% Executed
            uint8_t msg_type = (i % 10 == 0) ? 'S' : ((i % 2 == 0) ? 'E' : 'A');
            
            if (msg_type == 'A') {
                itch50::AddOrderMessage msg{};
                msg.header.type = 'A';
                msg.header.stock_locate = std::byteswap(static_cast<uint16_t>(1));
                msg.header.tracking_number = std::byteswap(static_cast<uint16_t>(i));
                
                msg.order_reference_number = std::byteswap(static_cast<uint64_t>(i));
                msg.buy_sell_indicator = 'B';
                msg.shares = std::byteswap(static_cast<uint32_t>(100));
                std::memcpy(msg.stock, "AAPL    ", 8); // Fixed 8-char string
                msg.price = std::byteswap(static_cast<uint32_t>(1500000)); // 150.0000
                
                uint8_t* raw = reinterpret_cast<uint8_t*>(&msg);
                buffer.insert(buffer.end(), raw, raw + sizeof(msg));
            } else if (msg_type == 'E') {
                itch50::OrderExecutedMessage msg{};
                msg.header.type = 'E';
                msg.header.stock_locate = std::byteswap(static_cast<uint16_t>(1));
                msg.header.tracking_number = std::byteswap(static_cast<uint16_t>(i));
                
                msg.order_reference_number = std::byteswap(static_cast<uint64_t>(i - 1));
                msg.executed_shares = std::byteswap(static_cast<uint32_t>(50));
                msg.match_number = std::byteswap(static_cast<uint64_t>(i * 2));
                
                uint8_t* raw = reinterpret_cast<uint8_t*>(&msg);
                buffer.insert(buffer.end(), raw, raw + sizeof(msg));
            } else {
                itch50::SystemEventMessage msg{};
                msg.header.type = 'S';
                msg.header.stock_locate = 0;
                msg.header.tracking_number = std::byteswap(static_cast<uint16_t>(i));
                
                msg.event_code = 'O'; // 'O' = Market Open
                
                uint8_t* raw = reinterpret_cast<uint8_t*>(&msg);
                buffer.insert(buffer.end(), raw, raw + sizeof(msg));
            }
        }
        return buffer;
    }
};

} // namespace hft
