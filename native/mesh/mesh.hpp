#pragma once
#include "record_pool.hpp"
#include <map>
#include <set>
namespace meshmixer::recovered {
// Native reconstruction of append paths at 0x1405c0210 / 0x1405c0120,
// with adjacency updates derived from 0x1405bf1d0 / 0x1405bf2f0.
class Mesh {
  RecordPool<VertexRecord> vertices_;
  RecordPool<TriangleRecord> triangles_;
  RecordPool<EdgeRecord> edges_;
  std::vector<std::unique_ptr<VertexAdjacency>> adjacency_;
  std::vector<std::unique_ptr<AdjacencyNode>> nodes_;
  std::vector<AdjacencyNode *> free_nodes_;
  std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> edge_index_;
  std::set<std::uint32_t> nonmanifold_edges_;
  std::map<std::uint32_t, std::vector<std::uint32_t>> extra_edge_triangles_;
  void append_incident(VertexAdjacency &, std::uint32_t, bool edge);
  void erase_incident(VertexAdjacency &, std::uint32_t, bool edge);
  void disconnect_edge(std::uint32_t triangle, std::uint32_t a,
                       std::uint32_t b);
  void connect_edge(std::uint32_t triangle, std::uint32_t a, std::uint32_t b);

public:
  explicit Mesh(std::uint32_t vertex_block_size = 910,
                std::uint32_t triangle_block_size = 2340,
                std::uint32_t edge_block_size = 3276)
      : vertices_(vertex_block_size), triangles_(triangle_block_size),
        edges_(edge_block_size) {}
  std::uint32_t append_vertex(const float *position,
                              const float *normal = nullptr);
  std::uint32_t append_triangle(std::uint32_t a, std::uint32_t b,
                                std::uint32_t c);
  // Detach all old faces, then reconnect replacements in caller order.
  // Geometry/attributes outside the changed incidence remain in place.
  void replace_triangles(
      const std::vector<std::pair<std::uint32_t, std::array<std::uint32_t, 3>>>
          &);
  void remove_triangle(std::uint32_t);
  void remove_isolated_vertex(std::uint32_t);
  const auto &vertex_pool() const { return vertices_; }
  const auto &triangle_pool() const { return triangles_; }
  const auto &edge_pool() const { return edges_; }
  auto &vertex_pool() { return vertices_; }
  auto &triangle_pool() { return triangles_; }
  auto &edge_pool() { return edges_; }
  const auto &nonmanifold_edges() const { return nonmanifold_edges_; }
  const auto &extra_edge_triangles() const { return extra_edge_triangles_; }
  VertexStorageHeader view() const;
  std::vector<std::uint32_t> boundary_edge_ids() const;
  std::uint32_t import_problem_edge_count() const;
  // Raw oriented boundary walks (which can be open) from 0x1405e5040, before
  // loop splitting.
  std::vector<std::vector<std::uint32_t>> boundary_loops() const;
  // First pass of 0x140597cf0 only: reverse-fill three-vertex walks.
  std::size_t fill_triangular_boundary_loops();
  // Split repeated vertex IDs, then align each walk with its first edge face.
  std::vector<std::vector<std::uint32_t>> split_boundary_loops(
      const std::vector<std::vector<std::uint32_t>> &walks) const;
};
} // namespace meshmixer::recovered
