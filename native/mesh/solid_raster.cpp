#include "solid_raster.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <stdexcept>
namespace meshmixer::recovered {
void solid_sample_band_cell(const SolidGridLayout &grid,
                            std::vector<float> &values,
                            const std::array<int, 3> &center,
                            const SolidBandOptions &options,
                            const SolidNearestQuery &nearest,
                            const SolidInsideQuery &inside) {
  if (!nearest || !inside || options.radius < 0 || options.radius > 1000000 ||
      !(grid.cell_size > 0) || !std::isfinite(grid.cell_size))
    throw std::invalid_argument("Invalid solid band sampling arguments");
  size_t samples = 1;
  std::array<int, 3> low, high;
  for (unsigned i = 0; i < 3; ++i) {
    if (grid.dimensions[i] <= 0 || center[i] < 0 ||
        center[i] >= grid.dimensions[i] ||
        size_t(grid.dimensions[i]) > values.size() / samples)
      throw std::invalid_argument("Invalid solid band grid");
    samples *= grid.dimensions[i];
    low[i] = std::max(0, center[i] - options.radius);
    high[i] = int(std::min<long long>(grid.dimensions[i] - 1,
                                      static_cast<long long>(center[i]) +
                                          options.radius));
  }
  if (samples != values.size())
    throw std::invalid_argument("Solid grid storage size differs");
  float sign = options.inside_fill >= 0 ? 1.f : -1.f;
  for (int z = low[2]; z <= high[2]; ++z)
    for (int y = low[1]; y <= high[1]; ++y)
      for (int x = low[0]; x <= high[0]; ++x) {
        size_t index =
            (size_t(z) * grid.dimensions[1] + y) * grid.dimensions[0] + x;
        float old = values[index];
        if (old != options.inside_fill && old != options.outside_fill &&
            old != 0)
          continue;
        SolidPoint p{(float(x) + .5f) * grid.cell_size + grid.origin[0],
                     (float(y) + .5f) * grid.cell_size + grid.origin[1],
                     (float(z) + .5f) * grid.cell_size + grid.origin[2]};
        auto q = nearest(p);
        double dx = double(p[0]) - double(q[0]),
               dy = double(p[1]) - double(q[1]),
               dz = double(p[2]) - double(q[2]);
        float distance = float(std::sqrt(dy * dy + dx * dx + dz * dz));
        bool contained = inside(p, options.robust_inside ? 5u : 1u,
                                options.robust_inside ? 2u : 3u);
        distance *= sign;
        values[index] = contained ? distance : -distance;
      }
}
} // namespace meshmixer::recovered

namespace meshmixer::recovered {
float solid_grid_value(const SolidGridLayout &grid,
                       const std::vector<float> &values,
                       const SolidPoint &point) {
  if (!(grid.cell_size > 0) || !std::isfinite(grid.cell_size))
    throw std::invalid_argument("Invalid solid scalar grid");
  size_t count = 1;
  std::array<int, 3> low, high;
  SolidPoint t;
  for (unsigned i = 0; i < 3; ++i) {
    if (grid.dimensions[i] < 3 ||
        size_t(grid.dimensions[i]) > values.size() / count ||
        !std::isfinite(point[i]))
      throw std::invalid_argument("Invalid solid scalar grid");
    count *= grid.dimensions[i];
    float coordinate = (point[i] - grid.origin[i]) / grid.cell_size;
    if (!std::isfinite(coordinate) ||
        std::abs(double(coordinate)) > 2000000000.)
      throw std::invalid_argument(
          "Solid scalar query exceeds representable coordinates");
    low[i] = std::clamp(int(float(std::floor(double(coordinate)))), 1,
                        grid.dimensions[i] - 2);
    float center = (float(low[i]) + .5f) * grid.cell_size + grid.origin[i];
    if (point[i] < center) {
      --low[i];
      center -= grid.cell_size;
      low[i] = std::max(low[i], 0);
    }
    high[i] = std::min(low[i] + 1, grid.dimensions[i] - 1);
    t[i] = (point[i] - center) / grid.cell_size;
  }
  if (count != values.size())
    throw std::invalid_argument("Solid scalar grid storage differs");
  auto value = [&](int x, int y, int z) {
    return values[(size_t(z) * grid.dimensions[1] + y) * grid.dimensions[0] +
                  x];
  };
  float result = 0;
  bool first = true;
  for (unsigned x = 0; x < 2; ++x)
    for (unsigned y = 0; y < 2; ++y)
      for (unsigned z = 0; z < 2; ++z) {
        float term = value(x ? high[0] : low[0], y ? high[1] : low[1],
                           z ? high[2] : low[2]);
        term *= x ? t[0] : 1.f - t[0];
        term *= y ? t[1] : 1.f - t[1];
        term *= z ? t[2] : 1.f - t[2];
        if (first) {
          result = term;
          first = false;
        } else
          result += term;
      }
  return result;
}
} // namespace meshmixer::recovered

namespace meshmixer::recovered {
namespace {
bool same_oriented_hit(const SolidRayHit &a, float normal_a,
                       const SolidRayHit &b, float normal_b) {
  for (unsigned i = 0; i < 3; ++i)
    if (double(std::abs(a.point[i] - b.point[i])) > 1e-6)
      return false;
  return (normal_a <= 0 || normal_b >= 0) && (normal_a >= 0 || normal_b <= 0) &&
         double(std::abs(normal_a)) >= 1e-6 &&
         double(std::abs(normal_b)) >= 1e-6;
}
} // namespace
std::vector<SolidRayHit>
solid_ray_intervals(const std::vector<SolidRayHit> &hits,
                    const std::vector<float> &normals) {
  if (hits.size() != normals.size())
    throw std::invalid_argument("Ray hits and normals differ in length");
  for (size_t i = 0; i < hits.size(); ++i) {
    if (!std::isfinite(normals[i]))
      throw std::invalid_argument("Nonfinite ray normal");
    for (float p : hits[i].point)
      if (!std::isfinite(p))
        throw std::invalid_argument("Nonfinite ray hit");
  }
  std::vector<SolidRayHit> result;
  if (hits.size() == 1)
    return result;
  int initial = 0;
  std::optional<SolidRayHit> saved;
  for (;;) {
    int count = initial;
    bool seen = false;
    size_t start = hits.size();
    for (size_t i = 0; i < hits.size(); ++i) {
      if (i &&
          same_oriented_hit(hits[i], normals[i], hits[i - 1], normals[i - 1]))
        continue;
      bool outside = count < 1;
      if (double(normals[i]) <= 1e-6) {
        if (double(normals[i]) >= -1e-6)
          continue;
        ++count;
      } else
        --count;
      if (outside && count == 1) {
        start = i;
        saved = hits[i];
      } else if (!outside && count == 0) {
        if (!saved)
          throw std::domain_error(
              "Ray intersections have no valid entering boundary");
        result.push_back(*saved);
        result.push_back(hits[i]);
        start = hits.size();
        saved->triangle = std::numeric_limits<unsigned>::max();
      } else if (count > 0 && !seen) {
        start = i;
        saved = hits[i];
      }
      seen = true;
    }
    if (count > 0) {
      if (start < hits.size() && start != hits.size() - 1) {
        result.push_back(*saved);
        result.push_back(hits.back());
      }
      return result;
    }
    if (count >= 0)
      return result;
    result.clear();
    initial = -count;
  }
}
} // namespace meshmixer::recovered
