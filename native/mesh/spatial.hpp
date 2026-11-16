#pragma once
#include "editing.hpp"
#include <functional>
#include <limits>
#include <memory>
namespace meshmixer::recovered {
using SpatialPoint = std::array<double, 3>;
struct NearestSurface {
  SpatialPoint point{};
  double squared_distance = std::numeric_limits<double>::infinity();
  unsigned triangle = UINT32_MAX;
  SpatialPoint normal{};
};
enum class SurfaceSide { Outside, Inside, OnSurface };
struct SurfaceIntersections {
  FaceSelection first, second;
  std::size_t triangle_tests = 0;
  bool has_coplanar = false;
  std::vector<std::pair<SpatialPoint, SpatialPoint>> segments;
};
class MeshSpatial {
  struct Impl;
  std::unique_ptr<Impl> impl;

public:
  explicit MeshSpatial(const Mesh &);
  MeshSpatial(const Mesh &, const FaceSelection &);
  ~MeshSpatial();
  MeshSpatial(MeshSpatial &&) noexcept;
  MeshSpatial &operator=(MeshSpatial &&) noexcept;
  NearestSurface nearest(const SpatialPoint &) const;
  SurfaceSide side(const SpatialPoint &, double surface_tolerance) const;
  // Generalized winding number; opening=0 evaluates every solid angle exactly.
  double winding_number(const SpatialPoint &, double opening = .25) const;
  SurfaceIntersections
  intersections(const MeshSpatial &, double tolerance = 0,
                const std::function<bool()> &cancelled = {}) const;
};
} // namespace meshmixer::recovered
