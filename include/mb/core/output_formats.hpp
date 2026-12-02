#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "mb/core/image.hpp"

namespace mb::core {

namespace detail {

inline void write_u16_le(std::uint8_t *dst, std::uint16_t v) noexcept {
  dst[0] = static_cast<std::uint8_t>(v & 0xFFU);
  dst[1] = static_cast<std::uint8_t>((v >> 8U) & 0xFFU);
}

inline void write_u32_le(std::uint8_t *dst, std::uint32_t v) noexcept {
  dst[0] = static_cast<std::uint8_t>(v & 0xFFU);
  dst[1] = static_cast<std::uint8_t>((v >> 8U) & 0xFFU);
  dst[2] = static_cast<std::uint8_t>((v >> 16U) & 0xFFU);
  dst[3] = static_cast<std::uint8_t>((v >> 24U) & 0xFFU);
}

inline void ensure_parent_dir(const std::filesystem::path &filepath) {
  if (filepath.has_parent_path()) {
    std::filesystem::create_directories(filepath.parent_path());
  }
}

} // namespace detail

/// Write binary PPM (P6) 24-bit RGB image file
inline void write_ppm(const Image &image,
                      const std::filesystem::path &filepath) {
  detail::ensure_parent_dir(filepath);
  std::ofstream out(filepath, std::ios::binary);
  if (!out) {
    throw std::runtime_error("Failed to open PPM output file: " +
                             filepath.string());
  }
  out << "P6\n" << image.width() << ' ' << image.height() << "\n255\n";
  const auto &pixels = image.data();
  std::vector<std::uint8_t> raw(pixels.size() * 3);
  for (std::size_t i = 0; i < pixels.size(); ++i) {
    raw[3 * i + 0] = pixels[i].r;
    raw[3 * i + 1] = pixels[i].g;
    raw[3 * i + 2] = pixels[i].b;
  }
  out.write(reinterpret_cast<const char *>(raw.data()),
            static_cast<std::streamsize>(raw.size()));
  if (!out) {
    throw std::runtime_error("Failed writing PPM payload to: " +
                             filepath.string());
  }
}

/// Write binary PGM (P5) 8-bit grayscale escape-time map
inline void write_pgm(const Image &image, std::uint32_t max_iterations,
                      const std::filesystem::path &filepath) {
  detail::ensure_parent_dir(filepath);
  std::ofstream out(filepath, std::ios::binary);
  if (!out) {
    throw std::runtime_error("Failed to open PGM output file: " +
                             filepath.string());
  }
  out << "P5\n" << image.width() << ' ' << image.height() << "\n255\n";
  const auto &iters = image.iterations();
  const std::uint64_t denom =
      max_iterations > 0 ? static_cast<std::uint64_t>(max_iterations) : 1ULL;
  std::vector<std::uint8_t> raw(iters.size());
  for (std::size_t i = 0; i < iters.size(); ++i) {
    const std::uint64_t scaled =
        (static_cast<std::uint64_t>(iters[i]) * 255ULL) / denom;
    raw[i] = static_cast<std::uint8_t>(std::min<std::uint64_t>(scaled, 255ULL));
  }
  out.write(reinterpret_cast<const char *>(raw.data()),
            static_cast<std::streamsize>(raw.size()));
  if (!out) {
    throw std::runtime_error("Failed writing PGM payload to: " +
                             filepath.string());
  }
}

/// Write uncompressed 24-bit Windows BMP (BGR bottom-up with 4-byte row
/// padding)
inline void write_bmp(const Image &image,
                      const std::filesystem::path &filepath) {
  if (image.width() > 0x7FFFFFFFUL || image.height() > 0x7FFFFFFFUL) {
    throw std::overflow_error("Image dimensions exceed 24-bit BMP limits");
  }
  detail::ensure_parent_dir(filepath);
  std::ofstream out(filepath, std::ios::binary);
  if (!out) {
    throw std::runtime_error("Failed to open BMP output file: " +
                             filepath.string());
  }

  const std::size_t w = image.width();
  const std::size_t h = image.height();
  const std::size_t raw_row_bytes = w * 3;
  const std::size_t padded_row_bytes = (raw_row_bytes + 3U) & ~std::size_t{3U};
  const std::uint64_t pixel_array_size =
      static_cast<std::uint64_t>(padded_row_bytes) *
      static_cast<std::uint64_t>(h);
  constexpr std::uint32_t kHeaderSize = 54U;
  if (pixel_array_size > 0xFFFFFFFFULL - kHeaderSize) {
    throw std::overflow_error("BMP file size exceeds 32-bit header limit");
  }
  const auto file_size =
      static_cast<std::uint32_t>(kHeaderSize + pixel_array_size);

  std::array<std::uint8_t, kHeaderSize> header{};
  // BITMAPFILEHEADER (14 bytes)
  header[0] = 'B';
  header[1] = 'M';
  detail::write_u32_le(&header[2], file_size);
  detail::write_u32_le(&header[10], kHeaderSize);

  // BITMAPINFOHEADER (40 bytes)
  detail::write_u32_le(&header[14], 40U);
  detail::write_u32_le(&header[18], static_cast<std::uint32_t>(w));
  detail::write_u32_le(&header[22], static_cast<std::uint32_t>(h));
  detail::write_u16_le(&header[26], 1U);  // planes
  detail::write_u16_le(&header[28], 24U); // bits per pixel
  detail::write_u32_le(&header[30], 0U);  // BI_RGB (uncompressed)
  detail::write_u32_le(&header[34],
                       static_cast<std::uint32_t>(pixel_array_size));
  detail::write_u32_le(&header[38], 2835U); // ~72 DPI X
  detail::write_u32_le(&header[42], 2835U); // ~72 DPI Y

  out.write(reinterpret_cast<const char *>(header.data()),
            static_cast<std::streamsize>(header.size()));

  std::vector<std::uint8_t> row_buf(padded_row_bytes, 0);
  for (std::size_t row = 0; row < h; ++row) {
    const std::size_t src_y = h - 1 - row; // BMP is bottom-up
    for (std::size_t x = 0; x < w; ++x) {
      const PixelRGB p = image.get_pixel(x, src_y);
      row_buf[3 * x + 0] = p.b;
      row_buf[3 * x + 1] = p.g;
      row_buf[3 * x + 2] = p.r;
    }
    out.write(reinterpret_cast<const char *>(row_buf.data()),
              static_cast<std::streamsize>(row_buf.size()));
  }
  if (!out) {
    throw std::runtime_error("Failed writing BMP payload to: " +
                             filepath.string());
  }
}

/// Render image to an output stream using 24-bit ANSI truecolor half-blocks
/// (`▀`, U+2580), packing 2 vertical pixels per terminal character cell.
inline void render_ansi_halfblock(const Image &image, std::ostream &out,
                                  std::size_t max_cols = 120,
                                  std::size_t max_rows = 40) {
  if (image.width() == 0 || image.height() == 0 || max_cols == 0 ||
      max_rows == 0) {
    return;
  }

  const std::size_t max_pixel_h = max_rows * 2;
  const double scale_x =
      static_cast<double>(max_cols) / static_cast<double>(image.width());
  const double scale_y =
      static_cast<double>(max_pixel_h) / static_cast<double>(image.height());
  const double scale = std::min({1.0, scale_x, scale_y});

  const std::size_t out_w = std::max<std::size_t>(
      1, static_cast<std::size_t>(static_cast<double>(image.width()) * scale));
  const std::size_t out_h = std::max<std::size_t>(
      2, static_cast<std::size_t>(static_cast<double>(image.height()) * scale));

  for (std::size_t py = 0; py < out_h; py += 2) {
    const std::size_t src_y_top =
        std::min(image.height() - 1, (py * image.height()) / out_h);
    const std::size_t src_y_bot =
        std::min(image.height() - 1,
                 (std::min(py + 1, out_h - 1) * image.height()) / out_h);

    for (std::size_t px = 0; px < out_w; ++px) {
      const std::size_t src_x =
          std::min(image.width() - 1, (px * image.width()) / out_w);
      const PixelRGB top = image.get_pixel(src_x, src_y_top);
      const PixelRGB bot = image.get_pixel(src_x, src_y_bot);
      out << "\x1b[38;2;" << static_cast<unsigned>(top.r) << ';'
          << static_cast<unsigned>(top.g) << ';' << static_cast<unsigned>(top.b)
          << "m\x1b[48;2;" << static_cast<unsigned>(bot.r) << ';'
          << static_cast<unsigned>(bot.g) << ';' << static_cast<unsigned>(bot.b)
          << "m\xE2\x96\x80";
    }
    out << "\x1b[0m\n";
  }
}

/// Render image to an output stream as pure ASCII art (no ANSI escape codes).
/// Adjusts for ~2:1 terminal character aspect ratio.
inline void render_ascii(const Image &image, std::ostream &out,
                         std::uint32_t max_iterations = 0,
                         std::size_t max_cols = 100,
                         std::size_t max_rows = 40) {
  if (image.width() == 0 || image.height() == 0 || max_cols == 0 ||
      max_rows == 0) {
    return;
  }

  constexpr std::string_view kRamp = " .:-=+*#%@";
  constexpr double kCharAspect = 0.5; // Terminal cells are ~2x taller than wide

  const double scale_x =
      static_cast<double>(max_cols) / static_cast<double>(image.width());
  const double scale_y = static_cast<double>(max_rows) /
                         (static_cast<double>(image.height()) * kCharAspect);
  const double scale = std::min(scale_x, scale_y);

  const std::size_t out_w = std::max<std::size_t>(
      1, static_cast<std::size_t>(static_cast<double>(image.width()) * scale));
  const std::size_t out_h = std::max<std::size_t>(
      1, static_cast<std::size_t>(static_cast<double>(image.height()) *
                                  kCharAspect * scale));

  for (std::size_t ry = 0; ry < out_h; ++ry) {
    const std::size_t src_y =
        std::min(image.height() - 1, (ry * image.height()) / out_h);
    for (std::size_t rx = 0; rx < out_w; ++rx) {
      const std::size_t src_x =
          std::min(image.width() - 1, (rx * image.width()) / out_w);
      double norm = 0.0;
      if (max_iterations > 0) {
        const std::uint32_t it = image.get_iter(src_x, src_y);
        norm = (it >= max_iterations) ? 0.0
                                      : static_cast<double>(it) /
                                            static_cast<double>(max_iterations);
      } else {
        const PixelRGB p = image.get_pixel(src_x, src_y);
        norm = (0.2126 * static_cast<double>(p.r) +
                0.7152 * static_cast<double>(p.g) +
                0.0722 * static_cast<double>(p.b)) /
               255.0;
      }
      const auto idx = static_cast<std::size_t>(
          clamp01(norm) * static_cast<double>(kRamp.size() - 1) + 0.5);
      out << kRamp[idx];
    }
    out << '\n';
  }
}

/// Static facade grouping all image/terminal output writers.
struct OutputWriters {
  static void write_ppm(const Image &image,
                        const std::filesystem::path &filepath) {
    mb::core::write_ppm(image, filepath);
  }

  static void write_pgm(const Image &image, std::uint32_t max_iterations,
                        const std::filesystem::path &filepath) {
    mb::core::write_pgm(image, max_iterations, filepath);
  }

  static void write_bmp(const Image &image,
                        const std::filesystem::path &filepath) {
    mb::core::write_bmp(image, filepath);
  }

  static void render_ansi_halfblock(const Image &image, std::ostream &out,
                                    std::size_t max_cols = 120,
                                    std::size_t max_rows = 40) {
    mb::core::render_ansi_halfblock(image, out, max_cols, max_rows);
  }

  static void render_ascii(const Image &image, std::ostream &out,
                           std::uint32_t max_iterations = 0,
                           std::size_t max_cols = 100,
                           std::size_t max_rows = 40) {
    mb::core::render_ascii(image, out, max_iterations, max_cols, max_rows);
  }
};

} // namespace mb::core
