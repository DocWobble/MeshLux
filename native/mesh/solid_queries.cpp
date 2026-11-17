#include "solid_queries.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
namespace meshmixer::recovered {
std::optional<SolidTriangleRayHit>
solid_ray_triangle(const SolidDoublePoint &origin,
                   const SolidDoublePoint &direction,
                   const SolidDoubleTriangle &triangle) {
  SolidDoublePoint edge1, edge2, difference;
  for (unsigned i = 0; i < 3; ++i) {
    edge1[i] = triangle[1][i] - triangle[0][i];
    edge2[i] = triangle[2][i] - triangle[0][i];
    difference[i] = origin[i] - triangle[0][i];
  }
  double nx = edge2[2] * edge1[1] - edge2[1] * edge1[2],
         ny = edge2[0] * edge1[2] - edge2[2] * edge1[0],
         nz = edge2[1] * edge1[0] - edge2[0] * edge1[1];
  double denominator =
      (ny * direction[1] + nx * direction[0]) + nz * direction[2];
  double sign = 1;
  if (denominator <= 1e-12) {
    if (denominator >= -1e-12)
      return {};
    sign = -1;
    denominator = -denominator;
  }
  double s =
      (((edge2[0] * difference[2] - edge2[2] * difference[0]) * direction[1] +
        (edge2[2] * difference[1] - edge2[1] * difference[2]) * direction[0]) +
       (edge2[1] * difference[0] - edge2[0] * difference[1]) * direction[2]) *
      sign;
  if (s < 0)
    return {};
  double t =
      (((edge1[2] * difference[0] - edge1[0] * difference[2]) * direction[1] +
        (edge1[1] * difference[2] - edge1[2] * difference[1]) * direction[0]) +
       (edge1[0] * difference[1] - edge1[1] * difference[0]) * direction[2]) *
      sign;
  if (t < 0 || t + s > denominator)
    return {};
  double distance = -(
      ((ny * difference[1] + nx * difference[0]) + nz * difference[2]) * sign);
  if (distance < 0)
    return {};
  double inverse = 1. / denominator;
  return SolidTriangleRayHit{
      inverse * distance,
      {(1. - inverse * s) - inverse * t, inverse * s, inverse * t}};
}
SolidTriangleClosest
solid_closest_triangle(const SolidDoublePoint &point,
                       const SolidDoubleTriangle &triangle) {
  SolidDoublePoint edge1, edge2, difference;
  for (unsigned i = 0; i < 3; ++i) {
    edge1[i] = triangle[1][i] - triangle[0][i];
    edge2[i] = triangle[2][i] - triangle[0][i];
    difference[i] = triangle[0][i] - point[i];
  }
  auto dot = [](const SolidDoublePoint &a, const SolidDoublePoint &b) {
    return (a[1] * b[1] + a[0] * b[0]) + a[2] * b[2];
  };
  double a = dot(edge1, edge1), b = dot(edge2, edge1), c = dot(edge2, edge2),
         d = dot(edge1, difference), e = dot(edge2, difference),
         f = dot(difference, difference);
  double determinant = std::abs(c * a - b * b), sn = e * b - d * c,
         tn = d * b - e * a;
  if (!(determinant > 0) || !std::isfinite(determinant))
    throw std::domain_error("Degenerate point/triangle distance input");
  double s = 1, t = 1, q;
  auto evaluate = [&] {
    return (t * c + s * b + e * 2.) * t + (t * b + s * a + d * 2.) * s;
  };
  auto finish = [&](double squared) {
    SolidTriangleClosest result{
        (squared < 0 ? 0. : squared), {}, {(1. - s) - t, s, t}};
    for (unsigned i = 0; i < 3; ++i)
      result.point[i] = (edge1[i] * s + triangle[0][i]) + edge2[i] * t;
    return result;
  };
  if (determinant < tn + sn) {
    if (sn >= 0) {
      if (tn < 0) {
        double numerator = d + a;
        if (numerator <= e + b) {
          t = 0;
          if (numerator <= 0)
            return finish(a + d * 2. + f);
          if (d >= 0) {
            s = 0;
            return finish(f);
          }
          s = -(d / a);
          q = s * d;
        } else {
          numerator = numerator - (e + b);
          double denominator = (a - b * 2.) + c;
          if (numerator < denominator) {
            t = numerator / denominator;
            s = 1. - t;
            q = evaluate();
          } else {
            s = 0;
            q = e * 2. + c;
          }
        }
      } else {
        double numerator = ((e + c) - b) - d;
        if (numerator > 0) {
          double denominator = (a - b * 2.) + c;
          if (numerator < denominator) {
            s = numerator / denominator;
            t = 1. - s;
            q = evaluate();
          } else {
            t = 0;
            q = d * 2. + a;
          }
        } else {
          s = 0;
          q = e * 2. + c;
        }
      }
    } else {
      double numerator = e + c;
      if (d + b < numerator) {
        numerator = numerator - (d + b);
        double denominator = (a - b * 2.) + c;
        if (numerator < denominator) {
          s = numerator / denominator;
          t = 1. - s;
          q = evaluate();
        } else {
          t = 0;
          q = d * 2. + a;
        }
      } else {
        s = 0;
        if (numerator > 0) {
          if (e >= 0) {
            t = 0;
            return finish(f);
          }
          t = -(e / c);
          q = t * e;
        } else
          q = e * 2. + c;
      }
    }
  } else if (sn >= 0) {
    if (tn < 0) {
      t = 0;
      if (d >= 0) {
        s = 0;
        return finish(f);
      }
      if (-d < a) {
        s = -(d / a);
        q = s * d;
      } else
        q = d * 2. + a;
    } else {
      double inverse = 1. / determinant;
      t = tn * inverse;
      s = sn * inverse;
      q = evaluate();
    }
  } else if (tn >= 0 || d >= 0) {
    s = 0;
    if (e >= 0) {
      t = 0;
      return finish(f);
    }
    if (c <= -e)
      q = e * 2. + c;
    else {
      t = -(e / c);
      q = t * e;
    }
  } else {
    if (-d < a) {
      s = -(d / a);
      q = s * d;
      t = 0;
    } else {
      q = d * 2. + a;
      t = 0;
    }
  }
  return finish(q + f);
}
namespace {
double inverse_sqrt(double value) {
  std::uint64_t bits;
  std::memcpy(&bits, &value, 8);
  bits = 0x5fe6ec85e7de30daULL - (bits >> 1);
  double estimate;
  std::memcpy(&estimate, &bits, 8);
  return (1.5 - value * .5 * estimate * estimate) * estimate;
}
SolidDoublePoint triangle_normal(const SolidDoubleTriangle &triangle,
                                 bool approximate) {
  SolidDoublePoint a, b;
  for (unsigned i = 0; i < 3; ++i) {
    a[i] = triangle[1][i] - triangle[0][i];
    b[i] = triangle[2][i] - triangle[0][i];
  }
  double aa = (a[1] * a[1] + a[0] * a[0]) + a[2] * a[2],
         bb = (b[1] * b[1] + b[0] * b[0]) + b[2] * b[2];
  double ia = approximate ? inverse_sqrt(aa) : 1. / std::sqrt(aa),
         ib = approximate ? inverse_sqrt(bb) : 1. / std::sqrt(bb);
  for (unsigned i = 0; i < 3; ++i) {
    a[i] *= ia;
    b[i] *= ib;
  }
  SolidDoublePoint n{b[2] * a[1] - b[1] * a[2], b[0] * a[2] - b[2] * a[0],
                     b[1] * a[0] - b[0] * a[1]};
  double length = std::sqrt((n[1] * n[1] + n[0] * n[0]) + n[2] * n[2]);
  if (!std::isfinite(length) ||
      length < double(std::numeric_limits<float>::epsilon()))
    return {0, 0, 0};
  double inverse = 1. / length;
  for (double &v : n)
    v = inverse * v;
  return n;
}
} // namespace
SolidPoint solid_triangle_normal(const std::array<SolidPoint, 3> &triangle) {
  SolidDoubleTriangle converted;
  for (unsigned v = 0; v < 3; ++v)
    for (unsigned a = 0; a < 3; ++a)
      converted[v][a] = triangle[v][a];
  auto n = triangle_normal(converted, true);
  return {float(n[0]), float(n[1]), float(n[2])};
}
SolidDoublePoint solid_triangle_normal(const SolidDoubleTriangle &triangle) {
  return triangle_normal(triangle, false);
}
std::optional<SolidRayHit>
solid_axis_triangle(const SolidPoint &point, unsigned axis,
                    const SolidDoubleTriangle &triangle, unsigned id) {
  if (axis > 2)
    throw std::invalid_argument("Invalid ray axis");
  if (double(point[axis]) > triangle[0][axis] &&
      double(point[axis]) > triangle[1][axis] &&
      double(point[axis]) > triangle[2][axis])
    return {};
  for (unsigned i = 1; i < 3; ++i) {
    unsigned a = (axis + i) % 3;
    double lo = std::min({triangle[0][a], triangle[1][a], triangle[2][a]}),
           hi = std::max({triangle[0][a], triangle[1][a], triangle[2][a]});
    if (point[a] < lo || point[a] > hi)
      return {};
  }
  SolidDoublePoint direction{};
  direction[axis] = 1;
  auto hit =
      solid_ray_triangle({point[0], point[1], point[2]}, direction, triangle);
  if (!hit)
    return {};
  float parameter = float(hit->parameter);
  SolidRayHit result{{}, id};
  for (unsigned i = 0; i < 3; ++i)
    result.point[i] = float(direction[i]) * parameter + point[i];
  return result;
}
bool solid_update_nearest(const SolidPoint &point,
                          const SolidDoubleTriangle &triangle, unsigned id,
                          SolidNearestTriangle &nearest) {
  auto result =
      solid_closest_triangle({point[0], point[1], point[2]}, triangle);
  float squared = float(result.squared_distance);
  if (!(squared < nearest.distance * nearest.distance))
    return false;
  nearest.distance = std::sqrt(squared);
  nearest.point = {0, 0, 0};
  nearest.triangle = id;
  for (unsigned vertex = 0; vertex < 3; ++vertex)
    for (unsigned axis = 0; axis < 3; ++axis)
      nearest.point[axis] +=
          float(result.barycentric[vertex] * triangle[vertex][axis]);
  return true;
}
SolidDoublePoint solid_random_direction(const SolidRandomQuery &random) {
  if (!random)
    throw std::invalid_argument("Missing inside random source");
  unsigned azimuth = random(), height = random();
  if (azimuth > 32767 || height > 32767)
    throw std::invalid_argument("Inside random source exceeds original range");
  double angle =
      (double(azimuth) / 32767.) * ((std::atan(1.) * 4.) * 2. - 0.) + 0.;
  double cosine = std::cos(angle), sine = std::sin(angle);
  double x = (double(height) / 32767.) * 2. - 1.;
  double radius = std::sqrt(std::abs(1. - x * x));
  return {x, radius * cosine * 1., radius * sine * 1.};
}
bool solid_classify_inside(const SolidPoint &point, unsigned rays,
                           unsigned mode, const SolidAxisRayQuery &axis_ray,
                           const SolidDirectedRayQuery &ray,
                           const SolidFirstRayQuery &first,
                           const SolidTriangleQuery &triangle,
                           const SolidRandomQuery &random) {
  if (mode > 3)
    throw std::invalid_argument("Unknown original inside mode");
  if (mode == 3)
    rays = std::min(rays, 3u);
  if (rays == 0)
    return false;
  unsigned votes = 0;
  for (unsigned i = 0; i < rays; ++i) {
    SolidDoublePoint direction{};
    SolidPoint floatDirection{};
    if (mode == 3)
      direction[i] = 1.;
    else {
      direction = solid_random_direction(random);
      double length = std::sqrt(
          (direction[0] * direction[0] + direction[1] * direction[1]) +
          direction[2] * direction[2]);
      if (length <= 1e-12)
        direction = {0, 0, 0};
      else {
        double inverse = 1. / length;
        for (double &v : direction)
          v *= inverse;
      }
    }
    for (unsigned a = 0; a < 3; ++a)
      floatDirection[a] = float(direction[a]);
    auto positive = [&](unsigned id) {
      auto normal = solid_triangle_normal(triangle(id));
      return (normal[0] * direction[0] + normal[1] * direction[1]) +
                 normal[2] * direction[2] >
             0;
    };
    if (mode == 1) {
      if (!first || !triangle)
        throw std::invalid_argument("Missing first-hit classifier provider");
      if (auto hit = first(point, floatDirection);
          hit && positive(hit->triangle))
        ++votes;
    } else {
      if ((mode == 3 && !axis_ray) || (mode != 3 && !ray))
        throw std::invalid_argument("Missing inside ray provider");
      auto hits = mode == 3 ? axis_ray(point, i) : ray(point, floatDirection);
      if (mode == 0) {
        if (hits.size() % 2)
          ++votes;
      } else {
        if (!triangle)
          throw std::invalid_argument("Missing classifier triangles");
        int oriented = 0;
        for (const auto &hit : hits)
          oriented += positive(hit.triangle) ? 1 : -1;
        if (oriented > 0)
          ++votes;
      }
    }
  }
  return float(votes) / float(rays) > .5f;
}
} // namespace meshmixer::recovered
