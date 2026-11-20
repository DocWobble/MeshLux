#include "original_image.hpp"
#include "solid_raster.hpp"
#include <cmath>
#include <cstring>
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
double __attribute__((ms_abi)) root(double x) { return std::sqrt(x); }
float __attribute__((ms_abi)) floor_original(float x) { return std::floor(x); }
struct OriginalGrid {
  void *vtable = nullptr;
  SolidPoint origin;
  float cell;
  std::array<unsigned, 3> dimensions;
  unsigned padding = 0;
  float *values;
};
namespace {
std::vector<SolidPoint> visited;
unsigned mode;
SolidPoint nearest(const SolidPoint &p) {
  visited.push_back(p);
  if (mode == 0)
    return p;
  if (mode == 1)
    return {p[0] + 1e-8f, p[1], p[2]};
  return {p[0] * .5f + .03125f, p[1] * .75f - .125f, p[2] * .25f + .0625f};
}
void __attribute__((ms_abi)) original_nearest(void *, const float *p, float *q,
                                              void *) {
  auto point = nearest({p[0], p[1], p[2]});
  std::memcpy(q, point.data(), 12);
}
} // namespace
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("sqrt", &root);
    image.bind_import("floorf", &floor_original);
    using Fn = void(__attribute__((ms_abi)) *)(OriginalGrid *, const float *,
                                               float, int);
    auto original = image.function<Fn>(0x6baa30);
    std::mt19937 random(0x6baa30);
    std::uniform_real_distribution<float> unit(-1, 1);
    for (unsigned trial = 0; trial < 1000; ++trial) {
      SolidGridLayout grid;
      grid.cell_size = .1f + std::abs(unit(random)) * 2.f;
      grid.origin = {unit(random) * 5.f, unit(random) * 5.f,
                     unit(random) * 5.f};
      std::size_t count = 1;
      for (auto &n : grid.dimensions) {
        n = 2 + random() % 13;
        count *= n;
      }
      SolidPoint center;
      for (unsigned a = 0; a < 3; ++a)
        center[a] = grid.origin[a] + (unit(random) + .5f) * grid.cell_size *
                                         float(grid.dimensions[a]);
      float radius = std::abs(unit(random)) * grid.cell_size * 4.f;
      int padding = random() % 4;
      std::vector<float> values(count);
      for (auto &v : values)
        v = unit(random) * 3.f;
      auto expected = values;
      OriginalGrid raw;
      raw.origin = grid.origin;
      raw.cell = grid.cell_size;
      raw.values = expected.data();
      for (unsigned a = 0; a < 3; ++a)
        raw.dimensions[a] = grid.dimensions[a];
      original(&raw, center.data(), radius, padding);
      solid_stamp_thickness_sphere(grid, values, center, radius, padding);
      if (std::memcmp(values.data(), expected.data(), count * sizeof(float)))
        throw std::runtime_error("Thickness sphere field differs trial " +
                                 std::to_string(trial));
    }
    using Measure = void(__attribute__((ms_abi)) *)(float *, float *, float,
                                                    void *, void *, unsigned);
    auto measure = image.function<Measure>(0x6ba610);
    std::array<void *, 5> table{};
    table[4] = reinterpret_cast<void *>(&original_nearest);
    auto *vtable = table.data();
    unsigned calls = 0;
    for (unsigned trial = 0; trial < 1000; ++trial) {
      mode = trial % 9;
      SolidPoint center{unit(random) * 5.f, unit(random) * 5.f,
                        unit(random) * 5.f};
      float radius = std::abs(unit(random)) * 8.f;
      unsigned iterations = trial % 35;
      auto expected = center;
      float distance = -1;
      visited.clear();
      measure(expected.data(), &distance, radius, &vtable, nullptr, iterations);
      auto expected_visits = visited;
      visited.clear();
      auto actual =
          solid_measure_thickness(center, radius, iterations, nearest);
      calls += visited.size();
      if (std::memcmp(expected.data(), actual.center.data(), 12) ||
          std::memcmp(&distance, &actual.distance, 4) ||
          visited != expected_visits)
        throw std::runtime_error("Thickness measurement differs trial " +
                                 std::to_string(trial));
    }
    std::cout << "1000 original/native thickness measurements match, " << calls
              << " nearest queries\n";
    std::cout << "1000 original/native thickness sphere grids match bitwise\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
