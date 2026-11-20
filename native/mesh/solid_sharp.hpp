#pragma once
#include "mesh.hpp"
#include "solid_octree.hpp"
#include "solid_raster.hpp"
#include "solid_remesh.hpp"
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
// Original 0x140bc4f90 phase schedule after warm-start/configuration. Starts
// with compact geometry and independently tracks logical slot deletion/reuse.
SolidRemeshPass
solid_sharp_refine(const Mesh &, float radius, float offset, bool lock_boundary,
                   const SolidSharpQuery &,
                   const SolidRemeshConstraints *constraints = nullptr,
                   size_t maximum_triangles = 1000000,
                   const std::function<bool()> &cancelled = {},
                   bool mean_value_smoothing = false);
struct SolidSharpEdgeLengths {
  float minimum, maximum, mean;
};
// Original 0x1405ed880: triangle-corner edge samples, float accumulation.
SolidSharpEdgeLengths solid_sharp_edge_lengths(const Mesh &);
std::unique_ptr<Mesh>
solid_sharp_warm_start(const Mesh &, const SolidSharpQuery &,
                       const std::function<bool()> &cancelled = {});
// Original 0x1409cf990 post-extraction Sharp path: Fast warm-start, automatic
// mean-edge radius, feature construction, and full refinement schedule.
SolidRemeshPass solid_sharp_finish(const Mesh &, const SolidSharpQuery &,
                                   size_t maximum_triangles = 1000000,
                                   const std::function<bool()> &cancelled = {});
// Native finalization: discard isolated two-face, opposite-winding collapsed
// shells only. They enclose no volume; raw original-comparison stages retain
// them.
std::unique_ptr<Mesh> solid_strip_collapsed_shells(const Mesh &);
} // namespace meshmixer::recovered
