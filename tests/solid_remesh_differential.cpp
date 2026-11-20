#include "compare_original_adjacency.hpp"
#include "editing.hpp"
#include "inspection.hpp"
#include "mesh_fixtures.hpp"
#include "original_mesh.hpp"
#include "solid_remesh.hpp"
#include "stl.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
double __attribute__((ms_abi)) root(double x) { return std::sqrt(x); }
int __attribute__((ms_abi)) finite_value(double x) { return std::isfinite(x); }
void __attribute__((ms_abi)) critical(void *) {}
int main(int argc, char **argv) {
  if (argc != 2 && argc != 3)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("sqrt", &root);
    image.bind_import("_finite", &finite_value);
    image.bind_import("InitializeCriticalSection", &critical);
    image.bind_import("EnterCriticalSection", &critical);
    image.bind_import("LeaveCriticalSection", &critical);
    std::mt19937 rng(0x6d8550);
    std::uniform_real_distribution<float> value(-.7f, .7f);
    using Quality = float(__attribute__((ms_abi)) *)(
        const float *, const float *, const float *);
    unsigned candidates = 0;
    for (unsigned trial = 0; trial < 3000; ++trial) {
      Mesh mesh;
      original_test::Mesh reference(image);
      SolidPoint p[4] = {{-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0}};
      for (auto &point : p) {
        for (unsigned a = 0; a < 3; ++a)
          point[a] += value(rng);
        mesh.append_vertex(point.data());
        reference.vertex(point.data());
      }
      mesh.append_triangle(0, 1, 2);
      mesh.append_triangle(0, 2, 3);
      reference.triangle(0, 1, 2);
      reference.triangle(0, 2, 3);
      float originalQuality = image.function<Quality>(0x57e3d0)(
          p[0].data(), p[1].data(), p[2].data());
      float nativeQuality = solid_remesh_quality(p[0], p[1], p[2]);
      if (std::memcmp(&originalQuality, &nativeQuality, 4))
        throw std::runtime_error("Remesh triangle quality bits differ");
      alignas(8) std::array<std::byte, 0x500> context{};
      using Construct = void(__attribute__((ms_abi)) *)(void *);
      image.function<Construct>(0x6cf720)(context.data());
      void *source = reference.data();
      std::memcpy(context.data() + 0xc8, &source, 8);
      context[0x108] = std::byte(0); // Whole-mesh test: no region restrictions.
      float limit = trial % 3 == 0 ? 0 : trial % 3 == 1 ? .2f : 1.f;
      std::memcpy(context.data() + 0x170, &limit, 4);
      using Candidate = bool(__attribute__((ms_abi)) *)(void *, unsigned,
                                                        unsigned *, unsigned *);
      for (unsigned face = 0; face < 2; ++face) {
        unsigned edge, opposite[2];
        bool accepted = image.function<Candidate>(0x6d8550)(
            context.data(), face, &edge, opposite);
        auto native = solid_remesh_flip_candidate(mesh, face, limit);
        if (accepted != bool(native))
          throw std::runtime_error("Remesh flip eligibility differs at " +
                                   std::to_string(trial) + " face " +
                                   std::to_string(face));
        if (accepted) {
          ++candidates;
          original_test::Mesh mutated(image);
          for (const auto &point : p)
            mutated.vertex(point.data());
          mutated.triangle(0, 1, 2);
          mutated.triangle(0, 2, 3);
          using Flip =
              bool(__attribute__((ms_abi)) *)(void *, unsigned, void *);
          if (!image.function<Flip>(0x5c88a0)(mutated.data(), edge, nullptr))
            throw std::runtime_error(
                "Original accepted candidate could not flip");
          auto flipped = solid_remesh_apply_flip(mesh, edge);
          auto local = copy_mesh(mesh);
          const auto *vertex_address = &local->vertex_pool().record(0);
          const auto *face_address = &local->triangle_pool().record(0);
          auto edge_extent = local->edge_pool().extent();
          solid_remesh_flip_in_place(*local, edge);
          if (vertex_address != &local->vertex_pool().record(0) ||
              face_address != &local->triangle_pool().record(0) ||
              edge_extent != local->edge_pool().extent())
            throw std::runtime_error(
                "Local flip relocated records or grew edge storage");
          original_test::compare_adjacency(mutated.data(), *local, {0, 1, 2, 3},
                                           {0, 1});
          auto &edge_pool = *reinterpret_cast<const PoolState<EdgeRecord> *>(
              static_cast<const std::byte *>(mutated.data()) + 0x1a0);
          if (edge_pool.free_head != local->edge_pool().state().free_head ||
              edge_pool.live_count != local->edge_pool().state().live_count)
            throw std::runtime_error("Local flip edge pool counts differ");
          for (unsigned id = 0; id < edge_extent; ++id) {
            const auto &a = edge_pool.begin[id / edge_pool.block_size]
                                .records[id % edge_pool.block_size];
            const auto &b = local->edge_pool().record(id);
            if (a.vertices != b.vertices || a.triangles != b.triangles)
              throw std::runtime_error(
                  "Local flip edge storage identity differs");
          }
          const auto &view =
              *reinterpret_cast<VertexStorageHeader *>(mutated.data());
          for (unsigned id = 0; id < 2; ++id) {
            std::array<unsigned, 3> f;
            read_triangle(view, id, f.data());
            if (f != local->triangle_pool().record(id).vertices)
              throw std::runtime_error("Local flip triangle rotation differs");
            if (f != flipped.mesh->triangle_pool()
                         .record(flipped.face_ids.at(id))
                         .vertices)
              throw std::runtime_error(
                  "Original/native flip triangle rotation differs");
          }
          for (unsigned id = 0; id < 4; ++id) {
            SolidPoint point;
            read_vertex(view, id, point.data(), nullptr);
            if (std::memcmp(point.data(),
                            flipped.mesh->vertex_pool()
                                .record(flipped.vertex_ids.at(id))
                                .position.data(),
                            12))
              throw std::runtime_error("Edge flip moved a vertex");
          }

          if (native->edge != edge ||
              native->opposite !=
                  std::array<unsigned, 2>{opposite[0], opposite[1]})
            throw std::runtime_error("Remesh flip identities differ");
        }
      }
      for (void *q : original_test::allocations)
        std::free(q);
      original_test::allocations.clear();
    }
    if (!candidates)
      throw std::runtime_error("No accepted flip candidates");
    auto cube = fixtures::cube();
    cube->vertex_pool().record(0).auxiliary[0] = .25f;
    original_test::Mesh closedOriginal(image);
    for (unsigned id = 0; id < cube->vertex_pool().extent(); ++id)
      closedOriginal.vertex(cube->vertex_pool().record(id).position.data());
    for (unsigned id = 0; id < cube->triangle_pool().extent(); ++id) {
      const auto &f = cube->triangle_pool().record(id).vertices;
      closedOriginal.triangle(f[0], f[1], f[2]);
    }
    alignas(8) std::array<std::byte, 0x500> closedContext{};
    using Construct = void(__attribute__((ms_abi)) *)(void *);
    image.function<Construct>(0x6cf720)(closedContext.data());
    void *closedSource = closedOriginal.data();
    std::memcpy(closedContext.data() + 0xc8, &closedSource, 8);
    closedContext[0x108] = std::byte(0);
    using Candidate = bool(__attribute__((ms_abi)) *)(void *, unsigned,
                                                      unsigned *, unsigned *);
    using Flip = bool(__attribute__((ms_abi)) *)(void *, unsigned, void *);
    for (unsigned step = 0; step < 4; ++step) {
      unsigned originalEdge, opposite[2];
      if (!image.function<Candidate>(0x6d8550)(closedContext.data(), 0,
                                               &originalEdge, opposite))
        throw std::runtime_error("Closed original cube candidate rejected");
      auto candidate = solid_remesh_flip_candidate(*cube, 0);
      if (!candidate)
        throw std::runtime_error("Closed native cube candidate rejected");
      if (!image.function<Flip>(0x5c88a0)(closedOriginal.data(), originalEdge,
                                          nullptr))
        throw std::runtime_error("Closed original flip failed");
      auto flipped = solid_remesh_apply_flip(*cube, candidate->edge);
      const auto &view =
          *reinterpret_cast<VertexStorageHeader *>(closedOriginal.data());
      for (unsigned id = 0; id < cube->triangle_pool().extent(); ++id) {
        std::array<unsigned, 3> f;
        read_triangle(view, id, f.data());
        if (f != flipped.mesh->triangle_pool()
                     .record(flipped.face_ids.at(id))
                     .vertices)
          throw std::runtime_error("Successive closed flip triangles differ");
      }
      auto report = inspect_mesh(*flipped.mesh);
      if (!report.volume_reliable || report.components != 1 ||
          std::abs(report.signed_volume - 1) > 1e-12 ||
          std::abs(report.surface_area - 6) > 1e-12)
        throw std::runtime_error(
            "Closed flip changed cube geometry/topology: volume " +
            std::to_string(report.signed_volume) + " area " +
            std::to_string(report.surface_area) + " boundaries " +
            std::to_string(report.boundary_count) + " nonmanifold " +
            std::to_string(report.nonmanifold_edges));
      if (flipped.mesh->vertex_pool()
              .record(flipped.vertex_ids.at(0))
              .auxiliary[0] != .25f)
        throw std::runtime_error("Flip lost vertex attributes");
      cube = std::move(flipped.mesh);
    }
    if (argc == 3) {
      std::ofstream out(argv[2], std::ios::binary);
      write_binary_stl(out, {cube.get()});
      if (!out)
        throw std::runtime_error("Flipped cube export failed");
    }
    std::cout
        << "3000 quality values and 6000 flip decisions match original "
           "bits and identities; "
        << candidates
        << " accepted and applied; four successive closed-cube flips match\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
