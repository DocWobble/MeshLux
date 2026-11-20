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
int __attribute__((ms_abi)) finite_value(double x) { return std::isfinite(x); }
void __attribute__((ms_abi)) critical(void *) {}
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
    unsigned cases = 0, applied = 0, old_edge_rejections = 0,
             new_diagonal_rejections = 0;
    for (unsigned shape : {0u, 1u})
      for (float maximum : {.1f, .2f, .5f, 1.f, 2.f})
        for (float threshold : {0.f, .75f, 1.1f}) {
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
            float length = std::sqrt((v.position[0] * v.position[0] +
                                      v.position[1] * v.position[1]) +
                                     v.position[2] * v.position[2]);
            for (unsigned a = 0; a < 3; ++a)
              v.normal[a] = v.position[a] / length;
          }
          original_test::Mesh original(image);
          for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id) {
            original.vertex(mesh->vertex_pool().record(id).position.data());
            auto &view =
                *reinterpret_cast<VertexStorageHeader *>(original.data());
            auto &v =
                const_cast<VertexRecord &>(view.blocks[id / view.block_size]
                                               .records[id % view.block_size]);
            v.normal = mesh->vertex_pool().record(id).normal;
          }
          for (unsigned id = 0; id < mesh->triangle_pool().extent(); ++id) {
            const auto &f = mesh->triangle_pool().record(id).vertices;
            original.triangle(f[0], f[1], f[2]);
          }
          alignas(8) std::array<std::byte, 0x500> context{};
          using Construct = void(__attribute__((ms_abi)) *)(void *);
          using Insert = void(__attribute__((ms_abi)) *)(
              void *, void *, unsigned, const unsigned *);
          image.function<Construct>(0x6cf720)(context.data());
          void *source = original.data();
          std::memcpy(context.data() + 0xc8, &source, 8);
          std::memcpy(context.data() + 0x170, &maximum, 4);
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
            image.function<Insert>(0x15fd40)(context.data() + 0x1b8, out, 0,
                                             &i);
          }
          for (unsigned i = 0; i < mesh->vertex_pool().extent(); ++i) {
            uintptr_t out[2];
            image.function<Insert>(0x15fd40)(context.data() + 0x1a8, out, 0,
                                             &i);
          }
          auto constraints = solid_remesh_constraints(*mesh, threshold);
          std::array<void *, 2> original_constraints{};
          using Build =
              void *(__attribute__((ms_abi)) *)(void *, void *, float);
          image.function<Build>(0x6d5030)(original_constraints.data(),
                                          original.data(), threshold);
          using Install = void(__attribute__((ms_abi)) *)(void *, void *);
          image.function<Install>(0x6d2e10)(context.data(),
                                            original_constraints.data());
          using Pass = void(__attribute__((ms_abi)) *)(void *);
          for (unsigned pass = 0; pass < 3; ++pass) {
            for (unsigned face = 0; face < mesh->triangle_pool().extent();
                 ++face) {
              auto plain = solid_remesh_flip_candidate(*mesh, face, maximum);
              if (plain) {
                bool old = constraints.contains(plain->endpoints[0],
                                                plain->endpoints[1]);
                old_edge_rejections += old;
                new_diagonal_rejections +=
                    !old && constraints.has_vertex(plain->opposite[0]) &&
                    constraints.has_vertex(plain->opposite[1]);
              }
              using Candidate = bool(__attribute__((ms_abi)) *)(
                  void *, unsigned, unsigned *, unsigned *);
              unsigned edge = ~0u, opposite[2] = {~0u, ~0u};
              bool original_candidate = image.function<Candidate>(0x6d8550)(
                  context.data(), face, &edge, opposite);
              auto native_candidate = solid_remesh_flip_candidate(
                  *mesh, face, maximum, &constraints);
              if (original_candidate != bool(native_candidate))
                throw std::runtime_error("Constrained flip candidate differs");
            }
            image.function<Pass>(0x6d59f0)(context.data());
            auto native =
                solid_remesh_flip_pass(*mesh, maximum, {}, &constraints);
            const auto &view =
                *reinterpret_cast<VertexStorageHeader *>(original.data());
            if (vertex_storage_extent(view) !=
                    native.mesh->vertex_pool().extent() ||
                triangle_storage_extent(view) !=
                    native.mesh->triangle_pool().extent())
              throw std::runtime_error(
                  "Flip pass counts differ at " + std::to_string(cases) +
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
                  std::cerr << p[a] << "/" << v.position[a] << " normal "
                            << n[a] << "/" << v.normal[a] << "\n";
                throw std::runtime_error("Flip pass vertex bits differ at " +
                                         std::to_string(cases) + " vertex " +
                                         std::to_string(id));
              }
            }
            for (unsigned id = 0; id < triangle_storage_extent(view); ++id) {
              unsigned f[3];
              read_triangle(view, id, f);
              if (std::memcmp(
                      f,
                      native.mesh->triangle_pool().record(id).vertices.data(),
                      12))
                throw std::runtime_error(
                    "Flip pass triangle order differs at " +
                    std::to_string(cases));
            }
            using EdgeQuery =
                bool(__attribute__((ms_abi)) *)(void *, unsigned, unsigned);
            for (unsigned a = 0; a < native.mesh->vertex_pool().extent(); ++a)
              for (unsigned b = 0; b < native.mesh->vertex_pool().extent(); ++b)
                if (image.function<EdgeQuery>(0x6c8550)(original_constraints[0],
                                                        a, b) !=
                    constraints.contains(a, b))
                  throw std::runtime_error("Flip pass changed feature graph");
            applied += native.applied;
            mesh = std::move(native.mesh);
            ++cases;
          }
          for (void *p : original_test::allocations)
            std::free(p);
          original_test::allocations.clear();
        }
    if (!old_edge_rejections || !new_diagonal_rejections)
      throw std::runtime_error(
          "Both constraint rejection rules must be exercised");
    std::cout << old_edge_rejections << " old-edge and "
              << new_diagonal_rejections << " new-diagonal rejections\n";
    if (!applied)
      throw std::runtime_error("No flips exercised");
    std::cout << applied << " flips applied\n";
    auto cube = fixtures::cube();
    unsigned checks = 0;
    bool cancelled = false;
    try {
      solid_remesh_flip_pass(*cube, .2f, [&] { return ++checks > 14; });
    } catch (const std::runtime_error &e) {
      cancelled = std::string(e.what()).find("cancelled") != std::string::npos;
    }
    if (!cancelled || cube->triangle_pool().extent() != 12)
      throw std::runtime_error(
          "Flip-pass cancellation/source integrity failed");
    for (unsigned pass = 0; pass < 3; ++pass) {
      auto next = solid_remesh_flip_pass(*cube);
      cube = std::move(next.mesh);
    }
    if (argc == 3) {
      std::ofstream out(argv[2], std::ios::binary);
      write_binary_stl(out, {cube.get()});
      if (!out)
        throw std::runtime_error("Flip-pass export failed");
    }
    std::cout
        << cases
        << " successive original/native constrained mode-0 flip passes match "
           "geometry bits and order\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
