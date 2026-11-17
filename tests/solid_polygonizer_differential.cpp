#include "original_image.hpp"
#include "solid_grid.hpp"
#include "solid_polygonizer.hpp"
#include <iostream>
#include <random>
void *__attribute__((ms_abi)) allocate_zero(std::size_t n, std::size_t width) {
  auto *p = std::calloc(n, width);
  if (!p)
    std::abort();
  original_test::allocations.insert(p);
  return p;
}
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("calloc", &allocate_zero);
    using Create = const char *(
        __attribute__((ms_abi)) *)(void *, const float *, int, int);
    auto original = image.function<Create>(0x744ca0);
    std::mt19937 random(0x744ca0);
    std::uniform_real_distribution<float> low(-100, 100), size(.1, 50);
    for (unsigned trial = 0; trial < 1000; ++trial) {
      std::array<float, 6> bounds;
      for (unsigned i = 0; i < 3; ++i) {
        bounds[i] = low(random);
        bounds[i + 3] = bounds[i] + size(random);
      }
      if (trial % 13 == 0)
        bounds[5] = bounds[2];
      int resolution = 1 + random() % 512;
      auto native =
          meshmixer::recovered::solid_polygonizer_layout(bounds, resolution);
      const char *p = original(nullptr, bounds.data(), resolution, 0);
      if (!p || std::memcmp(p + 0xc, &native.cell_size, 4) ||
          std::memcmp(p + 0x30, native.center.data(), 12) ||
          std::memcmp(p + 0x10, native.minimum_cell.data(), 12) ||
          std::memcmp(p + 0x1c, native.maximum_cell.data(), 12))
        throw std::runtime_error("Original/native polygonizer layout differs");
      // This isolated constructor has no surviving objects between cases.
      for (void *memory : original_test::allocations)
        std::free(memory);
      original_test::allocations.clear();
    }
    using Next = unsigned char(__attribute__((ms_abi)) *)(unsigned, int);
    auto next = image.function<Next>(0x746610);
    for (unsigned edge = 0; edge < 12; ++edge)
      for (unsigned face = 0; face < 6; ++face)
        if (next(edge, face) !=
            meshmixer::recovered::solid_next_cube_edge(edge, face))
          throw std::runtime_error(
              "Original/native polygonizer edge traversal differs");
    struct Edge {
      int id;
      int padding;
      Edge *next;
    };
    struct Loop {
      Edge *edges;
      Loop *next;
    };
    std::array<Loop *, 256> heads{};
    using Build = void(__attribute__((ms_abi)) *)(Loop **);
    image.function<Build>(0x746210)(heads.data());
    const auto topology = meshmixer::recovered::solid_cube_topology();
    for (unsigned mask = 0; mask < 256; ++mask) {
      meshmixer::recovered::SolidCubeLoops loops;
      for (auto *loop = heads[mask]; loop; loop = loop->next) {
        std::vector<unsigned> edges;
        for (auto *edge = loop->edges; edge; edge = edge->next)
          edges.push_back(edge->id);
        loops.push_back(std::move(edges));
      }
      if (loops != topology[mask])
        throw std::runtime_error(
            "Original/native cube topology differs for case " +
            std::to_string(mask));
    }
    for (void *memory : original_test::allocations)
      std::free(memory);
    original_test::allocations.clear();
    std::cout << "256 original/native cube topology cases matched in loop and "
                 "edge order\n";
    std::cout << "1000 original/native polygonizer layouts and 72 edge/face "
                 "transitions matched exactly\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
