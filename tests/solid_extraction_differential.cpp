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
int shape;
std::vector<SolidPoint> queries;
float value(const SolidPoint &p) {
  queries.push_back(p);
  if (shape == 2) {
    float x = p[0] - (p[0] < 0 ? -.8f : .8f);
    return ((x * x + p[1] * p[1]) + p[2] * p[2]) - .3025f + .25f;
  }
  return (p[0] * p[0] + (shape == 1 ? 2.f : 1.f) * p[1] * p[1]) +
         (shape == 1 ? 3.f : 1.f) * p[2] * p[2] - .8f;
}
float __attribute__((ms_abi)) evaluate(void *, const float *p) {
  return value({p[0], p[1], p[2]});
}
double __attribute__((ms_abi)) square_root(double v) { return std::sqrt(v); }
float __attribute__((ms_abi)) floor_float(float v) { return std::floor(v); }
float __attribute__((ms_abi)) ceil_float(float v) { return std::ceil(v); }
std::vector<SolidPoint> seeds;
int __attribute__((ms_abi)) seed_count(void *) { return seeds.size(); }
void __attribute__((ms_abi)) seed_copy(void *, float *out, int *count,
                                       int capacity) {
  if (capacity < int(seeds.size() * 3))
    std::abort();
  std::memcpy(out, seeds.data(), seeds.size() * 12);
  *count = seeds.size() * 3;
}
SolidFieldGradient gradient(const SolidPoint &p) {
  float x = shape == 2 ? p[0] - (p[0] < 0 ? -.8f : .8f) : p[0];
  return {{2.f * x, (shape == 1 ? 4.f : 2.f) * p[1],
           (shape == 1 ? 6.f : 2.f) * p[2]},
          value(p) - .25f};
}
void __attribute__((ms_abi)) eval_gradient(void *, const float *p, float *g,
                                           float *v) {
  auto r = gradient({p[0], p[1], p[2]});
  std::memcpy(g, r.gradient.data(), 12);
  *v = r.shifted_value;
}
struct Implicit {
  void **table;
  float level;
};
void inspect(const SolidPolygonizerMesh &mesh) {
  std::map<std::array<unsigned, 2>, std::pair<unsigned, int>> edges;
  for (const auto &triangle : mesh.triangles)
    for (unsigned i = 0; i < 3; ++i) {
      unsigned a = triangle[i], b = triangle[(i + 1) % 3];
      if (a == b || a >= mesh.vertices.size() || b >= mesh.vertices.size())
        throw std::runtime_error("Invalid emitted triangle");
      bool forward = a < b;
      auto &entry = edges[{std::min(a, b), std::max(a, b)}];
      ++entry.first;
      entry.second += forward ? 1 : -1;
    }
  for (const auto &entry : edges)
    if (entry.second.first != 2 || entry.second.second != 0)
      throw std::runtime_error(
          "Extracted analytic surface has nonclosed or inconsistent edge");
  long euler = long(mesh.vertices.size()) - long(edges.size()) +
               long(mesh.triangles.size());
  if (euler != (shape == 2 ? 4 : 2))
    throw std::runtime_error("Unexpected analytic surface topology");
}
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("calloc", &zero_allocate);
    image.bind_import("sqrt", &square_root);
    image.bind_import("floorf", &floor_float);
    image.bind_import("ceilf", &ceil_float);
    using Extract = const char *(__attribute__((ms_abi)) *)(void *);
    auto extract = image.function<Extract>(0x746790);
    using Create =
        char *(__attribute__((ms_abi)) *)(void *, const float *, int, int);
    auto create = image.function<Create>(0x744ca0);
    void *outputTable[18] = {};
    outputTable[15] = reinterpret_cast<void *>(&vertex);
    outputTable[17] = reinterpret_cast<void *>(&triangle);
    void *fieldTable[8] = {};
    fieldTable[1] = reinterpret_cast<void *>(&evaluate);
    fieldTable[4] = reinterpret_cast<void *>(&seed_count);
    fieldTable[5] = reinterpret_cast<void *>(&seed_copy);
    fieldTable[7] = reinterpret_cast<void *>(&eval_gradient);
    for (shape = 0; shape < 3; ++shape)
      for (int resolution : {5, 10, 19})
        for (int iterations : {1, 3, 10})
          for (unsigned flip = 0; flip < 2; ++flip) {
            Output out{outputTable, {}};
            Implicit implicit{fieldTable, .25f};
            void *wrapper[3] = {&implicit, &out, nullptr};
            std::array<float, 6> bounds = {-1.5f, -1.5f, -1.5f,
                                           1.5f,  1.5f,  1.5f};
            char *ctx = create(wrapper, bounds.data(), resolution, iterations);
            ctx[9] = flip;
            const auto layout = solid_polygonizer_layout(bounds, resolution);
            seeds = {{.9f, .3f, .3f},
                     {-.9f, .3f, .3f},
                     {.3f, .3f, .3f},
                     {0, 0, 0},
                     {50, 0, 0}};
            queries.clear();
            if (auto *error = extract(ctx))
              throw std::runtime_error(
                  std::string("Original extraction failed: ") + error);
            auto originalQueries = queries;
            queries.clear();
            auto result = solid_polygonize(layout, seeds, implicit.level,
                                           iterations, value, gradient, flip);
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
              throw std::runtime_error(
                  "Empty traversal test shape " + std::to_string(shape) +
                  " resolution " + std::to_string(resolution) + " iterations " +
                  std::to_string(iterations));
            inspect(result);
            for (void *memory : original_test::allocations)
              std::free(memory);
            original_test::allocations.clear();
          }
    std::cout << "54 original/native seeded extractions (sphere, ellipsoid, "
                 "disconnected spheres) match geometry, "
                 "triangle order and complete field query trace\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
