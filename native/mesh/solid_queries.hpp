#pragma once
#include "solid_raster.hpp"
#include <array>
#include <limits>
#include <optional>
namespace meshmixer::recovered {
using SolidDoublePoint = std::array<double, 3>;
using SolidDoubleTriangle = std::array<SolidDoublePoint, 3>;
struct SolidTriangleRayHit {
  double parameter;
  SolidDoublePoint barycentric;
};
// Original double-sided, forward ray/triangle predicate 0x140a3b520.
std::optional<SolidTriangleRayHit>
solid_ray_triangle(const SolidDoublePoint &origin,
                   const SolidDoublePoint &direction,
                   const SolidDoubleTriangle &);
struct SolidTriangleClosest {
  double squared_distance;
  SolidDoublePoint point, barycentric;
};
// Original double point/triangle distance regions at 0x140a6b550.
// Finite, nondegenerate input contract; zero/nonfinite determinant throws.
SolidTriangleClosest solid_closest_triangle(const SolidDoublePoint &,
                                            const SolidDoubleTriangle &);
// Mesh rasterizer float normals use the original one-step inverse-square-root
// approximation; inside classification uses a separate double normalization.
SolidPoint solid_triangle_normal(const std::array<SolidPoint, 3> &);
SolidDoublePoint solid_triangle_normal(const SolidDoubleTriangle &);
// Original float boundary around the double kernels.
std::optional<SolidRayHit> solid_axis_triangle(const SolidPoint &,
                                               unsigned axis,
                                               const SolidDoubleTriangle &,
                                               unsigned triangle);
struct SolidNearestTriangle {
  float distance = std::numeric_limits<float>::max();
  SolidPoint point{};
  unsigned triangle = ~0u;
};
bool solid_update_nearest(const SolidPoint &, const SolidDoubleTriangle &,
                          unsigned triangle, SolidNearestTriangle &);
using SolidRandomQuery = std::function<unsigned()>;
using SolidDirectedRayQuery = std::function<std::vector<SolidRayHit>(
    const SolidPoint &, const SolidPoint &)>;
using SolidFirstRayQuery = std::function<std::optional<SolidRayHit>(
    const SolidPoint &, const SolidPoint &)>;
using SolidTriangleQuery = std::function<SolidDoubleTriangle(unsigned)>;
// Original three-dimensional random direction math; source yields CRT-range
// integers [0,32767]. Original runtime angle is 2 * (4 * atan(1)).
SolidDoublePoint solid_random_direction(const SolidRandomQuery &);
// Original 0x1406766d0. Modes 0 parity, 1 first-hit normal, 2 all-hit normals,
// 3 fixed-axis all-hit normals (ray count capped at three).
bool solid_classify_inside(const SolidPoint &, unsigned rays, unsigned mode,
                           const SolidAxisRayQuery &,
                           const SolidDirectedRayQuery &,
                           const SolidFirstRayQuery &,
                           const SolidTriangleQuery &,
                           const SolidRandomQuery &);
} // namespace meshmixer::recovered
