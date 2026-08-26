#!/usr/bin/env bash
# Hardware Performance Counter Collection via Linux perf stat
# Objective O5: Cache-conscious layout verification

if ! command -v perf &>/dev/null; then
    echo "[Info] 'perf' tool is not installed or current OS is macOS/BSD."
    echo "[Info] To collect hardware performance counters on Linux (Ubuntu 24.04 LTS):"
    echo "       sudo apt-get install linux-tools-common linux-tools-generic linux-tools-\$(uname -r)"
    echo "       perf stat -e L1-dcache-loads,L1-dcache-load-misses,branches,branch-misses,cycles,instructions ./build/benchmarks/hst-benchmark"
    exit 0
fi

echo "Collecting hardware performance counters via perf stat..."
perf stat -e L1-dcache-loads,L1-dcache-load-misses,branches,branch-misses,cycles,instructions \
    ./build/benchmarks/hst-benchmark
