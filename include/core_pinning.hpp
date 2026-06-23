#pragma once
#include <pthread.h>
#include <sched.h>
#include <system_error>
#include <thread>
#include <iostream>

namespace hft {

/**
 * @brief Pins the calling thread to a specific, isolated CPU core.
 * Essential for HFT systems to prevent OS context switching, ensuring
 * CPU cache-lines remain warm and interrupts don't jitter the parser loop.
 */
inline void pin_thread_to_core(int core_id) {
    int num_cores = std::thread::hardware_concurrency();
    if (core_id < 0 || core_id >= num_cores) {
        throw std::out_of_range("Core ID is out of bounds for the host system topology");
    }

    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(core_id, &cpuset);

    pthread_t current_thread = pthread_self();
    if (int rc = pthread_setaffinity_np(current_thread, sizeof(cpu_set_t), &cpuset); rc != 0) {
        throw std::system_error(rc, std::generic_category(), "Failed to enforce strict thread affinity via pthread_setaffinity_np");
    }
}

} // namespace hft
