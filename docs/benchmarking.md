# Benchmarking and Evaluation Protocol

## 1. Objectives and Acceptance Criteria

The benchmark harness tests against the 8 primary objectives specified in the Review-1 SDD:

| ID | Objective | Evaluation Metric | Acceptance Criterion |
| :--- | :--- | :--- | :--- |
| **O1** | Constant-time lookup independent of scope size | Latency vs scope population | Bounded latency growth from $N=16$ to $N=1024$ |
| **O2** | Reduced per-symbol footprint | Resident bytes per live symbol | Significant footprint reduction vs Chained Hash |
| **O3** | Constant-time scope teardown | Teardown time vs symbols in scope | Teardown time independent of scope population |
| **O4** | Lower frontend compile time | End-to-end compilation wall time | Lower total frontend execution time |
| **O5** | Improved cache behaviour | L1-dcache misses via `perf stat` | Contiguous probe locality reduces cache misses |
| **O6** | Depth-tolerant resolution | Lookup latency across depths 1..32 | Sublinear latency scaling via 64-entry resolution cache |
| **O7** | Correctness parity | Differential test divergence | Zero divergence over 10,000 randomized operations |
| **O8** | Scalability to $10^5$ symbols | Footprint and latency at scale | Linear memory scaling, no superlinear degradation |

---

## 2. Allocation Cost Model: Analytical vs Measured

### Analytical Projection (Review-1 SDD Table 15.1)
Assumptions: 64-bit host, glibc `malloc` with 16-byte header + 16-byte alignment, 12-char identifier length, 0.70 hash load factor, 2.5x identifier sharing.

* **Linear Table**: $(32 \text{ B name} + 24 \text{ B attributes}) \times 1.25 \approx 70 \text{ B/sym}$
* **Chained Hash**: $48 \text{ B node chunk} + 32 \text{ B name chunk} + 11.4 \text{ B bucket slot} \approx 91.4 \text{ B/sym}$
* **AVL Tree**: $64 \text{ B node} + 32 \text{ B name chunk} \approx 96 \text{ B/sym}$
* **Hybrid Table**: $24 \text{ B packed record} + 5.2 \text{ B interned name} + 6 \text{ B index slot} \approx 35.2 \text{ B/sym}$

---

## 3. Reproducing Benchmark Results

To execute the automated benchmark suite, generate CSVs, and render publication-quality figures:

```bash
# 1. Build project
cmake -S . -B build
cmake --build build

# 2. Run benchmark executable
./build/hst-benchmark

# 3. Generate figures
python3 scripts/generate_plots.py

# 4. Validate objective criteria
python3 scripts/validate_results.py
```
Output figures are saved to `results/figures/`.
