#include "solid_polygonizer.hpp"
#include "solid_grid.hpp"
#include <cmath>
#include <set>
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
SolidCellIndex solid_polygonizer_cell(const SolidPolygonizerLayout &layout,
                                      const SolidPoint &point) {
  SolidCellIndex result;
  for (unsigned a = 0; a < 3; ++a) {
    float delta = point[a] - layout.center[a];
    float half = layout.cell_size * .5f;
    float step = std::floor(std::abs(delta) / half);
    int cell = int(std::ceil(step * .5f));
    result[a] = delta <= 0 ? -cell : cell;
  }
  return result;
}
std::optional<SolidSeedBracket>
solid_seed_bracket(float cell_size, const SolidPoint &seed,
                   const SolidGradientQuery &query, bool accept_zero_negative) {
  if (!query || !std::isfinite(cell_size) || cell_size <= 0)
    throw std::invalid_argument("Invalid seed bracket input");
  auto normalize = [](SolidPoint p, bool first) {
    float squared = first ? (p[0] * p[0] + p[1] * p[1]) + p[2] * p[2]
                          : (p[1] * p[1] + p[0] * p[0]) + p[2] * p[2];
    float length = float(std::sqrt(double(squared)));
    if (length <= 1e-6f)
      return SolidPoint{0, 0, 0};
    float inverse = 1.f / length;
    for (float &v : p)
      v *= inverse;
    return p;
  };
  auto initial = query(seed);
  auto direction = normalize(initial.gradient, true);
  float sign = initial.shifted_value >= 0 ? -1.f : 1.f;
  float step = sign * (cell_size / 1.1f);
  SolidPoint point;
  for (unsigned a = 0; a < 3; ++a)
    point[a] = direction[a] * step + seed[a];
  auto current = query(point);
  int attempts = 0;
  while (current.shifted_value * sign < 0 && attempts < 10) {
    direction = normalize(current.gradient, false);
    for (unsigned a = 0; a < 3; ++a)
      point[a] = point[a] + direction[a] * step;
    current = query(point);
    ++attempts;
  }
  if (attempts == 10)
    return {};
  SolidSeedBracket bracket =
      sign <= 0 ? SolidSeedBracket{point, seed, current.shifted_value,
                                   initial.shifted_value}
                : SolidSeedBracket{seed, point, initial.shifted_value,
                                   current.shifted_value};
  if ((bracket.negative_value < 0 ||
       (accept_zero_negative && bracket.negative_value == 0)) &&
      bracket.positive_value > 0)
    return bracket;
  return {};
}
SolidCubeEmitter::SolidCubeEmitter(float level, int iterations,
                                   SolidFieldQuery field, bool flip,
                                   size_t maximum_triangles)
    : level_(level), iterations_(iterations), field_(std::move(field)),
      flip_(flip), maximum_triangles_(maximum_triangles) {}
