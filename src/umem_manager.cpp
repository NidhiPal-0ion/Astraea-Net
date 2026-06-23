#include "umem_manager.hpp"
#include <sys/mman.h>
#include <system_error>
#include <stdexcept>
#include <iostream>

namespace hft {

UmemManager::UmemManager() {
    // Allocate memory backed by Hugepages (MAP_HUGETLB) to eliminate TLB misses
    buffer_ = mmap(nullptr, size_, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_HUGETLB, -1, 0);

    if (buffer_ == MAP_FAILED) {
        throw std::system_error(errno, std::generic_category(), "mmap hugepages failed. Is vm.nr_hugepages configured?");
    }

    struct xsk_umem_config cfg = {};
    cfg.fill_size = XSK_RING_PROD__DEFAULT_NUM_DESCS;
    cfg.comp_size = XSK_RING_CONS__DEFAULT_NUM_DESCS;
    cfg.frame_size = FRAME_SIZE;
    cfg.frame_headroom = XSK_UMEM__DEFAULT_FRAME_HEADROOM;
    cfg.flags = 0;

    int ret = xsk_umem__create(&umem_, buffer_, size_, &fq_, &cq_, &cfg);
    if (ret) {
        munmap(buffer_, size_);
        throw std::system_error(-ret, std::generic_category(), "xsk_umem__create failed");
    }

    // Pre-fill the Fill Ring with our pre-allocated UMEM frames
    uint32_t idx;
    size_t stock = xsk_ring_prod__reserve(&fq_, NUM_FRAMES, &idx);
    if (stock != NUM_FRAMES) {
        xsk_umem__delete(umem_);
        munmap(buffer_, size_);
        throw std::runtime_error("Failed to reserve frames in the fill ring");
    }

    for (size_t i = 0; i < NUM_FRAMES; i++) {
        *xsk_ring_prod__fill_addr(&fq_, idx + i) = i * FRAME_SIZE;
    }
    xsk_ring_prod__submit(&fq_, NUM_FRAMES);
}

UmemManager::~UmemManager() {
    if (umem_) {
        xsk_umem__delete(umem_);
    }
    if (buffer_ != MAP_FAILED && buffer_ != nullptr) {
        munmap(buffer_, size_);
    }
}

} // namespace hft
