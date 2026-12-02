#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <thread>

namespace mb::scheduling {

struct TileRect {
  std::size_t x0{0};
  std::size_t y0{0};
  std::size_t width{0};
  std::size_t height{0};

  [[nodiscard]] constexpr std::size_t x1() const noexcept { return x0 + width; }
  [[nodiscard]] constexpr std::size_t y1() const noexcept {
    return y0 + height;
  }
  [[nodiscard]] constexpr std::size_t area() const noexcept {
    return width * height;
  }
};

struct RowSlice {
  std::size_t y_begin{0};
  std::size_t y_end{0};

  [[nodiscard]] constexpr std::size_t height() const noexcept {
    return (y_end > y_begin) ? (y_end - y_begin) : 0;
  }
};

struct TileGrid {
  std::size_t image_width{0};
  std::size_t image_height{0};
  std::size_t tile_size{32};
  std::size_t tiles_x{0};
  std::size_t tiles_y{0};

  constexpr TileGrid() = default;

  constexpr TileGrid(std::size_t img_w, std::size_t img_h,
                     std::size_t tile_sz) noexcept
      : image_width(img_w), image_height(img_h),
        tile_size(tile_sz == 0 ? 1 : tile_sz),
        tiles_x((img_w + (tile_sz == 0 ? 1 : tile_sz) - 1) /
                (tile_sz == 0 ? 1 : tile_sz)),
        tiles_y((img_h + (tile_sz == 0 ? 1 : tile_sz) - 1) /
                (tile_sz == 0 ? 1 : tile_sz)) {}

  [[nodiscard]] constexpr std::size_t total_tiles() const noexcept {
    return tiles_x * tiles_y;
  }

  [[nodiscard]] constexpr TileRect
  tile_at(std::size_t tile_index) const noexcept {
    const std::size_t tx = tile_index % tiles_x;
    const std::size_t ty = tile_index / tiles_x;
    const std::size_t x0 = tx * tile_size;
    const std::size_t y0 = ty * tile_size;
    const std::size_t w = std::min(tile_size, image_width - x0);
    const std::size_t h = std::min(tile_size, image_height - y0);
    return TileRect{x0, y0, w, h};
  }

  [[nodiscard]] constexpr RowSlice
  row_slice_for_rank(std::size_t rank, std::size_t num_ranks) const noexcept {
    if (num_ranks <= 1) {
      return RowSlice{0, image_height};
    }
    const std::size_t base = image_height / num_ranks;
    const std::size_t rem = image_height % num_ranks;
    const std::size_t y0 = rank * base + std::min(rank, rem);
    const std::size_t count = base + (rank < rem ? 1 : 0);
    return RowSlice{y0, y0 + count};
  }
};

struct ExecutionConfig {
  std::size_t num_threads{1};
  std::size_t tile_size{32};
};

struct ExecutionTopology {
  std::size_t hardware_threads{1};
  std::size_t slurm_cpus_per_task{0};
  std::size_t slurm_proc_id{0};
  std::size_t slurm_ntasks{1};
  bool under_slurm{false};

  [[nodiscard]] std::size_t effective_threads() const noexcept {
    if (under_slurm && slurm_cpus_per_task > 0) {
      return slurm_cpus_per_task;
    }
    return hardware_threads > 0 ? hardware_threads : 1;
  }

  [[nodiscard]] static ExecutionTopology detect_host() noexcept {
    ExecutionTopology topo;
    const unsigned hw = std::thread::hardware_concurrency();
    topo.hardware_threads = hw > 0 ? static_cast<std::size_t>(hw) : 1;

    auto parse_env_size = [](const char *name) -> std::size_t {
      const char *val = std::getenv(name);
      if (!val || *val == '\0') {
        return 0;
      }
      char *end = nullptr;
      const unsigned long long parsed = std::strtoull(val, &end, 10);
      if (end == val) {
        return 0;
      }
      return static_cast<std::size_t>(parsed);
    };

    if (const char *cpus = std::getenv("SLURM_CPUS_PER_TASK");
        cpus && *cpus != '\0') {
      topo.slurm_cpus_per_task = parse_env_size("SLURM_CPUS_PER_TASK");
      topo.under_slurm = true;
    }
    if (const char *proc = std::getenv("SLURM_PROCID"); proc && *proc != '\0') {
      topo.slurm_proc_id = parse_env_size("SLURM_PROCID");
      topo.under_slurm = true;
    }
    if (const char *ntasks = std::getenv("SLURM_NTASKS");
        ntasks && *ntasks != '\0') {
      const std::size_t n = parse_env_size("SLURM_NTASKS");
      topo.slurm_ntasks = n > 0 ? n : 1;
      topo.under_slurm = true;
    }

    return topo;
  }
};

} // namespace mb::scheduling
