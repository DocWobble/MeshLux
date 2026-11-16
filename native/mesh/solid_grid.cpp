#include "solid_grid.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
namespace meshmixer::recovered {
SolidGridLayout solid_grid_layout(const std::array<float, 6> &bounds,
                                  unsigned resolution, int padding_cells) {
  if (!resolution || padding_cells < 0 || padding_cells > 1000000)
    throw std::invalid_argument("Invalid solid grid resolution or padding");
  std::array<float, 3> extent;
  for (unsigned i = 0; i < 3; ++i) {
    if (!std::isfinite(bounds[i]) || !std::isfinite(bounds[i + 3]) ||
        bounds[i + 3] < bounds[i])
      throw std::invalid_argument("Invalid solid grid bounds");
    extent[i] = bounds[i + 3] - bounds[i];
  }
  SolidGridLayout grid;
  grid.cell_size =
      std::max({extent[0], extent[1], extent[2]}) / float(resolution);
  if (!(grid.cell_size > 0) || !std::isfinite(grid.cell_size))
    throw std::invalid_argument("Solid grid requires positive finite extent");
  for (unsigned i = 0; i < 3; ++i) {
    grid.origin[i] = bounds[i];
    if (padding_cells > 0)
      grid.origin[i] -= grid.cell_size * float(padding_cells);
    float cells = extent[i] / grid.cell_size;
    if (!std::isfinite(cells) ||
        double(cells) >
            std::numeric_limits<int>::max() - 2. * padding_cells - 1)
      throw std::invalid_argument("Solid grid dimensions overflow");
    grid.dimensions[i] = 2 * padding_cells + 1 + int(cells);
  }
  return grid;
}
} // namespace meshmixer::recovered

namespace meshmixer::recovered {
SolidPolygonizerLayout
solid_polygonizer_layout(const std::array<float, 6> &bounds,
                         unsigned resolution) {
  if (!resolution)
    throw std::invalid_argument("Invalid polygonizer resolution");
  SolidPolygonizerLayout result;
  std::array<float, 3> extent;
  for (unsigned i = 0; i < 3; ++i) {
    if (!std::isfinite(bounds[i]) || !std::isfinite(bounds[i + 3]) ||
        bounds[i + 3] < bounds[i])
      throw std::invalid_argument("Invalid polygonizer bounds");
    extent[i] = bounds[i + 3] - bounds[i];
    result.center[i] = extent[i] * .5f + bounds[i];
  }
  float r = float(resolution);
  result.cell_size = (extent[1] / r + extent[0] / r + extent[2] / r) / 3.f;
  if (!(result.cell_size > 0) || !std::isfinite(result.cell_size))
    throw std::invalid_argument("Polygonizer requires positive finite extent");
  for (unsigned i = 0; i < 3; ++i) {
    float cells = extent[i] / result.cell_size;
    if (!std::isfinite(cells) ||
        double(cells) > std::numeric_limits<int>::max() - 2.)
      throw std::invalid_argument("Polygonizer dimensions overflow");
    int n = int(cells) / 2 + 1;
    result.minimum_cell[i] = -n;
    result.maximum_cell[i] = n;
  }
  return result;
}
} // namespace meshmixer::recovered

namespace meshmixer::recovered {
unsigned solid_next_cube_edge(unsigned edge, unsigned face) {
  if (edge >= 12 || face >= 6)
    throw std::invalid_argument("Invalid polygonizer edge or face");
  constexpr unsigned firstFace[12] = {0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3};
  constexpr unsigned first[12] = {3, 2, 0, 1, 6, 7, 5, 4, 4, 0, 1, 5};
  constexpr unsigned second[12] = {8, 11, 10, 9, 9, 10, 8, 11, 2, 7, 6, 3};
  return face == firstFace[edge] ? first[edge] : second[edge];
}
} // namespace meshmixer::recovered
