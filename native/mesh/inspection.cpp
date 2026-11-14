#include "inspection.hpp"
#include <algorithm>
#include <climits>
#include <cmath>
#include <limits>
#include <map>
#include <stdexcept>

namespace meshmixer::recovered {
namespace {
using Point = std::array<double, 3>;
using Edge = std::pair<unsigned, unsigned>;
bool live(int count) { return count > 0 && count != INT_MAX; }
Edge key(unsigned a, unsigned b) { return {std::min(a, b), std::max(a, b)}; }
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
Point position(const Mesh &mesh, unsigned id) {
  const auto &p = mesh.vertex_pool().record(id).position;
  return {p[0], p[1], p[2]};
}
std::map<Edge, std::vector<unsigned>> edge_faces(const Mesh &mesh) {
  std::map<Edge, std::vector<unsigned>> result;
  for (unsigned id = 0; id < mesh.triangle_pool().extent(); ++id) {
    const auto &face = mesh.triangle_pool().record(id);
    if (live(face.reference_count))
      for (unsigned c = 0; c < 3; ++c)
        result[key(face.vertices[c], face.vertices[(c + 1) % 3])].push_back(id);
  }
  return result;
}
int direction(const Mesh &mesh, unsigned face, unsigned a, unsigned b) {
  const auto &v = mesh.triangle_pool().record(face).vertices;
  for (unsigned i = 0; i < 3; ++i)
    if (v[i] == a && v[(i + 1) % 3] == b)
      return 1;
  return -1;
}
} // namespace
MeshInspection inspect_mesh(const Mesh &mesh,
                            const InspectionTransform &transform) {
  if (!std::all_of(transform.begin(), transform.end(),
                   [](double x) { return std::isfinite(x); }))
    throw std::invalid_argument(
        "Inspection transform contains non-finite values");
  MeshInspection result;
  std::vector<Point> positions(mesh.vertex_pool().extent());
  std::vector<bool> referenced(positions.size());
  for (unsigned id = 0; id < mesh.triangle_pool().extent(); ++id) {
    const auto &face = mesh.triangle_pool().record(id);
    if (live(face.reference_count))
      for (auto vertex : face.vertices)
        referenced[vertex] = true;
  }
  for (unsigned id = 0; id < positions.size(); ++id) {
    const auto &record = mesh.vertex_pool().record(id);
    if (!live(record.reference_count))
      continue;
    for (unsigned axis = 0; axis < 3; ++axis)
      positions[id][axis] = transform[axis] * record.position[0] +
                            transform[4 + axis] * record.position[1] +
                            transform[8 + axis] * record.position[2] +
                            transform[12 + axis];
    if (!referenced[id]) {
      ++result.isolated_vertices;
      result.findings.push_back({FindingKind::IsolatedVertex, {id}, {}});
      continue;
    }
    const auto &p = positions[id];
    if (!std::all_of(p.begin(), p.end(),
                     [](double x) { return std::isfinite(x); }))
      continue;
    if (!result.has_bounds) {
      result.minimum = result.maximum = p;
      result.has_bounds = true;
    } else
      for (unsigned axis = 0; axis < 3; ++axis) {
        result.minimum[axis] = std::min(result.minimum[axis], p[axis]);
        result.maximum[axis] = std::max(result.maximum[axis], p[axis]);
      }
  }
  const auto edges = edge_faces(mesh);
  std::vector<FaceSelection> incident(positions.size()),
      adjacent(mesh.triangle_pool().extent());
  std::map<std::array<Point, 3>, unsigned> face_keys;
  FaceSelection all_faces;
  for (unsigned id = 0; id < mesh.triangle_pool().extent(); ++id) {
    const auto &face = mesh.triangle_pool().record(id);
    if (!live(face.reference_count))
      continue;
    all_faces.insert(id);
    for (auto vertex : face.vertices)
      incident[vertex].insert(id);
    const auto &a = positions[face.vertices[0]];
    const auto &b = positions[face.vertices[1]];
    const auto &c = positions[face.vertices[2]];
    bool finite = true;
    for (auto vertex : face.vertices)
      for (auto coordinate : positions[vertex])
        finite = finite && std::isfinite(coordinate);
    if (!finite) {
      ++result.nonfinite_faces;
      result.findings.push_back({FindingKind::NonFiniteFace,
                                 {face.vertices.begin(), face.vertices.end()},
                                 {id}});
      continue;
    }
    std::array<Point, 3> sorted = {a, b, c};
    std::sort(sorted.begin(), sorted.end());
    auto inserted = face_keys.emplace(sorted, id);
    if (!inserted.second) {
      ++result.duplicate_faces;
      result.findings.push_back({FindingKind::DuplicateFace,
                                 {face.vertices.begin(), face.vertices.end()},
                                 {inserted.first->second, id}});
    }
    auto normal = cross(subtract(b, a), subtract(c, a));
    double area2 = std::hypot(normal[0], normal[1], normal[2]);
    if (!std::isfinite(area2)) {
      ++result.nonfinite_faces;
      result.findings.push_back({FindingKind::NonFiniteFace,
                                 {face.vertices.begin(), face.vertices.end()},
                                 {id}});
      continue;
    }
    if (area2 == 0) {
      ++result.degenerate_faces;
      result.findings.push_back({FindingKind::DegenerateFace,
                                 {face.vertices.begin(), face.vertices.end()},
                                 {id}});
    }
    result.surface_area += area2 * .5;
    result.signed_volume +=
        dot(subtract(a, result.minimum),
            cross(subtract(b, result.minimum), subtract(c, result.minimum))) /
        6.;
  }
  std::map<unsigned, std::vector<unsigned>> boundary_neighbors;
  for (const auto &entry : edges) {
    auto a = entry.first.first, b = entry.first.second;
    const auto &faces = entry.second;
    for (auto face : faces)
      for (auto other : faces)
        if (other != face)
          adjacent[face].insert(other);
    if (faces.size() == 1) {
      boundary_neighbors[a].push_back(b);
      boundary_neighbors[b].push_back(a);
    }
    if (faces.size() > 2) {
      ++result.nonmanifold_edges;
      result.findings.push_back(
          {FindingKind::NonManifoldEdge, {a, b}, {faces.begin(), faces.end()}});
    }
    if (faces.size() == 2 &&
        direction(mesh, faces[0], a, b) == direction(mesh, faces[1], a, b)) {
      ++result.winding_edges;
      result.findings.push_back({FindingKind::InconsistentWinding,
                                 {a, b},
                                 {faces.begin(), faces.end()}});
    }
  }
  auto walks = mesh.split_boundary_loops(mesh.boundary_loops());
  for (auto &walk : walks) {
    bool closed = walk.size() >= 3;
    FaceSelection faces;
    for (unsigned index = 0; index < walk.size(); ++index) {
      auto vertex = walk[index], next = walk[(index + 1) % walk.size()];
      if (boundary_neighbors[vertex].size() != 2)
        closed = false;
      auto found = edges.find(key(vertex, next));
      if (found == edges.end() || found->second.size() != 1)
        closed = false;
      else
        faces.insert(found->second.begin(), found->second.end());
    }
    ++result.boundary_count;
    result.findings.push_back(
        {FindingKind::Boundary, std::move(walk), std::move(faces), closed});
  }
  for (unsigned vertex = 0; vertex < incident.size(); ++vertex)
    if (incident[vertex].size() > 1) {
      auto remaining = incident[vertex];
      unsigned fans = 0;
      while (!remaining.empty()) {
        ++fans;
        std::vector<unsigned> queue{*remaining.begin()};
        remaining.erase(queue[0]);
        for (std::size_t index = 0; index < queue.size(); ++index) {
          const auto &face = mesh.triangle_pool().record(queue[index]).vertices;
          for (unsigned corner = 0; corner < 3; ++corner) {
            unsigned a = face[corner], b = face[(corner + 1) % 3];
            if (a != vertex && b != vertex)
              continue;
            for (auto neighbor : edges.at(key(a, b)))
              if (remaining.erase(neighbor))
                queue.push_back(neighbor);
          }
        }
      }
      if (fans > 1) {
        ++result.nonmanifold_vertices;
        result.findings.push_back(
            {FindingKind::NonManifoldVertex, {vertex}, incident[vertex]});
      }
    }
  while (!all_faces.empty()) {
    FaceSelection component{*all_faces.begin()};
    std::vector<unsigned> queue{*all_faces.begin()};
    all_faces.erase(queue[0]);
    for (std::size_t index = 0; index < queue.size(); ++index)
      for (auto neighbor : adjacent[queue[index]])
        if (all_faces.erase(neighbor)) {
          component.insert(neighbor);
          queue.push_back(neighbor);
        }
    std::set<unsigned> vertices;
    for (auto face : component) {
      const auto &v = mesh.triangle_pool().record(face).vertices;
      vertices.insert(v.begin(), v.end());
    }
    ++result.components;
    result.findings.push_back({FindingKind::Component,
                               {vertices.begin(), vertices.end()},
                               std::move(component)});
  }
  double determinant =
      transform[0] *
          (transform[5] * transform[10] - transform[9] * transform[6]) -
      transform[4] *
          (transform[1] * transform[10] - transform[9] * transform[2]) +
      transform[8] *
          (transform[1] * transform[6] - transform[5] * transform[2]);
  if (determinant < 0)
    result.signed_volume = -result.signed_volume;
  result.volume_reliable =
      mesh.triangle_pool().state().live_count > 0 &&
      result.boundary_count == 0 && result.nonmanifold_edges == 0 &&
      result.nonmanifold_vertices == 0 && result.degenerate_faces == 0 &&
      result.nonfinite_faces == 0 && result.duplicate_faces == 0 &&
      result.winding_edges == 0;
  return result;
}

std::unique_ptr<Mesh>
fill_planar_boundary(const Mesh &mesh, const std::vector<unsigned> &boundary,
                     double max_deviation) {
  if (boundary.size() < 3 || !std::isfinite(max_deviation) || max_deviation < 0)
    throw std::invalid_argument("Invalid boundary or planarity tolerance");
  const auto edges = edge_faces(mesh);
  std::map<unsigned, unsigned> boundary_degree;
  for (const auto &edge : edges)
    if (edge.second.size() == 1) {
      ++boundary_degree[edge.first.first];
      ++boundary_degree[edge.first.second];
    }
  std::set<unsigned> unique;
  for (unsigned index = 0; index < boundary.size(); ++index) {
    auto a = boundary[index], b = boundary[(index + 1) % boundary.size()];
    if (a >= mesh.vertex_pool().extent() ||
        !live(mesh.vertex_pool().record(a).reference_count) ||
        !unique.insert(a).second)
      throw std::invalid_argument(
          "Boundary repeats or references a missing vertex");
    if (boundary_degree[a] != 2)
      throw std::invalid_argument("Boundary joins multiple open loops");
    auto found = edges.find(key(a, b));
    if (found == edges.end() || found->second.size() != 1 ||
        direction(mesh, found->second[0], a, b) != 1)
      throw std::invalid_argument(
          "Boundary is not a consistently oriented closed opening");
  }
  // Build a local coordinate frame before using planar predicates.
  Point origin = position(mesh, boundary[0]), normal{};
  std::vector<Point> points;
  for (auto id : boundary) {
    auto p = subtract(position(mesh, id), origin);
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
  for (unsigned a = 0; a < boundary.size(); ++a)
    for (unsigned c = a + 1; c < boundary.size(); ++c) {
      unsigned b = (a + 1) % boundary.size(), d = (c + 1) % boundary.size();
      if (a == d || b == c)
        continue;
      if (segmentsMeet(a, b, c, d))
        throw std::invalid_argument(
            "Boundary is self-intersecting or self-touching");
    }
  auto inside = [&](const Point &point) {
    long double x = point[(drop + 1) % 3], y = point[(drop + 2) % 3];
    bool contained = false;
    for (unsigned i = 0, j = projected.size() - 1; i < projected.size();
         j = i++) {
      const auto &a = projected[i];
      const auto &b = projected[j];
      if ((a[1] > y) != (b[1] > y) &&
          x < (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) + a[0])
        contained = !contained;
    }
    return contained;
  };
  for (const auto &edge : edges)
    if (edge.second.size() == 1) {
      auto a = edge.first.first, b = edge.first.second;
      if (unique.count(a) || unique.count(b))
        continue;
      auto p = subtract(position(mesh, a), origin),
           q = subtract(position(mesh, b), origin);
      if (std::abs(dot(p, normal)) <= max_deviation &&
          std::abs(dot(q, normal)) <= max_deviation && (inside(p) || inside(q)))
        throw std::invalid_argument(
            "A nested boundary requires multi-loop filling");
    }
  long double area = 0;
  for (unsigned i = 0; i < projected.size(); ++i)
    area += projected[i][0] * projected[(i + 1) % projected.size()][1] -
            projected[(i + 1) % projected.size()][0] * projected[i][1];
  if (std::abs(area) <= epsilon)
    throw std::invalid_argument("Boundary has zero projected area");
  const int sign = area > 0 ? 1 : -1;
  const unsigned count = boundary.size();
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
    patch.push_back({boundary[c], boundary[b], boundary[a]});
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
  patch.push_back({boundary[c], boundary[b], boundary[a]});
  std::map<Edge, unsigned> counts;
  std::set<std::array<unsigned, 3>> faces;
  for (const auto &edge : edges)
    counts[edge.first] = edge.second.size();
  for (unsigned id = 0; id < mesh.triangle_pool().extent(); ++id) {
    const auto &record = mesh.triangle_pool().record(id);
    if (!live(record.reference_count))
      continue;
    auto sorted = record.vertices;
    std::sort(sorted.begin(), sorted.end());
    faces.insert(sorted);
  }
  for (const auto &face : patch) {
    auto sorted = face;
    std::sort(sorted.begin(), sorted.end());
    if (!faces.insert(sorted).second)
      throw std::invalid_argument("Patch would duplicate an existing face");
    for (unsigned i = 0; i < 3; ++i)
      if (++counts[key(face[i], face[(i + 1) % 3])] > 2)
        throw std::invalid_argument("Patch would create a nonmanifold edge");
  }
  auto result = copy_mesh(mesh);
  std::map<unsigned, unsigned> mapping;
  unsigned newVertexId = 0;
  for (unsigned id = 0; id < mesh.vertex_pool().extent(); ++id)
    if (live(mesh.vertex_pool().record(id).reference_count))
      mapping[id] = newVertexId++;
  for (const auto &face : patch)
    result->append_triangle(mapping.at(face[0]), mapping.at(face[1]),
                            mapping.at(face[2]));
  return result;
}
} // namespace meshmixer::recovered
