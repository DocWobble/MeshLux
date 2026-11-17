#include "original_image.hpp"
#include "solid_raster.hpp"
#include <cmath>
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
float __attribute__((ms_abi)) original_floor(float x) { return std::floor(x); }
struct OriginalGrid {
  void *vtable = nullptr;
  SolidPoint origin;
  float cell;
  std::array<unsigned, 3> dimensions;
  unsigned padding = 0;
  float *values;
};
static_assert(offsetof(OriginalGrid, values) == 0x28);
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("floorf", &original_floor);
    using Evaluate =
        float(__attribute__((ms_abi)) *)(const void *, const float *);
    auto original = image.function<Evaluate>(0x6b9670);
    using Gradient =
        void(__attribute__((ms_abi)) *)(const void *, const float *, float *);
    auto original_gradient = image.function<Gradient>(0x6b8400);
    auto layout =
        solid_grid_layout({-2.3f, -1.7f, -.4f, 2.8f, 3.2f, 1.6f}, 17, 5);
    std::vector<float> values(size_t(layout.dimensions[0]) *
                              layout.dimensions[1] * layout.dimensions[2]);
    std::mt19937 random(0x6b9670);
    std::uniform_real_distribution<float> distribution(-100, 100), unit(-1, 2);
    for (auto &v : values)
      v = distribution(random);
    OriginalGrid grid;
    grid.origin = layout.origin;
    grid.cell = layout.cell_size;
    grid.values = values.data();
    for (unsigned i = 0; i < 3; ++i)
      grid.dimensions[i] = layout.dimensions[i];
    alignas(8) std::array<std::byte, 0x30> implicit{};
    auto *pointer = &grid;
    std::memcpy(implicit.data() + 0x28, &pointer, 8);
    for (unsigned i = 0; i < 10000; ++i) {
      SolidPoint p;
      for (unsigned k = 0; k < 3; ++k)
        p[k] = layout.origin[k] +
               unit(random) * layout.cell_size * layout.dimensions[k];
      SolidPoint reference_gradient;
      original_gradient(&grid, p.data(), reference_gradient.data());
      auto gradient = solid_grid_gradient(layout, values, p);
      if (std::memcmp(gradient.data(), reference_gradient.data(), 12))
        throw std::runtime_error(
            "Original/native interpolation gradient differs at trial " +
            std::to_string(i));
      float reference = original(implicit.data(), p.data());
      float native = solid_grid_value(layout, values, p);
      if (std::memcmp(&reference, &native, 4)) {
        std::cerr << "trial " << i << " reference " << reference << " native "
                  << native << '\n';
        throw std::runtime_error(
            "Original/native scalar interpolation differs");
      }
    }
    std::cout << "10000 original/native field and gradient evaluations matched "
                 "bit-for-bit\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
