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
int __attribute__((ms_abi)) finite_double(double x) { return std::isfinite(x); }
double __attribute__((ms_abi)) root(double x) { return std::sqrt(x); }
int main(int argc, char **argv) {
  if (argc != 2 && argc != 3)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("sqrt", &root);
    image.bind_import("_finite", &finite_double);
    std::mt19937 random(0xc3030);
    std::uniform_real_distribution<float> coordinate(-1, 1);
    unsigned accepted = 0, rejected = 0, guardAccepted = 0, guardRejected = 0;
    for (unsigned trial = 0; trial < 1000; ++trial) {
      auto source = fixtures::cube();
      if (trial % 2) {
        source = std::make_unique<Mesh>();
        float a[3] = {.1f, 0, 1.1f}, b[3] = {-.1f, .1f, -1};
        source->append_vertex(a);
        source->append_vertex(b);
        unsigned ring = 3 + trial % 10;
        for (unsigned i = 0; i < ring; ++i) {
          float angle = float(i) * 6.2831853f / float(ring);
          float p[3] = {std::cos(angle), std::sin(angle), 0};
          source->append_vertex(p);
        }
        for (unsigned i = 0; i < ring; ++i) {
          unsigned j = (i + 1) % ring;
          source->append_triangle(0, 2 + i, 2 + j);
          source->append_triangle(1, 2 + j, 2 + i);
        }
      }
      if (trial % 5 == 0 && trial != 0) {
        source = std::make_unique<Mesh>();
        constexpr unsigned n = 3;
        for (unsigned i = 0; i < n; ++i)
          for (unsigned j = 0; j < n; ++j) {
            float u = float(i) * 6.2831853f / n, v = float(j) * 6.2831853f / n;
            float p[3] = {(2.f + .5f * std::cos(v)) * std::cos(u),
                          (2.f + .5f * std::cos(v)) * std::sin(u),
                          .5f * std::sin(v)};
            source->append_vertex(p);
          }
        for (unsigned i = 0; i < n; ++i)
          for (unsigned j = 0; j < n; ++j) {
            unsigned a = i * n + j, b = ((i + 1) % n) * n + j,
                     c = ((i + 1) % n) * n + (j + 1) % n,
                     d = i * n + (j + 1) % n;
            source->append_triangle(a, b, c);
            source->append_triangle(a, c, d);
          }
      }
      original_test::Mesh original(image);
      for (unsigned id = 0; id < source->vertex_pool().extent(); ++id) {
        auto &v = source->vertex_pool().record(id);
        for (float &p : v.position)
          p += coordinate(random) * .01f;
        for (float &n : v.normal)
          n = trial % 13 ? coordinate(random) : (trial % 26 ? 1e-7f : 0.f);
        for (float &a : v.auxiliary)
          a = coordinate(random);
        float extra[2] = {coordinate(random), coordinate(random)};
        std::memcpy(v.unknown32.data(), extra, 8);
        original.vertex(v.position.data());
        auto &view = *reinterpret_cast<VertexStorageHeader *>(original.data());
        auto &o = const_cast<VertexRecord &>(
            view.blocks[id / view.block_size].records[id % view.block_size]);
        o.normal = v.normal;
        o.auxiliary = v.auxiliary;
        o.unknown32 = v.unknown32;
        o.flags = v.flags;
      }
      for (unsigned id = 0; id < source->triangle_pool().extent(); ++id) {
        auto &f = source->triangle_pool().record(id);
        original.triangle(f.vertices[0], f.vertices[1], f.vertices[2]);
        for (unsigned b = 0; b < f.unknown_tail.size(); ++b)
          f.unknown_tail[b] = std::byte((id * 13 + b * 7) % 256);
        auto &view = *reinterpret_cast<VertexStorageHeader *>(original.data());
        auto &o = const_cast<TriangleRecord &>(
            view.triangle_blocks[id / view.triangle_block_size]
                .records[id % view.triangle_block_size]);
        o.unknown_tail = f.unknown_tail;
      }
      unsigned edge = trial % source->edge_pool().extent();
      auto endpoints = source->edge_pool().record(edge).vertices;
      SolidPoint proposal;
      for (unsigned a = 0; a < 3; ++a)
        proposal[a] = (source->vertex_pool().record(endpoints[0]).position[a] +
                       source->vertex_pool().record(endpoints[1]).position[a]) *
                          .5f +
                      coordinate(random) * .25f;
      using Guard = bool(__attribute__((ms_abi)) *)(void *, unsigned, unsigned,
                                                    const float *);
      for (unsigned side = 0; side < 2; ++side) {
        bool expected = image.function<Guard>(0x5e2b00)(
            original.data(), endpoints[side], endpoints[1 - side],
            proposal.data());
        bool actual = solid_cull_reject_move(*source, endpoints[side],
                                             endpoints[1 - side], proposal);
        if (expected)
          ++guardRejected;
        else
          ++guardAccepted;
        if (expected != actual)
          throw std::runtime_error("Cull move guard differs trial " +
                                   std::to_string(trial));
      }
      using Eligible =
          bool(__attribute__((ms_abi)) *)(void *, unsigned, void *, bool);
      bool ref = image.function<Eligible>(0x5c30a0)(original.data(), edge,
                                                    nullptr, false);
      bool ours = solid_remesh_can_collapse(*source, edge);
      if (ref != ours)
        throw std::runtime_error("Eligibility differs trial " +
                                 std::to_string(trial));
      if (ref) {
        auto native = solid_remesh_apply_collapse(*source, edge);
        auto local = copy_mesh(*source);
        auto identity = solid_remesh_collapse_in_place(*local, edge);
        if (identity[0] != native.retained_vertex ||
            identity[1] != native.removed_vertex)
          throw std::runtime_error("Local collapse endpoints differ");
        for (auto [old, compact] : native.vertex_ids) {
          const auto &a = local->vertex_pool().record(old);
          const auto &b = native.mesh->vertex_pool().record(compact);
          if (a.position != b.position || a.normal != b.normal ||
              a.unknown32 != b.unknown32 || a.auxiliary != b.auxiliary ||
              a.flags != b.flags)
            throw std::runtime_error("Local collapse attributes differ");
        }
        for (auto [old, compact] : native.face_ids) {
          const auto &a = local->triangle_pool().record(old);
          auto f = a.vertices;
          for (auto &id : f)
            id = native.vertex_ids.at(id);
          const auto &b = native.mesh->triangle_pool().record(compact);
          if (f != b.vertices || a.unknown_tail != b.unknown_tail)
            throw std::runtime_error("Local collapse faces differ");
        }
        auto compact_local = copy_mesh(*local);
        using Collapse = void(__attribute__((ms_abi)) *)(
            void *, unsigned, unsigned *, unsigned *, bool, void *);
        unsigned removed = ~0u, retained = ~0u;
        image.function<Collapse>(0x5c3030)(original.data(), edge, &removed,
                                           &retained, false, nullptr);
        if (removed != native.removed_vertex ||
            retained != native.retained_vertex)
          throw std::runtime_error("Retained endpoint differs");
        const auto &view =
            *reinterpret_cast<VertexStorageHeader *>(original.data());
        for (unsigned id = 0; id < vertex_storage_extent(view); ++id) {
          if (vertex_slot_is_live(view, id) !=
              bool(native.vertex_ids.count(id)))
            throw std::runtime_error("Live vertex set differs");
          if (!native.vertex_ids.count(id))
            continue;
          const auto &a =
              view.blocks[id / view.block_size].records[id % view.block_size];
          const auto &b =
              native.mesh->vertex_pool().record(native.vertex_ids.at(id));
          if (std::memcmp(a.position.data(), b.position.data(), 12) ||
              std::memcmp(a.normal.data(), b.normal.data(), 12) ||
              a.unknown32 != b.unknown32 || a.auxiliary != b.auxiliary ||
              a.flags != b.flags)
            throw std::runtime_error("Vertex attributes differ trial " +
                                     std::to_string(trial) + " vertex " +
                                     std::to_string(id));
        }
        const auto &original_edges =
            *reinterpret_cast<const PoolState<EdgeRecord> *>(
                static_cast<const char *>(original.data()) + 0x1a0);
        if (original_edges.live_count !=
                local->edge_pool().state().live_count ||
            original_edges.free_head != local->edge_pool().state().free_head)
          throw std::runtime_error("Local collapse edge pool differs");
        for (unsigned id = 0; id < local->edge_pool().extent(); ++id) {
          const auto &a = original_edges.begin[id / original_edges.block_size]
                              .records[id % original_edges.block_size];
          const auto &b = local->edge_pool().record(id);
          const bool alive_a =
              a.reference_count > 0 && a.reference_count != 0x7fffffff;
          const bool alive_b =
              b.reference_count > 0 && b.reference_count != 0x7fffffff;
          if (alive_a != alive_b || (alive_a && (a.vertices != b.vertices ||
                                                 a.triangles != b.triangles)))
            throw std::runtime_error("Local collapse live edge slot differs");
        }
        std::map<unsigned, unsigned> reverse;
        for (auto [a, b] : native.vertex_ids)
          reverse[b] = a;
        for (unsigned id = 0; id < triangle_storage_extent(view); ++id) {
          if (triangle_slot_is_live(view, id) !=
              bool(native.face_ids.count(id)))
            throw std::runtime_error("Live face set differs");
          if (!native.face_ids.count(id))
            continue;
          unsigned f[3];
          read_triangle(view, id, f);
          const auto &o = view.triangle_blocks[id / view.triangle_block_size]
                              .records[id % view.triangle_block_size];
          if (o.unknown_tail != native.mesh->triangle_pool()
                                    .record(native.face_ids.at(id))
                                    .unknown_tail)
            throw std::runtime_error("Face metadata differs");
          auto nf = native.mesh->triangle_pool()
                        .record(native.face_ids.at(id))
                        .vertices;
          for (unsigned i = 0; i < 3; ++i)
            if (f[i] != reverse.at(nf[i]))
              throw std::runtime_error("Triangle order differs");
        }
        std::vector<unsigned> vertex_keys(native.mesh->vertex_pool().extent()),
            face_keys(native.mesh->triangle_pool().extent());
        for (auto [key, id] : native.vertex_ids)
          vertex_keys[id] = key;
        for (auto [key, id] : native.face_ids)
          face_keys[id] = key;
        original_test::compare_adjacency(original.data(), *compact_local,
                                         vertex_keys, face_keys);
        original_test::compare_adjacency(original.data(), *native.mesh,
                                         vertex_keys, face_keys);
        if (trial == 0 && argc == 3) {
          std::ofstream out(argv[2], std::ios::binary);
          write_binary_stl(out, {native.mesh.get()});
        }
        ++accepted;
      } else
        ++rejected;
      for (void *p : original_test::allocations)
        std::free(p);
      original_test::allocations.clear();
    }
    if (!guardAccepted || !guardRejected)
      throw std::runtime_error("Both cull guard outcomes must be exercised");
    std::cout << guardAccepted << " accepted cull moves, " << guardRejected
              << " rejected match original\n";
    if (!accepted || !rejected)
      throw std::runtime_error("Both eligibility outcomes must be exercised");
    std::cout << accepted << " original/native collapses match, " << rejected
              << " rejected\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
