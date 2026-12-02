#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "mb/scheduling/farm.hpp"
#include "mb/scheduling/strategy.hpp"

namespace mb::scheduling {

class DynamicTilesStrategy final : public ISchedulingStrategy {
public:
  [[nodiscard]] std::string_view name() const noexcept override {
    return "dynamic_tiles";
  }

  [[nodiscard]] core::RenderMetrics
  render(const fractal::MandelbrotKernel &kernel, core::Image &image,
         const ExecutionConfig &exec_cfg) const override {
    const std::size_t width = image.width();
    const std::size_t height = image.height();
    const std::size_t n_threads =
        exec_cfg.num_threads > 0 ? exec_cfg.num_threads : 1;
    const std::size_t tile_size =
        exec_cfg.tile_size > 0 ? exec_cfg.tile_size : 32;
    const TileGrid grid(width, height, tile_size);
    const std::size_t total_tiles = grid.total_tiles();

    auto farm_res = TaskFarm::run_dynamic(
        n_threads, total_tiles,
        [&](std::size_t tile_idx, std::size_t /*tid*/,
            core::PerThreadStats &stats) {
          const TileRect rect = grid.tile_at(tile_idx);
          for (std::size_t y = rect.y0; y < rect.y1(); ++y) {
            for (std::size_t x = rect.x0; x < rect.x1(); ++x) {
              const auto sample = kernel.evaluate_pixel(x, y);
              image.set_pixel(x, y, sample.rgb, sample.iterations);
            }
          }
          stats.pixels_rendered += rect.area();
        });

    core::RenderMetrics metrics;
    metrics.strategy_name = std::string(name());
    metrics.num_threads = n_threads;
    metrics.tile_size = tile_size;
    metrics.width = width;
    metrics.height = height;
    metrics.max_iterations = kernel.config().max_iterations;
    metrics.wall_time_ms = farm_res.total_elapsed_ms;
    metrics.thread_stats = std::move(farm_res.per_thread);
    return metrics;
  }
};

static_assert(SchedulingConcept<DynamicTilesStrategy>);

} // namespace mb::scheduling
