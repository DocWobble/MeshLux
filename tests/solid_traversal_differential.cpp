#include "original_image.hpp"
#include "solid_polygonizer.hpp"
#include <cmath>
#include <iostream>
using namespace meshmixer::recovered;
void *__attribute__((ms_abi)) zero_allocate(std::size_t n, std::size_t w) {
  auto *p = std::calloc(n, w);
  if (!p)
    std::abort();
  original_test::allocations.insert(p);
  return p;
}
struct Output {
  void **table;
  SolidPolygonizerMesh mesh;
};
unsigned __attribute__((ms_abi)) vertex(Output *out, const float *p,
                                        const float *) {
  unsigned id = out->mesh.vertices.size();
  out->mesh.vertices.push_back({p[0], p[1], p[2]});
  return id;
}
void __attribute__((ms_abi)) triangle(Output *out, unsigned a, unsigned b,
                                      unsigned c) {
  out->mesh.triangles.push_back({a, b, c});
}
std::vector<SolidPoint> queries;
float value(const SolidPoint &p) {
  queries.push_back(p);
  return (p[0] * p[0] + p[1] * p[1]) + p[2] * p[2] - .8f;
}
float __attribute__((ms_abi)) evaluate(void *, const float *p) {
  return value({p[0], p[1], p[2]});
}
struct Implicit {
  void **table;
  float level;
};
struct Corner {
  SolidCellIndex index;
  SolidPoint point;
  float value;
};
struct Cube {
  SolidCellIndex index;
  int padding;
  Corner *corners[8];
  Cube *next;
};
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("calloc", &zero_allocate);
    using Create =
        char *(__attribute__((ms_abi)) *)(void *, const float *, int, int);
    using Emit = int(__attribute__((ms_abi)) *)(Cube *, void *);
    using SetCorner =
        Corner *(__attribute__((ms_abi)) *)(void *, int, int, int);
    using Visit = int(__attribute__((ms_abi)) *)(void *, int, int, int);
    using Face =
        void(__attribute__((ms_abi)) *)(int, int, int, Cube *, int, unsigned,
                                        unsigned, unsigned, unsigned, void *);
    auto create = image.function<Create>(0x744ca0);
    auto emit = image.function<Emit>(0x745600);
    auto corner = image.function<SetCorner>(0x746f50);
    auto visit = image.function<Visit>(0x746e00);
    auto face = image.function<Face>(0x747220);
    void *outputTable[18] = {};
    outputTable[15] = reinterpret_cast<void *>(&vertex);
    outputTable[17] = reinterpret_cast<void *>(&triangle);
    void *fieldTable[2] = {nullptr, reinterpret_cast<void *>(&evaluate)};
    constexpr unsigned faces[6][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {0, 1, 4, 5},
                                      {2, 3, 6, 7}, {0, 2, 4, 6}, {1, 3, 5, 7}};
    for (int resolution : {5, 10, 19})
      for (int iterations : {1, 3, 10})
        for (unsigned flip = 0; flip < 2; ++flip) {
          Output out{outputTable, {}};
          Implicit implicit{fieldTable, .25f};
          void *wrapper[3] = {&implicit, &out, nullptr};
          std::array<float, 6> bounds = {-1.5f, -1.5f, -1.5f, 1.5f, 1.5f, 1.5f};
          char *ctx = create(wrapper, bounds.data(), resolution, iterations);
          ctx[9] = flip;
          const auto layout = solid_polygonizer_layout(bounds, resolution);
          SolidCellIndex seed{int(1.024f / layout.cell_size + .5f), 0, 0};
          Cube initial{seed, 0, {}, nullptr};
          queries.clear();
          visit(ctx, seed[0], seed[1], seed[2]);
          for (unsigned c = 0; c < 8; ++c)
            initial.corners[c] =
                corner(ctx, seed[0] + int((c >> 2) & 1),
                       seed[1] + int((c >> 1) & 1), seed[2] + int(c & 1));
          Cube *active = &initial;
          std::memcpy(ctx + 0x58, &active, 8);
          while (active) {
            Cube cell = *active;
            emit(&cell, ctx);
            active = cell.next;
            std::memcpy(ctx + 0x58, &active, 8);
            for (unsigned f = 0; f < 6; ++f) {
              auto adjacent = cell.index;
              adjacent[f / 2] += f % 2 ? 1 : -1;
              face(adjacent[0], adjacent[1], adjacent[2], &cell, f, faces[f][0],
                   faces[f][1], faces[f][2], faces[f][3], ctx);
            }
            std::memcpy(&active, ctx + 0x58, 8);
          }
          auto originalQueries = queries;
          queries.clear();
          auto result = solid_polygonize_cells(layout, {seed}, implicit.level,
                                               iterations, value, flip);
          if (result.vertices.size() != out.mesh.vertices.size() ||
              result.triangles != out.mesh.triangles ||
              (!result.vertices.empty() &&
               std::memcmp(result.vertices.data(), out.mesh.vertices.data(),
                           result.vertices.size() * sizeof(SolidPoint))) ||
              queries != originalQueries)
            throw std::runtime_error(
                "Original/native traversal differs at resolution " +
                std::to_string(resolution) + " iterations " +
                std::to_string(iterations) + " flip " + std::to_string(flip));
          if (result.triangles.empty())
            throw std::runtime_error("Empty traversal test");
          for (void *memory : original_test::allocations)
            std::free(memory);
          original_test::allocations.clear();
        }
    std::cout << "18 original/native surface traversals match geometry, "
                 "triangle order and complete field query trace\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
