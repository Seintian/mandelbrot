#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "mb/core/color_map.hpp"

namespace mb::fractal {

struct MandelbrotConfig {
  std::size_t width{3840};
  std::size_t height{2400};
  std::uint32_t max_iterations{1000};
  double center_x{-0.5};
  double center_y{0.0};
  double scale{3.2};
  core::Palette palette{core::Palette::Cosine};
};

struct PixelSample {
  core::PixelRGB rgb{};
  std::uint32_t iterations{0};
};

/// Branchless Mandelbrot escape-time kernel with:
/// - Branchless cardioid and period-2 bulb fast-rejection
/// - Unrolled branchless active-mask inner iteration blocks
/// - Smooth continuous coloring: mu = n + 1 - log2(log2(r2) / 2)
/// - Branchless interior bitmasking (pure black interior)
/// - 100% deterministic output across threads and scheduling strategies
class MandelbrotKernel {
public:
  explicit MandelbrotKernel(const MandelbrotConfig &config) noexcept
      : config_(config) {
    const double w =
        config_.width > 0 ? static_cast<double>(config_.width) : 1.0;
    const double h =
        config_.height > 0 ? static_cast<double>(config_.height) : 1.0;
    const double scale_x = config_.scale;
    const double scale_y = config_.scale * (h / w);

    x_min_ = config_.center_x - 0.5 * scale_x;
    y_max_ = config_.center_y + 0.5 * scale_y;
    dx_ = scale_x / w;
    dy_ = scale_y / h;
    inv_log2_max_ =
        1.0 / std::log2(1.0 + static_cast<double>(std::max<std::uint32_t>(
                                  config_.max_iterations, 1U)));
  }

  [[nodiscard]] PixelSample evaluate_pixel(std::size_t x,
                                           std::size_t y) const noexcept {
    // Higher bailout radius (16.0 -> r2 = 256.0) yields accurate smooth
    // coloring without extra log corrections.
    constexpr double kBailoutSq = 256.0;

    const double cr = x_min_ + (static_cast<double>(x) + 0.5) * dx_;
    const double ci = y_max_ - (static_cast<double>(y) + 0.5) * dy_;

    // Branchless main cardioid and period-2 bulb membership test:
    //   Cardioid: q * (q + (cr - 0.25)) <= 0.25 * ci^2, where q = (cr - 0.25)^2
    //   + ci^2 Period-2 bulb: (cr + 1)^2 + ci^2 <= 1/16
    const double ci2 = ci * ci;
    const double xm = cr - 0.25;
    const double q = xm * xm + ci2;
    const double xp = cr + 1.0;
    const bool in_cardioid = (q * (q + xm)) <= (0.25 * ci2);
    const bool in_bulb = (xp * xp + ci2) <= 0.0625;
    const bool known_interior = static_cast<bool>(
        static_cast<unsigned>(in_cardioid) | static_cast<unsigned>(in_bulb));

    // Branchless selection (cmov): skip iterations for known interior points.
    const std::uint32_t max_iter = config_.max_iterations;
    const std::uint32_t loop_limit = known_interior ? 0U : max_iter;
    std::uint32_t iter = known_interior ? max_iter : 0U;

    double zr = 0.0;
    double zi = 0.0;
    double zr2 = 0.0;
    double zi2 = 0.0;
    double r2 = 0.0;

    // Branchless single iteration step: once escaped (r2 > kBailoutSq), state
    // freezes cleanly at the exact escape radius via conditional select.
    auto branchless_step = [&]() noexcept {
      const bool active = (r2 <= kBailoutSq);
      const double next_zr = zr2 - zi2 + cr;
      const double next_zi = 2.0 * zr * zi + ci;
      zr = active ? next_zr : zr;
      zi = active ? next_zi : zi;
      zr2 = zr * zr;
      zi2 = zi * zi;
      r2 = zr2 + zi2;
      iter += static_cast<std::uint32_t>(active);
    };

    // Unrolled 8-step branchless inner blocks amortize loop-exit checks
    // while keeping the hot arithmetic path free of unpredictable branches.
    std::uint32_t step = 0;
    while (step + 8U <= loop_limit && r2 <= kBailoutSq) {
      branchless_step();
      branchless_step();
      branchless_step();
      branchless_step();
      branchless_step();
      branchless_step();
      branchless_step();
      branchless_step();
      step += 8U;
    }
    while (step < loop_limit && r2 <= kBailoutSq) {
      branchless_step();
      ++step;
    }

    // Branchless smooth coloring & interior masking:
    // Clamp r2 >= 4.0 so log2(r2)/2 >= 1.0 and log2(...) >= 0.0 (never
    // NaN/Inf).
    const bool escaped = (iter < max_iter);
    const double safe_r2 = std::max(r2, 4.0);
    const double log_zn = 0.5 * std::log2(safe_r2);
    const double nu = std::log2(std::max(log_zn, 1.0));
    const double smooth_mu =
        std::max(0.0, static_cast<double>(iter) + 1.0 - nu);

    // Map smooth potential into palette domain:
    // - Cosine is cyclic; smooth_mu / 48.0 produces rich bands at all zoom
    // levels.
    // - Turbo/Viridis span [0, 1]; log normalization highlights boundary
    // filaments.
    const double t = (config_.palette == core::Palette::Cosine)
                         ? (smooth_mu / 48.0)
                         : (std::log2(1.0 + smooth_mu) * inv_log2_max_);

    const core::PixelRGB raw_color = core::sample_palette(t, config_.palette);
    const core::PixelRGB final_color =
        core::mask_pixel_branchless(raw_color, escaped);

    return PixelSample{final_color, iter};
  }

  [[nodiscard]] const MandelbrotConfig &config() const noexcept {
    return config_;
  }

private:
  MandelbrotConfig config_;
  double x_min_{0.0};
  double y_max_{0.0};
  double dx_{0.0};
  double dy_{0.0};
  double inv_log2_max_{1.0};
};

} // namespace mb::fractal
