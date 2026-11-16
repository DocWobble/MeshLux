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
} // namespace meshmixer::recovered
