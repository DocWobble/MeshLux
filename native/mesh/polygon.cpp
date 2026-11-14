#include "polygon.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <stdexcept>
namespace meshmixer::recovered {
namespace {
using Point = std::array<double, 3>;
Point subtract(const Point &a, const Point &b) {
  return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
Point cross(const Point &a, const Point &b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
          a[0] * b[1] - a[1] * b[0]};
}
double dot(const Point &a, const Point &b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
} // namespace
PolygonTriangulation triangulate_polygon(const std::vector<Point> &input,
                                         double max_deviation) {
  if (input.size() < 3 || !std::isfinite(max_deviation) || max_deviation < 0)
    throw std::invalid_argument("Invalid polygon or planarity tolerance");
  Point origin = input[0], normal{};
  std::vector<Point> points;
  for (const auto &source : input) {
    auto p = subtract(source, origin);
    for (auto x : p)
      if (!std::isfinite(x))
        throw std::invalid_argument("Boundary has non-finite coordinates");
    points.push_back(p);
  }
  for (unsigned i = 0; i < points.size(); ++i) {
    auto n = cross(points[i], points[(i + 1) % points.size()]);
    for (unsigned axis = 0; axis < 3; ++axis)
      normal[axis] += n[axis];
  }
  double length = std::sqrt(dot(normal, normal));
  if (length == 0)
    throw std::invalid_argument("Boundary has no stable plane");
  for (auto &x : normal)
    x /= length;
  unsigned drop = 0;
  for (unsigned axis = 1; axis < 3; ++axis)
    if (std::abs(normal[axis]) > std::abs(normal[drop]))
      drop = axis;
  using Point2 = std::array<long double, 2>;
  std::vector<Point2> projected;
  long double scale = 0;
  for (const auto &point : points) {
    if (std::abs(dot(point, normal)) > max_deviation)
      throw std::invalid_argument("Boundary exceeds the planarity tolerance");
    Point2 p{point[(drop + 1) % 3], point[(drop + 2) % 3]};
    projected.push_back(p);
    scale = std::max({scale, std::abs(p[0]), std::abs(p[1])});
  }
  const long double epsilon =
      scale * scale * std::numeric_limits<long double>::epsilon() * 128;
  auto turn = [&](unsigned a, unsigned b, unsigned c) {
    const auto &x = projected[a];
    const auto &y = projected[b];
    const auto &z = projected[c];
    return (y[0] - x[0]) * (z[1] - x[1]) - (y[1] - x[1]) * (z[0] - x[0]);
  };
  auto segmentsMeet = [&](unsigned a, unsigned b, unsigned c, unsigned d) {
    auto side = [&](long double value) {
      return value > epsilon ? 1 : value < -epsilon ? -1 : 0;
    };
    int abC = side(turn(a, b, c)), abD = side(turn(a, b, d)),
        cdA = side(turn(c, d, a)), cdB = side(turn(c, d, b));
    if (abC * abD < 0 && cdA * cdB < 0)
      return true;
    auto on = [&](unsigned x, unsigned y, unsigned p) {
      return projected[p][0] >= std::min(projected[x][0], projected[y][0]) &&
             projected[p][0] <= std::max(projected[x][0], projected[y][0]) &&
             projected[p][1] >= std::min(projected[x][1], projected[y][1]) &&
             projected[p][1] <= std::max(projected[x][1], projected[y][1]);
    };
    return (!abC && on(a, b, c)) || (!abD && on(a, b, d)) ||
           (!cdA && on(c, d, a)) || (!cdB && on(c, d, b));
  };
  for (unsigned a = 0; a < input.size(); ++a)
    for (unsigned c = a + 1; c < input.size(); ++c) {
      unsigned b = (a + 1) % input.size(), d = (c + 1) % input.size();
      if (a == d || b == c)
        continue;
      if (segmentsMeet(a, b, c, d))
        throw std::invalid_argument(
            "Boundary is self-intersecting or self-touching");
    }
  long double area = 0;
  for (unsigned i = 0; i < projected.size(); ++i)
    area += projected[i][0] * projected[(i + 1) % projected.size()][1] -
            projected[(i + 1) % projected.size()][0] * projected[i][1];
  if (std::abs(area) <= epsilon)
    throw std::invalid_argument("Boundary has zero projected area");
  const int sign = area > 0 ? 1 : -1;
  const unsigned count = input.size();
  std::vector<unsigned> previous(count), next(count);
  std::vector<bool> active(count, true);
  for (unsigned i = 0; i < count; ++i) {
    previous[i] = (i + count - 1) % count;
    next[i] = (i + 1) % count;
  }
  auto isEar = [&](unsigned b) {
    auto a = previous[b], c = next[b];
    if (sign * turn(a, b, c) <= epsilon)
      return false;
    for (unsigned p = 0; p < count; ++p) {
      if (!active[p] || p == a || p == b || p == c)
        continue;
      if (sign * turn(previous[p], p, next[p]) > epsilon)
        continue;
      if (sign * turn(a, b, p) >= -epsilon &&
          sign * turn(b, c, p) >= -epsilon && sign * turn(c, a, p) >= -epsilon)
        return false;
    }
    return true;
  };
  std::set<unsigned> ears;
  for (unsigned i = 0; i < count; ++i)
    if (isEar(i))
      ears.insert(i);
  std::vector<std::array<unsigned, 3>> patch;
  unsigned remaining = count;
  while (remaining > 3) {
    if (ears.empty())
      throw std::invalid_argument(
          "Could not triangulate this opening without degeneracies");
    auto b = *ears.begin(), a = previous[b], c = next[b];
    patch.push_back({a, b, c});
    active[b] = false;
    next[a] = c;
    previous[c] = a;
    ears.erase(b);
    --remaining;
    for (auto neighbor : {a, c}) {
      ears.erase(neighbor);
      if (isEar(neighbor))
        ears.insert(neighbor);
    }
  }
  unsigned a = 0;
  while (!active[a])
    ++a;
  auto b = next[a], c = next[b];
  if (sign * turn(a, b, c) <= epsilon)
    throw std::invalid_argument("Patch has a degenerate final triangle");
  patch.push_back({a, b, c});

  return {std::move(patch), origin, normal, drop};
}
} // namespace meshmixer::recovered
