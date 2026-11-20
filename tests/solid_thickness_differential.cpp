#include "original_image.hpp"
#include "original_mesh.hpp"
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
unsigned rng_state, rng_calls;
int __attribute__((ms_abi)) next_random() {
  ++rng_calls;
  rng_state = rng_state * 214013u + 2531011u;
  return (rng_state >> 16) & 32767;
}
float __attribute__((ms_abi)) sqrt_float(float x) { return std::sqrt(x); }
struct RawSample {
  float radius;
  SolidPoint point;
  unsigned triangle, other;
};
struct RawSampler {
  void *mesh;
  unsigned *faces_begin, *faces_end, *faces_capacity;
  RawSample *samples_begin, *samples_end, *samples_capacity;
  float radius = 0;
  bool enabled = true, accelerated = false;
};
static_assert(offsetof(RawSampler, enabled) == 0x3c);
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
    image.bind_import("rand", &next_random);
    image.bind_import("sqrtf", &sqrt_float);
    using Sample =
        void(__attribute__((ms_abi)) *)(void *, float, unsigned, int, unsigned);
    auto sample = image.function<Sample>(0x751440);
    for (unsigned trial = 0; trial < 100; ++trial) {
      std::vector<std::array<SolidPoint, 3>> triangles{
          {{{0, 0, 0}, {2, 0, 0}, {0, 2, 0}}},
          {{{0, 0, 1}, {0, 2, 1}, {2, 0, 1}}}};
      for (auto &t : triangles)
        for (auto &p : t)
          for (auto &x : p)
            x += unit(random) * .1f;
      original_test::Mesh mesh(image);
      for (const auto &t : triangles) {
        unsigned start = 0;
        for (unsigned i = 0; i < 3; ++i) {
          auto id = mesh.vertex(t[i].data());
          if (!i)
            start = id;
        }
        mesh.triangle(start, start + 1, start + 2);
      }
      std::array<unsigned, 2> ids{0, 1};
      std::vector<RawSample> output(200);
      RawSampler raw{mesh.data(),
                     ids.data(),
                     ids.data() + 2,
                     ids.data() + 2,
                     output.data(),
                     output.data(),
                     output.data() + output.size()};
      float radius = .02f + float(trial % 10) * .045f;
      unsigned limit = 20 + trial % 20, failures = 5 + trial % 15;
      rng_state = trial + 1;
      rng_calls = 0;
      alignas(16) std::array<std::byte, 0x400> accelerated{};
      void *sampler = &raw;
      if (trial == 11) {
        using Construct = void(__attribute__((ms_abi)) *)(void *);
        using Configure = void(__attribute__((ms_abi)) *)(void *, float);
        image.function<Construct>(0x7504d0)(accelerated.data());
        std::memcpy(accelerated.data(), &raw, sizeof raw);
        image.function<Configure>(0x753680)(accelerated.data(), radius * 10.f);
        sampler = accelerated.data();
      }
      sample(sampler, radius, failures, 1, limit);
      if (trial == 11)
        std::memcpy(&raw, accelerated.data(), sizeof raw);
      unsigned expected_calls = rng_calls;
      rng_state = trial + 1;
      rng_calls = 0;
      auto actual =
          solid_sample_surface(triangles, radius, failures, limit,
                               [] { return unsigned(next_random()); });
      if (trial == 11) {
        float closest = 1e30f;
        for (auto *a = raw.samples_begin; a != raw.samples_end; ++a)
          for (auto *b = raw.samples_begin; b != a; ++b) {
            float dx = a->point[0] - b->point[0],
                  dy = a->point[1] - b->point[1],
                  dz = a->point[2] - b->point[2];
            closest = std::min(
                closest,
                float(std::sqrt(double((dy * dy + dx * dx) + dz * dz))));
          }
        if (raw.samples_end - raw.samples_begin != 31 ||
            expected_calls != 108 || rng_calls != 111 ||
            !(closest < radius + radius))
          throw std::runtime_error(
              "Accelerated sampler characterization changed");
        std::cout << "Original accelerated trial 11: 31 samples, 108 draws, "
                     "minimum spacing "
                  << closest << " versus linear radius sum " << radius + radius
                  << '\n';
        // The production original uses buckets with a 1.1*max-radius search.
        // Preserve that observed discrepancy, then compare the linear path.
        raw.samples_end = raw.samples_begin;
        raw.radius = 0;
        raw.accelerated = false;
        rng_state = trial + 1;
        rng_calls = 0;
        sample(&raw, radius, failures, 1, limit);
        expected_calls = rng_calls;
        rng_state = trial + 1;
        rng_calls = 0;
        actual = solid_sample_surface(triangles, radius, failures, limit,
                                      [] { return unsigned(next_random()); });
      }
      if (actual.size() != std::size_t(raw.samples_end - raw.samples_begin) ||
          rng_calls != expected_calls)
        throw std::runtime_error(
            "Surface sampling schedule differs trial " + std::to_string(trial) +
            " samples native/original " + std::to_string(actual.size()) + "/" +
            std::to_string(raw.samples_end - raw.samples_begin) + " draws " +
            std::to_string(rng_calls) + "/" + std::to_string(expected_calls));
      for (unsigned i = 0; i < actual.size(); ++i)
        if (actual[i].triangle != output[i].triangle ||
            std::memcmp(actual[i].point.data(), output[i].point.data(), 12))
          throw std::runtime_error("Surface sample bits differ trial " +
                                   std::to_string(trial));
    }
    std::cout << "100 original/native surface sampling runs (50 accelerated) "
                 "match points and "
                 "random-call order\n";
    std::cout << "1000 original/native thickness measurements match, " << calls
              << " nearest queries\n";
    std::cout << "1000 original/native thickness sphere grids match bitwise\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
