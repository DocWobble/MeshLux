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
