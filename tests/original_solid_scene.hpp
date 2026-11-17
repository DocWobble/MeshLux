#pragma once
#include "mesh.hpp"
#include "original_image.hpp"
#include "solid_octree.hpp"
#include <cmath>
namespace solid_test {
using namespace meshmixer::recovered;
inline void __attribute__((ms_abi)) critical(void *) {}
inline int __attribute__((ms_abi)) finite_double(double v) {
  return std::isfinite(v);
}
inline double __attribute__((ms_abi)) sqrt_double(double v) {
  return std::sqrt(v);
}
inline float __attribute__((ms_abi)) sqrt_float(float v) {
  return std::sqrt(v);
}
inline float __attribute__((ms_abi)) floor_float(float v) {
  return std::floor(v);
}
inline int __attribute__((ms_abi)) timer(long long *v) {
  *v = 1;
  return 1;
}
inline void __attribute__((ms_abi)) debug(const char *) {}
inline int __attribute__((ms_abi)) format(unsigned long long, char *out, size_t,
                                          const char *, void *, void *) {
  out[0] = 0;
  return 0;
}
struct Geometry {
  void **table;
  const std::vector<std::array<SolidPoint, 3>> *triangles;
};
inline void __attribute__((ms_abi)) get_float(Geometry *g, unsigned id,
                                              float *out, unsigned) {
  std::memcpy(out, g->triangles->at(id).data(), 36);
}
inline void __attribute__((ms_abi)) get_double(Geometry *g, unsigned id,
                                               double *out, unsigned) {
  const auto &t = g->triangles->at(id);
  for (unsigned v = 0; v < 3; ++v)
    for (unsigned a = 0; a < 3; ++a)
      out[v * 3 + a] = t[v][a];
}
struct Grid {
  void *table;
  SolidPoint origin;
  float cell;
  std::array<int, 3> dimensions;
  int pad;
  float *values;
};
struct Options {
  unsigned enabled;
  float inside, outside;
  int radius;
  bool robust;
};
class OriginalSolidScene {
  original_test::Image &image_;
  void *geometryTable_[10]{};
  Geometry geometry_;
  Mesh mesh_;
  VertexStorageHeader meshView_;
  alignas(8) std::array<std::byte, 0x240> scene_{};

public:
  OriginalSolidScene(original_test::Image &image,
                     const std::vector<std::array<SolidPoint, 3>> &triangles)
      : image_(image), geometry_{geometryTable_, &triangles} {
    image.bind_import("InitializeCriticalSection", &critical);
    image.bind_import("EnterCriticalSection", &critical);
    image.bind_import("LeaveCriticalSection", &critical);
    image.bind_import("_finite", &finite_double);
    image.bind_import("sqrt", &sqrt_double);
    image.bind_import("sqrtf", &sqrt_float);
    image.bind_import("floorf", &floor_float);
    image.bind_import("QueryPerformanceCounter", &timer);
    image.bind_import("QueryPerformanceFrequency", &timer);
    image.bind_import("OutputDebugStringA", &debug);
    image.bind_import("__stdio_common_vsprintf_s", &format);
    geometryTable_[8] = reinterpret_cast<void *>(&get_double);
    geometryTable_[9] = reinterpret_cast<void *>(&get_float);
    for (const auto &t : triangles) {
      unsigned ids[3];
      for (unsigned v = 0; v < 3; ++v)
        ids[v] = mesh_.append_vertex(t[v].data());
      mesh_.append_triangle(ids[0], ids[1], ids[2]);
    }
    meshView_ = mesh_.view();
    void *view = &meshView_;
    std::memcpy(scene_.data() + 0x38, &view, 8);
    auto *tree = scene_.data() + 0xf0;
    using Construct = void(__attribute__((ms_abi)) *)(void *);
    using Reserve = void(__attribute__((ms_abi)) *)(void *, unsigned long long);
    using Allocate = char *(__attribute__((ms_abi)) *)(void *);
    using Insert = void(__attribute__((ms_abi)) *)(void *, unsigned, bool);
    image.function<Construct>(0x66d320)(tree);
    void *g = &geometry_;
    std::memcpy(tree + 0x48, &g, 8);
    image.function<Reserve>(0x679e40)(tree + 0x100, triangles.size());
    std::array<float, 6> bounds;
    for (unsigned a = 0; a < 3; ++a) {
      bounds[a] = bounds[a + 3] = triangles[0][0][a];
      for (const auto &t : triangles)
        for (const auto &p : t) {
          bounds[a] = std::min(bounds[a], p[a]);
          bounds[a + 3] = std::max(bounds[a + 3], p[a]);
        }
    }
    using Center = void(__attribute__((ms_abi)) *)(float *, const float *);
    using Extent = float(__attribute__((ms_abi)) *)(const float *);
    SolidPoint center;
    image.function<Center>(0x57f680)(center.data(), bounds.data());
    float extent = image.function<Extent>(0x581a70)(bounds.data());
    float factor;
    std::memcpy(&factor, tree + 0x68, 4);
    float radius = factor * extent, width = (factor * 2.f) * extent;
    auto *root = image.function<Allocate>(0x674030)(tree);
    std::memset(root, 0, 8);
    std::array<float, 6> rootBounds;
    for (unsigned a = 0; a < 3; ++a) {
      rootBounds[a] = center[a] - radius;
      rootBounds[a + 3] = radius + center[a];
    }
    std::memcpy(root + 8, rootBounds.data(), 24);
    std::memcpy(tree + 0x70, rootBounds.data(), 24);
    std::memcpy(tree + 0x88, &width, 4);
    std::memcpy(tree + 0xf0, &root, 8);
    for (unsigned id = 0; id < triangles.size(); ++id)
      image.function<Insert>(0x674dd0)(tree, id, false);
  }
  std::vector<float> raster(const SolidGridLayout &layout,
                            const SolidBandOptions &options, bool band = true) {
    std::vector<float> values(size_t(layout.dimensions[0]) *
                                  layout.dimensions[1] * layout.dimensions[2],
                              99);
    Grid grid{nullptr, layout.origin, layout.cell_size, layout.dimensions,
              0,       values.data()};
    Options raw{band, options.inside_fill, options.outside_fill, options.radius,
                options.robust_inside};
    void *rasterizer[5] = {scene_.data(), nullptr, nullptr, nullptr, nullptr};
    using Raster = void(__attribute__((ms_abi)) *)(void *, Grid *,
                                                   const Options *, void *);
    image_.function<Raster>(0x742450)(rasterizer, &grid, &raw, nullptr);
    return values;
  }
};
} // namespace solid_test
