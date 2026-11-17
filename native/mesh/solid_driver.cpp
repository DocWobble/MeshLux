#include "solid_driver.hpp"
#include "solid_queries.hpp"
#include <algorithm>
#include <climits>
#include <cmath>
#include <map>
#include <stdexcept>
namespace meshmixer::recovered {
SolidDriverGrid solid_driver_grid(const std::array<float, 6> &bounds,
                                  unsigned solid_resolution,
                                  unsigned mesh_resolution, float offset,
                                  bool distance, float inside, float outside,
                                  bool quick) {
  if (!solid_resolution || !mesh_resolution || !std::isfinite(offset))
    throw std::invalid_argument("Invalid solid driver settings");
  auto expanded = bounds;
  if (distance && offset > 0)
    for (unsigned a = 0; a < 3; ++a) {
      expanded[a] -= offset;
      expanded[a + 3] += offset;
    }
  auto layout = solid_grid_layout(expanded, solid_resolution, 5);
  unsigned radius = std::clamp(solid_resolution / mesh_resolution + 1, 2u, 10u);
  if (offset != 0 && float(radius - 1) * layout.cell_size < std::abs(offset)) {
    double cells = std::ceil(std::abs(offset) / layout.cell_size);
    if (cells > INT_MAX - 1)
      throw std::overflow_error("Solid offset exceeds band range");
    radius = unsigned(cells) + 1;
  }
  return {layout, {inside, outside, int(radius), !quick}, distance};
}
std::vector<SolidPoint> solid_surface_seeds(const Mesh &mesh, float offset) {
  auto live = [](int count) { return count > 0 && count != INT_MAX; };
  using Pair = std::pair<unsigned, unsigned>;
  std::map<Pair, std::array<unsigned, 2>> edges;
  for (unsigned id = 0; id < mesh.edge_pool().extent(); ++id) {
    const auto &edge = mesh.edge_pool().record(id);
    if (live(edge.reference_count))
      edges[{edge.vertices[0], edge.vertices[1]}] = edge.triangles;
  }
  std::vector<std::array<unsigned, 3>> adjacent(mesh.triangle_pool().extent(),
                                                {UINT_MAX, UINT_MAX, UINT_MAX});
  for (unsigned id = 0; id < adjacent.size(); ++id) {
    const auto &face = mesh.triangle_pool().record(id);
    if (!live(face.reference_count))
      continue;
    for (unsigned c = 0; c < 3; ++c) {
      auto key = std::minmax(face.vertices[c], face.vertices[(c + 1) % 3]);
      auto it = edges.find(key);
      if (it != edges.end())
        adjacent[id][c] = it->second[0] == id ? it->second[1] : it->second[0];
    }
  }
  std::vector<bool> visited(adjacent.size());
  std::vector<SolidPoint> seeds;
  for (unsigned first = 0; first < adjacent.size(); ++first) {
    if (visited[first] ||
        !live(mesh.triangle_pool().record(first).reference_count))
      continue;
    std::vector<unsigned> stack{first};
    size_t count = 0;
    while (!stack.empty()) {
      unsigned id = stack.back();
      stack.pop_back();
      if (visited[id])
        continue;
      visited[id] = true;
      if (count % 500 == 0) {
        const auto &face = mesh.triangle_pool().record(id);
        std::array<SolidPoint, 3> points;
        for (unsigned v = 0; v < 3; ++v)
          points[v] = mesh.vertex_pool().record(face.vertices[v]).position;
        SolidPoint point;
        for (unsigned a = 0; a < 3; ++a)
          point[a] =
              (points[2][a] + (points[0][a] + points[1][a])) * (1.f / 3.f);
        if (std::abs(offset) > 0) {
          SolidDoubleTriangle d;
          for (unsigned v = 0; v < 3; ++v)
            for (unsigned a = 0; a < 3; ++a)
              d[v][a] = points[v][a];
          auto normal = solid_triangle_normal(d);
          for (unsigned a = 0; a < 3; ++a)
            point[a] = point[a] + float(normal[a]) * offset;
        }
        seeds.push_back(point);
      }
      ++count;
      for (unsigned neighbor : adjacent[id])
        if (neighbor != UINT_MAX && !visited[neighbor])
          stack.push_back(neighbor);
    }
  }
  return seeds;
}
} // namespace meshmixer::recovered
