#include <array>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string_view>
#include <vector>

#include "mb/pipeline.hpp"

int main() {
  using namespace mb;

  // Non-divisible dimensions (197 x 131) to stress boundary/edge tiles and
  // cyclic strides across all scheduling strategies.
  fractal::MandelbrotConfig cfg;
  cfg.width = 197;
  cfg.height = 131;
  cfg.max_iterations = 500;

  auto baseline_pipeline =
      RenderPipeline<UnconfiguredState>{}
          .configure(cfg, scheduling::ExecutionConfig{1, 0}, "single")
          .render();

  const core::Image &reference = baseline_pipeline.image();
  const std::uint64_t ref_hash = reference.fnv1a_hash();

  std::cout << "[baseline] single " << cfg.width << "x" << cfg.height
            << " max_iter=" << cfg.max_iterations << " hash=0x" << std::hex
            << std::setw(16) << std::setfill('0') << ref_hash << std::dec
            << "\n";

  constexpr std::array<std::string_view, 4> strategies = {
      "single",
      "static_cyclic_pixels",
      "static_cyclic_tiles",
      "dynamic_tiles",
  };
  constexpr std::array<std::size_t, 4> thread_counts = {1, 2, 4, 7};
  constexpr std::array<std::size_t, 4> tile_sizes = {16, 17, 32, 64};

  int failures = 0;
  int checks = 0;

  for (const auto strategy : strategies) {
    for (const std::size_t threads : thread_counts) {
      if (strategy == "single" && threads != 1) {
        continue;
      }
      const bool uses_tiles =
          (strategy == "static_cyclic_tiles" || strategy == "dynamic_tiles");
      const std::vector<std::size_t> tiles =
          uses_tiles
              ? std::vector<std::size_t>(tile_sizes.begin(), tile_sizes.end())
              : std::vector<std::size_t>{0};

      for (const std::size_t tile : tiles) {
        auto verified =
            RenderPipeline<UnconfiguredState>{}
                .configure(cfg, scheduling::ExecutionConfig{threads, tile},
                           strategy)
                .render()
                .verify_against(reference);

        const auto &diff = verified.diff();
        const std::uint64_t h = verified.image().fnv1a_hash();
        ++checks;

        if (!diff.exact_match || h != ref_hash) {
          ++failures;
          std::cerr << "[FAIL] strategy=" << strategy << " threads=" << threads
                    << " tile=" << tile << " mismatches=" << diff.mismatch_count
                    << " max_diff=" << diff.max_channel_diff << " first=("
                    << diff.first_mismatch_x << "," << diff.first_mismatch_y
                    << ") hash=0x" << std::hex << h << std::dec << "\n";
        }
      }
    }
  }

  // Also verify pixel-level invariance on a second zoom region with divisible
  // dimensions.
  fractal::MandelbrotConfig zoom_cfg;
  zoom_cfg.width = 128;
  zoom_cfg.height = 96;
  zoom_cfg.max_iterations = 800;
  zoom_cfg.center_x = -0.743643887037151;
  zoom_cfg.center_y = 0.131825904205330;
  zoom_cfg.scale = 0.01;

  auto zoom_ref =
      RenderPipeline<UnconfiguredState>{}
          .configure(zoom_cfg, scheduling::ExecutionConfig{1, 0}, "single")
          .render();
  for (const auto strategy : strategies) {
    auto verified =
        RenderPipeline<UnconfiguredState>{}
            .configure(zoom_cfg, scheduling::ExecutionConfig{4, 17}, strategy)
            .render()
            .verify_against(zoom_ref.image());
    ++checks;
    if (!verified.diff().exact_match ||
        verified.image().fnv1a_hash() != zoom_ref.image().fnv1a_hash()) {
      ++failures;
      std::cerr << "[FAIL] zoom region strategy=" << strategy << "\n";
    }
  }

  if (failures > 0) {
    std::cerr << "Correctness test FAILED (" << failures << "/" << checks
              << " failed).\n";
    return 1;
  }

  std::cout << "All " << checks
            << " correctness checks PASSED (bit-for-bit identical).\n";
  return 0;
}
