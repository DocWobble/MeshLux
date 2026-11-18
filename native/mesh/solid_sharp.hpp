#pragma once
#include "mesh.hpp"
#include "solid_octree.hpp"
#include "solid_raster.hpp"
namespace meshmixer::recovered {
struct SolidSharpTarget {
  SolidPoint point, normal;
};
using SolidSharpQuery = std::function<SolidSharpTarget(const SolidPoint &)>;
// Original 0x1405cb1f0: distinct arithmetic from rasterizer/inside normals.
SolidPoint solid_sharp_triangle_normal(const std::array<SolidPoint, 3> &);
class SolidSharpSurface {
  SolidQueryTree tree_;
  std::vector<SolidPoint> normals_;

public:
  explicit SolidSharpSurface(std::vector<std::array<SolidPoint, 3>>);
  SolidSharpTarget operator()(const SolidPoint &) const;
};
struct SolidSharpPass {
  float total_distance = 0, mean_distance = 0;
  unsigned accepted_corners = 0, moved_vertices = 0;
};
// Projection/accumulation pass from original 0x140bc3830. The target query and
// interleaved topology-changing stage are separate reconstruction components.
SolidSharpPass solid_sharp_project(Mesh &, float radius, float offset,
                                   bool lock_boundary, const SolidSharpQuery &,
                                   const std::function<bool()> &cancelled = {});
} // namespace meshmixer::recovered
