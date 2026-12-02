# 02 — Testbed & Execution Environments

This document records the hardware, operating system, memory, cache hierarchy, compiler toolchain, and Slurm cluster configuration for every host used in the Mandelbrot benchmark campaign.

---

## 1. Side-by-Side Host Comparison

| Attribute | Local Laptop (`CHRIS-LAPTOP`) | Dijkstra Compute Node (`dijkstra04` / `dijkstra31` / `dijkstra32`) | Dijkstra Login Node (`slurm.labinfo.educ.di.unito.it`) |
| --- | --- | --- | --- |
| **Role** | Local development & multicore baseline | Slurm compute node (benchmark & distributed verification) | Job submission & Slurm controller |
| **OS** | CachyOS Linux (rolling, Arch-based) | Rocky Linux 9.8 (Blue Onyx) userspace | Rocky Linux 9.8 (Blue Onyx) |
| **Kernel** | `Linux 7.3.6-1-cachyos #1 SMP PREEMPT_DYNAMIC x86_64` | `Linux 6.17.0-1032-oem #32-Ubuntu SMP PREEMPT_DYNAMIC x86_64` | `Linux 5.14.0-687.36.1.el9_8.0.1.x86_64` |
| **CPU Model** | Intel Core i5-6300U @ 2.40 GHz (Skylake) | Intel Core i9-14900 (Raptor Lake Refresh) | N/A (controller only; no benchmarks run here) |
| **Physical Cores / HW Threads** | 2 physical cores / 4 logical threads (2-way SMT) | 24 physical cores (8 P-cores w/ HT + 16 E-cores) / 32 hardware threads | — |
| **Effective CPUs Available to Job** | 4 logical threads (`0-3`) | **8 physical P-cores** (`0,2,4,6,8,10,12,14` via Slurm cgroup/affinity) | — |
| **Clock Range (Min / Max)** | 400 MHz / 2.40 GHz base (3.00 GHz turbo) | 800 MHz / 5.80 GHz max turbo | — |
| **ISA Extensions** | SSE4.2, AVX, AVX2, FMA, BMI1/2 | SSE4.2, AVX, AVX2, FMA, AVX-VNNI, BMI1/2 | — |
| **NUMA Topology** | 1 socket, 1 NUMA node (`0-3`) | 1 socket, 1 NUMA node (`0-31`) | — |
| **Physical Memory** | 15 GiB RAM (+ 15 GiB Swap) | 62 GiB RAM (60,000 MiB Slurm-allocatable) + 8.0 GiB Swap | — |
| **C++ Compiler Used** | `clang++ 23.1.5` (`-std=c++23 -O3 -march=native -ffp-contract=off`) | `g++ 11.5.0 20240719 (Red Hat 11.5.0-14)` (`-std=c++20 -O3 -march=native -ffp-contract=off`) | `g++ 11.5.0` |
| **CMake Version** | `4.5.1` | `3.31.8` | `3.31.8` |

---

## 2. Cache Hierarchy & Memory Footprint

For `3840 × 2400` (`9,216,000` pixels), `mb::core::Image` allocates:

- `pixels_`: `9,216,000 × 3 B = 27.65 MiB`
- `iterations_`: `9,216,000 × 4 B = 36.86 MiB`
- **Total framebuffer footprint**: **`64.51 MiB`** (exceeding L3 cache on both hosts).

Coherency line size is **64 bytes** on both hosts (~21.3 `PixelRGB` entries or 16 `uint32_t` iteration counts per cache line).

### Local Laptop — Intel Core i5-6300U

| Level | Type | Per-Instance Size | Total Size | Associativity | Coherency Line |
| --- | --- | ---: | ---: | ---: | ---: |
| L1d | Data | 32 KiB | 64 KiB (2 instances) | 8-way | 64 B |
| L1i | Instruction | 32 KiB | 64 KiB (2 instances) | 8-way | 64 B |
| L2 | Unified | 256 KiB | 512 KiB (2 instances) | 4-way | 64 B |
| L3 | Unified (shared) | 3 MiB | 3 MiB (1 instance) | 12-way | 64 B |

### Dijkstra Compute Node — Intel Core i9-14900

| Level | Type | Per-Instance Size | Total Size | Associativity | Coherency Line |
| --- | --- | ---: | ---: | ---: | ---: |
| L1d | Data | 48 KiB (P-core) | 896 KiB (24 instances) | 12-way | 64 B |
| L1i | Instruction | 32 KiB | 1.3 MiB (24 instances) | 8-way | 64 B |
| L2 | Unified | 2 MiB (P-core) | 32 MiB (12 instances) | 16-way | 64 B |
| L3 | Unified (shared) | 36 MiB | 36 MiB (1 instance) | 12-way | 64 B |

---

## 3. Dijkstra SLURM Cluster Configuration

| Parameter | Value |
| --- | --- |
| **Cluster Name** | `dijkstra` (`slurm 26.05.0`) |
| **Controller Host** | `slurm.labinfo.educ.di.unito.it` |
| **Default Partition** | `allnodes` (`36` homogeneous nodes: `dijkstra[01-36]`, `864` total CPUs, `~2.11 TiB` RAM) |
| **Per-Node Slurm Geometry** | `CPUs=24`, `RealMemory=60000M`, `TaskPlugin = task/cgroup,task/affinity` |
| **Single-Node Allocation Used** | `srun -N 1 -n 1 -c 24 --exclusive` (executed on `dijkstra04`) |
| **2-Node Distributed Check Used** | `srun -N 2 -n 2 -c 8` (executed on `dijkstra31` + `dijkstra32`) |

### Slurm P-Core Affinity Mask Note

Although each `dijkstra` node physically contains an Intel Core i9-14900 with 24 cores (8 P-cores + 16 E-cores) and 32 hardware threads, Slurm's cgroup/affinity mask constrains single-node jobs to the **8 homogeneous physical Performance cores** (`0,2,4,6,8,10,12,14`). Consequently:

- Speedup scales cleanly up to **8 threads**.
- **16 threads** acts as a **2× oversubscription** stress test on the 8 P-cores, exposing how well each scheduling strategy absorbs OS preemption and uneven CPU quanta.
- Compiling inside `srun` ensures `-march=native` targets the compute node's Raptor Lake microarchitecture rather than the login node.
