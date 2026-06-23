#pragma once
#include <cstdint>
#include <cstddef>
#include <xdp/xsk.h>

namespace hft {

constexpr size_t NUM_FRAMES = 4096;
constexpr size_t FRAME_SIZE = 2048;

class UmemManager {
public:
    UmemManager();
    ~UmemManager();

    // Enforce strict uniqueness to prevent hardware-ring resource leaks
    UmemManager(const UmemManager&) = delete;
    UmemManager& operator=(const UmemManager&) = delete;
    UmemManager(UmemManager&&) = delete;
    UmemManager& operator=(UmemManager&&) = delete;

    [[nodiscard]] struct xsk_umem* get_umem() const noexcept { return umem_; }
    [[nodiscard]] void* get_buffer() const noexcept { return buffer_; }
    [[nodiscard]] struct xsk_ring_prod* get_fill_ring() noexcept { return &fq_; }
    [[nodiscard]] struct xsk_ring_cons* get_comp_ring() noexcept { return &cq_; }

private:
    void* buffer_{nullptr};
    size_t size_{NUM_FRAMES * FRAME_SIZE};
    struct xsk_umem* umem_{nullptr};
    
    struct xsk_ring_prod fq_{};
    struct xsk_ring_cons cq_{};
};

} // namespace hft
