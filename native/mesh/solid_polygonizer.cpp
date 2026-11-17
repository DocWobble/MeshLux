#include "solid_polygonizer.hpp"
#include "solid_grid.hpp"
#include <cmath>
#include <stdexcept>
namespace meshmixer::recovered {
std::array<SolidCubeLoops, 256> solid_cube_topology() {
  constexpr unsigned first[12] = {0, 2, 0, 1, 4, 6, 4, 5, 0, 1, 2, 3};
  constexpr unsigned second[12] = {1, 3, 2, 3, 5, 7, 6, 7, 4, 5, 6, 7};
  constexpr unsigned face1[12] = {2, 0, 0, 5, 1, 3, 4, 1, 4, 2, 3, 5};
  constexpr unsigned face2[12] = {0, 3, 4, 0, 2, 1, 1, 5, 2, 5, 4, 3};
  std::array<SolidCubeLoops, 256> table;
  for (unsigned mask = 0; mask < 256; ++mask) {
    bool visited[12] = {};
    auto positive = [&](unsigned corner) { return (mask >> corner) & 1u; };
    for (unsigned start = 0; start < 12; ++start) {
      if (visited[start] || positive(first[start]) == positive(second[start]))
        continue;
      unsigned edge = start,
               face = positive(first[start]) ? face2[start] : face1[start];
      std::vector<unsigned> loop;
      do {
        do {
          edge = solid_next_cube_edge(edge, face);
          visited[edge] = true;
        } while (positive(first[edge]) == positive(second[edge]));
        loop.insert(loop.begin(), edge);
        if (edge == start)
          break;
        face = face == face1[edge] ? face2[edge] : face1[edge];
      } while (true);
      table[mask].insert(table[mask].begin(), std::move(loop));
    }
  }
  return table;
}
SolidPoint solid_edge_root(const SolidPoint &a, const SolidPoint &b, float va,
                           float vb, float level, int iterations,
                           const SolidFieldQuery &field) {
  if ((iterations > 1 && !field) || !std::isfinite(va) || !std::isfinite(vb) ||
      !std::isfinite(level))
    throw std::invalid_argument("Invalid polygonizer root arguments");
  for (float p : a)
    if (!std::isfinite(p))
      throw std::invalid_argument("Nonfinite root endpoint");
  for (float p : b)
    if (!std::isfinite(p))
      throw std::invalid_argument("Nonfinite root endpoint");
  SolidPoint high = vb <= va ? a : b, low = vb <= va ? b : a;
  float upper = vb <= va ? va : vb, lower = vb <= va ? vb : va;
  float t = lower == upper ? .5f : (0.f - lower) / (upper - lower);
  SolidPoint point;
  auto interpolate = [&] {
    float one = 1.f - t;
    for (unsigned i = 0; i < 3; ++i)
      point[i] = one * low[i] + t * high[i];
  };
  interpolate();
  float last = 1.f;
  for (int i = 1; i < iterations; ++i) {
    if (std::abs(last) <= 1e-5f)
      break;
    last = field(point) - level;
    if (!std::isfinite(last))
      throw std::runtime_error("Nonfinite polygonizer field value");
    if (last <= 0) {
      low = point;
      lower = last;
    } else {
      high = point;
      upper = last;
    }
    t = (0.f - lower) / (upper - lower);
    interpolate();
  }
  return point;
}
} // namespace meshmixer::recovered
