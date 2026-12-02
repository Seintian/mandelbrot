#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "mb/core/output_formats.hpp"
#include "mb/pipeline.hpp"

namespace {

struct CliOptions {
  std::string mode{"render"};
  std::string strategy{"dynamic_tiles"};
  std::size_t width{3840};
  std::size_t height{2400};
  std::uint32_t max_iter{1000};
  double center_x{-0.5};
  double center_y{0.0};
  double scale{3.2};
  std::size_t threads{0};
  std::size_t tile_size{32};
  std::vector<std::size_t> thread_list{2, 4};
  std::vector<std::size_t> tile_list{16, 32, 64, 128};
  std::size_t repeats{3};
  bool out_stdout{false};
  bool out_ascii{false};
  std::string ppm_path;
  std::string pgm_path;
  std::string bmp_path;
  std::string csv_path;
  std::string thread_csv_path;
  bool print_threads{false};
};

std::vector<std::size_t> parse_csv_sizes(const std::string &arg) {
  std::vector<std::size_t> out;
  std::stringstream ss(arg);
  std::string item;
  while (std::getline(ss, item, ',')) {
    if (!item.empty()) {
      out.push_back(static_cast<std::size_t>(std::stoull(item)));
    }
  }
  return out;
}

void print_usage(const char *argv0) {
  std::cout
      << "Usage: " << argv0 << " [options]\n"
      << "Options:\n"
      << "  --mode <render|verify|benchmark>   Execution mode (default: "
         "render)\n"
      << "  --strategy <name>                  single | static_cyclic_pixels | "
         "static_cyclic_tiles | dynamic_tiles\n"
      << "  --width <N>                        Image width (default: 3840)\n"
      << "  --height <N>                       Image height (default: 2400)\n"
      << "  --max-iter <N>                     Max Mandelbrot iterations "
         "(default: 1000)\n"
      << "  --center-x <F>                     Complex plane center X "
         "(default: -0.5)\n"
      << "  --center-y <F>                     Complex plane center Y "
         "(default: 0.0)\n"
      << "  --scale <F>                        Complex plane horizontal span "
         "(default: 3.2)\n"
      << "  --threads <N>                      Worker thread count (default: "
         "auto)\n"
      << "  --tile-size <N>                    Square tile size (default: 32)\n"
      << "  --thread-list <a,b,...>            Thread counts for benchmark "
         "mode\n"
      << "  --tile-list <a,b,...>              Tile sizes for benchmark mode\n"
      << "  --repeats <N>                      Benchmark repeats for median "
         "(default: 3)\n"
      << "  --stdout                           Render ANSI 24-bit truecolor "
         "preview to stdout\n"
      << "  --ascii                            Render plain ASCII preview to "
         "stdout\n"
      << "  --ppm <path>                       Write binary PPM P6 image\n"
      << "  --pgm <path>                       Write binary PGM P5 escape-time "
         "map\n"
      << "  --bmp <path>                       Write 24-bit uncompressed BMP "
         "image\n"
      << "  --csv <path>                       Write benchmark summary CSV\n"
      << "  --thread-csv <path>                Write per-thread timings CSV\n"
      << "  --print-threads                    Print per-thread timing "
         "breakdown\n"
      << "  -h, --help                         Show this help\n";
}

CliOptions parse_args(int argc, char **argv) {
  CliOptions opts;
  const auto topo = mb::scheduling::ExecutionTopology::detect_host();
  opts.threads = topo.effective_threads();

  auto require_val = [&](int &i, const char *flag) -> std::string {
    if (i + 1 >= argc) {
      throw std::invalid_argument(std::string("Missing value for ") + flag);
    }
    return std::string(argv[++i]);
  };

  for (int i = 1; i < argc; ++i) {
    const std::string_view arg(argv[i]);
    if (arg == "-h" || arg == "--help") {
      print_usage(argv[0]);
      std::exit(0);
    } else if (arg == "--mode") {
      opts.mode = require_val(i, "--mode");
    } else if (arg == "--strategy") {
      opts.strategy = require_val(i, "--strategy");
    } else if (arg == "--width") {
      opts.width =
          static_cast<std::size_t>(std::stoull(require_val(i, "--width")));
    } else if (arg == "--height") {
      opts.height =
          static_cast<std::size_t>(std::stoull(require_val(i, "--height")));
    } else if (arg == "--max-iter") {
      opts.max_iter =
          static_cast<std::uint32_t>(std::stoul(require_val(i, "--max-iter")));
    } else if (arg == "--center-x") {
      opts.center_x = std::stod(require_val(i, "--center-x"));
    } else if (arg == "--center-y") {
      opts.center_y = std::stod(require_val(i, "--center-y"));
    } else if (arg == "--scale") {
      opts.scale = std::stod(require_val(i, "--scale"));
    } else if (arg == "--threads") {
      opts.threads =
          static_cast<std::size_t>(std::stoull(require_val(i, "--threads")));
    } else if (arg == "--tile-size") {
      opts.tile_size =
          static_cast<std::size_t>(std::stoull(require_val(i, "--tile-size")));
    } else if (arg == "--thread-list") {
      opts.thread_list = parse_csv_sizes(require_val(i, "--thread-list"));
    } else if (arg == "--tile-list") {
      opts.tile_list = parse_csv_sizes(require_val(i, "--tile-list"));
    } else if (arg == "--repeats") {
      opts.repeats =
          static_cast<std::size_t>(std::stoull(require_val(i, "--repeats")));
    } else if (arg == "--stdout") {
      opts.out_stdout = true;
    } else if (arg == "--ascii") {
      opts.out_ascii = true;
    } else if (arg == "--ppm") {
      opts.ppm_path = require_val(i, "--ppm");
    } else if (arg == "--pgm") {
      opts.pgm_path = require_val(i, "--pgm");
    } else if (arg == "--bmp") {
      opts.bmp_path = require_val(i, "--bmp");
    } else if (arg == "--csv") {
      opts.csv_path = require_val(i, "--csv");
    } else if (arg == "--thread-csv") {
      opts.thread_csv_path = require_val(i, "--thread-csv");
    } else if (arg == "--print-threads") {
      opts.print_threads = true;
    } else {
      throw std::invalid_argument("Unknown argument: " + std::string(arg));
    }
  }
  if (opts.repeats == 0) {
    opts.repeats = 1;
  }
  return opts;
}

std::string hex_hash(std::uint64_t h) {
  std::ostringstream oss;
  oss << "0x" << std::hex << std::setw(16) << std::setfill('0') << h;
  return oss.str();
}

void print_topology(const mb::scheduling::ExecutionTopology &topo) {
  std::cout << "Host topology: hw_threads=" << topo.hardware_threads
            << " effective_threads=" << topo.effective_threads();
  if (topo.under_slurm) {
    std::cout << " [SLURM rank=" << topo.slurm_proc_id << "/"
              << topo.slurm_ntasks
              << " cpus_per_task=" << topo.slurm_cpus_per_task << "]";
  }
  std::cout << "\n";
}

void print_per_thread_stats(const mb::core::RenderMetrics &m) {
  std::cout << "  Per-thread breakdown (" << m.strategy_name
            << ", T=" << m.num_threads << ", tile=" << m.tile_size << "):\n";
  for (const auto &t : m.thread_stats) {
    std::cout << "    tid=" << std::setw(2) << t.thread_id
              << "  time_ms=" << std::fixed << std::setprecision(2)
              << std::setw(9) << t.elapsed_ms << "  pixels=" << std::setw(10)
              << t.pixels_rendered << "  tasks=" << std::setw(8)
              << t.tasks_claimed << "\n";
  }
}

void write_requested_outputs(const mb::core::Image &img, std::uint32_t max_iter,
                             const CliOptions &opts) {
  if (opts.out_stdout) {
    mb::core::OutputWriters::render_ansi_halfblock(img, std::cout);
  }
  if (opts.out_ascii) {
    mb::core::OutputWriters::render_ascii(img, std::cout, max_iter);
  }
  if (!opts.ppm_path.empty()) {
    mb::core::OutputWriters::write_ppm(img, opts.ppm_path);
    std::cout << "Wrote PPM: " << opts.ppm_path << "\n";
  }
  if (!opts.pgm_path.empty()) {
    mb::core::OutputWriters::write_pgm(img, max_iter, opts.pgm_path);
    std::cout << "Wrote PGM: " << opts.pgm_path << "\n";
  }
  if (!opts.bmp_path.empty()) {
    mb::core::OutputWriters::write_bmp(img, opts.bmp_path);
    std::cout << "Wrote BMP: " << opts.bmp_path << "\n";
  }
}

struct BenchEntry {
  mb::core::RenderMetrics metrics;
  std::uint64_t hash{0};
  bool exact_match{true};
  double speedup{1.0};
  double efficiency{1.0};
};

struct MedianRun {
  mb::core::Image image;
  mb::core::RenderMetrics metrics;
};

MedianRun run_median(const mb::fractal::MandelbrotConfig &cfg,
                     const mb::scheduling::ExecutionConfig &exec_cfg,
                     std::string_view strategy, std::size_t repeats) {
  struct Trial {
    mb::core::Image image;
    mb::core::RenderMetrics metrics;
  };
  std::vector<Trial> trials;
  trials.reserve(repeats);

  for (std::size_t r = 0; r < repeats; ++r) {
    auto done = mb::RenderPipeline<mb::UnconfiguredState>{}
                    .configure(cfg, exec_cfg, strategy)
                    .render();
    trials.push_back(Trial{done.image(), done.metrics()});
  }

  std::vector<std::size_t> order(trials.size());
  for (std::size_t i = 0; i < trials.size(); ++i) {
    order[i] = i;
  }
  std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
    return trials[a].metrics.wall_time_ms < trials[b].metrics.wall_time_ms;
  });

  const std::size_t mid = order[order.size() / 2];
  return MedianRun{std::move(trials[mid].image),
                   std::move(trials[mid].metrics)};
}

} // namespace

