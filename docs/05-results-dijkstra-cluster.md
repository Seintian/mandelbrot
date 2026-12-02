# 05 — Experimental Results: Dijkstra Cluster (`dijkstra04`, `dijkstra31`, `dijkstra32`)

- **Host**: Dijkstra compute node `dijkstra04` — Intel Core i9-14900 (24 physical cores / 32 threads; **8 physical P-cores** `0,2,4,6,8,10,12,14` allocated by Slurm `task/cgroup,task/affinity`, 36 MiB L3, 62 GiB RAM)
- **OS & Compiler**: Rocky Linux 9.8 userspace on Linux `6.17.0-1032-oem`, `g++ 11.5.0` (`-std=c++20 -O3 -march=native -ffp-contract=off`)
- **Workload**: `3840 × 2400` (`9,216,000` pixels), `max_iter = 1000`, median of `3` runs
- **Verification**: All 37 single-node configurations matched baseline bit-for-bit (`FNV-1a = 0x8677f92e9c862abc` — identical to local Clang 23 output)
- **Raw Data**: [results/dijkstra/summary.csv](../results/dijkstra/summary.csv) | [results/dijkstra/threads.csv](../results/dijkstra/threads.csv) | [results/dijkstra/benchmark.txt](../results/dijkstra/benchmark.txt) | [results/dijkstra/distributed_check.txt](../results/dijkstra/distributed_check.txt)

---

## 1. Complete Single-Node Benchmark Summary Table (`dijkstra04`)