void SolidCubeEmitter::add_cell(const SolidCellIndex &cell,
                                const std::array<SolidPoint, 8> &points,
                                const std::array<float, 8> &values) {
  static const auto topology = solid_cube_topology();
  constexpr unsigned first[12] = {0, 2, 0, 1, 4, 6, 4, 5, 0, 1, 2, 3};
  constexpr unsigned second[12] = {1, 3, 2, 3, 5, 7, 6, 7, 4, 5, 6, 7};
  unsigned mask = 0;
  for (unsigned c = 0; c < 8; ++c) {
    if (!std::isfinite(values[c]))
      throw std::invalid_argument("Nonfinite cube value");
    if (values[c] > 0)
      mask |= 1u << c;
  }
  auto index = [&](unsigned c) {
    return SolidCellIndex{cell[0] + int((c >> 2) & 1),
                          cell[1] + int((c >> 1) & 1), cell[2] + int(c & 1)};
  };
  for (const auto &loop : topology[mask]) {
    std::vector<unsigned> ids;
    for (unsigned edge : loop) {
      unsigned a = first[edge], b = second[edge];
      std::array<SolidCellIndex, 2> key{index(a), index(b)};
      if (key[1] < key[0])
        std::swap(key[0], key[1]);
      auto found = edges_.find(key);
      unsigned id;
      if (found == edges_.end()) {
        auto point = solid_edge_root(points[a], points[b], values[a], values[b],
                                     level_, iterations_, field_);
        id = mesh_.vertices.size();
        mesh_.vertices.push_back(point);
        edges_.emplace(key, id);
      } else
        id = found->second;
      ids.push_back(id);
      if (ids.size() >= 3) {
        if (mesh_.triangles.size() >= maximum_triangles_)
          throw std::runtime_error("Make Solid triangle budget exceeded");
        unsigned previous = ids[ids.size() - 2];
        mesh_.triangles.push_back(
            flip_ ? std::array<unsigned, 3>{ids[0], previous, id}
                  : std::array<unsigned, 3>{ids[0], id, previous});
      }
    }
  }
}
static SolidPolygonizerMesh
polygonize_impl(const SolidPolygonizerLayout &layout,
                const std::vector<SolidCellIndex> &seeds, float level,
                int iterations, const SolidFieldQuery &field, bool flip,
                const std::vector<SolidPoint> *surface_seeds,
                const SolidGradientQuery &gradient,
                const SolidExtractionLimits &limits) {
  if (!field || !std::isfinite(layout.cell_size) || layout.cell_size <= 0)
    throw std::invalid_argument("Invalid polygonizer field or layout");
  struct Corner {
    SolidPoint point;
    float value;
  };
  struct Cell {
    SolidCellIndex index;
    std::array<Corner, 8> corners;
  };
  std::map<SolidCellIndex, Corner> corners;
  std::set<SolidCellIndex> visited;
  std::vector<Cell> stack;
  SolidCubeEmitter emitter(level, iterations, field, flip,
                           limits.maximum_triangles);
  auto check = [&] {
    if (limits.cancelled && limits.cancelled())
      throw std::runtime_error("Make Solid cancelled");
    if (visited.size() > limits.maximum_cells)
      throw std::runtime_error("Make Solid extraction cell budget exceeded");
  };
  auto in_bounds = [&](const SolidCellIndex &index) {
    for (unsigned a = 0; a < 3; ++a)
      if (index[a] < layout.minimum_cell[a] ||
          index[a] > layout.maximum_cell[a])
        return false;
    return true;
  };
  auto make_cell = [&](const SolidCellIndex &index) {
    Cell cell;
    cell.index = index;
    for (unsigned c = 0; c < 8; ++c) {
      SolidCellIndex key{index[0] + int((c >> 2) & 1),
                         index[1] + int((c >> 1) & 1), index[2] + int(c & 1)};
      auto it = corners.find(key);
      if (it == corners.end()) {
        Corner corner;
        for (unsigned a = 0; a < 3; ++a)
          corner.point[a] =
              (float(key[a]) - .5f) * layout.cell_size + layout.center[a];
        corner.value = field(corner.point) - level;
        if (!std::isfinite(corner.value))
          throw std::runtime_error("Nonfinite polygonizer field");
        it = corners.emplace(key, corner).first;
      }
      cell.corners[c] = it->second;
    }
    return cell;
  };
  constexpr unsigned faces[6][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {0, 1, 4, 5},
                                    {2, 3, 6, 7}, {0, 2, 4, 6}, {1, 3, 5, 7}};
  std::size_t count = surface_seeds ? surface_seeds->size() : seeds.size();
  for (std::size_t n = 0; n < count; ++n) {
    check();
    SolidCellIndex seed;
    if (surface_seeds) {
      const auto &point = (*surface_seeds)[n];
      if (!in_bounds(solid_polygonizer_cell(layout, point)))
        continue;
      auto bracket = solid_seed_bracket(layout.cell_size, point, gradient,
                                        limits.accept_zero_negative);
      if (!bracket ||
          visited.count(solid_polygonizer_cell(layout, bracket->negative)))
        continue;
      auto root = solid_edge_root(
          bracket->negative, bracket->positive, bracket->negative_value,
          bracket->positive_value, level, iterations, field);
      seed = solid_polygonizer_cell(layout, root);
    } else
      seed = seeds[n];
    if (!in_bounds(seed) || !visited.insert(seed).second)
      continue;
    stack.push_back(make_cell(seed));
    while (!stack.empty()) {
      check();
      Cell cell = stack.back();
      stack.pop_back();
      std::array<SolidPoint, 8> points;
      std::array<float, 8> values;
      for (unsigned c = 0; c < 8; ++c) {
        points[c] = cell.corners[c].point;
        values[c] = cell.corners[c].value;
      }
      emitter.add_cell(cell.index, points, values);
      for (unsigned f = 0; f < 6; ++f) {
        bool positive = values[faces[f][0]] > 0, crossing = false;
        for (unsigned i = 1; i < 4; ++i)
          if ((values[faces[f][i]] > 0) != positive)
            crossing = true;
        if (!crossing)
          continue;
        SolidCellIndex adjacent = cell.index;
        adjacent[f / 2] += f % 2 ? 1 : -1;
        if (in_bounds(adjacent) && visited.insert(adjacent).second)
          stack.push_back(make_cell(adjacent));
      }
    }
  }
  return emitter.mesh();
}
SolidPolygonizerMesh
solid_polygonize_cells(const SolidPolygonizerLayout &layout,
                       const std::vector<SolidCellIndex> &seeds, float level,
                       int iterations, const SolidFieldQuery &field, bool flip,
                       const SolidExtractionLimits &limits) {
  return polygonize_impl(layout, seeds, level, iterations, field, flip, nullptr,
                         {}, limits);
}
SolidPolygonizerMesh solid_polygonize(const SolidPolygonizerLayout &layout,
                                      const std::vector<SolidPoint> &seeds,
                                      float level, int iterations,
                                      const SolidFieldQuery &field,
                                      const SolidGradientQuery &gradient,
                                      bool flip,
                                      const SolidExtractionLimits &limits) {
  if (!gradient)
    throw std::invalid_argument("Missing polygonizer gradient");
  return polygonize_impl(layout, {}, level, iterations, field, flip, &seeds,
                         gradient, limits);
}
} // namespace meshmixer::recovered
