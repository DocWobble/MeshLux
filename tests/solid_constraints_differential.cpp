#include "mesh_fixtures.hpp"
#include "original_mesh.hpp"
#include "solid_remesh.hpp"
#include <cmath>
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
double __attribute__((ms_abi)) root(double x) { return std::sqrt(x); }
int __attribute__((ms_abi)) finite_value(double x) { return std::isfinite(x); }
void __attribute__((ms_abi)) critical(void *) {}
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("sqrt", &root);
    image.bind_import("_finite", &finite_value);
    image.bind_import("InitializeCriticalSection", &critical);
    image.bind_import("EnterCriticalSection", &critical);
    image.bind_import("LeaveCriticalSection", &critical);
    std::mt19937 random(0x6d5030);
    std::uniform_real_distribution<float> perturb(-.05f, .05f);
    unsigned queries = 0, present = 0, vertices = 0, junctions = 0, changed = 0;
    for (unsigned trial = 0; trial < 600; ++trial) {
      auto source = fixtures::cube();
      if (trial % 3 == 1) {
        source = std::make_unique<Mesh>();
        float angle = float(trial % 31) * .10471976f;
        for (SolidPoint p :
             {SolidPoint{0, 0, 0}, SolidPoint{1, 0, 0}, SolidPoint{0, 1, 0},
              SolidPoint{0, -std::cos(angle), std::sin(angle)}})
          source->append_vertex(p.data());
        source->append_triangle(0, 1, 2);
        source->append_triangle(1, 0, 3);
      } else if (trial % 3 == 2) {
        source = std::make_unique<Mesh>();
        for (SolidPoint p :
             {SolidPoint{0, 0, 1}, SolidPoint{0, 0, -1}, SolidPoint{1, 0, 0},
              SolidPoint{0, 1, 0}, SolidPoint{-1, 0, 0}, SolidPoint{0, -1, 0}})
          source->append_vertex(p.data());
        for (unsigned i = 0; i < 4; ++i) {
          unsigned j = (i + 1) % 4;
          source->append_triangle(0, 2 + i, 2 + j);
          source->append_triangle(1, 2 + j, 2 + i);
        }
      }
      original_test::Mesh original(image);
      for (unsigned id = 0; id < source->vertex_pool().extent(); ++id) {
        auto &v = source->vertex_pool().record(id);
        if (trial % 2)
          for (float &p : v.position)
            p += perturb(random);
        original.vertex(v.position.data());
      }
      for (unsigned id = 0; id < source->triangle_pool().extent(); ++id) {
        auto f = source->triangle_pool().record(id).vertices;
        original.triangle(f[0], f[1], f[2]);
      }
      float threshold = std::array<float, 6>{
          -1.f, 0.f, .25f, .75f, 1.f, 1.1f}[(trial / 3) % 6];
      auto native = solid_remesh_constraints(*source, threshold);
      using Build = void *(__attribute__((ms_abi)) *)(void *, void *, float);
      std::array<void *, 2> constraints{};
      image.function<Build>(0x6d5030)(constraints.data(), original.data(),
                                      threshold);
      using Edge = bool(__attribute__((ms_abi)) *)(void *, unsigned, unsigned);
      using Vertex = bool(__attribute__((ms_abi)) *)(void *, unsigned);
      alignas(8) std::array<std::byte, 0x240> context{};
      void *begin = constraints.data(), *end = constraints.data() + 2;
      std::memcpy(context.data() + 0x218, &begin, 8);
      std::memcpy(context.data() + 0x220, &end, 8);
      for (unsigned a = 0; a < source->vertex_pool().extent(); ++a) {
        bool v = image.function<Vertex>(0x6c87b0)(constraints[0], a);
        bool j = image.function<Vertex>(0x6def80)(context.data(), a);
        if (v != native.has_vertex(a) || j != native.junction(a))
          throw std::runtime_error(
              "Constraint vertex policy differs trial " +
              std::to_string(trial) + " vertex " + std::to_string(a) +
              " original " + std::to_string(v) + "," + std::to_string(j) +
              " native " + std::to_string(native.has_vertex(a)) + "," +
              std::to_string(native.junction(a)));
        vertices += v;
        junctions += j;
        for (unsigned b = 0; b < source->vertex_pool().extent(); ++b) {
          bool ref = image.function<Edge>(0x6c8550)(constraints[0], a, b);
          if (ref != native.contains(a, b))
            throw std::runtime_error("Constraint edge differs trial " +
                                     std::to_string(trial));
          ++queries;
          present += ref;
        }
      }
      if (trial % 3 != 1) {
        alignas(8) std::array<std::byte, 0x500> smooth_context{};
        using Construct = void(__attribute__((ms_abi)) *)(void *);
        image.function<Construct>(0x6cf720)(smooth_context.data());
        void *mesh = original.data();
        std::memcpy(smooth_context.data() + 0xc8, &mesh, 8);
        float strength = .01f;
        std::memcpy(smooth_context.data() + 0x11c, &strength, 4);
        using Insert = void(__attribute__((ms_abi)) *)(void *, void *, unsigned,
                                                       const unsigned *);
        for (unsigned id = 0; id < source->vertex_pool().extent(); ++id) {
          uintptr_t out[2];
          image.function<Insert>(0x15fd40)(smooth_context.data() + 0x1a8, out,
                                           0, &id);
        }
        using Install = void(__attribute__((ms_abi)) *)(void *, void *);
        image.function<Install>(0x6d2e10)(smooth_context.data(),
                                          constraints.data());
        using Smooth = void(__attribute__((ms_abi)) *)(void *, unsigned, bool);
        image.function<Smooth>(0x6d6230)(smooth_context.data(), 1, false);
        auto result =
            solid_remesh_smooth_pass(*source, 1, strength, {}, &native);
        auto &view = *reinterpret_cast<VertexStorageHeader *>(original.data());
        for (unsigned id = 0; id < source->vertex_pool().extent(); ++id) {
          float p[3];
          read_vertex(view, id, p, nullptr);
          if (std::memcmp(p, result->vertex_pool().record(id).position.data(),
                          12))
            throw std::runtime_error("Constrained smoothing differs trial " +
                                     std::to_string(trial));
        }
      }
      for (unsigned step = 0; step < 10; ++step) {
        const auto before = native.edges;
        unsigned count = source->vertex_pool().extent() + step + 1;
        if (step % 2 == 0) {
          unsigned a = 0, b = 1;
          if (!native.edges.empty()) {
            auto edge = *native.edges.begin();
            a = edge[0];
            b = edge[1];
          }
          unsigned inserted = count - 1;
          using Split = void(__attribute__((ms_abi)) *)(void *, unsigned,
                                                        unsigned, unsigned);
          image.function<Split>(0x6c8620)(constraints[0], a, b, inserted);
          native.split(a, b, inserted);
        } else {
          unsigned removed = count - 2,
                   retained = trial % source->vertex_pool().extent();
          using Collapse =
              void(__attribute__((ms_abi)) *)(void *, unsigned, unsigned);
          image.function<Collapse>(0x6c7e20)(constraints[0], removed, retained);
          native.collapse(removed, retained);
        }
        changed += native.edges != before;
        for (unsigned a = 0; a < count; ++a) {
          if (image.function<Vertex>(0x6c87b0)(constraints[0], a) !=
                  native.has_vertex(a) ||
              image.function<Vertex>(0x6def80)(context.data(), a) !=
                  native.junction(a))
            throw std::runtime_error(
                "Updated constraint vertex policy differs");
          for (unsigned b = 0; b < count; ++b)
            if (image.function<Edge>(0x6c8550)(constraints[0], a, b) !=
                native.contains(a, b))
              throw std::runtime_error("Updated constraint edge differs");
        }
      }
      for (void *p : original_test::allocations)
        std::free(p);
      original_test::allocations.clear();
    }
    if (!present || !junctions || !changed)
      throw std::runtime_error("Missing constrained cases");
    std::cout << queries << " directed edge queries match, " << present
              << " constrained; " << vertices << " vertex memberships and "
              << junctions << " junctions; 6000 sequential operations match ("
              << changed << " graph changes)\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
