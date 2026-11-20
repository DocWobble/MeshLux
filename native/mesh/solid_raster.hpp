#pragma once
#include "solid_grid.hpp"
#include <functional>
#include <vector>
namespace meshmixer::recovered {
using SolidPoint = std::array<float, 3>;
struct SolidRayHit {
  SolidPoint point;
  unsigned triangle;
};
// Original ray rasterizer interval construction (0x1407444f0, initial count 0).
std::vector<SolidRayHit>
solid_ray_intervals(const std::vector<SolidRayHit> &,
                    const std::vector<float> &normal_dot);
using SolidAxisRayQuery =
    std::function<std::vector<SolidRayHit>(const SolidPoint &, unsigned)>;
using SolidTriangleNormalQuery = std::function<SolidPoint(unsigned)>;
// Original 0x140743140: X-axis oriented ray interval fill. Does not initialize
// untouched cells; the caller supplies the outside-filled grid.
void solid_fill_rays(const SolidGridLayout &, std::vector<float> &,
                     float inside_fill, const SolidAxisRayQuery &,
                     const SolidTriangleNormalQuery &);
struct SolidBandOptions {
  float inside_fill = -1;
  float outside_fill = 1;
  int radius = 1;
  bool robust_inside = false;
};
using SolidInsideQuery =
    std::function<bool(const SolidPoint &, unsigned, unsigned)>;
// Original 0x1406baa30: union one thickness sphere into the cell-centred field.
// Selection of sphere centres/radii is a separate, unfinished recovery stage.
void solid_stamp_thickness_sphere(const SolidGridLayout &, std::vector<float> &,
                                  const SolidPoint &, float radius,
                                  int padding);
using SolidNearestQuery = std::function<SolidPoint(const SolidPoint &)>;
struct SolidSurfaceSample {
  SolidPoint point;
  unsigned triangle;
};
// Original 0x140751440 sampling schedule, with an explicit CRT-range source.
// Accelerated buckets reproduce 0x140753680/0x140750230; bucket_size is the
// setup radius (not sample radius), defaulting to ten sample radii.
std::vector<SolidSurfaceSample>
solid_sample_surface(const std::vector<std::array<SolidPoint, 3>> &,
                     float spacing_radius, unsigned consecutive_failures,
                     unsigned maximum_samples,
                     const std::function<unsigned()> &random,
                     const std::function<bool()> &cancelled = {},
                     bool accelerated = true, float bucket_size = 0);
struct SolidThicknessMeasurement {
  SolidPoint center;
  float distance = 0;
};
// Original 0x1406ba610: relax a candidate away from nearest source points.
SolidThicknessMeasurement solid_measure_thickness(const SolidPoint &,
                                                  float target_radius,
                                                  unsigned iterations,
                                                  const SolidNearestQuery &);
// Serial original raycast rasterization orchestration (0x140742450).
std::vector<float>
solid_rasterize_rays(const SolidGridLayout &, const SolidBandOptions &,
                     bool compute_band, const SolidAxisRayQuery &,
                     const SolidTriangleNormalQuery &,
                     const SolidNearestQuery &, const SolidInsideQuery &);
// M2SGridImplicit scalar evaluation at 0x1406b9670, including cell-centred
// coordinates and the original interpolation operation order.
float solid_grid_value(const SolidGridLayout &, const std::vector<float> &,
                       const SolidPoint &);
// Analytic derivative of the original cell interpolation (0x1406b8400).
// Components are derivatives with respect to cell weights, without division by
// h.
SolidPoint solid_grid_gradient(const SolidGridLayout &,
                               const std::vector<float> &, const SolidPoint &);
// Original 0x140743de0: update the clipped neighborhood around one surface
// cell. The geometric query providers are explicit: their implementation is a
// separate part of recovery, not established by the sampling arithmetic oracle.
void solid_sample_band_cell(const SolidGridLayout &, std::vector<float> &,
                            const std::array<int, 3> &center,
                            const SolidBandOptions &, const SolidNearestQuery &,
                            const SolidInsideQuery &);
} // namespace meshmixer::recovered
