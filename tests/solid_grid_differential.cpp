#include "original_image.hpp"
#include "solid_grid.hpp"
#include <array>
#include <cstring>
#include <iostream>
#include <random>
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    using Original = void(__attribute__((ms_abi)) *)(
        void *, const float *, unsigned, float *, float *, int *, int);
    auto original = image.function<Original>(0x741d00);
    std::mt19937 random(0x350741);
    std::uniform_real_distribution<float> position(-1000, 1000),
        length(.001, 1000);
    for (unsigned trial = 0; trial < 10000; ++trial) {
      std::array<float, 6> bounds;
      for (unsigned i = 0; i < 3; ++i) {
        bounds[i] = position(random);
        bounds[i + 3] = bounds[i] + length(random);
      }
      if (trial % 11 == 0)
        bounds[5] = bounds[2];
      unsigned resolution = 1 + random() % 1024;
      int padding = random() % 9;
      auto native =
          meshmixer::recovered::solid_grid_layout(bounds, resolution, padding);
      float cell;
      std::array<float, 3> origin;
      std::array<int, 3> dimensions;
      original(nullptr, bounds.data(), resolution, &cell, origin.data(),
               dimensions.data(), padding);
      if (std::memcmp(&cell, &native.cell_size, sizeof cell) ||
          std::memcmp(origin.data(), native.origin.data(), sizeof origin) ||
          dimensions != native.dimensions)
        throw std::runtime_error(
            "Original/native Make Solid grid layout differs");
    }
    std::cout << "10000 original/native grid layouts matched bit-for-bit\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
