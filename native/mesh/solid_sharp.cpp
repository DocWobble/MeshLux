#include "solid_sharp.hpp"
#include "editing.hpp"
#include "solid_relax.hpp"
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
SolidRemeshPass solid_sharp_refine(const Mesh &source, float radius,
                                   float offset, bool lock_boundary,
                                   const SolidSharpQuery &query,
                                   const SolidRemeshConstraints *constraints,
                                   size_t maximum_triangles,
                                   const std::function<bool()> &cancelled,
                                   bool mean_value_smoothing) {
  if (!(radius > 0) || !std::isfinite(radius) || !std::isfinite(offset) ||
      !query)
    throw std::invalid_argument("Invalid Sharp refinement settings");
  SolidRemeshPass result;
  result.mesh = copy_mesh(source);
  result.constraints =
      constraints ? *constraints : solid_remesh_constraints(source);
  for (unsigned i = 0; i < source.vertex_pool().extent(); ++i)
    result.slot_order.vertices.push_back(i);
  for (unsigned i = 0; i < source.triangle_pool().extent(); ++i)
    result.slot_order.faces.push_back(i);
  result.slot_order.vertex_extent = source.vertex_pool().extent();
  result.slot_order.face_extent = source.triangle_pool().extent();
  for (unsigned iteration = 0; iteration < 13; ++iteration) {
    if (cancelled && cancelled())
      throw std::runtime_error("Make Solid cancelled");
    auto stage = solid_remesh_pass(
        *result.mesh, iteration < 10 ? radius * (2.f / 3.f) : 0.f,
        iteration < 10 ? std::numeric_limits<float>::max()
                       : radius * (4.f / 3.f),
        iteration < 10 ? .01f : 0.f, &result.constraints, maximum_triangles,
        cancelled, &result.slot_order, mean_value_smoothing);
    if (iteration < 10)
      solid_sharp_project(*stage.mesh, radius, offset, lock_boundary, query,
                          cancelled);
    result.splits += stage.splits;
    result.collapses += stage.collapses;
    result.cleanups += stage.cleanups;
    result.flips += stage.flips;
    result.flip_rejections += stage.flip_rejections;
    result.mesh = std::move(stage.mesh);
    result.constraints = std::move(stage.constraints);
    result.slot_order = std::move(stage.slot_order);
  }
  result.vertex_keys = result.slot_order.vertices;
  result.face_keys = result.slot_order.faces;
  return result;
}
SolidSharpEdgeLengths solid_sharp_edge_lengths(const Mesh &mesh) {
  SolidSharpEdgeLengths result{std::numeric_limits<float>::max(),
                               std::numeric_limits<float>::min(), 0};
  unsigned faces = 0;
  auto view = mesh.view();
  for (unsigned id = 0; id < mesh.triangle_pool().extent(); ++id) {
    if (!triangle_slot_is_live(view, id))
      continue;
    ++faces;
    auto f = mesh.triangle_pool().record(id).vertices;
    for (unsigned i = 0; i < 3; ++i) {
      auto a = mesh.vertex_pool().record(f[i]).position;
      auto b = mesh.vertex_pool().record(f[(i + 1) % 3]).position;
      float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
      float length = float(std::sqrt(double((y * y + x * x) + z * z)));
      if (length > result.maximum)
        result.maximum = length;
      if (length < result.minimum)
        result.minimum = length;
      result.mean = length / 3.f + result.mean;
    }
  }
  result.mean = result.mean / float(faces);
  return result;
}
std::unique_ptr<Mesh>
solid_sharp_warm_start(const Mesh &source, const SolidSharpQuery &query,
                       const std::function<bool()> &cancelled) {
  if (!query)
    throw std::invalid_argument("Missing Sharp source surface");
  if (cancelled && cancelled())
    throw std::runtime_error("Make Solid cancelled");
  auto mesh = copy_mesh(source);
  solid_uniform_relax(*mesh, 3, .3f, cancelled);
  for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id) {
    if (cancelled && cancelled())
      throw std::runtime_error("Make Solid cancelled");
    auto &p = mesh->vertex_pool().record(id).position;
    p = query(p).point;
  }
  return mesh;
}
SolidRemeshPass solid_sharp_finish(const Mesh &source,
                                   const SolidSharpQuery &query,
                                   size_t maximum_triangles,
                                   const std::function<bool()> &cancelled) {
  auto mesh = solid_sharp_warm_start(source, query, cancelled);
  auto lengths = solid_sharp_edge_lengths(*mesh);
  return solid_sharp_refine(*mesh, lengths.mean, 0, true, query, nullptr,
                            maximum_triangles, cancelled, true);
}
std::unique_ptr<Mesh> solid_strip_collapsed_shells(const Mesh &source) {
  FaceSelection removed;
  auto view = source.view();
  for (unsigned id = 0; id < source.triangle_pool().extent(); ++id) {
    if (!triangle_slot_is_live(view, id))
      continue;
    auto f = source.triangle_pool().record(id).vertices;
    auto *adj = source.vertex_pool().record(f[0]).adjacency;
    if (adj->triangle_count != 2)
      continue;
    unsigned other =
        adj->triangles[0] == id ? adj->triangles[1] : adj->triangles[0];
    if (other <= id)
      continue;
    bool isolated = true;
    for (unsigned v : f) {
      auto *a = source.vertex_pool().record(v).adjacency;
      isolated &= a->triangle_count == 2 &&
                  ((a->triangles[0] == id && a->triangles[1] == other) ||
                   (a->triangles[1] == id && a->triangles[0] == other));
    }
    if (!isolated)
      continue;
    auto g = source.triangle_pool().record(other).vertices;
    for (unsigned i = 0; i < 3; ++i) {
      if (g == std::array<unsigned, 3>{f[0], f[2], f[1]}) {
        removed.insert(id);
        removed.insert(other);
        break;
      }
      g = {g[1], g[2], g[0]};
    }
  }
  return copy_mesh(source, removed);
}
} // namespace meshmixer::recovered