| Strategy | Threads | Tile | Median (ms) | Speedup | Efficiency | Min Thread (ms) | Avg Thread (ms) | Max Thread (ms) | Spread (ms) | Imbalance | Match |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | :---: |
| `single` | 1 | - | 1782.00 | 1.00× | 100.00% | 1782.00 | 1782.00 | 1782.00 | 0.00 | 1.000 | OK |
| `static_cyclic_pixels` | 2 | - | 967.56 | 1.84× | 92.09% | 948.19 | 957.83 | 967.46 | 19.26 | 1.010 | OK |
| `static_cyclic_tiles` | 2 | 16 | 567.52 | 3.14× | 157.00% | 558.94 | 563.16 | 567.37 | 8.43 | 1.007 | OK |
| `dynamic_tiles` | 2 | 16 | 565.96 | 3.15× | 157.43% | 565.89 | 565.89 | 565.89 | **0.00** | **1.000** | OK |
| `static_cyclic_tiles` | 2 | 32 | 565.78 | 3.15× | 157.48% | 559.33 | 562.47 | 565.62 | 6.29 | 1.006 | OK |
| `dynamic_tiles` | 2 | 32 | 562.23 | 3.17× | 158.48% | 562.08 | 562.10 | 562.12 | 0.04 | **1.000** | OK |
| `static_cyclic_tiles` | 2 | 64 | 572.83 | 3.11× | 155.55% | 549.73 | 561.22 | 572.70 | 22.97 | 1.020 | OK |
| `dynamic_tiles` | 2 | 64 | 562.09 | 3.17× | 158.52% | 561.95 | 561.98 | 562.02 | 0.07 | **1.000** | OK |
| `static_cyclic_tiles` | 2 | 128 | 598.74 | 2.98× | 148.81% | 528.05 | 563.35 | 598.65 | 70.60 | 1.063 | OK |
| `dynamic_tiles` | 2 | 128 | **560.32** | **3.18×** | **159.02%** | 559.75 | 559.94 | 560.14 | 0.38 | **1.000** | OK |
| `static_cyclic_pixels` | 4 | - | 450.59 | 3.95× | 98.87% | 447.50 | 448.82 | 450.44 | 2.95 | 1.004 | OK |
| `static_cyclic_tiles` | 4 | 16 | 291.26 | 6.12× | 152.96% | 269.95 | 281.35 | 291.14 | 21.19 | 1.035 | OK |
| `dynamic_tiles` | 4 | 16 | 281.59 | 6.33× | 158.21% | 281.43 | 281.47 | 281.50 | **0.07** | **1.000** | OK |
| `static_cyclic_tiles` | 4 | 32 | 296.83 | 6.00× | 150.09% | 262.83 | 280.64 | 296.66 | 33.83 | 1.057 | OK |
| `dynamic_tiles` | 4 | 32 | **281.45** | **6.33×** | **158.29%** | 281.26 | 281.32 | 281.38 | 0.13 | **1.000** | OK |
| `static_cyclic_tiles` | 4 | 64 | 321.46 | 5.54× | 138.59% | 237.65 | 286.17 | 321.32 | 83.67 | 1.123 | OK |
| `dynamic_tiles` | 4 | 64 | 300.28 | 5.93× | 148.36% | 300.10 | 300.15 | 300.21 | 0.11 | **1.000** | OK |
| `static_cyclic_tiles` | 4 | 128 | 344.21 | 5.18× | 129.43% | 255.73 | 281.21 | 344.04 | 88.31 | 1.223 | OK |
| `dynamic_tiles` | 4 | 128 | 282.17 | 6.32× | 157.89% | 279.81 | 280.51 | 281.91 | 2.09 | 1.005 | OK |
| `static_cyclic_pixels` | 8 | - | 226.98 | 7.85× | 98.14% | 224.34 | 225.11 | 226.62 | 2.29 | 1.007 | OK |
| `static_cyclic_tiles` | 8 | 16 | 152.18 | 11.71× | 146.37% | 125.14 | 141.08 | 151.88 | 26.74 | 1.077 | OK |
| `dynamic_tiles` | 8 | 16 | 141.69 | 12.58× | 157.20% | 141.04 | 141.12 | 141.20 | 0.16 | 1.001 | OK |
| `static_cyclic_tiles` | 8 | 32 | 161.87 | 11.01× | 137.61% | 111.02 | 141.08 | 161.46 | 50.43 | 1.144 | OK |
| `dynamic_tiles` | 8 | 32 | 140.96 | 12.64× | 158.02% | 140.71 | 140.76 | 140.79 | **0.08** | **1.000** | OK |
| `static_cyclic_tiles` | 8 | 64 | 157.84 | 11.29× | 141.12% | 115.44 | 140.56 | 157.52 | 42.08 | 1.121 | OK |
| `dynamic_tiles` | 8 | 64 | **140.59** | **12.67×** | **158.44%** | 140.17 | 140.27 | 140.40 | 0.22 | 1.001 | OK |
| `static_cyclic_tiles` | 8 | 128 | 175.23 | 10.17× | 127.12% | 117.76 | 140.98 | 174.83 | 57.07 | 1.240 | OK |
| `dynamic_tiles` | 8 | 128 | 160.40 | 11.11× | 138.87% | 136.48 | 140.51 | 160.17 | 23.68 | 1.140 | OK |
| `static_cyclic_pixels` | 16 | - | 245.82 | 7.25× | 45.31% | 149.34 | 200.71 | 241.06 | 91.73 | 1.201 | OK |
| `static_cyclic_tiles` | 16 | 16 | 161.74 | 11.02× | 68.86% | 75.88 | 128.86 | 161.38 | 85.51 | 1.252 | OK |
| `dynamic_tiles` | 16 | 16 | 141.31 | 12.61× | 78.82% | 127.51 | 137.47 | 141.01 | 13.50 | 1.026 | OK |
| `static_cyclic_tiles` | 16 | 32 | 167.33 | 10.65× | 66.56% | 68.25 | 125.75 | 161.46 | 93.21 | 1.284 | OK |
| `dynamic_tiles` | 16 | 32 | **140.89** | **12.65×** | **79.05%** | 130.71 | 137.79 | 140.77 | **10.06** | **1.022** | OK |
| `static_cyclic_tiles` | 16 | 64 | 179.03 | 9.95× | 62.21% | 67.94 | 123.39 | 172.11 | 104.17 | 1.395 | OK |
| `dynamic_tiles` | 16 | 64 | 141.99 | 12.55× | 78.44% | 132.54 | 137.32 | 141.65 | 9.12 | 1.032 | OK |
| `static_cyclic_tiles` | 16 | 128 | 198.64 | 8.97× | 56.07% | 84.50 | 116.48 | 184.53 | 100.03 | 1.584 | OK |
| `dynamic_tiles` | 16 | 128 | 163.96 | 10.87× | 67.93% | 114.47 | 131.01 | 163.58 | 49.11 | 1.249 | OK |

---

## 2. Per-Thread Execution Time Breakdown (8 Physical P-Cores)

Comparing `32×32` and `64×64` tiled strategies against `static_cyclic_pixels` across all 8 Slurm-pinned P-cores:

