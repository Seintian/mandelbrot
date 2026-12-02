#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

namespace mb::core {

struct PixelRGB {
  std::uint8_t r{0};
  std::uint8_t g{0};
  std::uint8_t b{0};

  constexpr bool operator==(const PixelRGB &) const noexcept = default;
};

enum class Palette : std::uint8_t {
  Cosine = 0,
  Turbo = 1,
  Viridis = 2,
};

[[nodiscard]] inline std::string_view palette_name(Palette palette) noexcept {
  switch (palette) {
  case Palette::Cosine:
    return "cosine";
  case Palette::Turbo:
    return "turbo";
  case Palette::Viridis:
    return "viridis";
  }
  return "cosine";
}

[[nodiscard]] inline Palette parse_palette(std::string_view name) {
  if (name == "cosine") {
    return Palette::Cosine;
  }
  if (name == "turbo") {
    return Palette::Turbo;
  }
  if (name == "viridis") {
    return Palette::Viridis;
  }
  throw std::invalid_argument("Unknown palette: " + std::string(name) +
                              " (expected: cosine, turbo, viridis)");
}

/// Branchless clamp to [0.0, 1.0] (compiles to minsd/maxsd)
[[nodiscard]] inline constexpr double clamp01(double v) noexcept {
  return std::min(1.0, std::max(0.0, v));
}

/// Branchless conversion from normalized [0.0, 1.0] double to uint8_t [0, 255]
[[nodiscard]] inline constexpr std::uint8_t
to_u8_branchless(double v) noexcept {
  return static_cast<std::uint8_t>(clamp01(v) * 255.0 + 0.5);
}

/// Branchless bitmasking: returns `rgb` when `keep` is true, else `{0, 0, 0}`
[[nodiscard]] inline constexpr PixelRGB
mask_pixel_branchless(PixelRGB rgb, bool keep) noexcept {
  const auto mask = static_cast<std::uint8_t>(-static_cast<int>(keep));
  return PixelRGB{
      static_cast<std::uint8_t>(rgb.r & mask),
      static_cast<std::uint8_t>(rgb.g & mask),
      static_cast<std::uint8_t>(rgb.b & mask),
  };
}

/// Smooth cyclic cosine palette (Inigo Quilez formulation)
[[nodiscard]] inline PixelRGB cosine_palette(double t) noexcept {
  constexpr double kTwoPi = 6.28318530717958647692;
  const double r = 0.5 + 0.5 * std::cos(kTwoPi * (t + 0.00));
  const double g = 0.5 + 0.5 * std::cos(kTwoPi * (t + 0.15));
  const double b = 0.5 + 0.5 * std::cos(kTwoPi * (t + 0.35));
  return PixelRGB{
      to_u8_branchless(r),
      to_u8_branchless(g),
      to_u8_branchless(b),
  };
}

/// Branchless 5th-degree polynomial Turbo colormap (Anton Mikhailov)
[[nodiscard]] inline PixelRGB turbo_palette(double t) noexcept {
  const double x = clamp01(t);
  const double x2 = x * x;
  const double x3 = x2 * x;
  const double x4 = x2 * x2;
  const double x5 = x4 * x;

  const double r = 0.13572138 + 4.61539260 * x - 42.66032258 * x2 +
                   132.13108234 * x3 - 152.94239396 * x4 + 59.28637943 * x5;
  const double g = 0.09140261 + 2.19418839 * x + 4.84296658 * x2 -
                   14.18503333 * x3 + 4.27729857 * x4 + 2.82956604 * x5;
  const double b = 0.10667330 + 12.64194608 * x - 60.58204836 * x2 +
                   110.36276771 * x3 - 89.90310912 * x4 + 27.34824973 * x5;

  return PixelRGB{
      to_u8_branchless(r),
      to_u8_branchless(g),
      to_u8_branchless(b),
  };
}

/// Branchless 5th-degree polynomial Viridis colormap approximation
[[nodiscard]] inline PixelRGB viridis_palette(double t) noexcept {
  const double x = clamp01(t);
  const double x2 = x * x;
  const double x3 = x2 * x;
  const double x4 = x2 * x2;
  const double x5 = x4 * x;

  const double r = 0.27772733 + 0.10509304 * x - 0.33086183 * x2 +
                   4.63423049 * x3 - 6.22826994 * x4 + 2.53632404 * x5;
  const double g = 0.00540734 + 1.40461353 * x + 0.21484756 * x2 -
                   5.79910097 * x3 + 14.17993336 * x4 - 9.10633223 * x5;
  const double b = 0.33409981 + 1.38459016 * x + 0.09509516 * x2 -
                   19.33244096 * x3 + 56.69055260 * x4 - 38.04623320 * x5;

  return PixelRGB{
      to_u8_branchless(r),
      to_u8_branchless(g),
      to_u8_branchless(b),
  };
}

[[nodiscard]] inline PixelRGB
sample_palette(double t, Palette palette = Palette::Cosine) noexcept {
  switch (palette) {
  case Palette::Cosine:
    return cosine_palette(t);
  case Palette::Turbo:
    return turbo_palette(t);
  case Palette::Viridis:
    return viridis_palette(t);
  }
  return cosine_palette(t);
}

} // namespace mb::core
