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
struct SolidBandOptions {
  float inside_fill = -1;
  float outside_fill = 1;
  int radius = 1;
  bool robust_inside = false;
};
using SolidNearestQuery = std::function<SolidPoint(const SolidPoint &)>;
using SolidInsideQuery =
    std::function<bool(const SolidPoint &, unsigned, unsigned)>;
// M2SGridImplicit scalar evaluation at 0x1406b9670, including cell-centred
// coordinates and the original interpolation operation order.
float solid_grid_value(const SolidGridLayout &, const std::vector<float> &,
                       const SolidPoint &);
// Original 0x140743de0: update the clipped neighborhood around one surface
// cell. The geometric query providers are explicit: their implementation is a
// separate part of recovery, not established by the sampling arithmetic oracle.
void solid_sample_band_cell(const SolidGridLayout &, std::vector<float> &,
                            const std::array<int, 3> &center,
                            const SolidBandOptions &, const SolidNearestQuery &,
                            const SolidInsideQuery &);
} // namespace meshmixer::recovered
