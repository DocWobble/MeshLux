#include "mesh.hpp"
#include "original_mesh.hpp"
#include "solid_blocky.hpp"
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
bool __attribute__((ms_abi)) predicate(void *, float a, float b) {
  return a < 0 && b > 0;
}
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    std::mt19937 rng(0x747f90);
    for (unsigned trial = 0; trial < 300; ++trial) {
      SolidGridLayout grid{
          .037f + float(rng() % 100) / 37.f,
          {.31f, -.27f, .17f},
          {int(rng() % 5) + 4, int(rng() % 5) + 4, int(rng() % 5) + 4}};
      std::vector<float> values(size_t(grid.dimensions[0]) *
                                    grid.dimensions[1] * grid.dimensions[2],
                                1);
      for (int z = 1; z < grid.dimensions[2] - 1; ++z)
        for (int y = 1; y < grid.dimensions[1] - 1; ++y)
          for (int x = 1; x < grid.dimensions[0] - 1; ++x)
            values[x + grid.dimensions[0] * (y + grid.dimensions[1] * z)] =
                int(rng() % 3) - 1;
      alignas(8) std::array<std::byte, 0x40> raw{};
      std::memcpy(raw.data() + 8, grid.origin.data(), 12);
      std::memcpy(raw.data() + 0x14, &grid.cell_size, 4);
      std::memcpy(raw.data() + 0x18, grid.dimensions.data(), 12);
      const float *data = values.data();
      std::memcpy(raw.data() + 0x28, &data, 8);
      uintptr_t table[2] = {0, reinterpret_cast<uintptr_t>(&predicate)};
      uintptr_t function[4] = {reinterpret_cast<uintptr_t>(table) | 1, 0, 0, 0};
      original_test::Mesh original(image);
      using Emit = void(__attribute__((ms_abi)) *)(void *, void *, void *);
      image.function<Emit>(0x747f90)(raw.data(), function, original.data());
      auto native = solid_blocky(grid, values);
      auto &view =
          *reinterpret_cast<const VertexStorageHeader *>(original.data());
      if (native.vertices.size() != vertex_storage_extent(view) ||
          native.triangles.size() != triangle_storage_extent(view))
        throw std::runtime_error("Blocky counts differ at " +
                                 std::to_string(trial));
      for (unsigned id = 0; id < native.vertices.size(); ++id) {
        float p[3];
        read_vertex(view, id, p, nullptr);
        if (std::memcmp(p, native.vertices[id].data(), 12)) {
          for (unsigned a = 0; a < 3; ++a)
            std::cerr << std::hexfloat << p[a] << " / "
                      << native.vertices[id][a] << "\n";
          throw std::runtime_error("Blocky vertex bits differ at " +
                                   std::to_string(trial) + " vertex " +
                                   std::to_string(id));
        }
      }
      for (unsigned id = 0; id < native.triangles.size(); ++id) {
        unsigned f[3];
        read_triangle(view, id, f);
        if (std::memcmp(f, native.triangles[id].data(), 12))
          throw std::runtime_error("Blocky triangles differ");
      }
      for (void *p : original_test::allocations)
        std::free(p);
      original_test::allocations.clear();
    }
    SolidGridLayout single{1, {0, 0, 0}, {3, 3, 3}};
    std::vector<float> field(27, 1);
    field[13] = -1;
    auto voxel = solid_blocky(single, field);
    if (voxel.vertices.size() != 8 || voxel.triangles.size() != 12)
      throw std::runtime_error("Single voxel topology changed");
    auto fails = [&](const SolidExtractionLimits &limits,
                     const std::string &message) {
      try {
        solid_blocky(single, field, limits);
      } catch (const std::runtime_error &e) {
        if (std::string(e.what()).find(message) != std::string::npos)
          return;
      }
      throw std::runtime_error("Blocky did not enforce " + message);
    };
    SolidExtractionLimits limits;
    limits.maximum_triangles = 1;
    fails(limits, "triangle budget");
    limits = {};
    limits.maximum_cells = 0;
    fails(limits, "cell budget");
    limits = {};
    unsigned checks = 0;
    limits.cancelled = [&] { return ++checks > 2; };
    fails(limits, "cancelled");
    std::cout << "300 original/native Blocky grids match vertex bits, identity "
                 "and triangle order\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
