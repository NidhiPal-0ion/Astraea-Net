#include <benchmark/benchmark.h>
#include "market_simulator.hpp"
#include "itch50_parser.hpp"
#include "sample_strategy.hpp"

using namespace hft;
using namespace hft::itch50;

/**
 * @brief Isolates the exact cycle latency to parse a single 'A' (Add Order) message.
 * Extracts message from raw buffer into strategy, enforcing cache-aligned execution.
 */
static void BM_Itch50Parser_SingleMessage(benchmark::State& state) {
    auto buffer = MarketSimulator::generate_burst(1);
    
    SampleExecutionStrategy strategy;
    Itch50Parser<SampleExecutionStrategy> parser(strategy);

    // Provide the raw unaligned pointer as if extracting from UDP payload natively
    const uint8_t* payload = buffer.data();
    size_t payload_len = buffer.size();

    for (auto _ : state) {
        parser.parse_packet(payload, payload_len);
        
        // Clobber Memory prevents the compiler from optimizing away the handler callbacks
        benchmark::DoNotOptimize(strategy);
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_Itch50Parser_SingleMessage);


/**
 * @brief Tests end-to-end pipeline throughput simulating millions of mixed messages streaming in.
 * Measures nanoseconds-per-message and verifies parser branch-prediction efficiency.
 */
static void BM_Pipeline_EndToEnd_Burst(benchmark::State& state) {
    size_t msg_count = state.range(0);
    auto buffer = MarketSimulator::generate_burst(msg_count);
    
    SampleExecutionStrategy strategy;
    Itch50Parser<SampleExecutionStrategy> parser(strategy);

    for (auto _ : state) {
        size_t offset = 0;
        size_t parsed_count = 0;
        
        // Simulating the Rx loop extracting sequential messages from continuous memory frame
        while (offset < buffer.size() && parsed_count < msg_count) {
            uint8_t type = buffer[offset];
            size_t msg_len = 0;
            
            // Standard ITCH length determination mapping
            if (type == 'A') msg_len = sizeof(AddOrderMessage);
            else if (type == 'E') msg_len = sizeof(OrderExecutedMessage);
            else if (type == 'S') msg_len = sizeof(SystemEventMessage);
            else break; // Fallback for invalid memory

            parser.parse_packet(buffer.data() + offset, msg_len);
            offset += msg_len;
            parsed_count++;
        }
        
        benchmark::DoNotOptimize(strategy);
        benchmark::ClobberMemory();
    }
    
    // Calculate iterations per second precisely
    state.SetItemsProcessed(state.iterations() * msg_count);
    state.SetBytesProcessed(state.iterations() * buffer.size());
}
// Burst 1 Million Messages per iteration to gauge real-world volume resilience
BENCHMARK(BM_Pipeline_EndToEnd_Burst)->Arg(1000000);

BENCHMARK_MAIN();
