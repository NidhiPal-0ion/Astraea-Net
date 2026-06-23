# NASDAQ ITCH 5.0 Low-Latency Kernel Bypass Engine

This repository represents an end-to-end HFT architecture, designed for extreme determinism and throughput utilizing modern C++23. It completely bypasses the standard Linux networking stack using an eBPF/AF_XDP bridge and feeds hardware packets asynchronously directly into a zero-copy parser.

## Architecture Pipeline

The project is structured into four integrated phases:

### Phase 1: eBPF Kernel Bypass (`xdp_prog.c`, `XdpBypassEngine`)
- Inspects Ethernet, IP, and UDP headers seamlessly within the Linux Kernel.
- Bypasses traditional `sk_buff` allocations by invoking `bpf_redirect_map` (`XDP_REDIRECT`), injecting raw packets instantaneously into an AF_XDP socket.
- Utilizes an RAII `UmemManager` backed exclusively by Linux Hugepages (`MAP_HUGETLB`) to eradicate Translation Lookaside Buffer (TLB) misses.

### Phase 2: Zero-Copy ITCH 5.0 Parser (`itch50_protocol.hpp`, `itch50_parser.hpp`)
- Strictly memory-mapped, zero-padded (`#pragma pack`) structs defining ITCH 'A', 'E', and 'S' messages.
- Overlays incoming raw bytes directly over properties. Big-endian extraction is optimized via C++23 `<bit>` (`std::byteswap`).
- Implements `FixedPoint<uint32_t, 10000>` replacing all floating-point price arithmetic with deterministic integers.

### Phase 3: io_uring Event Orchestration (`io_uring_loop.hpp`, `core_pinning.hpp`)
- Enforces strict thread topology affinity via `pthread_setaffinity_np()`, keeping parsing contexts clamped to isolated L1 cache cores.
- Swaps CPU-wasting `poll()` loops for the modern Linux `io_uring` facility, querying the AF_XDP socket lazily via `POLLIN`.
- Routes zero-copy packet structures directly to the `ItchMessageHandler` concept.

### Phase 4: Google Benchmark Profiling
- Synthesizes market bursts natively using `MarketSimulator`.
- Targets precise latency thresholds for Single Message extractions and End-to-End millions-per-second burst processing.

---

## Linux Environment Configuration

To achieve the maximum latency properties tested by this codebase, your host system must be explicitly configured:

### 1. Enable Hugepages
To support `MAP_HUGETLB` in `UmemManager`, allocate massive pages natively:
```bash
sudo sysctl -w vm.nr_hugepages=1024
```

### 2. Isolate CPU Cores
To guarantee the benchmark results, modify your Linux boot loader (`/etc/default/grub`) to forcefully isolate your target parser CPU from OS kernel scheduling:
```text
GRUB_CMDLINE_LINUX_DEFAULT="... isolcpus=1,2 nohz_full=1,2 rcu_nocbs=1,2"
```

## Build Requirements
- Modern Linux Kernel (5.x+)
- C++23 Compliant Compiler (`g++ 12+` or `clang 15+`)
- Clang Toolkit (for compiling eBPF)
- `libbpf`
- `libxdp`
- `liburing`
- Google Benchmark (`libbenchmark-dev`)

## Building & Profiling

```bash
# Provide execution privileges to the profiler
chmod +x scripts/profile.sh

# Run the full cache-miss tracked profiler
sudo ./scripts/profile.sh
```

### Interpreting Benchmark Results
- **Instructions Per Cycle (IPC):** You want this number consistently above 2.0. High IPC verifies that your parser avoids branching and successfully overlaps independent CPU executions.
- **L1-dcache-load-misses:** A critical metric. Ensure this sits firmly at ~0%. Any cache misses implies the thread strayed outside its isolated CPU topology.
