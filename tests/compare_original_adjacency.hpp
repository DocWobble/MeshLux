#pragma once
#include "mesh.hpp"
#include "triangle_adjacency.hpp"
#include <stdexcept>
namespace original_test {
inline void compare_adjacency(void *original,
                              const meshmixer::recovered::Mesh &native,
                              const std::vector<unsigned> &vertices,
                              const std::vector<unsigned> &faces) {
  using namespace meshmixer::recovered;
  const auto &view = *reinterpret_cast<const VertexStorageHeader *>(original);
  const auto &pool = *reinterpret_cast<const PoolState<EdgeRecord> *>(
      static_cast<const char *>(original) + 0x1a0);
  auto edge = [&](unsigned id) -> const EdgeRecord & {
    return pool.begin[id / pool.block_size].records[id % pool.block_size];
  };
  auto edges = [](const VertexRecord &v) {
    std::vector<unsigned> out;
    auto *a = v.adjacency;
    for (unsigned i = 0; i < std::min(a->edge_count, 7u); ++i)
      out.push_back(a->edges[i]);
    for (auto *node = a->edge_overflow; node; node = node->next)
      out.push_back(node->id);
    return out;
  };
  for (unsigned id = 0; id < vertices.size(); ++id) {
    unsigned key = vertices[id];
    const auto &ov =
        view.blocks[key / view.block_size].records[key % view.block_size];
    const auto &nv = native.vertex_pool().record(id);
    auto original_faces = triangle_adjacency_ids(ov),
         native_faces = triangle_adjacency_ids(nv);
    for (unsigned &f : native_faces)
      f = faces.at(f);
    if (original_faces != native_faces)
      throw std::runtime_error(
          "Ordered face adjacency differs at original vertex " +
          std::to_string(key));
    auto oe = edges(ov), ne = edges(nv);
    if (oe.size() != ne.size())
      throw std::runtime_error("Edge adjacency size differs");
    for (unsigned i = 0; i < oe.size(); ++i) {
      const auto &old = edge(oe[i]), &next = native.edge_pool().record(ne[i]);
      auto pair = next.vertices;
      for (unsigned &v : pair)
        v = vertices.at(v);
      if (pair[1] < pair[0])
        std::swap(pair[0], pair[1]);
      if (pair != old.vertices)
        throw std::runtime_error(
            "Ordered edge adjacency differs at original vertex " +
            std::to_string(key));
      auto incident = next.triangles;
      for (unsigned &f : incident)
        if (f != ~0u)
          f = faces.at(f);
      if (incident != old.triangles)
        throw std::runtime_error(
            "Ordered edge faces differ at original vertex " +
            std::to_string(key) + " edge " + std::to_string(pair[0]) + "," +
            std::to_string(pair[1]) + " original " +
            std::to_string(old.triangles[0]) + "," +
            std::to_string(old.triangles[1]) + " native " +
            std::to_string(incident[0]) + "," + std::to_string(incident[1]));
    }
  }
}
} // namespace original_test
