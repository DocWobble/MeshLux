#include "solid_raster.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <optional>
#include <stdexcept>
namespace meshmixer::recovered {
void solid_stamp_thickness_sphere(const SolidGridLayout &grid,
                                  std::vector<float> &values,
                                  const SolidPoint &center, float radius,
                                  int padding) {
  if (!(grid.cell_size > 0) || !std::isfinite(grid.cell_size) ||
      !std::isfinite(radius) || radius < 0 || padding < 0)
    throw std::invalid_argument("Invalid thickness sphere");
  std::size_t count = 1;
  std::array<int, 3> lo, hi;
  for (unsigned a = 0; a < 3; ++a) {
    int n = grid.dimensions[a];
    if (n <= 0 || std::size_t(n) > values.size() / count ||
        !std::isfinite(center[a]) || !std::isfinite(grid.origin[a]))
      throw std::invalid_argument("Invalid thickness grid");
    count *= n;
    float lower = float(std::floor(
        double(((center[a] - radius) - grid.origin[a]) / grid.cell_size)));
    float upper = float(std::floor(
        double(((center[a] + radius) - grid.origin[a]) / grid.cell_size)));
    // Clip in double before integer conversion to avoid overflow off-grid.
    lo[a] = int(std::clamp(double(lower) - padding, 0., double(n - 1)));
    hi[a] = int(std::clamp(double(upper) + padding, 0., double(n - 1)));
  }
  if (count != values.size())
    throw std::invalid_argument("Thickness grid storage differs");
  for (int z = lo[2]; z <= hi[2]; ++z)
    for (int y = lo[1]; y <= hi[1]; ++y)
      for (int x = lo[0]; x <= hi[0]; ++x) {
        float dx =
            ((float(x) + .5f) * grid.cell_size + grid.origin[0]) - center[0];
        float dy =
            ((float(y) + .5f) * grid.cell_size + grid.origin[1]) - center[1];
        float dz =
            ((float(z) + .5f) * grid.cell_size + grid.origin[2]) - center[2];
        float distance =
            float(std::sqrt(double((dy * dy + dx * dx) + dz * dz))) - radius;
        auto &value = values[(std::size_t(z) * grid.dimensions[1] + y) *
                                 grid.dimensions[0] +
                             x];
        if (distance < value)
          value = distance;
      }
}
std::vector<SolidSurfaceSample>
solid_sample_surface(const std::vector<std::array<SolidPoint, 3>> &triangles,
                     float radius, unsigned failures, unsigned maximum,
                     const std::function<unsigned()> &random,
                     const std::function<bool()> &cancelled, bool accelerated,
                     float bucket_size) {
  if (!random || !(radius > 0) || !std::isfinite(radius) || !maximum ||
      !failures || !std::isfinite(bucket_size) || bucket_size < 0)
    throw std::invalid_argument("Invalid surface sampler options");
  for (const auto &t : triangles)
    for (const auto &p : t)
      for (float x : p)
        if (!std::isfinite(x))
          throw std::invalid_argument("Nonfinite surface sample input");
  auto unit = [&] {
    auto r = random();
    if (r > 32767)
      throw std::invalid_argument("Sampler random source exceeds CRT range");
    return float(double(r) / 32767.);
  };
  std::vector<SolidSurfaceSample> result;
  if (triangles.empty())
    return result;
  SolidPoint origin = triangles[0][0], upper = origin;
  for (const auto &t : triangles)
    for (const auto &p : t)
      for (unsigned a = 0; a < 3; ++a) {
        origin[a] = std::min(origin[a], p[a]);
        upper[a] = std::max(upper[a], p[a]);
      }
  float extent = std::max(
      {upper[0] - origin[0], upper[1] - origin[1], upper[2] - origin[2]});
  float width = std::max(extent * .0078125f,
                         bucket_size > 0 ? bucket_size : radius * 10.f);
  if (!(width > 0) || !std::isfinite(width))
    throw std::invalid_argument("Unrepresentable surface sampler cell size");
  using Cell = std::array<int, 3>;
  std::map<Cell, std::vector<unsigned>> buckets;
  auto cell = [&](const SolidPoint &p, float padding) {
    Cell key;
    for (unsigned a = 0; a < 3; ++a) {
      float v = std::floor(((p[a] + padding) - origin[a]) / width);
      if (!std::isfinite(v) ||
          double(v) < double(std::numeric_limits<int>::min()) ||
          double(v) > double(std::numeric_limits<int>::max() - 1))
        throw std::runtime_error("Unrepresentable surface sampling bucket");
      key[a] = int(v);
    }
    return key;
  };
  unsigned rejected = 0;
  do {
    if (cancelled && cancelled())
      throw std::runtime_error("Make Solid cancelled");
    if (result.size() >= maximum)
      break;
    unsigned id = std::min(unsigned(unit() * float(triangles.size())),
                           unsigned(triangles.size() - 1));
    float radial = unit(), split = unit();
    float root = std::sqrt(radial), w2 = root * split;
    float w0 = 1.f - root, w1 = (1.f - split) * root;
    SolidPoint p;
    for (unsigned a = 0; a < 3; ++a)
      p[a] = (w0 * triangles[id][0][a] + w1 * triangles[id][1][a]) +
             w2 * triangles[id][2][a];
    bool blocked = false;
    auto close = [&](const SolidSurfaceSample &old) {
      float dx = old.point[0] - p[0], dy = old.point[1] - p[1],
            dz = old.point[2] - p[2];
      float distance = float(std::sqrt(double((dy * dy + dx * dx) + dz * dz)));
      return distance < radius + radius;
    };
    if (accelerated) {
      float search = result.empty() ? 0.f : radius * 1.1f;
      auto lo = cell(p, -search), hi = cell(p, search);
      for (int z = lo[2]; z <= hi[2] && !blocked; ++z)
        for (int y = lo[1]; y <= hi[1] && !blocked; ++y)
          for (int x = lo[0]; x <= hi[0] && !blocked; ++x) {
            auto found = buckets.find({x, y, z});
            if (found != buckets.end())
              for (unsigned id : found->second)
                if (close(result[id])) {
                  blocked = true;
                  break;
                }
          }
    } else {
      for (const auto &old : result)
        if (close(old)) {
          blocked = true;
          break;
        }
    }
    if (blocked)
      ++rejected;
    else {
      if (accelerated)
        buckets[cell(p, 0)].push_back(unsigned(result.size()));
      result.push_back({p, id});
      rejected = 0;
    }
  } while (rejected < failures);
  return result;
}
SolidThicknessMeasurement
solid_measure_thickness(const SolidPoint &center, float radius,
                        unsigned iterations, const SolidNearestQuery &nearest) {
  if (!nearest || !std::isfinite(radius) || radius < 0 || iterations > 1000000)
    throw std::invalid_argument("Invalid thickness measurement");
  for (float p : center)
    if (!std::isfinite(p))
      throw std::invalid_argument("Invalid thickness centre");
  SolidThicknessMeasurement result{center, 0};
  for (unsigned i = 0; i < iterations; ++i) {
    auto q = nearest(result.center);
    SolidPoint direction;
    for (unsigned a = 0; a < 3; ++a)
      direction[a] = q[a] - result.center[a];
    float length = float(std::sqrt(
        double((direction[1] * direction[1] + direction[0] * direction[0]) +
               direction[2] * direction[2])));
    if (length <= 1e-6f) {
      length = 0;
      direction = {};
    } else {
      float inv = 1.f / length;
      for (auto &d : direction)
        d *= inv;
    }
    if (length < radius) {
      float step = (radius - length) * .25f;
      float cap = radius * .2f;
      if (step < cap)
        cap = step;
      for (unsigned a = 0; a < 3; ++a)
        result.center[a] = result.center[a] - direction[a] * cap;
      result.distance = length;
    }
  }
  return result;
}
void solid_fill_rays(const SolidGridLayout &grid, std::vector<float> &values,
                     float inside, const SolidAxisRayQuery &ray,
                     const SolidTriangleNormalQuery &normal) {
  if (!ray || !normal || !(grid.cell_size > 0) ||
      !std::isfinite(grid.cell_size))
    throw std::invalid_argument("Invalid ray rasterizer arguments");
  size_t count = 1;
  for (int n : grid.dimensions) {
    if (n <= 0 || size_t(n) > values.size() / count)
      throw std::invalid_argument("Invalid ray grid");
    count *= n;
  }
  if (count != values.size())
    throw std::invalid_argument("Ray grid storage differs");
  for (int z = 0; z < grid.dimensions[2]; ++z)
    for (int y = 0; y < grid.dimensions[1]; ++y) {
      SolidPoint origin{grid.origin[0] - grid.cell_size * 100.f,
                        (float(y) + .5f) * grid.cell_size + grid.origin[1],
                        grid.cell_size * (float(z) + .5f) + grid.origin[2]};
      auto hits = ray(origin, 0);
      std::vector<float> dots;
      for (const auto &hit : hits) {
        auto n = normal(hit.triangle);
        dots.push_back((0.f * n[1] + 1.f * n[0]) + 0.f * n[2]);
      }
      auto intervals = solid_ray_intervals(hits, dots);
      for (size_t i = 0; i < intervals.size(); i += 2) {
        auto first = intervals[i].point, last = intervals[i + 1].point;
        int begin =
            int(std::floor((first[0] - grid.origin[0]) / grid.cell_size));
        int end = int(std::floor((last[0] - grid.origin[0]) / grid.cell_size));
        int row = int(std::floor((first[1] - grid.origin[1]) / grid.cell_size));
        int slice =
            int(std::floor((first[2] - grid.origin[2]) / grid.cell_size));
        if (begin < 0 || end >= grid.dimensions[0] || row < 0 ||
            row >= grid.dimensions[1] || slice < 0 ||
            slice >= grid.dimensions[2])
          throw std::domain_error("Ray interval falls outside grid");
        for (int x = begin; x <= end; ++x)
          values[(size_t(slice) * grid.dimensions[1] + row) *
                     grid.dimensions[0] +
                 x] = inside;
      }
    }
}
std::vector<float> solid_rasterize_rays(const SolidGridLayout &grid,
                                        const SolidBandOptions &options,
                                        bool compute_band,
                                        const SolidAxisRayQuery &ray,
                                        const SolidTriangleNormalQuery &normal,
                                        const SolidNearestQuery &nearest,
                                        const SolidInsideQuery &inside) {
  size_t count = 1;
  for (int n : grid.dimensions) {
    if (n <= 0 || size_t(n) > std::numeric_limits<size_t>::max() / count)
      throw std::invalid_argument("Invalid raster dimensions");
    count *= n;
  }
  std::vector<float> values(count, options.outside_fill);
  solid_fill_rays(grid, values, options.inside_fill, ray, normal);
  if (!compute_band)
    return values;
  std::vector<std::array<int, 3>> surface;
  const int nx = grid.dimensions[0], ny = grid.dimensions[1],
            nz = grid.dimensions[2];
  for (int z = 1; z < nz - 1; ++z)
    for (int y = 1; y < ny - 1; ++y)
      for (int x = 1; x < nx - 1; ++x) {
        size_t i = (size_t(z) * ny + y) * nx + x;
        float v = values[i];
        if (v == options.outside_fill)
          continue;
        if (v * values[i - 1] < 0 || v * values[i + 1] < 0 ||
            v * values[i - nx] < 0 || v * values[i + nx] < 0 ||
            v * values[i - size_t(nx) * ny] < 0 ||
            v * values[i + size_t(nx) * ny] < 0)
          surface.push_back({x, y, z});
      }
  for (const auto &cell : surface)
    solid_sample_band_cell(grid, values, cell, options, nearest, inside);
  return values;
}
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
namespace {
struct InterpolationCell {
  std::array<int, 3> low, high;
  SolidPoint t;
};
InterpolationCell interpolation_cell(const SolidGridLayout &grid,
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
  return {low, high, t};
}
} // namespace
SolidPoint solid_grid_gradient(const SolidGridLayout &grid,
                               const std::vector<float> &values,
                               const SolidPoint &point) {
  auto [low, high, t] = interpolation_cell(grid, values, point);
  auto get = [&](unsigned x, unsigned y, unsigned z) {
    return values[(size_t(z ? high[2] : low[2]) * grid.dimensions[1] +
                   (y ? high[1] : low[1])) *
                      grid.dimensions[0] +
                  (x ? high[0] : low[0])];
  };
  float v000 = get(0, 0, 0), v001 = get(0, 0, 1), v010 = get(0, 1, 0),
        v011 = get(0, 1, 1), v100 = get(1, 0, 0), v101 = get(1, 0, 1),
        v110 = get(1, 1, 0), v111 = get(1, 1, 1);
  float x = t[0], y = t[1], z = t[2], ix = 1.f - x, iy = 1.f - y, iz = 1.f - z;
  float m000 = v000 * ix, m001 = v001 * ix, m010 = v010 * ix, m011 = v011 * ix,
        m100 = v100 * x, m101 = v101 * x, m110 = v110 * x, m111 = v111 * x;
  float a000 = iy * m000, a010 = m010 * y, a011 = m011 * y, a100 = m100 * iy,
        a101 = m101 * iy, a110 = m110 * y, a111 = m111 * y;
  SolidPoint result;
  result[2] =
      ((((((m001 * iy - a000) - a010) + a011) - a100) + a101) - a110) + a111;
  result[1] = ((((m010 * iz - (iz * m000 + m001 * z)) + m011 * z) - m100 * iz) -
               m101 * z) +
              m110 * iz + m111 * z;
  result[0] = (v100 * iy * iz - (v001 * iy * z + v000 * iy * iz +
                                 v010 * y * iz + v011 * y * z)) +
              v101 * iy * z + v110 * y * iz + v111 * y * z;
  return result;
}
float solid_grid_value(const SolidGridLayout &grid,
                       const std::vector<float> &values,
                       const SolidPoint &point) {
  auto [low, high, t] = interpolation_cell(grid, values, point);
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
