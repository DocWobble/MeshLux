#pragma once
#include "mesh.hpp"
#include "solid_raster.hpp"
namespace meshmixer::recovered {
struct SolidSharpTarget {
  SolidPoint point, normal;
};
using SolidSharpQuery = std::function<SolidSharpTarget(const SolidPoint &)>;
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