int main(int argc, char **argv) {
  try {
    const CliOptions opts = parse_args(argc, argv);
    const auto topo = mb::scheduling::ExecutionTopology::detect_host();

    mb::fractal::MandelbrotConfig cfg;
    cfg.width = opts.width;
    cfg.height = opts.height;
    cfg.max_iterations = opts.max_iter;
    cfg.center_x = opts.center_x;
    cfg.center_y = opts.center_y;
    cfg.scale = opts.scale;

    if (opts.mode == "render") {
      print_topology(topo);
      const mb::scheduling::ExecutionConfig exec_cfg{opts.threads,
                                                     opts.tile_size};
      auto done = mb::RenderPipeline<mb::UnconfiguredState>{}
                      .configure(cfg, exec_cfg, opts.strategy)
                      .render();
      const auto &m = done.metrics();
      const std::uint64_t h = done.image().fnv1a_hash();

      std::cout << "Rendered " << cfg.width << "x" << cfg.height
                << " max_iter=" << cfg.max_iterations
                << " strategy=" << m.strategy_name
                << " threads=" << m.num_threads << " tile=" << m.tile_size
                << " elapsed_ms=" << std::fixed << std::setprecision(2)
                << m.wall_time_ms << " imbalance=" << std::setprecision(3)
                << m.load_imbalance_ratio() << " hash=" << hex_hash(h) << "\n";
      if (opts.print_threads) {
        print_per_thread_stats(m);
      }
      write_requested_outputs(done.image(), cfg.max_iterations, opts);
      return 0;
    }

    if (opts.mode == "verify") {
      print_topology(topo);
      std::cout << "Verifying " << cfg.width << "x" << cfg.height
                << " max_iter=" << cfg.max_iterations
                << " threads=" << opts.threads << " tile=" << opts.tile_size
                << "\n";

      auto ref_pipe =
          mb::RenderPipeline<mb::UnconfiguredState>{}
              .configure(cfg, mb::scheduling::ExecutionConfig{1, 0}, "single")
              .render();
      const auto &ref_img = ref_pipe.image();
      const double base_ms = ref_pipe.metrics().wall_time_ms;
      const std::uint64_t ref_hash = ref_img.fnv1a_hash();

      std::cout << "  single               elapsed_ms=" << std::fixed
                << std::setprecision(2) << std::setw(9) << base_ms
                << "  hash=" << hex_hash(ref_hash) << "  [BASELINE]\n";

      bool all_ok = true;
      for (const std::string_view strat :
           {"static_cyclic_pixels", "static_cyclic_tiles", "dynamic_tiles"}) {
        const std::size_t tile =
            (strat == "static_cyclic_pixels") ? 0 : opts.tile_size;
        auto verified =
            mb::RenderPipeline<mb::UnconfiguredState>{}
                .configure(cfg,
                           mb::scheduling::ExecutionConfig{opts.threads, tile},
                           strat)
                .render()
                .verify_against(ref_img);
        const auto &m = verified.metrics();
        const auto &d = verified.diff();
        const std::uint64_t h = verified.image().fnv1a_hash();
        const bool ok = d.exact_match && (h == ref_hash);
        all_ok = all_ok && ok;

        std::cout << "  " << std::left << std::setw(21) << strat << std::right
                  << "elapsed_ms=" << std::fixed << std::setprecision(2)
                  << std::setw(9) << m.wall_time_ms
                  << "  speedup=" << std::setw(5) << m.speedup(base_ms)
                  << "x  imbalance=" << std::setprecision(3)
                  << m.load_imbalance_ratio() << "  hash=" << hex_hash(h)
                  << "  [" << (ok ? "PASS" : "FAIL") << "]\n";
        if (opts.print_threads) {
          print_per_thread_stats(m);
        }
      }

      write_requested_outputs(ref_img, cfg.max_iterations, opts);
      return all_ok ? 0 : 1;
    }

    if (opts.mode == "benchmark") {
      print_topology(topo);
      std::cout << "Benchmarking Mandelbrot " << cfg.width << "x" << cfg.height
                << " max_iter=" << cfg.max_iterations
                << " repeats=" << opts.repeats << " (median)\n";

      auto base_run = run_median(cfg, mb::scheduling::ExecutionConfig{1, 0},
                                 "single", opts.repeats);
      const mb::core::Image &ref_img = base_run.image;
      const double base_ms = base_run.metrics.wall_time_ms;
      const std::uint64_t ref_hash = ref_img.fnv1a_hash();

      std::vector<BenchEntry> entries;
      entries.push_back(BenchEntry{base_run.metrics, ref_hash, true, 1.0, 1.0});

      bool all_ok = true;

      for (const std::size_t n_threads : opts.thread_list) {
        // 1. static_cyclic_pixels
        {
          auto run =
              run_median(cfg, mb::scheduling::ExecutionConfig{n_threads, 0},
                         "static_cyclic_pixels", opts.repeats);
          const auto diff = run.image.compare(ref_img);
          const std::uint64_t h = run.image.fnv1a_hash();
          const bool ok = diff.exact_match && (h == ref_hash);
          all_ok = all_ok && ok;
          const double sp = run.metrics.speedup(base_ms);
          const double eff = run.metrics.efficiency(base_ms);
          entries.push_back(BenchEntry{std::move(run.metrics), h, ok, sp, eff});
        }

        // 2. static_cyclic_tiles & 3. dynamic_tiles
        for (const std::size_t tile : opts.tile_list) {
          for (const std::string_view strat :
               {"static_cyclic_tiles", "dynamic_tiles"}) {
            auto run = run_median(
                cfg, mb::scheduling::ExecutionConfig{n_threads, tile}, strat,
                opts.repeats);
            const auto diff = run.image.compare(ref_img);
            const std::uint64_t h = run.image.fnv1a_hash();
            const bool ok = diff.exact_match && (h == ref_hash);
            all_ok = all_ok && ok;
            const double sp = run.metrics.speedup(base_ms);
            const double eff = run.metrics.efficiency(base_ms);
            entries.push_back(
                BenchEntry{std::move(run.metrics), h, ok, sp, eff});
          }
        }
      }

      // Print summary table
      std::cout << "\n"
                << std::left << std::setw(22) << "Strategy" << std::right
                << std::setw(8) << "Threads" << std::setw(6) << "Tile"
                << std::setw(12) << "Median(ms)" << std::setw(9) << "Speedup"
                << std::setw(9) << "Eff(%)" << std::setw(11) << "MinT(ms)"
                << std::setw(11) << "MaxT(ms)" << std::setw(11) << "AvgT(ms)"
                << std::setw(10) << "Imbal" << std::setw(20) << "Hash"
                << std::setw(7) << "Match"
                << "\n"
                << std::string(136, '-') << "\n";

      for (const auto &e : entries) {
        const auto &m = e.metrics;
        std::cout << std::left << std::setw(22) << m.strategy_name << std::right
                  << std::setw(8) << m.num_threads << std::setw(6)
                  << m.tile_size << std::fixed << std::setprecision(2)
                  << std::setw(12) << m.wall_time_ms << std::setw(8)
                  << e.speedup << "x" << std::setw(9) << (e.efficiency * 100.0)
                  << std::setw(11) << m.min_thread_ms() << std::setw(11)
                  << m.max_thread_ms() << std::setw(11) << m.avg_thread_ms()
                  << std::setprecision(3) << std::setw(10)
                  << m.load_imbalance_ratio() << std::setw(20)
                  << hex_hash(e.hash) << std::setw(7)
                  << (e.exact_match ? "OK" : "FAIL") << "\n";
        if (opts.print_threads) {
          print_per_thread_stats(m);
        }
      }

      // Write summary CSV
      if (!opts.csv_path.empty()) {
        std::ofstream csv(opts.csv_path);
        if (!csv) {
          throw std::runtime_error("Failed to open CSV file: " + opts.csv_path);
        }
        csv << "strategy,threads,tile_size,median_ms,speedup,efficiency,min_"
               "thread_ms,"
               "max_thread_ms,avg_thread_ms,load_imbalance_ratio,fnv1a_hash,"
               "exact_match\n";
        for (const auto &e : entries) {
          const auto &m = e.metrics;
          csv << m.strategy_name << "," << m.num_threads << "," << m.tile_size
              << "," << std::fixed << std::setprecision(4) << m.wall_time_ms
              << "," << e.speedup << "," << e.efficiency << ","
              << m.min_thread_ms() << "," << m.max_thread_ms() << ","
              << m.avg_thread_ms() << "," << m.load_imbalance_ratio() << ","
              << hex_hash(e.hash) << "," << (e.exact_match ? 1 : 0) << "\n";
        }
        std::cout << "Wrote summary CSV: " << opts.csv_path << "\n";
      }

      // Write per-thread CSV
      if (!opts.thread_csv_path.empty()) {
        std::ofstream tcsv(opts.thread_csv_path);
        if (!tcsv) {
          throw std::runtime_error("Failed to open thread CSV file: " +
                                   opts.thread_csv_path);
        }
        tcsv << "strategy,threads,tile_size,thread_id,elapsed_ms,pixels_"
                "rendered,"
                "tasks_claimed\n";
        for (const auto &e : entries) {
          const auto &m = e.metrics;
          for (const auto &t : m.thread_stats) {
            tcsv << m.strategy_name << "," << m.num_threads << ","
                 << m.tile_size << "," << t.thread_id << "," << std::fixed
                 << std::setprecision(4) << t.elapsed_ms << ","
                 << t.pixels_rendered << "," << t.tasks_claimed << "\n";
          }
        }
        std::cout << "Wrote thread CSV: " << opts.thread_csv_path << "\n";
      }

      write_requested_outputs(ref_img, cfg.max_iterations, opts);
      return all_ok ? 0 : 1;
    }

    throw std::invalid_argument("Unknown mode: " + opts.mode);
  } catch (const std::exception &ex) {
    std::cerr << "Error: " << ex.what() << "\n";
    return 1;
  }
}
