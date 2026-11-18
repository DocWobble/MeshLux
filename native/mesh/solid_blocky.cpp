#include "solid_blocky.hpp"
#include <cmath>
#include <map>
#include <stdexcept>
namespace meshmixer::recovered {
SolidPolygonizerMesh solid_blocky(const SolidGridLayout &grid,
                                  const std::vector<float> &values,
                                  const SolidExtractionLimits &limits) {
  if (!std::isfinite(grid.cell_size))
    throw std::invalid_argument("Nonfinite Blocky cell size");
  for (float v : grid.origin)
    if (!std::isfinite(v))
      throw std::invalid_argument("Nonfinite Blocky origin");
  size_t size = 1;
  for (int n : grid.dimensions) {
    if (n < 3 || size > values.size() / size_t(n))
      throw std::invalid_argument("Invalid Blocky grid");
    size *= n;
  }
  if (size != values.size() || !(grid.cell_size > 0))
    throw std::invalid_argument("Invalid Blocky field");
  constexpr int neighbor[6][3] = {{-1, 0, 0}, {1, 0, 0},  {0, -1, 0},
                                  {0, 1, 0},  {0, 0, -1}, {0, 0, 1}};
  constexpr int corners[6][4][3] = {
      {{-1, -1, -1}, {-1, 1, -1}, {-1, 1, 1}, {-1, -1, 1}},
      {{1, -1, -1}, {1, -1, 1}, {1, 1, 1}, {1, 1, -1}},
      {{-1, -1, -1}, {-1, -1, 1}, {1, -1, 1}, {1, -1, -1}},
      {{-1, 1, -1}, {1, 1, -1}, {1, 1, 1}, {-1, 1, 1}},
      {{-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1}},
      {{-1, -1, 1}, {-1, 1, 1}, {1, 1, 1}, {1, -1, 1}}};
  auto at = [&](int x, int y, int z) {
    return values[size_t(x) +
                  size_t(grid.dimensions[0]) *
                      (size_t(y) + size_t(grid.dimensions[1]) * size_t(z))];
  };
  SolidPolygonizerMesh mesh;
  std::map<std::array<int, 3>, unsigned> vertices;
  float half = grid.cell_size * .5f;
  size_t visited = 0;
  for (int z = 1; z < grid.dimensions[2] - 1; ++z)
    for (int y = 1; y <= grid.dimensions[1] - 1; ++y)
      for (int x = 1; x <= grid.dimensions[0] - 1; ++x) {
        if (limits.cancelled && limits.cancelled())
          throw std::runtime_error("Make Solid cancelled");
        if (++visited > limits.maximum_cells)
          throw std::runtime_error("Make Solid Blocky cell budget exceeded");
        float current = at(x, y, z);
        for (unsigned side = 0; side < 6; ++side) {
          const auto &n = neighbor[side];
          if (!(current < 0 && at(x + n[0], y + n[1], z + n[2]) > 0))
            continue;
          if (mesh.triangles.size() > limits.maximum_triangles ||
              limits.maximum_triangles - mesh.triangles.size() < 2)
            throw std::runtime_error("Make Solid triangle budget exceeded");
          std::array<unsigned, 4> face;
          for (unsigned v = 0; v < 4; ++v) {
            const auto &c = corners[side][v];
            std::array<int, 3> key{2 * x + c[0], 2 * y + c[1], 2 * z + c[2]};
            auto found = vertices.find(key);
            if (found == vertices.end()) {
              SolidPoint p;
              p[0] = ((float(x) + .5f) * grid.cell_size + grid.origin[0]) +
                     float(c[0]) * half;
              p[1] = ((float(y) + .5f) * grid.cell_size + grid.origin[1]) +
                     float(c[1]) * half;
              p[2] = (grid.cell_size * (float(z) + .5f) + grid.origin[2]) +
                     float(c[2]) * half;
              unsigned id = unsigned(mesh.vertices.size());
              mesh.vertices.push_back(p);
              vertices.emplace(key, id);
              face[v] = id;
            } else
              face[v] = found->second;
          }
          mesh.triangles.push_back({face[0], face[2], face[1]});
          mesh.triangles.push_back({face[0], face[3], face[2]});
        }
      }
  return mesh;
}
} // namespace meshmixer::recovered
