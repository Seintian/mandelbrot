# 06 — Cross-Host Comparative Analysis & Conclusions

This document synthesizes the results from both the local laptop (**Intel Core i5-6300U**, 2 cores / 4 HT, Clang 23.1.5) and the Dijkstra cluster (**Intel Core i9-14900**, 8 Slurm-pinned P-cores, GCC 11.5.0) to explain which parallel scheduling strategy performs best and why.

---

## 1. Cross-Host Performance Overview (`3840 × 2400`, `max_iter = 1000`)

| Metric | Local Laptop (`i5-6300U`, Clang 23) | Dijkstra Node (`dijkstra04`, `i9-14900`, GCC 11.5) | Ratio (Dijkstra / Laptop) |
| --- | ---: | ---: | ---: |
| Single-threaded baseline (`single`) | 3,422.32 ms | 1,782.00 ms | **1.92× faster** single-core |
| Best parallel wall time | **1,432.14 ms** (`dynamic_tiles 32`, 4T) | **140.59 ms** (`dynamic_tiles 64`, 8T) / **140.89 ms** (`dynamic_tiles 32`, 16T) | **10.19× faster** parallel |
| Peak speedup vs `single` | **2.39×** (2 physical cores / 4 HT) | **12.67×** (8 physical P-cores, superlinear via 2D tile locality) | — |
| Best load-imbalance ratio (at peak T) | **1.001** (`1.62 ms` spread @ 4T) | **1.000** (`0.08 ms` spread @ 8T, `32×32`) | — |
| Cross-host 64-bit FNV-1a hash | `0x8677f92e9c862abc` | `0x8677f92e9c862abc` | **Bit-for-bit identical** |

---

## 2. Strategy-by-Strategy Evaluation

### 1. `static_cyclic_pixels`

- **Mechanism**: Assigns pixel `idx` to thread `idx % P`.
- **Strengths**: Fine-grained interleaving naturally smooths out the Mandelbrot fractal's spatial workload skew on homogeneous dedicated cores (`imbalance = 1.007` at 8T on Dijkstra).
- **Weaknesses**:
  1. **Severe 64 B cache-line false sharing**: Each pixel writes 3 bytes to `pixels_` and 4 bytes to `iterations_`, so adjacent threads constantly invalidate each other's cache lines.
  2. **Destroyed 2D spatial coherence**: Strided pixel writes prevent L1d tile residency and degrade branch prediction across the fractal boundary, leaving it **61% slower** than `dynamic_tiles` on Dijkstra (`226.98 ms` vs `140.59 ms` at 8T).
  3. **No resilience to SMT or oversubscription**: Spread jumps to `257.03 ms` at 4T on the laptop and `91.73 ms` (`245.82 ms` wall time) at 16T on Dijkstra.

### 2. `static_cyclic_tiles`

- **Mechanism**: Divides the image into `T × T` tiles and assigns tile `k` to thread `k % P`.
- **Strengths**: Zero atomic overhead and full 2D tile cache locality (recovering the 1.58× per-core speedup on Dijkstra).
- **Weaknesses**:
  1. **Fractal boundary alignment skew**: Because Mandelbrot's high-iteration filaments are strongly localized, modulo assignment clusters expensive boundary tiles onto unlucky threads—producing a **42–57 ms** spread (`imbalance = 1.12–1.24`) at 8T on Dijkstra and **556.64 ms** (`imbalance = 1.178`) at 4T `128×128` on the laptop.
  2. **Severe oversubscription penalty**: At 16T on Dijkstra, `imbalance` balloons to `1.25–1.58` (`161.74–198.64 ms`).

### 3. `dynamic_tiles` (Best Overall)

- **Mechanism**: Workers claim tile indices via a cache-line-padded lock-free `std::atomic<std::size_t>::fetch_add(1, std::memory_order_relaxed)`.
- **Strengths**:
  1. **Near-perfect load balance (`Imbalance = 1.000–1.001`)**: Automatically compensates for **both** 100× per-pixel Mandelbrot iteration variance **and** runtime execution-rate variance (SMT, Turbo, OS preemption). At 8T on Dijkstra (`32×32`), all 8 P-cores finished within **0.08 ms**.
  2. **Full 2D tile cache locality & branch coherence**: Achieves the full 1.58× per-core tiled speedup on Dijkstra (`140.59 ms` @ `64×64`, `140.96 ms` @ `32×32`).
  3. **Zero degradation under 2× oversubscription**: At 16T on Dijkstra, `dynamic_tiles (32×32)` runs in **`140.89 ms`** (virtually identical to 8T's `140.96 ms`).

---

## 3. Tile Size Sensitivity (`16×16` vs `32×32` vs `64×64` vs `128×128`)

On `3840 × 2400`:

| Tile Size | Total Tiles | Tile Memory (`RGB + iter`) | Trade-off Profile |
| ---: | ---: | ---: | --- |
| `16 × 16` | 36,000 | 1.75 KiB | Ultra-tight balance (`0.16–0.27 ms` spread), slightly higher atomic counter traffic (`141.69 ms` @ 8T Dijkstra, `1526.83 ms` @ 4T laptop). |
| **`32 × 32`** | **9,000** | **7.0 KiB** | **Best all-around sweet spot**: fastest on local laptop (`1432.14 ms`, 2.39×), fastest at 16T Dijkstra (`140.89 ms`, 12.65×), virtually tied for #1 at 8T Dijkstra (`140.96 ms`, **0.08 ms** spread, `imbalance = 1.000`). |
| **`64 × 64`** | **2,280** | **28.0 KiB** | **Fastest single-node Dijkstra time (`140.59 ms`, 12.67× @ 8T)** with `0.22 ms` spread (`28 KiB` fits cleanly in i9-14900's `48 KiB` L1d); slightly slower than `32×32` on the smaller-cache i5-6300U (`1586.90 ms`). |
| `128 × 128` | 570 | 112.0 KiB | **Too coarse** for high-contrast fractal boundaries at ≥4T: overflows L1d (`32–48 KiB`) and causes tail-straggler spikes (`160.40 ms` / `imbal 1.140` at 8T Dijkstra; `1924.45 ms` at 4T laptop). |

---

## 4. Final Verdict

**`dynamic_tiles` with `32 × 32` tiles** (with `64 × 64` as a close runner-up on large-L1d server CPUs) is the clear winner across both architectures. It delivers:

- **Peak performance**: `140.59–140.96 ms` (**12.64–12.67×** vs `single`) on Dijkstra's 8 P-cores and `1432.14 ms` (**2.39×**) on the 2-core / 4-thread laptop.
- **Sub-millisecond load balance**: `0.08 ms` spread (`imbalance = 1.000`) on 8 P-cores and `1.62 ms` (`imbalance = 1.001`) under 4T laptop SMT.
- **Unmatched robustness**: zero throughput loss under 2× OS oversubscription (`140.89 ms` at 16T) and **100% bit-for-bit determinism** (`0x8677f92e9c862abc`) across Clang 23 and GCC 11.5.
