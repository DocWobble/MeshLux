#include "inspection.hpp"
#include "mesh_fixtures.hpp"
#include "original_mesh.hpp"
#include "solid_remesh.hpp"
#include "stl.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
using namespace meshmixer::recovered;
double __attribute__((ms_abi)) root(double x) { return std::sqrt(x); }
float __attribute__((ms_abi)) root_float(float x) { return std::sqrt(x); }
void __attribute__((ms_abi)) critical(void *) {}
int __attribute__((ms_abi)) finite_value(double x) { return std::isfinite(x); }
int main(int argc, char **argv) {
  if (argc != 2 && argc != 3)
    return 2;
  try {
    original_test::Image image(argv[1]);
    static float nan = std::numeric_limits<float>::quiet_NaN();
    image.bind_import("_FNan", &nan);
    image.bind_import("sqrt", &root);
    image.bind_import("_finite", &finite_value);
    image.bind_import("sqrtf", &root_float);
    image.bind_import("InitializeCriticalSection", &critical);
    image.bind_import("EnterCriticalSection", &critical);
    image.bind_import("LeaveCriticalSection", &critical);
    unsigned cases = 0;
    for (unsigned shape : {0u, 1u})
      for (float maximum : {.4f, .9f, 1.f, 1.3f, 1.5f}) {
        auto mesh = fixtures::cube(.31f, -.27f, .17f, 1.7f);
        if (shape == 1) {
          mesh = std::make_unique<Mesh>();
          float top[3] = {.1f, .2f, 1.2f}, bottom[3] = {-.2f, .05f, -1.1f};
          mesh->append_vertex(top);
          mesh->append_vertex(bottom);
          for (unsigned i = 0; i < 12; ++i) {
            float angle = float(i) * .5235988f;
            float p[3] = {std::cos(angle) * (1 + .015f * i), std::sin(angle),
                          .03f * float(i % 3)};
            mesh->append_vertex(p);
          }
          for (unsigned i = 0; i < 12; ++i) {
            unsigned j = (i + 1) % 12;
            mesh->append_triangle(0, 2 + i, 2 + j);
            mesh->append_triangle(1, 2 + j, 2 + i);
          }
        }
        for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id) {
          auto &v = mesh->vertex_pool().record(id);
          float length = std::sqrt(
              (v.position[0] * v.position[0] + v.position[1] * v.position[1]) +
              v.position[2] * v.position[2]);
          for (unsigned a = 0; a < 3; ++a)
            v.normal[a] = v.position[a] / length;
        }
        original_test::Mesh original(image);
        for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id) {
          original.vertex(mesh->vertex_pool().record(id).position.data());
          auto &view =
              *reinterpret_cast<VertexStorageHeader *>(original.data());
          auto &v = const_cast<VertexRecord &>(
              view.blocks[id / view.block_size].records[id % view.block_size]);
          v.normal = mesh->vertex_pool().record(id).normal;
        }
        for (unsigned id = 0; id < mesh->triangle_pool().extent(); ++id) {
          const auto &f = mesh->triangle_pool().record(id).vertices;
          original.triangle(f[0], f[1], f[2]);
        }
        alignas(8) std::array<std::byte, 0x500> context{};
        using Construct = void(__attribute__((ms_abi)) *)(void *);
        using Insert = void(__attribute__((ms_abi)) *)(void *, void *, unsigned,
                                                       const unsigned *);
        image.function<Construct>(0x6cf720)(context.data());
        void *source = original.data();
        std::memcpy(context.data() + 0xc8, &source, 8);
        std::memcpy(context.data() + 0x178, &maximum, 4);
        unsigned linear = 0;
        std::memcpy(context.data() + 0x118, &linear, 4);
        auto *faces =
            static_cast<unsigned *>(original_test::allocate(4096 * 4));
        for (unsigned i = 0; i < mesh->triangle_pool().extent(); ++i)
          faces[i] = i;
        unsigned *end = faces + mesh->triangle_pool().extent(),
                 *capacity = faces + 4096;
        std::memcpy(context.data() + 0x238, &faces, 8);
        std::memcpy(context.data() + 0x240, &end, 8);
        std::memcpy(context.data() + 0x248, &capacity, 8);
        for (unsigned i = 0; i < mesh->triangle_pool().extent(); ++i) {
          uintptr_t out[2];
          image.function<Insert>(0x15fd40)(context.data() + 0x1b8, out, 0, &i);
        }
        for (unsigned i = 0; i < mesh->vertex_pool().extent(); ++i) {
          uintptr_t out[2];
          image.function<Insert>(0x15fd40)(context.data() + 0x1a8, out, 0, &i);
        }
        auto constraints = solid_remesh_constraints(*mesh, .75f);
        std::array<void *, 2> original_constraints{};
        using Build = void *(__attribute__((ms_abi)) *)(void *, void *, float);
        image.function<Build>(0x6d5030)(original_constraints.data(),
                                        original.data(), .75f);
        using Install = void(__attribute__((ms_abi)) *)(void *, void *);
        image.function<Install>(0x6d2e10)(context.data(),
                                          original_constraints.data());
        using Pass = void(__attribute__((ms_abi)) *)(void *);
        for (unsigned pass = 0; pass < 3; ++pass) {
          image.function<Pass>(0x6d5ba0)(context.data());
          auto native =
              solid_remesh_split_pass(*mesh, maximum, 10000, {}, &constraints);
          const auto &view =
              *reinterpret_cast<VertexStorageHeader *>(original.data());
          if (vertex_storage_extent(view) !=
                  native.mesh->vertex_pool().extent() ||
              triangle_storage_extent(view) !=
                  native.mesh->triangle_pool().extent())
            throw std::runtime_error(
                "Split pass counts differ at " + std::to_string(cases) +
                " original vertices " +
                std::to_string(vertex_storage_extent(view)) + " native " +
                std::to_string(native.mesh->vertex_pool().extent()));
          for (unsigned id = 0; id < vertex_storage_extent(view); ++id) {
            float p[3], n[3];
            read_vertex(view, id, p, n);
            const auto &v = native.mesh->vertex_pool().record(id);
            if (std::memcmp(p, v.position.data(), 12) ||
                std::memcmp(n, v.normal.data(), 12)) {
              for (unsigned a = 0; a < 3; ++a)
                std::cerr << p[a] << "/" << v.position[a] << " normal " << n[a]
                          << "/" << v.normal[a] << "\n";
              for (auto e : native.split_edges)
                std::cerr << e[0] << "," << e[1] << " ";
              std::cerr << "\n";
              throw std::runtime_error("Split pass vertex bits differ at " +
                                       std::to_string(cases) + " vertex " +
                                       std::to_string(id));
            }
          }
          for (unsigned id = 0; id < triangle_storage_extent(view); ++id) {
            unsigned f[3];
            read_triangle(view, id, f);
            if (std::memcmp(
                    f, native.mesh->triangle_pool().record(id).vertices.data(),
                    12))
              throw std::runtime_error("Split pass triangle order differs at " +
                                       std::to_string(cases));
          }
          using EdgeQuery =
              bool(__attribute__((ms_abi)) *)(void *, unsigned, unsigned);
          using VertexQuery = bool(__attribute__((ms_abi)) *)(void *, unsigned);
          for (unsigned id = 0; id < native.mesh->vertex_pool().extent(); ++id)
            if (image.function<VertexQuery>(0x6c87b0)(original_constraints[0],
                                                      id) !=
                native.constraints.has_vertex(id))
              throw std::runtime_error("Split-pass feature vertex differs");
          for (unsigned id = 0; id < native.mesh->edge_pool().extent(); ++id) {
            auto e = native.mesh->edge_pool().record(id).vertices;
            if (image.function<EdgeQuery>(0x6c8550)(original_constraints[0],
                                                    e[0], e[1]) !=
                native.constraints.contains(e[0], e[1]))
              throw std::runtime_error("Split-pass feature edge differs");
          }
          for (auto e : native.split_edges)
            if (image.function<EdgeQuery>(0x6c8550)(original_constraints[0],
                                                    e[0], e[1]) ||
                native.constraints.contains(e[0], e[1]))
              throw std::runtime_error(
                  "Split-pass retained stale feature edge");
          constraints = std::move(native.constraints);
          mesh = std::move(native.mesh);
          ++cases;
        }
        for (void *p : original_test::allocations)
          std::free(p);
        original_test::allocations.clear();
      }
    auto cube = fixtures::cube();
    bool limited = false;
    try {
      solid_remesh_split_pass(*cube, .6f, 13);
    } catch (const std::runtime_error &e) {
      limited =
          std::string(e.what()).find("triangle budget") != std::string::npos;
    }
    if (!limited)
      throw std::runtime_error("Split pass ignored triangle budget");
    unsigned checks = 0;
    bool cancelled = false;
    try {
      solid_remesh_split_pass(*cube, .6f, 10000, [&] { return ++checks > 25; });
    } catch (const std::runtime_error &e) {
      cancelled = std::string(e.what()).find("cancelled") != std::string::npos;
    }
    if (!cancelled || cube->triangle_pool().extent() != 12 ||
        cube->vertex_pool().extent() != 8)
      throw std::runtime_error(
          "Split-pass cancellation/source integrity failed");
    for (unsigned pass = 0; pass < 3; ++pass) {
      auto next = solid_remesh_split_pass(*cube, .6f, 10000);
      cube = std::move(next.mesh);
      auto report = inspect_mesh(*cube);
      if (!report.volume_reliable || report.components != 1 ||
          std::abs(report.signed_volume - 1) > 1e-12 ||
          std::abs(report.surface_area - 6) > 1e-12)
        throw std::runtime_error(
            "Whole split pass changed cube geometry/topology");
    }
    if (argc == 3) {
      std::ofstream out(argv[2], std::ios::binary);
      write_binary_stl(out, {cube.get()});
      if (!out)
        throw std::runtime_error("Split-pass export failed");
    }
    std::cout << cases
              << " successive original/native constrained split passes match "
                 "geometry bits and order\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
