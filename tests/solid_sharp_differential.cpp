#include "editing.hpp"
#include "mesh_fixtures.hpp"
#include "original_mesh.hpp"
#include "solid_sharp.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <random>
using namespace meshmixer::recovered;
SolidPoint normal;
float plane;
bool curved;
std::vector<SolidPoint> trace;
SolidSharpTarget target(const SolidPoint &p) {
  trace.push_back(p);
  if (curved) {
    SolidPoint d{p[0] - .2f, p[1] + .1f, p[2] - .3f};
    float length =
        float(std::sqrt(double((d[0] * d[0] + d[1] * d[1]) + d[2] * d[2])));
    SolidPoint n = length > 1e-6f
                       ? SolidPoint{d[0] / length, d[1] / length, d[2] / length}
                       : SolidPoint{0, 0, 1};
    return {{.2f + n[0] * .8f, -.1f + n[1] * .8f, .3f + n[2] * .8f}, n};
  }
  float dot =
      ((p[0] * normal[0] + p[1] * normal[1]) + p[2] * normal[2]) - plane;
  SolidPoint point;
  for (unsigned a = 0; a < 3; ++a)
    point[a] = p[a] - normal[a] * dot;
  return {point, normal};
}
void __attribute__((ms_abi)) query(void *, const float *p, float *out,
                                   float *outNormal) {
  auto result = target({p[0], p[1], p[2]});
  std::memcpy(out, result.point.data(), 12);
  std::memcpy(outNormal, result.normal.data(), 12);
}
double __attribute__((ms_abi)) root(double x) { return std::sqrt(x); }
int __attribute__((ms_abi)) finite_value(double x) { return std::isfinite(x); }
double __attribute__((ms_abi)) arc_cos(double x) { return std::acos(x); }
double __attribute__((ms_abi)) sine(double x) { return std::sin(x); }
double __attribute__((ms_abi)) cosine(double x) { return std::cos(x); }
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("sqrt", &root);
    image.bind_import("_finite", &finite_value);
    image.bind_import("acos", &arc_cos);
    image.bind_import("sin", &sine);
    image.bind_import("cos", &cosine);
    std::mt19937 rng(0xbc3830);
    unsigned cases = 0;
    for (unsigned trial = 0; trial < 320; ++trial) {
      float scale = .1f + float(rng() % 100) * .031f;
      auto mesh = fixtures::cube(.31f, -.27f, .17f, scale);
      if (trial % 3 == 0)
        mesh = copy_mesh(*mesh, {4, 5});
      float edgeHeight = 0;
      if (trial >= 300) {
        unsigned group = (trial - 300) / 4;
        edgeHeight = group == 0   ? 0.f
                     : group == 1 ? std::nextafter(1e-6f, 0.f)
                     : group == 2 ? 1e-6f
                     : group == 3 ? std::nextafter(1e-6f, 1.f)
                                  : .3f;
        mesh = std::make_unique<Mesh>();
        float p[3] = {0, 0, edgeHeight};
        mesh->append_vertex(p);
        p[0] = 1;
        mesh->append_vertex(p);
        p[0] = 0;
        p[1] = 1;
        mesh->append_vertex(p);
        mesh->append_triangle(0, 1, 2);
      }
      original_test::Mesh original(image);
      for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id)
        original.vertex(mesh->vertex_pool().record(id).position.data());
      for (unsigned id = 0; id < mesh->triangle_pool().extent(); ++id) {
        auto &f = mesh->triangle_pool().record(id).vertices;
        original.triangle(f[0], f[1], f[2]);
      }
      alignas(8) std::array<std::byte, 0xc0> context{};
      using Construct = void(__attribute__((ms_abi)) *)(void *);
      using Run = void(__attribute__((ms_abi)) *)(void *, float, bool);
      image.function<Construct>(0xbc2e10)(context.data());
      void *source = original.data();
      std::memcpy(context.data() + 8, &source, 8);
      void *table[3] = {nullptr, nullptr, reinterpret_cast<void *>(&query)};
      void **queryTable = table;
      void *object = &queryTable;
      std::memcpy(context.data() + 0x10, &object, 8);
      bool lock = trial < 300 && trial % 2;
      context[0x20] = std::byte(lock);
      float offset = trial % 5 == 0 ? .07f : 0;
      std::memcpy(context.data() + 0x2c, &offset, 4);
      normal = trial % 2 ? SolidPoint{0, 0, 1} : SolidPoint{.6f, .8f, 0};
      plane = float(int(rng() % 40) - 20) * .1f;
      curved = trial % 4 == 2;
      float radius = .01f + float(rng() % 100) * .07f;
      if (trial >= 300) {
        offset = 0;
        std::memcpy(context.data() + 0x2c, &offset, 4);
        normal = {0, 0, 1};
        plane = 0;
        curved = false;
        radius = edgeHeight > 0 ? edgeHeight : .3f;
        if ((trial - 300) % 4 == 0)
          radius = std::nextafter(radius, 0.f);
        if ((trial - 300) % 4 == 2)
          radius =
              std::nextafter(radius, std::numeric_limits<float>::infinity());
        if ((trial - 300) % 4 == 3)
          radius = .4f;
      }
      trace.clear();
      image.function<Run>(0xbc3830)(context.data(), radius, false);
      auto originalTrace = trace;
      float originalTotal, originalMean;
      std::memcpy(&originalTotal, context.data() + 0x28, 4);
      std::memcpy(&originalMean, context.data() + 0x24, 4);
      trace.clear();
      auto report = solid_sharp_project(*mesh, radius, offset, lock, target);
      if (trace != originalTrace) {
        for (unsigned i = 0; i < std::min(trace.size(), originalTrace.size());
             ++i)
          if (trace[i] != originalTrace[i]) {
            for (unsigned a = 0; a < 3; ++a)
              std::cerr << std::hexfloat << originalTrace[i][a] << " / "
                        << trace[i][a] << "\n";
            break;
          }
        throw std::runtime_error("Sharp target query trace differs at " +
                                 std::to_string(trial));
      }
      if (std::memcmp(&originalTotal, &report.total_distance, 4) ||
          (!(std::isnan(originalMean) && std::isnan(report.mean_distance)) &&
           std::memcmp(&originalMean, &report.mean_distance, 4)))
        throw std::runtime_error("Sharp error statistics differ at " +
                                 std::to_string(trial));
      auto &view = *reinterpret_cast<VertexStorageHeader *>(original.data());
      for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id) {
        float p[3];
        read_vertex(view, id, p, nullptr);
        if (std::memcmp(p, mesh->vertex_pool().record(id).position.data(), 12))
          throw std::runtime_error("Sharp position bits differ at " +
                                   std::to_string(trial) + " vertex " +
                                   std::to_string(id));
      }
      ++cases;
      for (void *p : original_test::allocations)
        std::free(p);
      original_test::allocations.clear();
    }
    Mesh flat;
    for (SolidPoint p : {SolidPoint{0, 0, .75f}, SolidPoint{1, 0, .75f},
                         SolidPoint{0, 1, .75f}})
      flat.append_vertex(p.data());
    flat.append_triangle(0, 1, 2);
    normal = {0, 0, 1};
    plane = 0;
    curved = false;
    auto projected = solid_sharp_project(flat, 3, 0, false, target);
    if (projected.moved_vertices != 3 || projected.mean_distance != .75f)
      throw std::runtime_error(
          "Plane projection did not produce the expected move");
    for (unsigned id = 0; id < 3; ++id)
      if (flat.vertex_pool().record(id).position[2] != 0)
        throw std::runtime_error(
            "Plane projection did not reach the target plane");
    std::cout << cases
              << " original/native sharp projection passes match query traces, "
                 "position bits and error statistics\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
