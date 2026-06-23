#pragma once
#include "XdpBypassEngine.hpp"
#include "itch50_parser.hpp"
#include "core_pinning.hpp"
#include <liburing.h>
#include <system_error>

namespace hft {

/**
 * Base isolation class implementing the RAII logic for io_uring initialization
 * keeping the templated downstream loop uncluttered.
 */
class IoUringBase {
public:
    IoUringBase();
    ~IoUringBase();

    // Prevent unsafe copying of ring handles
    IoUringBase(const IoUringBase&) = delete;
    IoUringBase& operator=(const IoUringBase&) = delete;

protected:
    struct io_uring ring_{};
};

/**
 * @brief Zero-allocation AF_XDP io_uring event loop.
 * Monitors the Rx socket via POLLIN asynchronously without maxing CPU at 100%
 * during quiet market periods. Instantly delegates raw payloads to the Handler concept.
 */
template <itch50::ItchMessageHandler Handler>
class EngineEventLoop : public IoUringBase {
public:
    EngineEventLoop(XdpBypassEngine& engine, itch50::Itch50Parser<Handler>& parser, int core_id)
        : engine_(engine), parser_(parser) {
        
        // Pin this specific event loop thread tightly to a physical CPU core
        pin_thread_to_core(core_id);
    }

    void run() {
        running_ = true;
        submit_poll();

        while (running_) {
            struct io_uring_cqe* cqe;
            // Sleep without busy spinning until a CQE resolves (AF_XDP socket receives traffic)
            int ret = io_uring_wait_cqe(&ring_, &cqe);
            if (ret < 0) {
                if (ret == -EINTR) continue; // Safe interrupt resumption
                throw std::system_error(-ret, std::generic_category(), "io_uring_wait_cqe failure");
            }

            if (cqe->res & POLLIN) {
                // Instantly consume all pending memory frames in the Rx ring
                process_rx_ring();
            }

            io_uring_cqe_seen(&ring_, cqe);
            
            // Re-arm the poll watcher for the AF_XDP socket
            submit_poll();
        }
    }

    void stop() noexcept {
        running_ = false;
    }

private:
    void submit_poll() {
        struct io_uring_sqe* sqe = io_uring_get_sqe(&ring_);
        if (!sqe) {
            // Flush submission queue if full
            io_uring_submit(&ring_);
            sqe = io_uring_get_sqe(&ring_);
        }
        
        // Tell io_uring to monitor the AF_XDP underlying network socket descriptor
        io_uring_prep_poll_add(sqe, engine_.get_socket_fd(), POLLIN);
        io_uring_sqe_set_data(sqe, nullptr);
        io_uring_submit(&ring_);
    }

    // Hot-path processing mapping to Parser Pipeline
    inline void process_rx_ring() {
        uint32_t idx_rx;
        struct xsk_ring_cons* rx = engine_.get_rx_ring();
        struct xsk_ring_prod* fq = engine_.get_umem_manager().get_fill_ring();
        
        size_t rcvd = xsk_ring_cons__peek(rx, 64, &idx_rx);
        if (rcvd == 0) return;

        // Pass 1: Parse precisely out of UMEM Hugepages zero-copy payload addresses
        for (size_t i = 0; i < rcvd; i++) {
            const struct xdp_desc* desc = xsk_ring_cons__rx_desc(rx, idx_rx + i);
            void* pkt = xsk_umem__get_data(engine_.get_umem_manager().get_buffer(), desc->addr);
            
            // Assume 42 bytes hardware standard for Ethernet(14) + IPv4(20) + UDP(8) wrapper
            // Direct arithmetic overlay directly to the ITCH Message Type byte
            uint8_t* payload = static_cast<uint8_t*>(pkt) + 42; 
            size_t payload_len = desc->len > 42 ? desc->len - 42 : 0;

            parser_.parse_packet(payload, payload_len);
        }

        // Pass 2: Instantly recycle the utilized UMEM frame addresses into the Fill Queue
        // allowing the eBPF kernel program to stream new packets securely.
        uint32_t idx_fq;
        size_t reserved = xsk_ring_prod__reserve(fq, rcvd, &idx_fq);
        while (reserved != rcvd) {
            // Tight spin lock fallback in heavy packet bursts where the kernel is filling fast
            reserved = xsk_ring_prod__reserve(fq, rcvd, &idx_fq);
        }

        for (size_t i = 0; i < rcvd; i++) {
            const struct xdp_desc* desc = xsk_ring_cons__rx_desc(rx, idx_rx + i);
            *xsk_ring_prod__fill_addr(fq, idx_fq + i) = desc->addr;
        }

        xsk_ring_prod__submit(fq, rcvd);
        xsk_ring_cons__release(rx, rcvd);
    }

    XdpBypassEngine& engine_;
    itch50::Itch50Parser<Handler>& parser_;
    bool running_{false};
};

} // namespace hft
