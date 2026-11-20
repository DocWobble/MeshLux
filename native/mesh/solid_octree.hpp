#pragma once
#include "solid_queries.hpp"
#include <memory>
namespace meshmixer::recovered {
struct SolidOctreeNode {
  unsigned depth = 0;
  std::array<int, 3> coordinates{};
  std::array<float, 6> bounds{};
  std::array<std::unique_ptr<SolidOctreeNode>, 8> children;
  std::vector<unsigned> triangles;
};
// Recovered immutable construction subset of IMeshOctree, using original
// default padding factor 4, depth 12 and triangle placement rule.
class SolidQueryTree {
  std::vector<std::array<SolidPoint, 3>> triangles_;
  SolidPoint origin_;
  float width_;
  std::unique_ptr<SolidOctreeNode> root_;
  std::unique_ptr<SolidOctreeNode> node(unsigned, std::array<int, 3>);
  void insert(unsigned);

public:
  explicit SolidQueryTree(std::vector<std::array<SolidPoint, 3>>);
  SolidNearestTriangle nearest(const SolidPoint &) const;
  std::vector<SolidRayHit> axis_hits(const SolidPoint &, unsigned axis,
                                     bool sorted = true) const;
  // Original 0x1406712e0 directed traversal; raw node/child ordering.
  std::vector<SolidRayHit> directed_hits(const SolidPoint &,
                                         const SolidPoint &) const;
  const SolidOctreeNode &root() const { return *root_; }
  const auto &triangles() const { return triangles_; }
};
} // namespace meshmixer::recovered
