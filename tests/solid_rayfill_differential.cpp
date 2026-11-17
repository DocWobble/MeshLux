#include "original_image.hpp"
#include "solid_raster.hpp"
#include "vertex_access.hpp"
#include <cmath>
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
template <class T> struct RawVector {
  T *begin, *end, *capacity;
};
struct Grid {
  void *table;
  SolidPoint origin;
  float cell;
  std::array<int, 3> dimensions;
  int pad;
  float *values;
};
static_assert(offsetof(Grid, values) == 0x28);
SolidGridLayout layout;
std::vector<SolidPoint> rays;
unsigned column;
std::vector<SolidRayHit> ray(const SolidPoint &p, unsigned axis) {
  if (axis != 0)
    throw std::runtime_error("Unexpected axis");
  rays.push_back(p);
  unsigned id = column++;
  if (id % 5 == 0)
    return {};
  auto point = [&](float x, unsigned triangle) {
    return SolidRayHit{{layout.origin[0] + x * layout.cell_size, p[1], p[2]},
                       triangle};
  };
  std::vector<SolidRayHit> hits{point(1.2f, 0),
                                point(float(layout.dimensions[0]) - 2.2f, 1)};
  if (id % 3 == 0)
    hits.insert(hits.begin() + 1, hits[0]);
  if (id % 4 == 0)
    hits = {point(1.2f, 0), point(2.7f, 1), point(3.2f, 0),
            point(float(layout.dimensions[0]) - 2.2f, 1)};
  return hits;
}
void __attribute__((ms_abi)) ray_original(void *, const float *p, unsigned axis,
                                          RawVector<SolidRayHit> *out, bool) {
  auto hits = ray({p[0], p[1], p[2]}, axis);
  size_t capacity = out->begin ? out->capacity - out->begin : 0;
  if (capacity < hits.size()) {
    if (out->begin)
      original_test::release(out->begin);
    out->begin = static_cast<SolidRayHit *>(
        original_test::allocate(hits.size() * sizeof(SolidRayHit)));
    out->capacity = out->begin + hits.size();
  }
  if (!hits.empty())
    std::memcpy(out->begin, hits.data(), hits.size() * sizeof(SolidRayHit));
  out->end = out->begin ? out->begin + hits.size() : nullptr;
}
std::vector<SolidPoint> nearestQueries;
std::vector<std::array<unsigned, 2>> insideModes;
SolidPoint nearest(const SolidPoint &p) {
  nearestQueries.push_back(p);
  return {p[0] * .25f + .13f, p[1] * .5f - 1.37f, p[2] * .75f + .03125f};
}
bool inside(const SolidPoint &p, unsigned rays, unsigned mode) {
  insideModes.push_back({rays, mode});
  return p[0] * p[0] + p[1] * p[1] + p[2] * p[2] < 15.f;
}
void __attribute__((ms_abi)) nearest_original(void *, const float *p, float *q,
                                              void *aux) {
  auto v = nearest({p[0], p[1], p[2]});
  std::memcpy(q, v.data(), 12);
  std::memset(aux, 0, 8);
}
bool __attribute__((ms_abi)) inside_original(void *, const float *p,
                                             unsigned rays, unsigned mode) {
  return inside({p[0], p[1], p[2]}, rays, mode);
}
struct Options {
  unsigned enabled;
  float inside, outside;
  int radius;
  bool robust;
};
SolidPoint normal(unsigned id) { return {id == 0 ? -1.f : 1.f, 0, 0}; }
float __attribute__((ms_abi)) floor_float(float x) { return std::floor(x); }
int __attribute__((ms_abi)) finite_double(double x) { return std::isfinite(x); }
double __attribute__((ms_abi)) square_root(double x) { return std::sqrt(x); }
int __attribute__((ms_abi)) timer(long long *v) {
  *v = 1;
  return 1;
}
void __attribute__((ms_abi)) debug_string(const char *) {}
int __attribute__((ms_abi)) format_debug(unsigned long long, char *out, size_t,
                                         const char *, void *, void *) {
  out[0] = 0;
  return 0;
}
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("floorf", &floor_float);
    image.bind_import("sqrt", &square_root);
    image.bind_import("_finite", &finite_double);
    image.bind_import("QueryPerformanceCounter", &timer);
    image.bind_import("QueryPerformanceFrequency", &timer);
    image.bind_import("OutputDebugStringA", &debug_string);
    image.bind_import("__stdio_common_vsprintf_s", &format_debug);
    std::array<VertexRecord, 6> vertices{};
    vertices[0].position = {0, 0, 0};
    vertices[1].position = {0, 0, 1};
    vertices[2].position = {0, 1, 0};
    vertices[3].position = {0, 0, 0};
    vertices[4].position = {0, 1, 0};
    vertices[5].position = {0, 0, 1};
    std::array<TriangleRecord, 2> triangles{};
    triangles[0].vertices = {0, 1, 2};
    triangles[1].vertices = {3, 4, 5};
    VertexBlock vb{vertices.data(), 6, 6};
    TriangleBlock tb{triangles.data(), 2, 2};
    VertexStorageHeader mesh{};
    mesh.block_size = 6;
    mesh.blocks = &vb;
    mesh.triangle_block_size = 2;
    mesh.triangle_blocks = &tb;
    void *vtable[23] = {};
    vtable[4] = reinterpret_cast<void *>(&nearest_original);
    vtable[22] = reinterpret_cast<void *>(&inside_original);
    vtable[19] = reinterpret_cast<void *>(&ray_original);
    void **vt = vtable;
    alignas(8) std::array<std::byte, 0xf8> scene{};
    void *meshPointer = &mesh;
    std::memcpy(scene.data() + 0x38, &meshPointer, 8);
    std::memcpy(scene.data() + 0xf0, &vt, 8);
    void *rasterizer[5] = {scene.data(), nullptr, nullptr, nullptr, nullptr};
    using Fill = void(__attribute__((ms_abi)) *)(void *, Grid *, const void *);
    auto original = image.function<Fill>(0x743140);
    std::mt19937 random(0x743140);
    for (unsigned trial = 0; trial < 100; ++trial) {
      layout = solid_grid_layout({-2.3f, -1.7f, -.4f, 2.8f, 3.2f, 1.6f},
                                 8 + random() % 15, 2);
      size_t count = size_t(layout.dimensions[0]) * layout.dimensions[1] *
                     layout.dimensions[2];
      std::vector<float> a(count, 13.f), b = a;
      Grid grid{nullptr, layout.origin, layout.cell_size, layout.dimensions,
                0,       a.data()};
      float options[5] = {1, -7, 13, 1, 0};
      rays.clear();
      column = 0;
      original(rasterizer, &grid, options);
      auto reference = rays;
      rays.clear();
      column = 0;
      solid_fill_rays(layout, b, -7, ray, normal);
      if (rays != reference || std::memcmp(a.data(), b.data(), count * 4))
        throw std::runtime_error(
            "Original/native ray fill or queries differ at trial " +
            std::to_string(trial));
    }
    using Rasterize = void(__attribute__((ms_abi)) *)(void *, Grid *,
                                                      const Options *, void *);
    auto raster = image.function<Rasterize>(0x742450);
    for (unsigned trial = 0; trial < 40; ++trial) {
      layout = solid_grid_layout({-2.3f, -1.7f, -.4f, 2.8f, 3.2f, 1.6f},
                                 8 + random() % 7, 2);
      size_t count = size_t(layout.dimensions[0]) * layout.dimensions[1] *
                     layout.dimensions[2];
      std::vector<float> a(count, 99.f);
      SolidBandOptions options;
      options.inside_fill = trial % 2 ? -7 : 7;
      options.outside_fill = -options.inside_fill;
      options.radius = trial % 3;
      options.robust_inside = trial % 4 == 0;
      bool band = trial % 5 != 0;
      Options raw{band, options.inside_fill, options.outside_fill,
                  options.radius, options.robust_inside};
      Grid grid{nullptr, layout.origin, layout.cell_size, layout.dimensions,
                0,       a.data()};
      rays.clear();
      nearestQueries.clear();
      insideModes.clear();
      column = 0;
      raster(rasterizer, &grid, &raw, nullptr);
      auto referenceRays = rays, referenceNearest = nearestQueries;
      auto referenceModes = insideModes;
      rays.clear();
      nearestQueries.clear();
      insideModes.clear();
      column = 0;
      auto b = solid_rasterize_rays(layout, options, band, ray, normal, nearest,
                                    inside);
      if (rays != referenceRays || nearestQueries != referenceNearest ||
          insideModes != referenceModes ||
          std::memcmp(a.data(), b.data(), count * 4))
        throw std::runtime_error(
            "Original/native complete ray rasterization differs at trial " +
            std::to_string(trial));
    }
    std::cout << "40 original/native complete serial ray rasters match field "
                 "bits and all provider queries\n";
    std::cout << "100 original/native ray-fill grids and ray-query sequences "
                 "matched bit-for-bit\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
