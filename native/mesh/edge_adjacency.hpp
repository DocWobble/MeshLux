#pragma once
#include "mesh.hpp"
#include <algorithm>
#include <stdexcept>
namespace meshmixer::recovered {
// Ordered incidence during original detach/reconnect paths (0x1405cfab0,
// 0x1405d0a90). Endpoint pairs survive native pool compaction.
class EdgeAdjacencyOrder {
  using Key = std::array<unsigned, 2>;
  std::map<Key, std::vector<unsigned>> faces_;
  std::vector<std::vector<Key>> vertices_;
  static Key key(unsigned a, unsigned b) {
    return {std::min(a, b), std::max(a, b)};
  }

public:
  explicit EdgeAdjacencyOrder(const Mesh &source)
      : vertices_(source.vertex_pool().extent()) {
    for (unsigned id = 0; id < source.edge_pool().extent(); ++id) {
      const auto &e = source.edge_pool().record(id);
      if (e.reference_count <= 0 || e.reference_count == 0x7fffffff)
        continue;
      for (unsigned f : e.triangles)
        if (f != ~0u)
          faces_[e.vertices].push_back(f);
    }
    auto view = source.view();
    for (unsigned id = 0; id < vertices_.size(); ++id) {
      if (!vertex_slot_is_live(view, id))
        continue;
      auto *a = source.vertex_pool().record(id).adjacency;
      auto add = [&](unsigned edge) {
        vertices_[id].push_back(source.edge_pool().record(edge).vertices);
      };
      for (unsigned i = 0; i < std::min(a->edge_count, 7u); ++i)
        add(a->edges[i]);
      for (auto *node = a->edge_overflow; node; node = node->next)
        add(node->id);
    }
  }
  void erase(unsigned face, const std::array<unsigned, 3> &triangle) {
    for (unsigned i = 0; i < 3; ++i) {
      Key edge = key(triangle[i], triangle[(i + 1) % 3]);
      auto found = faces_.find(edge);
      if (found == faces_.end())
        throw std::logic_error("Missing detached edge");
      auto &incident = found->second;
      auto f = std::find(incident.begin(), incident.end(), face);
      if (f == incident.end())
        throw std::logic_error("Missing detached edge face");
      auto index = std::size_t(f - incident.begin());
      if (incident.size() > 2 && index < 2) {
        if (index == 0)
          incident[0] = incident[1];
        incident[1] = incident[2];
        incident.erase(incident.begin() + 2);
      } else
        incident.erase(f);
      if (incident.empty()) {
        for (unsigned v : edge) {
          auto &ids = vertices_.at(v);
          auto e = std::find(ids.begin(), ids.end(), edge);
          if (e == ids.end())
            throw std::logic_error("Missing endpoint edge");
          ids.erase(e);
        }
        faces_.erase(found);
      }
    }
  }
  void append(unsigned face, const std::array<unsigned, 3> &triangle) {
    for (unsigned i = 0; i < 3; ++i) {
      Key edge = key(triangle[i], triangle[(i + 1) % 3]);
      if (!faces_.count(edge))
        for (unsigned v : edge) {
          if (vertices_.size() <= v)
            vertices_.resize(v + 1);
          vertices_[v].push_back(edge);
        }
      auto &incident = faces_[edge];
      if (incident.size() > 1) {
        // Original's temporary nonmanifold insertion spills the previous
        // second face to the overflow tail, then replaces the second slot.
        unsigned previous = incident[1];
        incident.push_back(previous);
        incident[1] = face;
      } else
        incident.push_back(face);
    }
  }
  void replace(unsigned face, const std::array<unsigned, 3> &old,
               const std::array<unsigned, 3> &next) {
    erase(face, old);
    append(face, next);
  }
  void restore(Mesh &mesh, const std::map<unsigned, unsigned> &vertices,
               const std::map<unsigned, unsigned> &faces) const {
    std::map<Key, unsigned> target;
    for (unsigned id = 0; id < mesh.edge_pool().extent(); ++id)
      target[mesh.edge_pool().record(id).vertices] = id;
    std::map<Key, unsigned> mapped;
    for (const auto &[edge, incident] : faces_) {
      auto a = vertices.find(edge[0]), b = vertices.find(edge[1]);
      if (a == vertices.end() || b == vertices.end())
        continue;
      auto found = target.find(key(a->second, b->second));
      if (found == target.end())
        continue; // filtered mesh copies may omit faces
      std::vector<unsigned> expected;
      for (unsigned f : incident) {
        auto next = faces.find(f);
        if (next != faces.end())
          expected.push_back(next->second);
      }
      if (expected.empty())
        continue;
      auto &record = mesh.edge_pool().record(found->second);
      std::vector<unsigned> actual;
      for (unsigned f : record.triangles)
        if (f != ~0u)
          actual.push_back(f);
      auto sorted = expected;
      std::sort(sorted.begin(), sorted.end());
      std::sort(actual.begin(), actual.end());
      if (sorted != actual)
        throw std::logic_error("Edge face membership differs");
      record.triangles = {expected[0], expected.size() > 1 ? expected[1] : ~0u};
      mapped[edge] = found->second;
    }
    for (auto [old, out] : vertices) {
      auto *a = mesh.vertex_pool().record(out).adjacency;
      std::vector<unsigned> expected;
      for (auto edge : vertices_.at(old)) {
        auto found = mapped.find(edge);
        if (found != mapped.end())
          expected.push_back(found->second);
      }
      if (expected.size() != a->edge_count)
        throw std::logic_error("Edge adjacency count differs");
      for (unsigned i = 0; i < std::min(a->edge_count, 7u); ++i)
        a->edges[i] = expected[i];
      unsigned i = 7;
      for (auto *node = a->edge_overflow; node; node = node->next)
        node->id = expected[i++];
    }
  }
};
} // namespace meshmixer::recovered
