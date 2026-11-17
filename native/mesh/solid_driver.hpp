#pragma once
#include "mesh.hpp"
#include "solid_raster.hpp"
namespace meshmixer::recovered {
struct SolidDriverGrid {
  SolidGridLayout layout;
  SolidBandOptions band;
  bool compute_band;
};
// Original field-driver policy at 0x1406b6d40, including positive-offset bounds
// expansion, resolution-dependent narrow band and offset-driven band extension.
SolidDriverGrid solid_driver_grid(const std::array<float, 6> &bounds,
                                  unsigned solid_resolution,
                                  unsigned mesh_resolution, float offset,
                                  bool distance_field, float inside_fill,
                                  float outside_fill, bool quick_inside);
// Original component DFS and every-500th-face seed preparation at 0x1406b9bc0.
std::vector<SolidPoint> solid_surface_seeds(const Mesh &, float offset);
} // namespace meshmixer::recovered