| Thread ID | `static_cyclic_pixels` (ms) | `static_cyclic_tiles 32×32` (ms) | `dynamic_tiles 32×32` (ms / tiles) | `dynamic_tiles 64×64` (ms / tiles) |
| ---: | ---: | ---: | ---: | ---: |
| `tid=0` | 224.34 | 135.76 | 140.79 ms / 1,121 | 140.40 ms / 269 |
| `tid=1` | 224.40 | 148.54 | 140.79 ms / 1,029 | 140.25 ms / 267 |
| `tid=2` | 224.93 | 154.09 | 140.76 ms / 1,157 | 140.24 ms / 337 |
| `tid=3` | 225.22 | 161.05 | 140.77 ms / 1,145 | 140.37 ms / 280 |
| `tid=4` | 225.28 | 161.46 | 140.73 ms / 1,149 | 140.21 ms / 289 |
| `tid=5` | 225.31 | 131.42 | 140.71 ms / 1,167 | 140.23 ms / 314 |
| `tid=6` | 226.62 | 111.02 | 140.76 ms / 1,135 | 140.17 ms / 264 |
| `tid=7` | 224.78 | 125.30 | 140.76 ms / 1,097 | 140.27 ms / 260 |
| **Spread (Max − Min)** | **2.29 ms** | **50.43 ms** | **0.08 ms** | **0.22 ms** |

In `dynamic_tiles (32×32)`, all 8 cores finished within **81 microseconds** (`0.08 ms`, `imbalance = 1.000`) while dynamically redistributing tile counts from **1,029** (`tid=1`, heavier fractal boundary tiles) to **1,167** (`tid=5`, lighter exterior/bulb tiles). In contrast, `static_cyclic_tiles (32×32)` forced every thread to render exactly 1,125 tiles, leaving `tid=6` idle for **50.43 ms** waiting on `tid=4`.

---

## 3. Why Tiled Strategies Achieve Superlinear (~158%) Efficiency on Dijkstra

Notice that across 2T, 4T, and 8T:

- `single` takes **`1782.00 ms`** (`1782 core-ms`).
- `static_cyclic_pixels` scales linearly from `single`: `2×967 = 1935 core-ms`, `4×451 = 1802 core-ms`, `8×227 = 1816 core-ms`.
- `dynamic_tiles` consumes only **`~1125 core-ms`** (`2×562 = 1124`, `4×281.4 = 1126`, `8×140.6 = 1125`) — **1.58× faster per core** than full-scanline execution!

This 1.58× per-core speedup stems from two synergistic microarchitectural effects on the i9-14900:

1. **L1d/L2 Cache Locality**: A `32×32` tile touches `7 KiB` and a `64×64` tile touches `28 KiB` (fitting completely inside each P-core's `48 KiB` L1d cache), whereas row-major `single` and `static_cyclic_pixels` stream across the `64.5 MiB` framebuffer (`pixels_` + `iterations_`) and cause cache-line false sharing across cores.
2. **2D Spatial Coherence & Branch Prediction**: Adjacent pixels within a 2D tile share nearly identical escape counts, making the 8×-unrolled loop exit guard (`while (step + 8 <= loop_limit && r2 <= kBailoutSq)`) highly predictable compared to strided pixel traversal.

---

## 4. Oversubscription Resilience (16 Threads on 8 P-Cores)

Running **16 threads** on the 8 Slurm-pinned P-cores creates 2× OS oversubscription:

- **`dynamic_tiles (32×32)`** maintains peak throughput (**`140.89 ms`**, **12.65×**, `imbalance = 1.022`), smoothly scaling tile claims between **431** (`tid=15`) and **721** (`tid=5`) to absorb OS preemption.
- **`static_cyclic_tiles (128×128)`** degrades to **`198.64 ms`** (`imbalance = 1.584`, `100.03 ms` spread).
- **`static_cyclic_pixels`** degrades to **`245.82 ms`** (`imbalance = 1.201`, `91.73 ms` spread) due to compounded false sharing + preemption.

---

## 5. Two-Node Distributed Verification (`srun -N 2 -n 2 -c 8`)

Verified on `dijkstra31` (Rank `0/2`) and `dijkstra32` (Rank `1/2`) at `960 × 600`, `max_iter = 1000`, `threads = 8`, `tile = 32`:

- Both nodes auto-detected `SLURM_PROCID`, `SLURM_NTASKS=2`, `SLURM_CPUS_PER_TASK=8` via `ExecutionTopology::detect_host()`.
- Both nodes verified all 4 strategies bit-for-bit identical (`hash = 0xc7aebb2dced9a461`, `[PASS]`), with `dynamic_tiles` fastest on both nodes (`7.62 ms` / `10.65×` on `dijkstra31`, `10.34 ms` / `12.13×` on `dijkstra32`).
