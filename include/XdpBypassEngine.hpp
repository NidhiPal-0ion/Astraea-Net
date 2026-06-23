#pragma once
#include "umem_manager.hpp"
#include <string>
#include <cstdint>
#include <bpf/bpf.h>
#include <bpf/libbpf.h>
#include <xdp/xsk.h>
#include <memory>
#include <poll.h>

namespace hft {

class XdpBypassEngine {
public:
    XdpBypassEngine(const std::string& ifname, uint32_t queue_id, uint16_t udp_target_port);
    ~XdpBypassEngine();

    // Enforce strict uniqueness to prevent hardware-ring resource leaks
    XdpBypassEngine(const XdpBypassEngine&) = delete;
    XdpBypassEngine& operator=(const XdpBypassEngine&) = delete;
    XdpBypassEngine(XdpBypassEngine&&) = delete;
    XdpBypassEngine& operator=(XdpBypassEngine&&) = delete;

    [[nodiscard]] struct xsk_ring_cons* get_rx_ring() noexcept { return &rx_; }
    [[nodiscard]] struct xsk_ring_prod* get_tx_ring() noexcept { return &tx_; }
    [[nodiscard]] UmemManager& get_umem_manager() noexcept { return umem_mgr_; }
    
    // Expose AF_XDP socket file descriptor for io_uring registration
    [[nodiscard]] int get_socket_fd() const noexcept { return xsk_ ? xsk_socket__fd(xsk_) : -1; }

private:
    void load_bpf_program(uint16_t port);
    void setup_xsk();

    std::string ifname_;
    uint32_t queue_id_;
    int ifindex_;
    uint16_t udp_target_port_;

    UmemManager umem_mgr_;
    
    struct bpf_object* bpf_obj_{nullptr};
    int bpf_prog_fd_{-1};
    int xsks_map_fd_{-1};

    struct xsk_socket* xsk_{nullptr};
    struct xsk_ring_cons rx_{};
    struct xsk_ring_prod tx_{};
};

} // namespace hft
