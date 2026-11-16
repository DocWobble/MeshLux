#include "original_image.hpp"
#include "solid_raster.hpp"
#include <array>
#include <cmath>
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
namespace {
std::vector<SolidPoint> visits;
std::vector<unsigned> ray_counts;
std::vector<unsigned> ray_modes;
SolidPoint query(const SolidPoint &p) {
  visits.push_back(p);
  return {p[0] * .25f + .13f, p[1] * .5f - 1.37f, p[2] * .75f + .03125f};
}
bool contained(const SolidPoint &p, unsigned rays, unsigned mode) {
  ray_modes.push_back(mode);
  ray_counts.push_back(rays);
  return p[0] * p[0] + p[1] * p[1] + p[2] * p[2] < 15.f;
}
void __attribute__((ms_abi)) nearest_original(void *, const float *p, float *q,
                                              void *aux) {
  auto result = query({p[0], p[1], p[2]});
  std::memcpy(q, result.data(), 12);
  std::memset(aux, 0, 8);
}
bool __attribute__((ms_abi)) inside_original(void *, const float *p,
                                             unsigned rays, unsigned mode) {
  return contained({p[0], p[1], p[2]}, rays, mode);
}
double __attribute__((ms_abi)) square_root(double x) { return std::sqrt(x); }
struct OriginalGrid {
  void *vtable = nullptr;
  SolidPoint origin;
  float cell;
  std::array<unsigned, 3> dimensions;
  unsigned padding = 0;
  float *values;
};
static_assert(offsetof(OriginalGrid, cell) == 0x14 &&
              offsetof(OriginalGrid, values) == 0x28);
struct Options {
  unsigned enabled = 1;
  float inside, outside;
  int radius;
  bool robust;
};
static_assert(offsetof(Options, inside) == 4 &&
              offsetof(Options, robust) == 0x10);
} // namespace
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("sqrt", &square_root);
    using Fn = void(__attribute__((ms_abi)) *)(const int *, void *,
                                               OriginalGrid *, const Options *);
    auto original = image.function<Fn>(0x743de0);
    std::array<void *, 23> table{};
    table[4] = reinterpret_cast<void *>(&nearest_original);
    table[22] = reinterpret_cast<void *>(&inside_original);
    auto *vtable = table.data();
    alignas(8) std::array<std::byte, 0xf8> scene{};
    std::memcpy(scene.data() + 0xf0, &vtable, sizeof vtable);
    std::mt19937 random(0x743de0);
    for (unsigned trial = 0; trial < 500; ++trial) {
      auto layout = solid_grid_layout({-2.3f, -1.7f, -.4f, 2.8f, 3.2f, 1.6f},
                                      8 + random() % 15, 1);
      size_t count = size_t(layout.dimensions[0]) * layout.dimensions[1] *
                     layout.dimensions[2];
      SolidBandOptions options;
      options.inside_fill = trial % 2 ? 2.f : -2.f;
      options.outside_fill = -options.inside_fill;
      options.radius = trial % 4;
      options.robust_inside = trial % 3 == 0;
      std::vector<float> a(count), b;
      for (auto &v : a) {
        switch (random() % 4) {
        case 0:
          v = options.inside_fill;
          break;
        case 1:
          v = options.outside_fill;
          break;
        case 2:
          v = 0;
          break;
        default:
          v = .123f;
        }
      }
      b = a;
      std::array<int, 3> center;
      for (unsigned i = 0; i < 3; ++i)
        center[i] = random() % layout.dimensions[i];
      OriginalGrid grid;
      grid.origin = layout.origin;
      grid.cell = layout.cell_size;
      grid.values = a.data();
      for (unsigned i = 0; i < 3; ++i)
        grid.dimensions[i] = layout.dimensions[i];
      Options raw{1, options.inside_fill, options.outside_fill, options.radius,
                  options.robust_inside};
      visits.clear();
      ray_counts.clear();
      ray_modes.clear();
      original(center.data(), scene.data(), &grid, &raw);
      auto reference_visits = visits;
      auto reference_counts = ray_counts;
      auto reference_modes = ray_modes;
      visits.clear();
      ray_counts.clear();
      ray_modes.clear();
      solid_sample_band_cell(layout, b, center, options, query, contained);
      if (a.size() != b.size() ||
          std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) ||
          visits != reference_visits || ray_counts != reference_counts ||
          ray_modes != reference_modes)
        throw std::runtime_error(
            "Original/native narrow-band sampling differs");
    }
    std::cout << "500 original/native band updates matched field bits, sample "
                 "order and ray counts\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
