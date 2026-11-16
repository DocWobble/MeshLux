#include "boolean.hpp"
#include "inspection.hpp"
#include "solid_boolean.hpp"
#include "spatial.hpp"
#include <algorithm>
#include <climits>
#include <cmath>
#include <stdexcept>
namespace meshmixer::recovered {
namespace {
using Point = SpatialPoint;
bool live(int count) { return count > 0 && count != INT_MAX; }
void validate_input(const Mesh &mesh) {
  if (!mesh.triangle_pool().state().live_count &&
      mesh.vertex_pool().state().live_count)
    throw std::invalid_argument(
        "Boolean input contains points without surface triangles");
  for (unsigned id = 0; id < mesh.vertex_pool().extent(); ++id) {
    const auto &v = mesh.vertex_pool().record(id);
    if (!live(v.reference_count))
      continue;
    for (auto value : v.normal)
      if (!std::isfinite(value))
        throw std::invalid_argument(
            "Boolean input has non-finite vertex normals");
    for (auto value : v.auxiliary)
      if (!std::isfinite(value))
        throw std::invalid_argument(
            "Boolean input has non-finite vertex colors");
  }
  auto report = inspect_mesh(mesh);
  if (report.volume_reliable && report.signed_volume < 0)
    throw std::invalid_argument(
        "Boolean input has inward-facing volume orientation");
  if (report.nonfinite_faces || report.degenerate_faces ||
      report.duplicate_faces || report.nonmanifold_edges ||
      report.nonmanifold_vertices || report.winding_edges)
    throw std::invalid_argument(
        "Boolean input requires consistently oriented manifold triangles");
}
void cancelled(const BooleanOptions &options) {
  if (options.cancelled && options.cancelled())
    throw std::runtime_error("Boolean cancelled");
}
std::unique_ptr<Mesh> remove_strips(const Mesh &mesh,
                                    const FaceSelection &intersected) {
  auto result = copy_mesh(mesh, intersected);
  for (unsigned round = 0; round < 32; ++round) {
    auto report = inspect_mesh(*result);
    if (!report.nonmanifold_vertices)
      return result;
    FaceSelection omit;
    for (const auto &finding : report.findings)
      if (finding.kind == FindingKind::NonManifoldVertex)
        omit.insert(finding.faces.begin(), finding.faces.end());
    if (omit.empty())
      throw std::runtime_error("Boolean cut bowtie repair made no progress");
    result = copy_mesh(*result, omit);
  }
  throw std::runtime_error("Boolean cut bowtie repair did not stabilize");
}
std::unique_ptr<Mesh> retained_patches(const Mesh &mesh,
                                       const MeshSpatial &other,
                                       bool keepInside, double tolerance,
                                       const BooleanOptions &options) {
  FaceSelection omitted;
  for (const auto &component : face_components(mesh)) {
    cancelled(options);
    Point probe{};
    double largest = -1;
    for (auto face : component) {
      if ((face & 255u) == 0)
        cancelled(options);
      const auto &f = mesh.triangle_pool().record(face);
      Point p[3];
      for (unsigned i = 0; i < 3; ++i) {
        const auto &v = mesh.vertex_pool().record(f.vertices[i]).position;
        p[i] = {v[0], v[1], v[2]};
      }
      Point u, v;
      for (unsigned i = 0; i < 3; ++i) {
        u[i] = p[1][i] - p[0][i];
        v[i] = p[2][i] - p[0][i];
      }
      double x = u[1] * v[2] - u[2] * v[1], y = u[2] * v[0] - u[0] * v[2],
             z = u[0] * v[1] - u[1] * v[0];
      double area = x * x + y * y + z * z;
      if (area > largest) {
        largest = area;
        for (unsigned i = 0; i < 3; ++i)
          probe[i] = (p[0][i] + p[1][i] + p[2][i]) / 3;
      }
    }
    auto side = other.side(probe, tolerance);
    if (side == SurfaceSide::OnSurface)
      throw std::runtime_error("Boolean patch classification is coincident");
    if ((side == SurfaceSide::Inside) != keepInside)
      omitted.insert(component.begin(), component.end());
  }
  if (omitted.size() == mesh.triangle_pool().state().live_count)
    return std::make_unique<Mesh>();
  return copy_mesh(mesh, omitted);
}
int sample_keep(const Point &point, const Point &normal,
                const MeshSpatial &other, BooleanOperation operation,
                bool first, double tolerance) {
  auto side = other.side(point, tolerance);
  if (side != SurfaceSide::OnSurface) {
    bool inside = side == SurfaceSide::Inside;
    bool keepInside = operation == BooleanOperation::Intersection ||
                      (!first && operation == BooleanOperation::Difference);
    return inside == keepInside ? 1 : 0;
  }
  auto nearest = other.nearest(point);
  double alignment = 0;
  for (unsigned i = 0; i < 3; ++i)
    alignment += normal[i] * nearest.normal[i];
  if (alignment > 1 - 1e-6)
    return operation == BooleanOperation::Difference ? 0 : (first ? 1 : 0);
  if (alignment < -1 + 1e-6)
    return operation == BooleanOperation::Difference && first ? 1 : 0;
  return -1;
}
std::unique_ptr<Mesh> coplanar_patches(const Mesh &mesh,
                                       const FaceSelection &candidates,
                                       const MeshSpatial &other,
                                       BooleanOperation operation, bool first,
                                       double tolerance, bool &unresolved,
                                       const BooleanOptions &options) {
  FaceSelection omitted = candidates;
  auto triangle = [&](unsigned id) {
    std::array<Point, 3> p;
    const auto &f = mesh.triangle_pool().record(id);
    for (unsigned i = 0; i < 3; ++i) {
      const auto &v = mesh.vertex_pool().record(f.vertices[i]).position;
      p[i] = {v[0], v[1], v[2]};
    }
    return p;
  };
  auto center = [](const std::array<Point, 3> &p) {
    Point c{};
    for (unsigned k = 0; k < 3; ++k)
      c[k] = (p[0][k] + p[1][k] + p[2][k]) / 3;
    return c;
  };
  auto normal = [](const std::array<Point, 3> &p) {
    Point a, b;
    for (unsigned i = 0; i < 3; ++i) {
      a[i] = p[1][i] - p[0][i];
      b[i] = p[2][i] - p[0][i];
    }
    Point n{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0]};
    double length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    for (auto &x : n)
      x /= length;
    return n;
  };
  for (const auto &component : face_components(mesh, candidates)) {
    cancelled(options);
    auto p = triangle(*component.begin());
    auto state =
        sample_keep(center(p), normal(p), other, operation, first, tolerance);
    if (state < 0)
      throw std::runtime_error(
          "Coplanar Boolean patch classification is ambiguous");
    if (state == 0)
      omitted.insert(component.begin(), component.end());
  }
  for (auto face : candidates) {
    cancelled(options);
    auto p = triangle(face);
    auto c = center(p), n = normal(p);
    int state = sample_keep(c, n, other, operation, first, tolerance);
    bool same = state >= 0;
    for (auto v : p) {
      Point q;
      for (unsigned k = 0; k < 3; ++k)
        q[k] = .8 * v[k] + .2 * c[k];
      if (sample_keep(q, n, other, operation, first, tolerance) != state)
        same = false;
    }
    if (same && state == 1)
      omitted.erase(face);
    else if (!same)
      unresolved = true;
  }
  return omitted.size() == mesh.triangle_pool().state().live_count
             ? std::make_unique<Mesh>()
             : remove_strips(mesh, omitted);
}
bool same_surface(const Mesh &a, const Mesh &b) {
  using Facet = std::array<Point, 3>;
  auto facets = [](const Mesh &mesh) {
    std::multiset<Facet> result;
    for (unsigned i = 0; i < mesh.triangle_pool().extent(); ++i) {
      const auto &f = mesh.triangle_pool().record(i);
      if (!live(f.reference_count))
        continue;
      Facet t;
      for (unsigned k = 0; k < 3; ++k) {
        const auto &p = mesh.vertex_pool().record(f.vertices[k]).position;
        t[k] = {p[0], p[1], p[2]};
      }
      std::sort(t.begin(), t.end());
      result.insert(t);
    }
    return result;
  };
  return a.triangle_pool().state().live_count ==
             b.triangle_pool().state().live_count &&
         facets(a) == facets(b);
}
} // namespace
std::unique_ptr<Mesh> mesh_boolean(const Mesh &firstInput,
                                   const Mesh &secondInput,
                                   BooleanOperation operation,
                                   const BooleanOptions &options) {
  if (!std::isfinite(options.maximum_edge_length) ||
      options.maximum_edge_length <= 0 || !std::isfinite(options.tolerance) ||
      options.tolerance <= 0 || options.refinement_levels == 0 ||
      options.refinement_levels > 20 || options.zipper_iterations == 0 ||
      options.maximum_triangles <
          firstInput.triangle_pool().state().live_count +
              secondInput.triangle_pool().state().live_count)
    throw std::invalid_argument(
        "Invalid Boolean parameters or triangle budget");
  if (operation != BooleanOperation::Union &&
      operation != BooleanOperation::Intersection &&
      operation != BooleanOperation::Difference)
    throw std::invalid_argument("Invalid Boolean operation");
  cancelled(options);
  // STL represents each face independently. Reconnect exact positional seams
  // on private copies before diagnosing topology; never mutate document inputs.
  auto connectedA =
      firstInput.boundary_edge_ids().empty() ? nullptr : weld_exact(firstInput);
  auto connectedB = secondInput.boundary_edge_ids().empty()
                        ? nullptr
                        : weld_exact(secondInput);
  const Mesh &first = connectedA ? *connectedA : firstInput;
  const Mesh &second = connectedB ? *connectedB : secondInput;
  validate_input(first);
  validate_input(second);
  if (same_surface(first, second))
    return operation == BooleanOperation::Difference ? std::make_unique<Mesh>()
                                                     : copy_mesh(first);
  if (!options.adaptive_only && inspect_mesh(first).volume_reliable &&
      inspect_mesh(second).volume_reliable) {
    auto result = closed_mesh_boolean(first, second, operation, options);
    auto report = inspect_mesh(*result);
    if (report.boundary_count || report.nonmanifold_edges ||
        report.nonmanifold_vertices || report.degenerate_faces ||
        report.duplicate_faces || report.winding_edges ||
        report.nonfinite_faces)
      throw std::runtime_error(
          "Closed-mesh Boolean output failed topology validation");
    return result;
  }
  MeshSpatial originalA(first), originalB(second);
  auto a = copy_mesh(first), b = copy_mesh(second);
  std::string failure;
  for (unsigned level = 0; level < options.refinement_levels; ++level) {
    cancelled(options);
    MeshSpatial spatialA(*a), spatialB(*b);
    auto crossing = spatialA.intersections(spatialB, options.tolerance * .01,
                                           options.cancelled);
    double length = options.maximum_edge_length / std::pow(2., level);
    if (!crossing.first.empty()) {
      RemeshOptions remesh;
      remesh.maximum_edge_length = length;
      remesh.iterations = 4;
      remesh.allow_feature_splits = true;
      remesh.maximum_triangles = options.maximum_triangles;
      remesh.cancelled = options.cancelled;
      auto firstRegion = grow_selection(*a, crossing.first),
           secondRegion = grow_selection(*b, crossing.second);
      remesh.maximum_triangles =
          options.maximum_triangles - b->triangle_pool().state().live_count;
      auto refinedA = remesh_region(*a, firstRegion, remesh, &first);
      remesh.maximum_triangles =
          options.maximum_triangles -
          refinedA.mesh->triangle_pool().state().live_count;
      auto refinedB = remesh_region(*b, secondRegion, remesh, &second);
      a = std::move(refinedA.mesh);
      b = std::move(refinedB.mesh);
      crossing = MeshSpatial(*a).intersections(
          MeshSpatial(*b), options.tolerance * .01, options.cancelled);
    }
    try {
      std::unique_ptr<Mesh> keptA, keptB;
      bool unresolved = false;
      if (crossing.has_coplanar) {
        keptA = coplanar_patches(*a, crossing.first, originalB, operation, true,
                                 options.tolerance * .01, unresolved, options);
        keptB =
            coplanar_patches(*b, crossing.second, originalA, operation, false,
                             options.tolerance * .01, unresolved, options);
      } else {
        auto cutA = crossing.first.empty() ? copy_mesh(*a)
                                           : remove_strips(*a, crossing.first);
        auto cutB = crossing.second.empty()
                        ? copy_mesh(*b)
                        : remove_strips(*b, crossing.second);
        keptA = retained_patches(*cutA, originalB,
                                 operation == BooleanOperation::Intersection,
                                 options.tolerance * .01, options);
        keptB = retained_patches(*cutB, originalA,
                                 operation != BooleanOperation::Union,
                                 options.tolerance * .01, options);
      }
      if (operation == BooleanOperation::Difference) {
        for (unsigned i = 0; i < keptB->triangle_pool().extent(); ++i) {
          auto &f = keptB->triangle_pool().record(i);
          std::swap(f.vertices[1], f.vertices[2]);
        }
        for (unsigned i = 0; i < keptB->vertex_pool().extent(); ++i)
          for (auto &component : keptB->vertex_pool().record(i).normal)
            component = -component;
      }
      bool boundaries = !keptA->boundary_edge_ids().empty() ||
                        !keptB->boundary_edge_ids().empty();
      std::unique_ptr<Mesh> result;
      if (!boundaries) {
        if (!crossing.first.empty() && (!crossing.has_coplanar || unresolved) &&
            keptA->triangle_pool().state().live_count +
                    keptB->triangle_pool().state().live_count ==
                0)
          throw std::runtime_error(
              "Boolean refinement removed the entire retained surface");
        result = combine_meshes({keptA.get(), keptB.get()});
      } else {
        ZipperOptions zipper;
        zipper.maximum_edge_length = options.maximum_edge_length;
        zipper.tolerance = options.tolerance;
        zipper.iterations = options.zipper_iterations;
        zipper.maximum_triangles = options.maximum_triangles;
        zipper.cancelled = options.cancelled;
        result = zipper_meshes(*keptA, *keptB, first, second, zipper);
      }
      auto report = inspect_mesh(*result);
      if (report.boundary_count || report.nonmanifold_edges ||
          report.nonmanifold_vertices || report.degenerate_faces ||
          report.duplicate_faces || report.winding_edges ||
          report.nonfinite_faces)
        throw std::runtime_error("Boolean output failed topology validation");
      if (result->triangle_pool().state().live_count >
          options.maximum_triangles)
        throw std::runtime_error("Boolean triangle budget exceeded");
      return result;
    } catch (const std::runtime_error &error) {
      failure = error.what();
      if (options.cancelled && options.cancelled())
        throw;
      if (failure.find("budget") != std::string::npos)
        throw;
    }
  }
  throw std::runtime_error("Adaptive Boolean refinement exhausted: " + failure);
}
} // namespace meshmixer::recovered
