#!/bin/bash
# profile.sh - Linux perf caching profiling suite for XDP Bypass Parser
# Usage: ./scripts/profile.sh

set -e

echo "=========================================================="
echo "    HFT Pipeline Profiling & Cache-Miss Tracking Suite    "
echo "=========================================================="
echo "[*] Step 1: Compiling with Max Optimization (-O3 -march=native -flto)"

# Ensure we're in the project root
cd "$(dirname "$0")/.."

# Create build directory
mkdir -p build
cd build

# Use Release build type for maximum optimization leveraging CMake rules
cmake -DCMAKE_BUILD_TYPE=Release ..
cmake --build . -j $(nproc)

echo ""
echo "[*] Step 2: Executing Google Benchmark Suite (Raw Throughput)"
./bin/pipeline_benchmark

echo ""
echo "----------------------------------------------------------"
echo "[*] Step 3: Running Hardware Performance Counters via perf"
echo "NOTE for HFT Recruiters: We are targeting a near 0% L1-dcache"
echo "and LLC (Last Level Cache) miss rate on the BM_Pipeline_EndToEnd_Burst"
echo "to prove zero-allocation, cache-aligned execution determinism."
echo "----------------------------------------------------------"

if [ "$EUID" -ne 0 ]; then
  echo "[WARNING] 'perf stat' often requires root privileges for hardware cache counters."
  echo "          If counters show <not counted>, re-run this script with sudo."
  echo ""
fi

# Run perf stat targeting exclusively the EndToEnd burst scenario
perf stat -e cache-misses,L1-dcache-load-misses,LLC-load-misses,instructions,cycles,context-switches \
          ./bin/pipeline_benchmark --benchmark_filter=BM_Pipeline_EndToEnd_Burst

echo "=========================================================="
echo " Profiling Complete. Interpret results above carefully."
echo " A high instructions-per-cycle (IPC) and low cache-miss "
echo " rate indicates optimal HFT architectural alignment."
echo "=========================================================="
