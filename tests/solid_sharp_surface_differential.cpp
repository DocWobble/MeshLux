#include "editing.hpp"
#include "mesh_fixtures.hpp"
#include "mesh_io.hpp"
#include "original_solid_scene.hpp"
#include "solid_sharp.hpp"
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
double __attribute__((ms_abi)) acos_value(double x) { return std::acos(x); }
double __attribute__((ms_abi)) sin_value(double x) { return std::sin(x); }
double __attribute__((ms_abi)) cos_value(double x) { return std::cos(x); }
int main(int argc, char **argv) {
  if (argc != 2 && argc != 3)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("sqrt", &solid_test::sqrt_double);
    image.bind_import("_finite", &solid_test::finite_double);
    image.bind_import("acos", &acos_value);
    image.bind_import("sin", &sin_value);
    image.bind_import("cos", &cos_value);
    std::mt19937 rng(0x58a010);
    std::uniform_real_distribution<float> value(-4, 4);
    using Normal = void(__attribute__((ms_abi)) *)(void *, unsigned, float *);
    for (unsigned trial = 0; trial < 10000; ++trial) {
      std::array<SolidPoint, 3> t;
      float scale = trial % 4 == 0 ? 1e-6f : trial % 4 == 1 ? 1e6f : 1.f;
      for (auto &p : t)
        for (float &v : p)
          v = value(rng) * scale;
      if (trial % 17 == 0)
        t[2] = t[1];
      original_test::Mesh mesh(image);
      for (auto &p : t)
        mesh.vertex(p.data());
      mesh.triangle(0, 1, 2);
      SolidPoint reference;
      image.function<Normal>(0x5cb1f0)(mesh.data(), 0, reference.data());
      auto native = solid_sharp_triangle_normal(t);
      if (std::memcmp(reference.data(), native.data(), 12))
        throw std::runtime_error("Sharp triangle normal bits differ at " +
                                 std::to_string(trial));
      for (void *p : original_test::allocations)
        std::free(p);
      original_test::allocations.clear();
    }
    std::vector<std::array<SolidPoint, 3>> triangles(100);
    for (auto &t : triangles)
      for (auto &p : t)
        for (float &v : p)
          v = value(rng);
    if (argc == 3) {
      auto imported = read_mesh_file(argv[2]);
      if (imported.size() != 1)
        throw std::runtime_error("Expected one source surface");
      triangles.clear();
      const auto &source = *imported[0].mesh;
      for (unsigned id = 0; id < source.triangle_pool().extent(); ++id) {
        if (!triangle_slot_is_live(source.view(), id))
          continue;
        const auto &f = source.triangle_pool().record(id).vertices;
        triangles.push_back({source.vertex_pool().record(f[0]).position,
                             source.vertex_pool().record(f[1]).position,
                             source.vertex_pool().record(f[2]).position});
      }
    }
    solid_test::OriginalSolidScene original(image, triangles);
    SolidSharpSurface surface(triangles);
    SolidPoint minimum = triangles[0][0], maximum = minimum;
    for (const auto &t : triangles)
      for (const auto &p : t)
        for (unsigned a = 0; a < 3; ++a) {
          minimum[a] = std::min(minimum[a], p[a]);
          maximum[a] = std::max(maximum[a], p[a]);
        }
    for (unsigned i = 0; i < 10000; ++i) {
      SolidPoint p;
      for (unsigned a = 0; a < 3; ++a)
        p[a] =
            minimum[a] + (maximum[a] - minimum[a]) * (value(rng) * .2f + .5f);
      auto a = original.sharp_target(p), b = surface(p);
      if (std::memcmp(a.point.data(),b.point.data(),12) || std::memcmp(a.normal.data(),b.normal.data(),12))
        throw std::runtime_error("Sharp source target bits differ at query " +
                                 std::to_string(i));
    }
    unsigned movedVertices = 0;
    for (unsigned trial = 0; trial < 60; ++trial) {
      auto mesh = fixtures::cube(.31f, -.27f, .17f, 1.7f);
      if (argc == 3) {
        Mesh patch;
        for (unsigned i = 0; i < 12; ++i) {
          const auto &t = triangles[(trial * 37 + i * 113) % triangles.size()];
          unsigned first = patch.vertex_pool().extent();
          for (const auto &p : t)
            patch.append_vertex(p.data());
          patch.append_triangle(first, first + 1, first + 2);
        }
        mesh = weld_exact(patch);
      }
      if (trial % 3 == 0)
        mesh = copy_mesh(*mesh, {4, 5});
      original_test::Mesh reference(image);
      for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id)
        reference.vertex(mesh->vertex_pool().record(id).position.data());
      for (unsigned id = 0; id < mesh->triangle_pool().extent(); ++id) {
        auto &f = mesh->triangle_pool().record(id).vertices;
        reference.triangle(f[0], f[1], f[2]);
      }
      float radius = .1f + float(trial % 11) * .1f,
            offset = trial % 5 == 0 ? -.07f : .03f;
      bool lock = trial % 2;
      for (unsigned pass = 0; pass < 3; ++pass) {
        auto a = original.sharp_project(reference, radius, offset, lock);
        auto b = solid_sharp_project(
            *mesh, radius, offset, lock,
            [&](const SolidPoint &p) { return surface(p); });
        movedVertices += b.moved_vertices;
        if (std::memcmp(&a.total_distance, &b.total_distance, 4) ||
            (!(std::isnan(a.mean_distance) && std::isnan(b.mean_distance)) &&
             std::memcmp(&a.mean_distance, &b.mean_distance, 4)))
          throw std::runtime_error(
              "Sharp actual-provider pass statistics differ");
        auto &view = *reinterpret_cast<VertexStorageHeader *>(reference.data());
        for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id) {
          SolidPoint p;
          read_vertex(view, id, p.data(), nullptr);
          if (std::memcmp(p.data(),mesh->vertex_pool().record(id).position.data(),12))
            throw std::runtime_error(
                "Sharp actual-provider pass position bits differ");
        }
      }
    }
    if (!movedVertices)
      throw std::runtime_error(
          "Actual-provider projection never moved a vertex");
    std::cout
        << "10000 normals, 10000 source-surface queries and 180 successive "
           "actual-provider projection passes match original bits\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
