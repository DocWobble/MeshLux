#include "editing.hpp"
#include "mesh_fixtures.hpp"
#include "original_mesh.hpp"
#include "solid_relax.hpp"
#include <cmath>
#include <iostream>
using namespace meshmixer::recovered;
long long __attribute__((ms_abi)) fixed_time(void *) { return 0; }
void __attribute__((ms_abi)) seed(unsigned) {}
double __attribute__((ms_abi)) root(double x) { return std::sqrt(x); }
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("sqrt", &root);
    image.bind_import("_time64", &fixed_time);
    image.bind_import("srand", &seed);
    unsigned cases = 0;
    for (unsigned shape : {0u, 1u, 2u, 3u})
      for (unsigned iterations : {0u, 1u, 3u, 7u})
        for (float strength : {.3f, -.2f, 1.f}) {
          auto mesh = fixtures::cube(.31f, -.27f, .17f, 1.7f);
          if (shape >= 2) {
            mesh = std::make_unique<Mesh>();
            float top[3] = {.1f, .2f, 1.7f}, bottom[3] = {-.2f, .05f, -1.3f};
            mesh->append_vertex(top);
            mesh->append_vertex(bottom);
            for (unsigned i = 0; i < 24; ++i) {
              float angle = float(i) * .2617994f;
              float p[3] = {std::cos(angle) * (1 + .03f * i), std::sin(angle),
                            .07f * float(i % 3)};
              mesh->append_vertex(p);
            }
            for (unsigned i = 0; i < 24; ++i) {
              unsigned j = (i + 1) % 24;
              mesh->append_triangle(0, 2 + i, 2 + j);
              mesh->append_triangle(1, 2 + j, 2 + i);
            }
          }
          if (shape == 1)
            mesh = copy_mesh(*mesh, {4, 5});
          if (shape == 3)
            mesh = copy_mesh(*mesh, {0});
          original_test::Mesh original(image);
          for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id)
            original.vertex(mesh->vertex_pool().record(id).position.data());
          for (unsigned id = 0; id < mesh->triangle_pool().extent(); ++id) {
            auto &f = mesh->triangle_pool().record(id).vertices;
            original.triangle(f[0], f[1], f[2]);
          }
          alignas(8) std::array<std::byte, 0x70> smoother{};
          using Construct = void(__attribute__((ms_abi)) *)(void *);
          using Set = void(__attribute__((ms_abi)) *)(void *, void *);
          using Run = void(__attribute__((ms_abi)) *)(void *, unsigned, float);
          image.function<Construct>(0x75e740)(smoother.data());
          image.function<Set>(0x75f420)(smoother.data(), original.data());
          image.function<Run>(0x75ea60)(smoother.data(), iterations, strength);
          solid_uniform_relax(*mesh, iterations, strength);
          auto &view =
              *reinterpret_cast<VertexStorageHeader *>(original.data());
          for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id) {
            float p[3];
            read_vertex(view, id, p, nullptr);
            if (std::memcmp(p, mesh->vertex_pool().record(id).position.data(),
                            12))
              throw std::runtime_error(
                  "Original/native smoothing bits differ at case " +
                  std::to_string(cases) + " vertex " + std::to_string(id));
          }
          ++cases;
          for (void *p : original_test::allocations)
            std::free(p);
          original_test::allocations.clear();
        }
    std::cout
        << cases
        << " original/native uniform relaxation runs match position bits\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
