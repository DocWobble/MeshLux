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
int main(int argc, char **argv) {
  if (argc != 2 && argc != 3)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("sqrt", &root);
    image.bind_import("_finite", &finite_value);
    std::mt19937 rng(0x5d14c0);
    std::uniform_real_distribution<float> random(-4, 4);
    using Blend = float(__attribute__((ms_abi)) *)(const float *, const float *,
                                                   const float *, const float *,
                                                   float, float *, float *);
    for (unsigned i = 0; i < 10000; ++i) {
      SolidPoint a, b, na, nb;
      for (unsigned k = 0; k < 3; ++k) {
        a[k] = random(rng);
        b[k] = random(rng);
        na[k] = random(rng);
        nb[k] = random(rng);
      }
      if (i % 13 == 0)
        for (unsigned k = 0; k < 3; ++k)
          nb[k] = -na[k];
      float t = i % 3 == 0 ? .5f : random(rng);
      SolidRemeshSample ref;
      ref.normal_length = image.function<Blend>(0x6da490)(
          a.data(), b.data(), na.data(), nb.data(), t, ref.position.data(),
          ref.normal.data());
      auto native = solid_remesh_linear_sample(a, b, na, nb, t);
      if (std::memcmp(ref.position.data(), native.position.data(), 12) ||
          std::memcmp(ref.normal.data(), native.normal.data(), 12) ||
          std::memcmp(&ref.normal_length, &native.normal_length, 4))
        throw std::runtime_error("Split placement arithmetic differs");
      ref.normal_length = image.function<Blend>(0x6da950)(
          a.data(), b.data(), na.data(), nb.data(), t, ref.position.data(),
          ref.normal.data());
      native = solid_remesh_curved_sample(a, b, na, nb, t);
      if (std::memcmp(ref.position.data(), native.position.data(), 12) ||
          std::memcmp(ref.normal.data(), native.normal.data(), 12) ||
          std::memcmp(&ref.normal_length, &native.normal_length, 4))
        throw std::runtime_error("Curved placement arithmetic differs trial " +
                                 std::to_string(i));
    }
    unsigned applied = 0, rejected = 0;
    using Split =
        bool(__attribute__((ms_abi)) *)(void *, unsigned, void *, bool, void *);
    for (unsigned trial = 0; trial < 2000; ++trial) {
      auto source = fixtures::cube();
      if (trial % 3 != 0) {
        source = std::make_unique<Mesh>();
        for (SolidPoint p : {SolidPoint{0, 0, 0}, SolidPoint{1, 0, 0},
                             SolidPoint{1, 1, 0}, SolidPoint{0, 1, 0}})
          source->append_vertex(p.data());
        source->append_triangle(0, 1, 2);
        source->append_triangle(0, 2, 3);
      }
      original_test::Mesh original(image);
      for (unsigned id = 0; id < source->vertex_pool().extent(); ++id) {
        auto &v = source->vertex_pool().record(id);
        for (float &p : v.position)
          p += random(rng) * .01f;
        for (float &n : v.normal)
          n = random(rng);
        for (float &c : v.auxiliary)
          c = random(rng);
        float unknown[2] = {random(rng), random(rng)};
        std::memcpy(v.unknown32.data(), unknown, 8);
        if (trial % 17 == 0)
          v.normal = {0, 0, 0};
        original.vertex(v.position.data());
        auto &view = *reinterpret_cast<VertexStorageHeader *>(original.data());
        auto &record = const_cast<VertexRecord &>(
            view.blocks[id / view.block_size].records[id % view.block_size]);
        record.normal = v.normal;
        record.auxiliary = v.auxiliary;
        record.unknown32 = v.unknown32;
        record.flags = v.flags;
      }
      for (unsigned id = 0; id < source->triangle_pool().extent(); ++id) {
        auto &face = source->triangle_pool().record(id);
        unsigned group = (trial + id) % 11;
        std::memcpy(face.unknown_tail.data() + 4, &group, 4);
        auto &f = face.vertices;
        original.triangle(f[0], f[1], f[2]);
        auto &view = *reinterpret_cast<VertexStorageHeader *>(original.data());
        auto &copy = const_cast<TriangleRecord &>(
            view.triangle_blocks[id / view.triangle_block_size]
                .records[id % view.triangle_block_size]);
        copy.unknown_tail = face.unknown_tail;
      }
      using Normal =
          void(__attribute__((ms_abi)) *)(float *, void *, unsigned, int);
      for (unsigned id = 0; id < source->vertex_pool().extent(); ++id) {
        SolidPoint expected;
        image.function<Normal>(0x5e3330)(expected.data(), original.data(), id,
                                         1);
        auto actual = solid_remesh_vertex_normal(*source, id);
        if (expected != actual)
          throw std::runtime_error(
              "Area-weighted vertex normal differs trial " +
              std::to_string(trial) + " vertex " + std::to_string(id));
      }
      unsigned edge = trial % source->edge_pool().extent();
      bool allow = trial % 2;
      alignas(8) std::array<std::byte, 0x90> info{};
      bool accepted = image.function<Split>(0x5d14c0)(
          original.data(), edge, info.data(), allow, nullptr);
      std::optional<SolidRemeshSplitResult> native;
      try {
        native.emplace(solid_remesh_apply_split(*source, edge, allow));
      } catch (const std::invalid_argument &) {
      }
      auto local = copy_mesh(*source);
      auto *vertex_address = &local->vertex_pool().record(0);
      auto *face_address = &local->triangle_pool().record(0);
      std::optional<SolidRemeshLocalSplit> local_result;
      try {
        local_result = solid_remesh_split_in_place(*local, edge, allow);
      } catch (const std::invalid_argument &) {
      }
      if (accepted != bool(local_result))
        throw std::runtime_error("Local split eligibility differs");
      if (vertex_address != &local->vertex_pool().record(0) ||
          face_address != &local->triangle_pool().record(0))
        throw std::runtime_error("Local split relocated existing records");
      if (accepted != bool(native))
        throw std::runtime_error("Split eligibility differs");
      if (accepted) {
        ++applied;
        const auto &view =
            *reinterpret_cast<VertexStorageHeader *>(original.data());
        unsigned newVertex;
        std::memcpy(&newVertex, info.data() + 0x28, 4);
        if (newVertex != native->new_vertex ||
            vertex_storage_extent(view) !=
                native->mesh->vertex_pool().extent() ||
            triangle_storage_extent(view) !=
                native->mesh->triangle_pool().extent())
          throw std::runtime_error(
              "Split counts or new vertex identity differ");
        std::vector<unsigned> vk(native->mesh->vertex_pool().extent()),
            fk(native->mesh->triangle_pool().extent());
        for (unsigned id = 0; id < vk.size(); ++id)
          vk[id] = id;
        for (unsigned id = 0; id < fk.size(); ++id)
          fk[id] = id;
        original_test::compare_adjacency(original.data(), *native->mesh, vk,
                                         fk);
        original_test::compare_adjacency(original.data(), *local, vk, fk);
        if (local_result->new_vertex != newVertex ||
            local->vertex_pool().extent() != vk.size() ||
            local->triangle_pool().extent() != fk.size())
          throw std::runtime_error("Local split allocation identity differs");
        auto &edges = *reinterpret_cast<const PoolState<EdgeRecord> *>(
            static_cast<const std::byte *>(original.data()) + 0x1a0);
        if (edges.live_count != local->edge_pool().state().live_count ||
            edges.free_head != local->edge_pool().state().free_head)
          throw std::runtime_error("Local split edge pool state differs");
        for (unsigned id = 0; id < local->edge_pool().extent(); ++id) {
          const auto &a =
              edges.begin[id / edges.block_size].records[id % edges.block_size];
          const auto &b = local->edge_pool().record(id);
          if (a.vertices != b.vertices || a.triangles != b.triangles)
            throw std::runtime_error(
                "Local split edge storage identity differs");
        }
        for (unsigned id = 0; id < vertex_storage_extent(view); ++id) {
          const auto &a =
              view.blocks[id / view.block_size].records[id % view.block_size];
          const auto &b = native->mesh->vertex_pool().record(id);
          const auto &c = local->vertex_pool().record(id);
          if (std::memcmp(a.position.data(), c.position.data(), 12) ||
              std::memcmp(a.normal.data(), c.normal.data(), 12) ||
              std::memcmp(a.auxiliary.data(), c.auxiliary.data(), 16) ||
              a.unknown32 != c.unknown32 || a.flags != c.flags)
            throw std::runtime_error("Local split vertex attributes differ");
          if (std::memcmp(a.position.data(), b.position.data(), 12) ||
              std::memcmp(a.normal.data(), b.normal.data(), 12) ||
              std::memcmp(a.auxiliary.data(), b.auxiliary.data(), 16) ||
              a.unknown32 != b.unknown32 || a.flags != b.flags)
            throw std::runtime_error(
                "Split vertex attributes differ at trial " +
                std::to_string(trial) + " vertex " + std::to_string(id));
        }
        for (unsigned id = 0; id < triangle_storage_extent(view); ++id) {
          std::array<unsigned, 3> f;
          read_triangle(view, id, f.data());
          const auto &refFace =
              view.triangle_blocks[id / view.triangle_block_size]
                  .records[id % view.triangle_block_size];
          if (refFace.unknown_tail !=
                  local->triangle_pool().record(id).unknown_tail ||
              f != local->triangle_pool().record(id).vertices)
            throw std::runtime_error("Local split face data differs");
          if (refFace.unknown_tail !=
              native->mesh->triangle_pool().record(id).unknown_tail)
            throw std::runtime_error("Split face metadata differs");
          if (f != native->mesh->triangle_pool().record(id).vertices)
            throw std::runtime_error("Split triangle order differs at " +
                                     std::to_string(trial));
        }
      } else
        ++rejected;
      for (void *p : original_test::allocations)
        std::free(p);
      original_test::allocations.clear();
    }
    if (!applied || !rejected)
      throw std::runtime_error("Split fixture did not exercise both outcomes");
    auto cube = fixtures::cube();
    original_test::Mesh reference(image);
    for (unsigned id = 0; id < cube->vertex_pool().extent(); ++id)
      reference.vertex(cube->vertex_pool().record(id).position.data());
    for (unsigned id = 0; id < cube->triangle_pool().extent(); ++id) {
      const auto &f = cube->triangle_pool().record(id).vertices;
      reference.triangle(f[0], f[1], f[2]);
    }
    using Find =
        unsigned(__attribute__((ms_abi)) *)(void *, unsigned, unsigned);
    for (unsigned step = 0; step < 8; ++step) {
      unsigned edge = (step * 7) % cube->edge_pool().extent();
      const auto endpoints = cube->edge_pool().record(edge).vertices;
      unsigned originalEdge = image.function<Find>(0x5c7e10)(
          reference.data(), endpoints[0], endpoints[1]);
      alignas(8) std::array<std::byte, 0x90> info{};
      if (!image.function<Split>(0x5d14c0)(reference.data(), originalEdge,
                                           info.data(), false, nullptr))
        throw std::runtime_error("Successive original split failed");
      auto split = solid_remesh_apply_split(*cube, edge);
      const auto &view =
          *reinterpret_cast<VertexStorageHeader *>(reference.data());
      if (vertex_storage_extent(view) != split.mesh->vertex_pool().extent() ||
          triangle_storage_extent(view) != split.mesh->triangle_pool().extent())
        throw std::runtime_error("Successive split counts differ");
      for (unsigned id = 0; id < vertex_storage_extent(view); ++id) {
        SolidPoint p;
        read_vertex(view, id, p.data(), nullptr);
        if (std::memcmp(p.data(),
                        split.mesh->vertex_pool().record(id).position.data(),
                        12))
          throw std::runtime_error("Successive split positions differ");
      }
      for (unsigned id = 0; id < triangle_storage_extent(view); ++id) {
        std::array<unsigned, 3> f;
        read_triangle(view, id, f.data());
        if (f != split.mesh->triangle_pool().record(id).vertices)
          throw std::runtime_error("Successive split triangle order differs");
      }
      auto report = inspect_mesh(*split.mesh);
      if (!report.volume_reliable || report.components != 1 ||
          std::abs(report.signed_volume - 1) > 1e-12 ||
          std::abs(report.surface_area - 6) > 1e-12)
        throw std::runtime_error(
            "Successive split changed cube geometry/topology");
      cube = std::move(split.mesh);
    }
    if (argc == 3) {
      std::ofstream out(argv[2], std::ios::binary);
      write_binary_stl(out, {cube.get()});
      if (!out)
        throw std::runtime_error("Split cube export failed");
    }
    std::cout
        << "10000 linear and 10000 curved placements, area-weighted normals, "
           "and 2000 split operations match original; "
        << applied << " applied, " << rejected
        << " rejected; eight successive cube splits match\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
