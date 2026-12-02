# 04 — Experimental Results: Local Laptop (`CHRIS-LAPTOP`)

- **Host**: Intel Core i5-6300U (2 physical cores / 4 logical threads via Hyper-Threading, 3 MiB L3, 15 GiB RAM)
- **OS & Compiler**: CachyOS Linux (`7.3.6-1-cachyos`), `clang++ 23.1.5` (`-std=c++23 -O3 -march=native -ffp-contract=off`)
- **Workload**: `3840 × 2400` (`9,216,000` pixels), `max_iter = 1000`, median of `3` runs
- **Verification**: All 19 configurations matched baseline bit-for-bit (`FNV-1a = 0x8677f92e9c862abc`)
- **Raw Data**: [results/local/summary.csv](../results/local/summary.csv) | [results/local/threads.csv](../results/local/threads.csv) | [results/local/benchmark.txt](../results/local/benchmark.txt)

---

## 1. Complete Benchmark Summary Table

| Strategy | Threads | Tile | Median (ms) | Speedup | Efficiency | Min Thread (ms) | Avg Thread (ms) | Max Thread (ms) | Spread (ms) | Imbalance | Match |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | :---: |
| `single` | 1 | - | 3422.32 | 1.00× | 100.00% | 3422.32 | 3422.32 | 3422.32 | 0.00 | 1.000 | OK |
| `static_cyclic_pixels` | 2 | - | 2259.95 | 1.51× | 75.72% | 2138.84 | 2198.29 | 2257.75 | 118.91 | 1.027 | OK |
| `static_cyclic_tiles` | 2 | 16 | 2326.54 | 1.47× | 73.55% | 1888.64 | 2106.76 | 2324.88 | 436.24 | 1.104 | OK |
| `dynamic_tiles` | 2 | 16 | 2125.22 | 1.61× | 80.52% | 2124.31 | 2124.59 | 2124.88 | 0.57 | **1.000** | OK |
| `static_cyclic_tiles` | 2 | 32 | 2168.00 | 1.58× | 78.93% | 2038.38 | 2102.87 | 2167.35 | 128.97 | 1.031 | OK |
| `dynamic_tiles` | 2 | 32 | 2151.29 | 1.59× | 79.54% | 2149.22 | 2149.49 | 2149.77 | 0.55 | **1.000** | OK |
| `static_cyclic_tiles` | 2 | 64 | 2428.13 | 1.41× | 70.47% | 2003.21 | 2215.13 | 2427.04 | 423.83 | 1.096 | OK |
| `dynamic_tiles` | 2 | 64 | 2199.81 | 1.56× | 77.79% | 2199.02 | 2199.28 | 2199.53 | 0.51 | **1.000** | OK |
| `static_cyclic_tiles` | 2 | 128 | **2068.45** | **1.65×** | **82.73%** | 1992.20 | 2030.22 | 2068.24 | 76.04 | 1.019 | OK |
| `dynamic_tiles` | 2 | 128 | 2325.17 | 1.47× | 73.59% | 2321.00 | 2322.61 | 2324.23 | 3.23 | 1.001 | OK |
| `static_cyclic_pixels` | 4 | - | 1649.76 | 2.07× | 51.86% | 1392.08 | 1498.37 | 1649.11 | 257.03 | 1.101 | OK |
| `static_cyclic_tiles` | 4 | 16 | 1624.36 | 2.11× | 52.67% | 1470.75 | 1557.61 | 1623.51 | 152.76 | 1.042 | OK |
| `dynamic_tiles` | 4 | 16 | 1526.83 | 2.24× | 56.04% | 1524.88 | 1525.04 | 1525.14 | **0.27** | **1.000** | OK |
| `static_cyclic_tiles` | 4 | 32 | 1691.05 | 2.02× | 50.59% | 1633.45 | 1672.52 | 1688.96 | 55.52 | 1.010 | OK |
| `dynamic_tiles` | 4 | 32 | **1432.14** | **2.39×** | **59.74%** | 1430.20 | 1430.74 | 1431.82 | 1.62 | **1.001** | OK |
| `static_cyclic_tiles` | 4 | 64 | 1607.32 | 2.13× | 53.23% | 1431.88 | 1510.45 | 1605.72 | 173.84 | 1.063 | OK |
| `dynamic_tiles` | 4 | 64 | 1586.90 | 2.16× | 53.92% | 1582.23 | 1584.69 | 1586.56 | 4.33 | 1.001 | OK |
| `static_cyclic_tiles` | 4 | 128 | 1775.93 | 1.93× | 48.18% | 1218.32 | 1506.86 | 1774.96 | 556.64 | 1.178 | OK |
| `dynamic_tiles` | 4 | 128 | 1924.45 | 1.78× | 44.46% | 1918.31 | 1918.67 | 1919.19 | 0.88 | **1.000** | OK |

---

## 2. Per-Thread Execution Time Breakdown (4 Threads, Representative Configs)

Comparing per-thread timings at **4 logical threads** (2 physical cores × 2-way SMT) shows how `dynamic_tiles` absorbs both Mandelbrot boundary skew and mobile SMT/thermal variance:

| Thread ID | `static_cyclic_pixels` Time (ms) / Pixels | `static_cyclic_tiles (128×128)` Time (ms) / Tiles | `dynamic_tiles (32×32)` Time (ms) / Tiles |
| ---: | ---: | ---: | ---: |
| `tid=0` | 1527.20 ms / 2,304,000 px | 1218.32 ms / 143 tiles | 1430.52 ms / 2,405 tiles |
| `tid=1` | 1649.11 ms / 2,304,000 px | 1602.67 ms / 143 tiles | 1430.43 ms / 2,386 tiles |
| `tid=2` | 1425.12 ms / 2,304,000 px | 1774.96 ms / 142 tiles | 1431.82 ms / 2,072 tiles |
| `tid=3` | 1392.08 ms / 2,304,000 px | 1431.50 ms / 142 tiles | 1430.20 ms / 2,137 tiles |
| **Spread (Max − Min)** | **257.03 ms** | **556.64 ms** | **1.62 ms** |

In `dynamic_tiles (32×32)`, `tid=0` claimed **2,405 tiles** while `tid=2` (which landed on denser fractal boundary regions / slower SMT quanta) claimed **2,072 tiles** (+16.1% difference in tile count), yet all 4 threads finished within **1.62 ms** (`imbalance = 1.001`).

---

## 3. Laptop-Specific Observations

1. **Best Overall Configuration**: **`dynamic_tiles (32×32)` at 4T** achieves **`1432.14 ms`** (**2.39×** speedup over `single`, **+15.2%** faster than `static_cyclic_pixels` and **+18.1%** faster than `static_cyclic_tiles 32×32`).
2. **Mobile Thermal / Turbo Scaling**: On a 15 W ultrabook TDP (i5-6300U), all-core clock frequency drops below single-core Turbo during sustained 3840×2400 runs, capping 2-core speedup around ~1.6× and 4-thread SMT speedup at **2.39×** (+49% gain from SMT).
3. **Coarse Tile Degradation**: At `128×128`, `static_cyclic_tiles` suffers a **556.64 ms** spread (`imbalance = 1.178`) because coarse cyclic assignment clusters high-iteration boundary filaments onto `tid=2`.
