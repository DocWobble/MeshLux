#pragma once
#include <array>
namespace meshmixer::recovered {
struct SolidGridLayout {
  float cell_size;
  std::array<float, 3> origin;
  std::array<int, 3> dimensions;
};
// Reconstructed valid-input arithmetic from original 0x140741d00.
// Bounds: xmin,ymin,zmin,xmax,ymax,zmax. Not yet a complete Make Solid
// pipeline.
SolidGridLayout solid_grid_layout(const std::array<float, 6> &bounds,
                                  unsigned resolution, int padding_cells);
struct SolidPolygonizerLayout {
  float cell_size;
  std::array<float, 3> center;
  std::array<int, 3> minimum_cell, maximum_cell;
};
// Original polygonizer constructor 0x140744ca0. This second grid uses the mean
// axis extent per resolution, unlike the longest-axis voxel grid above.
SolidPolygonizerLayout
solid_polygonizer_layout(const std::array<float, 6> &bounds,
                         unsigned resolution);
// Clockwise cube-edge traversal from original 0x140746610.
unsigned solid_next_cube_edge(unsigned edge, unsigned face);
} // namespace meshmixer::recovered
