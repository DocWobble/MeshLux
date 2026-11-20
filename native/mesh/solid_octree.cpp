#include "solid_octree.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace meshmixer::recovered {
std::unique_ptr<SolidOctreeNode>
SolidQueryTree::node(unsigned depth, std::array<int, 3> coordinates) {
  auto n = std::make_unique<SolidOctreeNode>();
  n->depth = depth;
  n->coordinates = coordinates;
  float h = width_ / float(1u << depth);
  for (unsigned a = 0; a < 3; ++a) {
    n->bounds[a] = float(coordinates[a]) * h + origin_[a];
    n->bounds[a + 3] = n->bounds[a] + h;
  }
  return n;
}
SolidQueryTree::SolidQueryTree(std::vector<std::array<SolidPoint, 3>> triangles)
    : triangles_(std::move(triangles)) {
  if (triangles_.empty())
    throw std::invalid_argument("Cannot build an empty solid query tree");
  std::array<float, 6> bounds;
  for (unsigned a = 0; a < 3; ++a)
    bounds[a] = bounds[a + 3] = triangles_[0][0][a];
  for (const auto &t : triangles_)
    for (const auto &p : t)
      for (unsigned a = 0; a < 3; ++a) {
        if (!std::isfinite(p[a]))
          throw std::invalid_argument("Nonfinite solid query triangle");
        bounds[a] = std::min(bounds[a], p[a]);
        bounds[a + 3] = std::max(bounds[a + 3], p[a]);
      }
  float extent = std::max(
      {bounds[3] - bounds[0], bounds[4] - bounds[1], bounds[5] - bounds[2]});
  float radius = 4.f * extent;
  width_ = (4.f * 2.f) * extent;
  if (!(width_ > 0) || !std::isfinite(width_))
    throw std::invalid_argument("Unrepresentable solid octree bounds");
  for (unsigned a = 0; a < 3; ++a)
    origin_[a] = (bounds[a + 3] + bounds[a]) * .5f - radius;
  root_ = node(0, {0, 0, 0});
  // Original root uses center+radius directly, not origin+width rounding.
  for (unsigned a = 0; a < 3; ++a)
    root_->bounds[a + 3] = radius + (bounds[a + 3] + bounds[a]) * .5f;
  for (unsigned i = 0; i < triangles_.size(); ++i)
    insert(i);
}
void SolidQueryTree::insert(unsigned id) {
  const auto &triangle = triangles_[id];
  SolidPoint centroid, radius;
  for (unsigned a = 0; a < 3; ++a)
    centroid[a] =
        ((triangle[0][a] + triangle[1][a]) + triangle[2][a]) * (1.f / 3.f);
  for (unsigned v = 0; v < 3; ++v)
    radius[v] = std::max({std::abs(triangle[v][0] - centroid[0]),
                          std::abs(triangle[v][1] - centroid[1]),
                          std::abs(triangle[v][2] - centroid[2])});
  auto *current = root_.get();
  for (;;) {
    for (const auto &p : triangle)
      for (unsigned a = 0; a < 3; ++a) {
        current->bounds[a] = std::min(current->bounds[a], p[a]);
        current->bounds[a + 3] = std::max(current->bounds[a + 3], p[a]);
      }
    if (current->depth == 12) {
      current->triangles.push_back(id);
      return;
    }
    float h = width_ / float(1u << current->depth);
    SolidPoint delta;
    for (unsigned a = 0; a < 3; ++a) {
      float minimum = float(current->coordinates[a]) * h + origin_[a];
      delta[a] = centroid[a] - ((minimum + h) + minimum) * .5f;
    }
    float clearance = std::min({std::abs(delta[0]) - radius[0],
                                std::abs(delta[1]) - radius[1],
                                std::abs(delta[2]) - radius[2]});
    if (h * .25f < -clearance) {
      current->triangles.push_back(id);
      return;
    }
    unsigned child = (delta[0] > 0 ? 1 : 0) | (delta[1] > 0 ? 2 : 0) |
                     (delta[2] > 0 ? 4 : 0);
    if (!current->children[child]) {
      auto index = current->coordinates;
      for (unsigned a = 0; a < 3; ++a)
        index[a] = index[a] * 2 + int((child >> a) & 1);
      current->children[child] = node(current->depth + 1, index);
    }
    current = current->children[child].get();
  }
}
SolidNearestTriangle SolidQueryTree::nearest(const SolidPoint &point) const {
  SolidNearestTriangle result;
  auto distance = [&](const SolidOctreeNode &n) {
    SolidPoint d;
    for (unsigned a = 0; a < 3; ++a) {
      float delta = std::abs(point[a] - (n.bounds[a] + n.bounds[a + 3]) * .5f) -
                    (n.bounds[a + 3] - n.bounds[a]) * .5f;
      d[a] = delta > 0 ? delta : 0.f;
    }
    return (d[1] * d[1] + d[0] * d[0]) + d[2] * d[2];
  };
  auto visit = [&](auto &&self, const SolidOctreeNode &n) -> void {
    std::array<std::pair<float, unsigned>, 8> children;
    unsigned count = 0;
    for (unsigned c = 0; c < 8; ++c)
      if (n.children[c]) {
        auto candidate = std::make_pair(distance(*n.children[c]), c);
        unsigned at = count++;
        while (at && candidate.first < children[at - 1].first) {
          children[at] = children[at - 1];
          --at;
        }
        children[at] = candidate;
      }
    for (unsigned i = 0; i < count; ++i) {
      const auto &child = children[i];
      if (result.distance * result.distance < child.first)
        break;
      self(self, *n.children[child.second]);
    }
    for (unsigned id : n.triangles) {
      SolidDoubleTriangle triangle;
      for (unsigned v = 0; v < 3; ++v)
        for (unsigned a = 0; a < 3; ++a)
          triangle[v][a] = triangles_[id][v][a];
      try {
        solid_update_nearest(point, triangle, id, result);
      } catch (const std::domain_error &) { /* Original nonfinite degenerate
                                               distances cannot win. */
      }
    }
  };
  visit(visit, *root_);
  return result;
}
std::vector<SolidRayHit> SolidQueryTree::axis_hits(const SolidPoint &point,
                                                   unsigned axis,
                                                   bool sorted) const {
  if (axis > 2)
    throw std::invalid_argument("Invalid octree ray axis");
  std::vector<SolidRayHit> hits;
  auto visit = [&](auto &&self, const SolidOctreeNode &n) -> void {
    if (point[axis] > n.bounds[axis + 3])
      return;
    for (unsigned i = 1; i < 3; ++i) {
      unsigned a = (axis + i) % 3;
      if (point[a] < n.bounds[a] || point[a] > n.bounds[a + 3])
        return;
    }
    for (unsigned id : n.triangles) {
      SolidDoubleTriangle triangle;
      for (unsigned v = 0; v < 3; ++v)
        for (unsigned a = 0; a < 3; ++a)
          triangle[v][a] = triangles_[id][v][a];
      if (auto hit = solid_axis_triangle(point, axis, triangle, id))
        hits.push_back(*hit);
    }
    for (const auto &child : n.children)
      if (child)
        self(self, *child);
  };
  visit(visit, *root_);
  if (sorted)
    std::stable_sort(hits.begin(), hits.end(),
                     [&](const auto &a, const auto &b) {
                       return a.point[axis] < b.point[axis];
                     });
  return hits;
}
std::vector<SolidRayHit>
SolidQueryTree::directed_hits(const SolidPoint &point,
                              const SolidPoint &direction) const {
  SolidPoint inverse;
  for (unsigned a = 0; a < 3; ++a) {
    if (!std::isfinite(point[a]) || !std::isfinite(direction[a]))
      throw std::invalid_argument("Nonfinite directed solid ray");
    inverse[a] = 1.f / direction[a];
  }
  auto intersects = [&](const SolidOctreeNode &n) {
    bool inside = true;
    for (unsigned a = 0; a < 3; ++a)
      inside = inside && point[a] >= n.bounds[a] && point[a] <= n.bounds[a + 3];
    if (inside)
      return true;
    auto interval = [&](unsigned a) {
      unsigned sign = inverse[a] < 0.f;
      return std::array<float, 2>{
          (n.bounds[a + 3 * sign] - point[a]) * inverse[a],
          (n.bounds[a + 3 * (1 - sign)] - point[a]) * inverse[a]};
    };
    auto x = interval(0), y = interval(1);
    if (!(x[0] <= y[1] && y[0] <= x[1]))
      return false;
    if (x[0] < y[0])
      x[0] = y[0];
    if (y[1] < x[1])
      x[1] = y[1];
    auto z = interval(2);
    return x[0] <= z[1] && z[0] <= x[1];
  };
  std::vector<SolidRayHit> hits;
  auto visit = [&](auto &&self, const SolidOctreeNode &n) -> void {
    if (!intersects(n))
      return;
    for (unsigned id : n.triangles) {
      SolidDoubleTriangle t;
      for (unsigned v = 0; v < 3; ++v)
        for (unsigned a = 0; a < 3; ++a)
          t[v][a] = triangles_[id][v][a];
      auto hit =
          solid_ray_triangle({point[0], point[1], point[2]},
                             {direction[0], direction[1], direction[2]}, t);
      if (hit) {
        float parameter = float(hit->parameter);
        SolidRayHit result{{}, id};
        for (unsigned a = 0; a < 3; ++a)
          result.point[a] = direction[a] * parameter + point[a];
        hits.push_back(result);
      }
    }
    for (const auto &child : n.children)
      if (child)
        self(self, *child);
  };
  visit(visit, *root_);
  return hits;
}
} // namespace meshmixer::recovered
