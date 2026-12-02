# Parallel Mandelbrot Fractal Renderer & Scheduler Benchmark (`mandelbrot`)

A modular, host-agnostic C++20/23 parallel Mandelbrot set renderer that evaluates a **3840 × 2400** (`9,216,000` pixels, `max_iter = 1000`) complex viewport using a **branchless escape-time kernel** (branchless cardioid/period-2 bulb fast-reject, 8× unrolled active-mask inner loop, smooth continuous coloring, and branchless interior masking).

The project benchmarks a single-threaded baseline against three parallel scheduling strategies (**`static_cyclic_pixels`**, **`static_cyclic_tiles`**, and **`dynamic_tiles`**) across both a local laptop (**Intel Core i5-6300U**, Clang 23.1.5) and the UniTo **Dijkstra** Slurm cluster (**Intel Core i9-14900**, GCC 11.5.0), supporting ANSI 24-bit truecolor stdout, ASCII stdout, PPM (`P6`), PGM (`P5`), and 24-bit BMP outputs.

---

## Documentation Index (Separation of Concerns)

| # | Document | Scope |
|---|---|---|
| 01 | [Architecture & Design](docs/01-architecture-and-design.md) | Module layout, branchless Mandelbrot kernel, Type-State Pipeline, Strategy/Factory/Farm patterns, determinism & cache hygiene |
| 02 | [Testbed & Environments](docs/02-testbed-and-environments.md) | Hardware, OS, kernel, cache hierarchy, memory footprint, compiler toolchains, and Dijkstra Slurm cluster topology |
| 03 | [Reproducibility Guide](docs/03-reproducibility-guide.md) | Local build/test commands, terminal/image rendering flags, Dijkstra deployment (`tar \| ssh` + `srun`), and verification hash |
| 04 | [Results: Local Laptop](docs/04-results-local-laptop.md) | Complete 3840 × 2400 benchmark table, per-thread breakdown, and SMT analysis on Intel Core i5-6300U |
| 05 | [Results: Dijkstra Cluster](docs/05-results-dijkstra-cluster.md) | Complete 3840 × 2400 single-node (1–16T) benchmark table, per-thread timings, superlinear tile-locality analysis, oversubscription resilience, and 2-node distributed check |
| 06 | [Comparative Analysis](docs/06-comparative-analysis.md) | Cross-host comparison, strategy-by-strategy evaluation, tile-size sensitivity (`16–128`), and final verdict |

---

## Executive Summary

- **Cross-Host Bit-for-Bit Determinism**: All 56 full `3840 × 2400` benchmark configurations across 4 strategies, 5 thread counts (`1,2,4,8,16`), 4 tile sizes (`16,32,64,128`), both hosts, and both compilers (Clang 23.1.5 `-std=c++23` and GCC 11.5.0 `-std=c++20` with `-ffp-contract=off`) produced identical images (`0` mismatched pixels, 64-bit FNV-1a hash **`0x8677f92e9c862abc`**).
- **Best Strategy**: **`dynamic_tiles` (`32 × 32` overall; `64 × 64` tied on Dijkstra)** achieves:
  - **Dijkstra (`i9-14900`, 8 Slurm P-cores)**: **`140.59 ms`** (`64×64`, **12.67×** speedup, `0.22 ms` spread) and **`140.96 ms`** (`32×32`, **12.64×** speedup, **`0.08 ms`** spread, `imbalance = 1.000`), sustaining **`140.89 ms`** even under 2× oversubscription (16T).
  - **Local Laptop (`i5-6300U`, 2 cores / 4 HT)**: **`1432.14 ms`** (`32×32` @ 4T, **2.39×** speedup, `1.62 ms` spread, `imbalance = 1.001`).
- **Archived Raw Data**: [results/local/](results/local/summary.csv) and [results/dijkstra/](results/dijkstra/summary.csv).
