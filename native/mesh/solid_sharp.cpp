#include "solid_sharp.hpp"
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>
namespace meshmixer::recovered {
namespace {
double sharp_inverse_sqrt(double x) {
  uint64_t bits;
  std::memcpy(&bits, &x, 8);
  bits = 0x5fe6ec85e7de30daULL - (bits >> 1);
  double estimate;
  std::memcpy(&estimate, &bits, 8);
  return (1.5 - x * .5 * estimate * estimate) * estimate;
}
} // namespace
SolidPoint
solid_sharp_triangle_normal(const std::array<SolidPoint, 3> &triangle) {
  SolidDoublePoint a, b;
  for (unsigned i = 0; i < 3; ++i) {
    a[i] = double(triangle[1][i]) - double(triangle[0][i]);
    b[i] = double(triangle[2][i]) - double(triangle[0][i]);
  }
  double ia = sharp_inverse_sqrt((a[1] * a[1] + a[0] * a[0]) + a[2] * a[2]);
  double ib = sharp_inverse_sqrt((b[1] * b[1] + b[0] * b[0]) + b[2] * b[2]);
  SolidDoublePoint n{((b[2] * ib) * a[1]) * ia - ((b[1] * ib) * a[2]) * ia,
                     ((b[0] * ib) * a[2]) * ia - ((b[2] * ib) * a[0]) * ia,
                     ((b[1] * ib) * a[0]) * ia - ((b[0] * ib) * a[1]) * ia};
  double length = std::sqrt((n[1] * n[1] + n[0] * n[0]) + n[2] * n[2]);
  if (!std::isfinite(length) ||
      length < double(std::numeric_limits<float>::epsilon()))
    return {};
  double inverse = 1. / length;
  return {float(inverse * n[0]), float(inverse * n[1]), float(inverse * n[2])};
}
SolidSharpSurface::SolidSharpSurface(
    std::vector<std::array<SolidPoint, 3>> triangles)
    : tree_(std::move(triangles)) {
  for (const auto &t : tree_.triangles())
    normals_.push_back(solid_sharp_triangle_normal(t));
}
SolidSharpTarget SolidSharpSurface::operator()(const SolidPoint &point) const {
  auto nearest = tree_.nearest(point);
  if (nearest.triangle == ~0u)
    throw std::runtime_error("Sharp target has no usable source triangle");
  return {nearest.point, normals_.at(nearest.triangle)};
}
SolidSharpPass solid_sharp_project(Mesh &mesh, float radius, float offset,
                                   bool lock_boundary,
                                   const SolidSharpQuery &query,
                                   const std::function<bool()> &cancelled) {
  if (!(radius > 0) || !std::isfinite(radius) || !std::isfinite(offset) ||
      !query)
    throw std::invalid_argument("Invalid sharp projection settings");
  auto cancel = [&] {
    if (cancelled && cancelled())
      throw std::runtime_error("Make Solid cancelled");
  };
  std::vector<SolidPoint> sums(mesh.vertex_pool().extent());
  std::vector<float> weights(sums.size());
  std::vector<bool> boundary(sums.size());
  if (lock_boundary)
    for (unsigned id : mesh.boundary_edge_ids())
      for (unsigned v : mesh.edge_pool().record(id).vertices)
        boundary[v] = true;
  SolidSharpPass report;
  auto view = mesh.view();
  for (unsigned id = 0; id < mesh.triangle_pool().extent(); ++id) {
    cancel();
    if (!triangle_slot_is_live(view, id))
      continue;
    const auto &face = mesh.triangle_pool().record(id).vertices;
    std::array<SolidPoint, 3> p;
    for (unsigned v = 0; v < 3; ++v)
      p[v] = mesh.vertex_pool().record(face[v]).position;
    SolidPoint center;
    for (unsigned a = 0; a < 3; ++a)
      center[a] = (p[2][a] + (p[0][a] + p[1][a])) * (1.f / 3.f);
    auto target = query(center);
    for (unsigned a = 0; a < 3; ++a) {
      if (!std::isfinite(target.point[a]) || !std::isfinite(target.normal[a]))
        throw std::runtime_error("Nonfinite sharp projection target");
      target.point[a] = target.point[a] + target.normal[a] * offset;
    }
    float dx = center[0] - target.point[0], dy = center[1] - target.point[1],
          dz = center[2] - target.point[2];
    float distance = float(std::sqrt(double((dy * dy + dx * dx) + dz * dz)));
    if (distance > radius)
      continue;
    report.accepted_corners += 3;
    for (unsigned v = 0; v < 3; ++v) {
      float dot = ((p[v][0] - target.point[0]) * target.normal[0] +
                   target.normal[1] * (p[v][1] - target.point[1])) +
                  target.normal[2] * (p[v][2] - target.point[2]);
      SolidPoint delta;
      for (unsigned a = 0; a < 3; ++a)
        delta[a] = (p[v][a] - target.normal[a] * dot) - p[v][a];
      float length = float(std::sqrt(double(
          (delta[0] * delta[0] + delta[1] * delta[1]) + delta[2] * delta[2])));
      if (length <= 1e-6f) {
        length = 0;
        delta = {};
      } else {
        float inv = 1.f / length;
        for (float &x : delta)
          x *= inv;
      }
      float step = length <= radius / 3.f ? length : radius / 3.f;
      float weight = length / radius;
      for (unsigned a = 0; a < 3; ++a)
        sums[face[v]][a] =
            (p[v][a] + delta[a] * step) * weight + sums[face[v]][a];
      weights[face[v]] = weight + weights[face[v]];
      report.total_distance = length + report.total_distance;
    }
  }
  for (unsigned id = 0; id < sums.size(); ++id) {
    cancel();
    if (!vertex_slot_is_live(view, id) || boundary[id] || weights[id] == 0)
      continue;
    float inverse = 1.f / weights[id];
    SolidPoint next;
    auto &p = mesh.vertex_pool().record(id).position;
    for (unsigned a = 0; a < 3; ++a)
      next[a] = inverse * sums[id][a];
    double dx = double(p[0]) - double(next[0]),
           dy = double(p[1]) - double(next[1]),
           dz = double(p[2]) - double(next[2]);
    float distance = float(std::sqrt((dy * dy + dx * dx) + dz * dz));
    if (distance < radius) {
      p = next;
      ++report.moved_vertices;
    }
  }
  report.mean_distance = report.total_distance / float(report.accepted_corners);
  return report;
}
} // namespace meshmixer::recovered
