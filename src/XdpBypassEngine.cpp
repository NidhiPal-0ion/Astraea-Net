#include "XdpBypassEngine.hpp"
#include <net/if.h>
#include <arpa/inet.h>
#include <linux/if_xdp.h>
#include <system_error>
#include <stdexcept>
#include <iostream>
#include <poll.h>

namespace hft {

XdpBypassEngine::XdpBypassEngine(const std::string& ifname, uint32_t queue_id, uint16_t udp_target_port)
    : ifname_(ifname), queue_id_(queue_id), udp_target_port_(udp_target_port) {
    
    ifindex_ = if_nametoindex(ifname_.c_str());
    if (ifindex_ == 0) {
        throw std::system_error(errno, std::generic_category(), "if_nametoindex failed");
    }

    load_bpf_program(udp_target_port_);
    setup_xsk();
}

void XdpBypassEngine::load_bpf_program(uint16_t port) {
    bpf_obj_ = bpf_object__open_file("xdp_prog.o", nullptr);
    if (!bpf_obj_) {
        throw std::runtime_error("Failed to open xdp_prog.o");
    }

    if (bpf_object__load(bpf_obj_) != 0) {
        bpf_object__close(bpf_obj_);
        throw std::runtime_error("Failed to load bpf_object");
    }

    bpf_prog_fd_ = bpf_program__fd(bpf_object__find_program_by_name(bpf_obj_, "xdp_bypass_prog"));
    if (bpf_prog_fd_ < 0) {
        bpf_object__close(bpf_obj_);
        throw std::runtime_error("Failed to find bpf program xdp_bypass_prog");
    }

    int config_map_fd = bpf_object__find_map_fd_by_name(bpf_obj_, "config_map");
    if (config_map_fd < 0) {
        throw std::runtime_error("Failed to find config_map in eBPF program");
    }

    // Update the config map with our dynamic port
    uint32_t key = 0;
    uint16_t port_net = htons(port);
    if (bpf_map_update_elem(config_map_fd, &key, &port_net, BPF_ANY) != 0) {
        throw std::system_error(errno, std::generic_category(), "Failed to update target UDP port in BPF config_map");
    }

    xsks_map_fd_ = bpf_object__find_map_fd_by_name(bpf_obj_, "xsks_map");
    if (xsks_map_fd_ < 0) {
        throw std::runtime_error("Failed to find xsks_map");
    }

    // Attach XDP program to interface
    if (bpf_xdp_attach(ifindex_, bpf_prog_fd_, XDP_FLAGS_UPDATE_IF_NOEXIST, nullptr) < 0) {
        throw std::system_error(errno, std::generic_category(), "Failed to attach XDP program");
    }
}

void XdpBypassEngine::setup_xsk() {
    struct xsk_socket_config xsk_cfg{};
    xsk_cfg.rx_size = XSK_RING_CONS__DEFAULT_NUM_DESCS;
    xsk_cfg.tx_size = XSK_RING_PROD__DEFAULT_NUM_DESCS;
    xsk_cfg.libbpf_flags = XSK_LIBBPF_FLAGS__INHIBIT_PROG_LOAD;
    xsk_cfg.xdp_flags = 0;
    xsk_cfg.bind_flags = XDP_USE_NEED_WAKEUP | XDP_ZEROCOPY; // Require zero-copy

    int ret = xsk_socket__create(&xsk_, ifname_.c_str(), queue_id_, umem_mgr_.get_umem(), &rx_, &tx_, &xsk_cfg);
    if (ret) {
        // Fallback to copy mode if zerocopy is not supported by driver
        if (ret == -EOPNOTSUPP) {
            std::cerr << "[WARNING] Zero-copy not supported by interface driver, falling back to copy mode.\n";
            xsk_cfg.bind_flags &= ~XDP_ZEROCOPY;
            xsk_cfg.bind_flags |= XDP_COPY;
            ret = xsk_socket__create(&xsk_, ifname_.c_str(), queue_id_, umem_mgr_.get_umem(), &rx_, &tx_, &xsk_cfg);
        }
        if (ret) {
            throw std::system_error(-ret, std::generic_category(), "xsk_socket__create failed");
        }
    }

    // Associate the XDP socket File Descriptor with our interface queue inside the eBPF map
    int xsk_fd = xsk_socket__fd(xsk_);
    if (bpf_map_update_elem(xsks_map_fd_, &queue_id_, &xsk_fd, BPF_ANY) != 0) {
        throw std::system_error(errno, std::generic_category(), "Failed to insert AF_XDP socket into xsks_map");
    }
}

XdpBypassEngine::~XdpBypassEngine() {
    // Remove the socket from the XSK map
    if (xsks_map_fd_ >= 0) {
        bpf_map_delete_elem(xsks_map_fd_, &queue_id_);
    }
    
    // Destroy AF_XDP socket
    if (xsk_) {
        xsk_socket__delete(xsk_);
    }

    // Detach eBPF program from interface
    if (bpf_prog_fd_ >= 0) {
        bpf_xdp_detach(ifindex_, 0, nullptr);
    }

    // Free loaded eBPF object
    if (bpf_obj_) {
        bpf_object__close(bpf_obj_);
    }
}

// Note: The traditional spin poll() method has been successfully refactored 
// into the highly-optimized asynchronous EngineEventLoop leveraging io_uring.

} // namespace hft
