#pragma once
#include "mesh.hpp"
#include "original_image.hpp"
#include "original_mesh.hpp"
#include "solid_octree.hpp"
#include "solid_polygonizer.hpp"
#include "solid_sharp.hpp"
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
inline float __attribute__((ms_abi)) ceil_float(float x) {
  return std::ceil(x);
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
inline void *__attribute__((ms_abi)) calloc_host(size_t n, size_t width) {
  void *p = std::calloc(n, width);
  if (!p)
    std::abort();
  original_test::allocations.insert(p);
  return p;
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
    image.bind_import("calloc", &calloc_host);
    image.bind_import("ceilf", &ceil_float);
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
  struct DriverResult {
    SolidGridLayout layout;
    int radius;
    float band_distance;
    std::vector<float> values;
  };
  DriverResult driver(const std::array<float, 6> &bounds, unsigned solid,
                      unsigned density, float offset, bool distance,
                      float inside, float outside, bool quick = true) {
    alignas(8) std::array<std::byte, 0xe0> object{};
    void *scene = scene_.data();
    std::memcpy(object.data() + 0x30, &scene, 8);
    std::memcpy(object.data() + 0x38, bounds.data(), 24);
    object[0x50] = std::byte(quick);
    int mode = distance ? 0 : 1;
    std::memcpy(object.data() + 0x54, &mode, 4);
    std::memcpy(object.data() + 0xac, &solid, 4);
    std::memcpy(object.data() + 0xd0, &density, 4);
    std::memcpy(object.data() + 0xb0, &inside, 4);
    std::memcpy(object.data() + 0xb4, &outside, 4);
    std::memcpy(object.data() + 0xb8, &offset, 4);
    using Driver = void(__attribute__((ms_abi)) *)(void *);
    image_.function<Driver>(0x6b6d40)(object.data());
    DriverResult result;
    std::memcpy(result.layout.origin.data(), object.data() + 0x60, 12);
    std::memcpy(&result.layout.cell_size, object.data() + 0x6c, 4);
    std::memcpy(result.layout.dimensions.data(), object.data() + 0x70, 12);
    std::memcpy(&result.radius, object.data() + 0xc0, 4);
    std::memcpy(&result.band_distance, object.data() + 0xbc, 4);
    float *begin, *end;
    std::memcpy(&begin, object.data() + 0x80, 8);
    std::memcpy(&end, object.data() + 0x88, 8);
    result.values.assign(begin, end);
    return result;
  }
  SolidPolygonizerMesh extract(original_test::Mesh &source,
                               const DriverResult &field, float offset,
                               unsigned density, bool distance = true) {
    void *input = source.data();
    std::memcpy(scene_.data() + 0x38, &input, 8);
    alignas(8) std::array<std::byte, 0xe0> object{};
    void *scene = scene_.data();
    std::memcpy(object.data() + 0x30, &scene, 8);
    std::memcpy(object.data() + 0x60, field.layout.origin.data(), 12);
    std::memcpy(object.data() + 0x6c, &field.layout.cell_size, 4);
    std::memcpy(object.data() + 0x70, field.layout.dimensions.data(), 12);
    const float *begin = field.values.data(),
                *end = begin + field.values.size();
    std::memcpy(object.data() + 0x80, &begin, 8);
    std::memcpy(object.data() + 0x88, &end, 8);
    std::memcpy(object.data() + 0x90, &end, 8);
    std::memcpy(object.data() + 0xb8, &offset, 4);
    int mode = distance ? 0 : 1;
    std::memcpy(object.data() + 0x54, &mode, 4);
    std::memcpy(object.data() + 0xd0, &density, 4);
    using Extract = void(__attribute__((ms_abi)) *)(void *);
    image_.function<Extract>(0x6b7d80)(object.data());
    const char *output;
    std::memcpy(&output, object.data() + 0xa0, 8);
    const VertexStorageHeader *view;
    std::memcpy(&view, output + 0x38, 8);
    SolidPolygonizerMesh result;
    for (unsigned id = 0; id < vertex_storage_extent(*view); ++id)
      result.vertices.push_back(view->blocks[id / view->block_size]
                                    .records[id % view->block_size]
                                    .position);
    for (unsigned id = 0; id < triangle_storage_extent(*view); ++id)
      if (triangle_slot_is_live(*view, id)) {
        std::array<unsigned, 3> f;
        read_triangle(*view, id, f.data());
        result.triangles.push_back(f);
      }
    return result;
  }
  SolidSharpTarget sharp_target(const SolidPoint &point) {
    void *wrapper[2] = {nullptr, scene_.data()};
    using Query = bool(__attribute__((ms_abi)) *)(void *, const float *,
                                                  float *, float *);
    SolidSharpTarget result;
    if (!image_.function<Query>(0x58a010)(
            wrapper, point.data(), result.point.data(), result.normal.data()))
      throw std::runtime_error("Original sharp target query failed");
    return result;
  }
  SolidSharpPass sharp_project(original_test::Mesh &mesh, float radius,
                               float offset, bool lock) {
    alignas(8) std::array<std::byte, 0xc0> object{};
    using Construct = void(__attribute__((ms_abi)) *)(void *);
    image_.function<Construct>(0xbc2e10)(object.data());
    void *input = mesh.data();
    std::memcpy(object.data() + 8, &input, 8);
    void *wrapper[2] = {image_.function<void *>(0x1330818), scene_.data()};
    void *target = wrapper;
    std::memcpy(object.data() + 0x10, &target, 8);
    object[0x20] = std::byte(lock);
    std::memcpy(object.data() + 0x2c, &offset, 4);
    using Run = void(__attribute__((ms_abi)) *)(void *, float, bool);
    image_.function<Run>(0xbc3830)(object.data(), radius, false);
    SolidSharpPass result;
    std::memcpy(&result.total_distance, object.data() + 0x28, 4);
    std::memcpy(&result.mean_distance, object.data() + 0x24, 4);
    return result;
  }
  void sharp_refine(original_test::Mesh &mesh, float radius, float offset,
                    bool lock, void *context) {
    alignas(8) std::array<std::byte, 0xc0> object{};
    using Construct = void(__attribute__((ms_abi)) *)(void *);
    image_.function<Construct>(0xbc2e10)(object.data());
    void *input = mesh.data();
    std::memcpy(object.data() + 8, &input, 8);
    void *wrapper[2] = {image_.function<void *>(0x1330818), scene_.data()};
    void *target = wrapper;
    std::memcpy(object.data() + 0x10, &target, 8);
    object[0x20] = std::byte(lock);
    std::memcpy(object.data() + 0x2c, &offset, 4);
    using Run =
        void(__attribute__((ms_abi)) *)(void *, float, void *, unsigned);
    image_.function<Run>(0xbc4f90)(object.data(), radius, context, 10);
  }
  SolidSharpEdgeLengths edge_lengths(original_test::Mesh &mesh) {
    SolidSharpEdgeLengths result;
    using Run =
        void(__attribute__((ms_abi)) *)(void *, float *, float *, float *);
    image_.function<Run>(0x5ed880)(mesh.data(), &result.minimum,
                                   &result.maximum, &result.mean);
    return result;
  }
  void sharp_finish(original_test::Mesh &mesh) {
    image_.bind_import("_time64", &fixed_time);
    image_.bind_import("srand", &fixed_seed);
    alignas(8) std::array<std::byte, 0x40> operation{}, output{};
    std::array<void *, 7> worker{};
    worker[6] = scene_.data();
    void *worker_ptr = worker.data(), *mesh_ptr = mesh.data();
    std::memcpy(operation.data() + 0x30, &worker_ptr, 8);
    std::memcpy(output.data() + 0x38, &mesh_ptr, 8);
    void *result[2] = {output.data(), nullptr};
    using Run = void(__attribute__((ms_abi)) *)(void *, void *);
    image_.function<Run>(0x9cf990)(operation.data(), result);
  }
  void cull(original_test::Mesh &mesh, float threshold) {
    image_.replace_platform_helper(0x74cbe0, &debug);
    alignas(16) std::array<std::byte, 0x400> context{};
    using Construct = void(__attribute__((ms_abi)) *)(void *);
    using Set = void(__attribute__((ms_abi)) *)(void *, void *);
    using Run = void(__attribute__((ms_abi)) *)(void *, float, void *);
    image_.function<Construct>(0x7496c0)(context.data());
    image_.function<Set>(0x74c790)(context.data(), mesh.data());
    image_.function<Run>(0x74c1e0)(context.data(), threshold, nullptr);
  }
  void smooth_project(original_test::Mesh &mesh) {
    using Run = void(__attribute__((ms_abi)) *)(void *, void *, unsigned, float,
                                                void *);
    image_.bind_import("_time64", &fixed_time);
    image_.bind_import("srand", &fixed_seed);
    image_.function<Run>(0x9d0150)(mesh.data(), scene_.data(), 3, .3f, nullptr);
  }
  static long long __attribute__((ms_abi)) fixed_time(void *) { return 0; }
  static void __attribute__((ms_abi)) fixed_seed(unsigned) {}
  SolidPolygonizerMesh blocky(const DriverResult &field) {
    original_test::Mesh output(image_);
    alignas(8) std::array<std::byte, 0x40> grid{};
    std::memcpy(grid.data() + 8, field.layout.origin.data(), 12);
    std::memcpy(grid.data() + 0x14, &field.layout.cell_size, 4);
    std::memcpy(grid.data() + 0x18, field.layout.dimensions.data(), 12);
    const float *data = field.values.data();
    std::memcpy(grid.data() + 0x28, &data, 8);
    using Code = void (*)();
    uintptr_t table[2] = {
        0, reinterpret_cast<uintptr_t>(image_.function<Code>(0x6ba880))};
    uintptr_t callback[4] = {
        reinterpret_cast<uintptr_t>(table) | 1,
        reinterpret_cast<uintptr_t>(image_.function<Code>(0x6ba8a0)), 0, 0};
    using Emit = void(__attribute__((ms_abi)) *)(void *, void *, void *);
    image_.function<Emit>(0x747f90)(grid.data(), callback, output.data());
    const auto &view =
        *reinterpret_cast<const VertexStorageHeader *>(output.data());
    SolidPolygonizerMesh result;
    for (unsigned id = 0; id < vertex_storage_extent(view); ++id) {
      SolidPoint p;
      read_vertex(view, id, p.data(), nullptr);
      result.vertices.push_back(p);
    }
    for (unsigned id = 0; id < triangle_storage_extent(view); ++id) {
      std::array<unsigned, 3> f;
      read_triangle(view, id, f.data());
      result.triangles.push_back(f);
    }
    return result;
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
