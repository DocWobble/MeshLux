#pragma once
#include "mesh.hpp"
#include <algorithm>
#include <stdexcept>
namespace meshmixer::recovered {
// Original 0x1405d9f70 erases face IDs stably, including overflow storage.
inline std::vector<unsigned> triangle_adjacency_ids(const VertexRecord &v) {
  std::vector<unsigned> ids;
  auto *a = v.adjacency;
  for (unsigned i = 0; i < std::min(a->triangle_count, 7u); ++i)
    ids.push_back(a->triangles[i]);
  for (auto *node = a->triangle_overflow; node; node = node->next)
    ids.push_back(node->id);
  return ids;
}
inline std::vector<std::vector<unsigned>>
triangle_adjacency_orders(const Mesh &mesh) {
  std::vector<std::vector<unsigned>> orders(mesh.vertex_pool().extent());
  auto view = mesh.view();
  for (unsigned id = 0; id < orders.size(); ++id)
    if (vertex_slot_is_live(view, id))
      orders[id] = triangle_adjacency_ids(mesh.vertex_pool().record(id));
  return orders;
}
inline void
restore_triangle_adjacency(Mesh &mesh,
                           const std::vector<std::vector<unsigned>> &orders) {
  if (orders.size() != mesh.vertex_pool().extent())
    throw std::logic_error("Invalid face adjacency size");
  for (unsigned id = 0; id < orders.size(); ++id) {
    auto *a = mesh.vertex_pool().record(id).adjacency;
    auto actual = triangle_adjacency_ids(mesh.vertex_pool().record(id)),
         expected = orders[id];
    std::sort(actual.begin(), actual.end());
    std::sort(expected.begin(), expected.end());
    if (actual != expected)
      throw std::logic_error("Invalid face adjacency membership");
    for (unsigned i = 0; i < std::min(a->triangle_count, 7u); ++i)
      a->triangles[i] = orders[id][i];
    unsigned i = 7;
    for (auto *node = a->triangle_overflow; node; node = node->next)
      node->id = orders[id][i++];
  }
}
inline void
remap_triangle_adjacency(Mesh &mesh,
                         const std::vector<std::vector<unsigned>> &orders,
                         const std::map<unsigned, unsigned> &vertices,
                         const std::map<unsigned, unsigned> &faces) {
  std::vector<std::vector<unsigned>> next(mesh.vertex_pool().extent());
  for (auto [old, out] : vertices)
    for (unsigned face : orders.at(old)) {
      auto found = faces.find(face);
      if (found != faces.end())
        next[out].push_back(found->second);
    }
  restore_triangle_adjacency(mesh, next);
}
inline void erase_incident_face(std::vector<std::vector<unsigned>> &orders,
                                const std::array<unsigned, 3> &vertices,
                                unsigned face) {
  for (unsigned v : vertices) {
    auto &ids = orders.at(v);
    auto found = std::find(ids.begin(), ids.end(), face);
    if (found == ids.end())
      throw std::logic_error("Missing incident face");
    ids.erase(found);
  }
}
inline void append_incident_face(std::vector<std::vector<unsigned>> &orders,
                                 const std::array<unsigned, 3> &vertices,
                                 unsigned face) {
  for (unsigned v : vertices)
    orders.at(v).push_back(face);
}
} // namespace meshmixer::recovered
