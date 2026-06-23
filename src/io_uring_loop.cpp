#include "io_uring_loop.hpp"
#include <system_error>

namespace hft {

IoUringBase::IoUringBase() {
    // Initialize standard io_uring submission queues
    if (int ret = io_uring_queue_init(256, &ring_, 0); ret < 0) {
        throw std::system_error(-ret, std::generic_category(), "io_uring_queue_init hardware configuration failed");
    }
}

IoUringBase::~IoUringBase() {
    io_uring_queue_exit(&ring_);
}

} // namespace hft
