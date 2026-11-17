#include "original_image.hpp"
#include "solid_polygonizer.hpp"
#include <iostream>
#include <random>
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
  void *next;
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
    auto create = image.function<Create>(0x744ca0);
    auto emit = image.function<Emit>(0x745600);
    void *outputTable[18] = {};
    outputTable[15] = reinterpret_cast<void *>(&vertex);
    outputTable[17] = reinterpret_cast<void *>(&triangle);
    std::mt19937 random(0x745600);
    std::uniform_real_distribution<float> magnitude(.1, 5);
    for (unsigned mask = 0; mask < 256; ++mask)
      for (unsigned flip = 0; flip < 2; ++flip) {
        Output out{outputTable, {}};
        Implicit implicit{nullptr, .25f};
        void *wrapper[3] = {&implicit, &out, nullptr};
        float bounds[6] = {-1, -1, -1, 1, 1, 1};
        char *ctx = create(wrapper, bounds, 4, 1);
        ctx[9] = flip;
        Corner corners[8];
        Cube cube{{-3, 2, -1}, 0, {}, nullptr};
        std::array<SolidPoint, 8> points;
        std::array<float, 8> values;
        for (unsigned c = 0; c < 8; ++c) {
          auto &corner = corners[c];
          corner.index = {-3 + int((c >> 2) & 1), 2 + int((c >> 1) & 1),
                          -1 + int(c & 1)};
          for (unsigned a = 0; a < 3; ++a)
            corner.point[a] = float(corner.index[a]) * .7f;
          corner.value = ((mask >> c) & 1 ? 1.f : -1.f) * magnitude(random);
          cube.corners[c] = &corner;
          points[c] = corner.point;
          values[c] = corner.value;
        }
        SolidCubeEmitter native(.25f, 1, {}, flip);
        for (unsigned repeat = 0; repeat < 2; ++repeat) {
          emit(&cube, ctx);
          native.add_cell(cube.index, points, values);
          const auto &result = native.mesh();
          if (result.vertices.size() != out.mesh.vertices.size() ||
              result.triangles != out.mesh.triangles ||
              (!result.vertices.empty() &&
               std::memcmp(result.vertices.data(), out.mesh.vertices.data(),
                           result.vertices.size() * sizeof(SolidPoint))))
            throw std::runtime_error(
                "Original/native cube emission differs for mask " +
                std::to_string(mask) + " flip " + std::to_string(flip));
        }
        for (void *memory : original_test::allocations)
          std::free(memory);
        original_test::allocations.clear();
      }
    std::cout << "512 original/native cube emissions match vertices, triangle "
                 "order, orientation and repeated-edge identity\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
