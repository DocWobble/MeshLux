#include "remesh.hpp"
#include "inspection.hpp"
#include "spatial.hpp"
#include "stl.hpp"
#include "zipper.hpp"
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <numeric>
#include <queue>
#include <stdexcept>
namespace meshmixer::recovered {
namespace {
using Point = std::array<double, 3>;
using Edge = std::pair<unsigned, unsigned>;
Point add(Point a, const Point &b) {
  for (unsigned i = 0; i < 3; ++i)
    a[i] += b[i];
  return a;
}
Point sub(Point a, const Point &b) {
  for (unsigned i = 0; i < 3; ++i)
    a[i] -= b[i];
  return a;
}
Point mul(Point a, double s) {
  for (auto &x : a)
    x *= s;
  return a;
}
double dot(const Point &a, const Point &b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
Point cross(const Point &a, const Point &b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
          a[0] * b[1] - a[1] * b[0]};
}
double length2(Point a) { return dot(a, a); }
Edge edge(unsigned a, unsigned b) { return std::minmax(a, b); }
bool live(int count) { return count > 0 && count != INT_MAX; }
FaceSelection all_faces(const Mesh &mesh) {
  FaceSelection result;
  for (unsigned id = 0; id < mesh.triangle_pool().extent(); ++id)
    if (live(mesh.triangle_pool().record(id).reference_count))
      result.insert(id);
  return result;
}
struct Vertex {
  Point position, normal;
  std::array<float, 4> color;
  unsigned flags;
  int curve = -1;
  bool live = true, changed = false, corner = false;
  std::set<unsigned> faces;
};
struct Face {
  std::array<unsigned, 3> vertices;
  std::array<std::byte, 12> attributes;
  bool active, live = true;
};
class Refinement {
public:
  std::vector<Vertex> vertices;
  std::vector<Face> faces;
  std::map<Edge, std::set<unsigned>> edges;
  std::set<unsigned> fixed, border;
  std::set<Edge> constrained, featureEdges;
  std::size_t faceCount = 0;
  const RemeshOptions &options;
  MeshSpatial projection;
  std::vector<std::vector<std::pair<Point, Point>>> curves;
  Point project(const Point &point, int curve = -1) const {
    if (curve < 0)
      return projection.nearest(point).point;
    Point result = point;
    double best = INFINITY;
    for (const auto &segment : curves[curve]) {
      auto direction = sub(segment.second, segment.first);
      double t = std::clamp(dot(sub(point, segment.first), direction) /
                                length2(direction),
                            0., 1.);
      auto p = add(segment.first, mul(direction, t));
      auto distance = length2(sub(point, p));
      if (distance < best) {
        best = distance;
        result = p;
      }
    }
    return result;
  }
  void feature_curves(const Mesh &source) {
    std::vector<Edge> segments;
    std::map<unsigned, std::vector<unsigned>> incidence;
    auto point = [&](unsigned id) {
      const auto &p = source.vertex_pool().record(id).position;
      return Point{p[0], p[1], p[2]};
    };
    auto faceNormal = [&](unsigned id) {
      const auto &f = source.triangle_pool().record(id).vertices;
      return cross(sub(point(f[1]), point(f[0])),
                   sub(point(f[2]), point(f[0])));
    };
    for (unsigned id = 0; id < source.edge_pool().extent(); ++id) {
      const auto &e = source.edge_pool().record(id);
      if (!live(e.reference_count) || e.triangles[1] == UINT_MAX)
        continue;
      auto a = faceNormal(e.triangles[0]), b = faceNormal(e.triangles[1]);
      if (dot(a, b) >= std::cos(3.14159265358979323846 / 4) *
                           std::sqrt(length2(a) * length2(b)))
        continue;
      unsigned index = segments.size();
      segments.push_back(edge(e.vertices[0], e.vertices[1]));
      incidence[e.vertices[0]].push_back(index);
      incidence[e.vertices[1]].push_back(index);
    }
    std::vector<unsigned> parent(segments.size());
    std::iota(parent.begin(), parent.end(), 0u);
    auto root = [&](unsigned i) {
      while (parent[i] != i) {
        parent[i] = parent[parent[i]];
        i = parent[i];
      }
      return i;
    };
    for (const auto &entry : incidence)
      if (entry.second.size() == 2) {
        auto a = root(entry.second[0]), b = root(entry.second[1]);
        parent[a] = b;
      }
    std::map<unsigned, unsigned> groups;
    double scale = 1;
    for (unsigned i = 0; i < segments.size(); ++i) {
      auto group = root(i);
      if (!groups.count(group)) {
        groups[group] = curves.size();
        curves.emplace_back();
      }
      auto a = point(segments[i].first), b = point(segments[i].second);
      curves[groups[group]].push_back({a, b});
      for (auto coordinate : a)
        scale = std::max(scale, std::abs(coordinate));
      for (auto coordinate : b)
        scale = std::max(scale, std::abs(coordinate));
    }
    double tolerance = 8 * std::numeric_limits<float>::epsilon() * scale;
    if (curves.empty())
      return;
    std::map<unsigned, std::set<unsigned>> vertexCurves;
    for (unsigned i = 0; i < segments.size(); ++i) {
      auto group = groups.at(root(i));
      vertexCurves[segments[i].first].insert(group);
      vertexCurves[segments[i].second].insert(group);
    }
    for (auto &vertex : vertices) {
      auto nearest = projection.nearest(vertex.position);
      std::set<unsigned> candidates;
      for (auto v : source.triangle_pool().record(nearest.triangle).vertices) {
        auto found = incidence.find(v);
        if (found != incidence.end() && found->second.size() != 2 &&
            length2(sub(vertex.position, point(v))) <= tolerance * tolerance)
          vertex.corner = true;
        auto curvesAtVertex = vertexCurves.find(v);
        if (curvesAtVertex != vertexCurves.end())
          candidates.insert(curvesAtVertex->second.begin(),
                            curvesAtVertex->second.end());
      }
      double best = tolerance * tolerance;
      for (auto curve : candidates) {
        auto p = project(vertex.position, curve);
        double distance = length2(sub(p, vertex.position));
        if (distance <= best) {
          best = distance;
          vertex.curve = int(curve);
        }
      }
    }
  }
  RemeshResult result;
  std::function<bool(unsigned, unsigned)> boundary_collapse_allowed;
  Refinement(const Mesh &source, const FaceSelection &region,
             const RemeshOptions &settings, const Mesh *surface = nullptr)
      : options(settings), projection(surface ? *surface : source,
                                      surface ? all_faces(*surface) : region) {
    std::map<unsigned, unsigned> ids;
    for (unsigned id = 0; id < source.vertex_pool().extent(); ++id) {
      const auto &v = source.vertex_pool().record(id);
      if (!live(v.reference_count))
        continue;
      ids[id] = vertices.size();
      vertices.push_back({{v.position[0], v.position[1], v.position[2]},
                          {v.normal[0], v.normal[1], v.normal[2]},
                          v.auxiliary,
                          v.flags});
    }
    for (unsigned id = 0; id < source.triangle_pool().extent(); ++id) {
      const auto &f = source.triangle_pool().record(id);
      if (live(f.reference_count))
        append({ids.at(f.vertices[0]), ids.at(f.vertices[1]),
                ids.at(f.vertices[2])},
               f.unknown_tail, region.count(id));
    }
    if (options.project_feature_curves)
      feature_curves(surface ? *surface : source);
  }
  void check_cancel() const {
    if (options.cancelled && options.cancelled())
      throw std::runtime_error("Remeshing cancelled");
  }
  Point normal(const std::array<unsigned, 3> &f) const {
    return cross(sub(vertices[f[1]].position, vertices[f[0]].position),
                 sub(vertices[f[2]].position, vertices[f[0]].position));
  }
  unsigned append(std::array<unsigned, 3> v,
                  std::array<std::byte, 12> attributes, bool active) {
    unsigned id = faces.size();
    faces.push_back({v, attributes, active});
    ++faceCount;
    for (auto vertex : v)
      vertices[vertex].faces.insert(id);
    for (unsigned i = 0; i < 3; ++i)
      edges[edge(v[i], v[(i + 1) % 3])].insert(id);
    return id;
  }
  void remove(unsigned id) {
    auto &f = faces[id];
    if (!f.live)
      return;
    for (auto v : f.vertices)
      vertices[v].faces.erase(id);
    for (unsigned i = 0; i < 3; ++i) {
      auto key = edge(f.vertices[i], f.vertices[(i + 1) % 3]);
      auto found = edges.find(key);
      found->second.erase(id);
      if (found->second.empty())
        edges.erase(found);
    }
    f.live = false;
    --faceCount;
  }
  void activate_border_region() {
    FaceSelection active;
    for (const auto &[key, incident] : edges)
      if (incident.size() == 1) {
        active.insert(vertices[key.first].faces.begin(),
                      vertices[key.first].faces.end());
        active.insert(vertices[key.second].faces.begin(),
                      vertices[key.second].faces.end());
      }
    for (unsigned ring = 0; ring < 2; ++ring) {
      auto next = active;
      for (auto id : active) {
        const auto &f = faces[id].vertices;
        for (unsigned k = 0; k < 3; ++k) {
          const auto &neighbors = edges.at(edge(f[k], f[(k + 1) % 3]));
          next.insert(neighbors.begin(), neighbors.end());
        }
      }
      active = std::move(next);
    }
    for (unsigned id = 0; id < faces.size(); ++id)
      faces[id].active = faces[id].live && active.count(id);
  }
  void constraints() {
    fixed.clear();
    border.clear();
    featureEdges.clear();
    for (unsigned v = 0; v < vertices.size(); ++v)
      if (vertices[v].live && vertices[v].corner)
        fixed.insert(v);
    constrained.clear();
    double cosine =
        std::cos(options.feature_angle_degrees * 3.14159265358979323846 / 180);
    for (const auto &[key, incident] : edges) {
      if (incident.size() == 1) {
        border.insert(key.first);
        border.insert(key.second);
      }
      bool lock = incident.size() > 2 ||
                  (incident.size() == 1 && options.preserve_boundary);
      for (auto id : incident)
        if (!faces[id].active)
          lock = true;
      if (!lock && incident.size() == 2 &&
          options.feature_angle_degrees < 180) {
        auto first = normal(faces[*incident.begin()].vertices),
             second = normal(faces[*incident.rbegin()].vertices);
        lock = dot(first, second) <
               cosine * std::sqrt(length2(first) * length2(second));
        if (lock)
          featureEdges.insert(key);
      }
      if (lock) {
        constrained.insert(key);
        fixed.insert(key.first);
        fixed.insert(key.second);
      }
    }
  }
  bool eligible(Edge key) const {
    auto found = edges.find(key);
    if (found == edges.end() || constrained.count(key))
      return false;
    for (auto id : found->second)
      if (!faces[id].active)
        return false;
    return true;
  }
  std::set<unsigned> neighbors(unsigned v) const {
    std::set<unsigned> result;
    for (auto id : vertices[v].faces)
      for (auto u : faces[id].vertices)
        if (u != v)
          result.insert(u);
    return result;
  }
  bool orientation(Point before, Point after) const {
    double a = length2(before), b = length2(after);
    return b > a * 1e-16 && dot(before, after) > 1e-8 * std::sqrt(a * b);
  }
  Vertex midpoint(unsigned a, unsigned b) const {
    Vertex v = vertices[a];
    v.curve = vertices[a].curve == vertices[b].curve ? vertices[a].curve : -1;
    v.position = project(
        mul(add(vertices[a].position, vertices[b].position), .5), v.curve);
    v.normal = mul(add(vertices[a].normal, vertices[b].normal), .5);
    v.flags |= vertices[b].flags;
    for (unsigned k = 0; k < 4; ++k)
      v.color[k] = (vertices[a].color[k] + vertices[b].color[k]) * .5f;
    v.corner = false;
    v.faces.clear();
    v.changed = true;
    return v;
  }
  void split(Edge key) {
    auto incident = edges.at(key);
    if (faceCount + incident.size() > options.maximum_triangles)
      throw std::runtime_error("Remeshing triangle budget exceeded");
    auto vertex = midpoint(key.first, key.second);
    if (incident.size() == 1 || featureEdges.count(key)) {
      auto linear = mul(
          add(vertices[key.first].position, vertices[key.second].position), .5);
      vertex.position =
          vertex.curve >= 0 ? project(linear, vertex.curve) : linear;
    }
    unsigned added = vertices.size();
    vertices.push_back(vertex);
    std::vector<std::array<unsigned, 3>> replacement;
    for (auto id : incident) {
      const auto &f = faces[id].vertices;
      for (unsigned i = 0; i < 3; ++i)
        if (edge(f[i], f[(i + 1) % 3]) == key) {
          replacement.push_back({f[i], added, f[(i + 2) % 3]});
          replacement.push_back({added, f[(i + 1) % 3], f[(i + 2) % 3]});
          if (!orientation(normal(f),
                           normal(replacement[replacement.size() - 2])) ||
              !orientation(normal(f), normal(replacement.back()))) {
            vertices.pop_back();
            return;
          }
          break;
        }
    }
    unsigned index = 0;
    for (auto id : incident) {
      auto f = faces[id];
      remove(id);
      append(replacement[index++], f.attributes, f.active);
      append(replacement[index++], f.attributes, f.active);
    }
    ++result.splits;
  }
  void collapse(Edge key) {
    if (vertices[key.first].curve >= 0 && vertices[key.second].curve >= 0 &&
        vertices[key.first].curve != vertices[key.second].curve)
      return;
    if (edges.at(key).size() == 1 && boundary_collapse_allowed &&
        length2(
            sub(vertices[key.first].position, vertices[key.second].position)) >
            options.maximum_edge_length * options.maximum_edge_length * 1e-12 &&
        !boundary_collapse_allowed(key.first, key.second))
      return;
    if (fixed.count(key.first) || fixed.count(key.second) ||
        (edges.at(key).size() != 2 &&
         (options.preserve_boundary || edges.at(key).size() != 1)))
      return;
    if (border.count(key.first) && border.count(key.second) &&
        edges.at(key).size() != 1)
      return;
    auto a = neighbors(key.first), b = neighbors(key.second);
    std::set<unsigned> common;
    std::set_intersection(a.begin(), a.end(), b.begin(), b.end(),
                          std::inserter(common, common.end()));
    std::set<unsigned> opposite;
    for (auto id : edges.at(key))
      for (auto v : faces[id].vertices)
        if (v != key.first && v != key.second)
          opposite.insert(v);
    if (common != opposite)
      return;
    std::set<unsigned> incident = vertices[key.first].faces;
    incident.insert(vertices[key.second].faces.begin(),
                    vertices[key.second].faces.end());
    if ((border.count(key.first) && vertices[key.second].curve >= 0 &&
         !border.count(key.second) &&
         vertices[key.first].curve != vertices[key.second].curve) ||
        (border.count(key.second) && vertices[key.first].curve >= 0 &&
         !border.count(key.first) &&
         vertices[key.first].curve != vertices[key.second].curve))
      return;
    auto merged = midpoint(key.first, key.second);
    if (vertices[key.first].curve >= 0) {
      merged.curve = vertices[key.first].curve;
      merged.position = vertices[key.first].position;
    } else if (vertices[key.second].curve >= 0) {
      merged.curve = vertices[key.second].curve;
      merged.position = vertices[key.second].position;
    } else if (border.count(key.first))
      merged.position = vertices[key.first].position;
    else if (border.count(key.second))
      merged.position = vertices[key.second].position;
    auto old = vertices[key.first].position;
    std::vector<Face> replacement;
    std::set<std::array<unsigned, 3>> unique;
    for (auto id : incident) {
      auto f = faces[id];
      if (std::find(f.vertices.begin(), f.vertices.end(), key.first) !=
              f.vertices.end() &&
          std::find(f.vertices.begin(), f.vertices.end(), key.second) !=
              f.vertices.end())
        continue;
      auto before = normal(f.vertices);
      for (auto &v : f.vertices)
        if (v == key.second)
          v = key.first;
      auto sorted = f.vertices;
      std::sort(sorted.begin(), sorted.end());
      if (!unique.insert(sorted).second)
        return;
      vertices[key.first].position = merged.position;
      auto after = normal(f.vertices);
      vertices[key.first].position = old;
      if (!orientation(before, after))
        return;
      replacement.push_back(f);
    }
    for (auto id : incident)
      remove(id);
    vertices[key.first] = std::move(merged);
    vertices[key.second].live = false;
    for (const auto &f : replacement)
      append(f.vertices, f.attributes, f.active);
    std::set<unsigned> affected;
    for (const auto &f : replacement)
      affected.insert(f.vertices.begin(), f.vertices.end());
    for (auto v : affected) {
      border.erase(v);
      for (auto id : vertices[v].faces) {
        const auto &f = faces[id].vertices;
        for (unsigned i = 0; i < 3; ++i)
          if ((f[i] == v || f[(i + 1) % 3] == v) &&
              edges.at(edge(f[i], f[(i + 1) % 3])).size() == 1)
            border.insert(v);
      }
    }
    ++result.collapses;
  }
  double quality(const std::array<unsigned, 3> &f) const {
    double sum = 0;
    for (unsigned i = 0; i < 3; ++i)
      sum += length2(
          sub(vertices[f[i]].position, vertices[f[(i + 1) % 3]].position));
    return std::sqrt(length2(normal(f))) / sum;
  }
  void flip(Edge key, bool quality_only = false) {
    const auto incident = edges.at(key);
    if (incident.size() != 2)
      return;
    auto first = *incident.begin(), second = *incident.rbegin();
    auto f = faces[first], g = faces[second];
    unsigned a = 0, b = 0, c = 0, d = UINT_MAX;
    for (unsigned i = 0; i < 3; ++i)
      if (edge(f.vertices[i], f.vertices[(i + 1) % 3]) == key) {
        a = f.vertices[i];
        b = f.vertices[(i + 1) % 3];
        c = f.vertices[(i + 2) % 3];
        break;
      }
    for (unsigned i = 0; i < 3; ++i)
      if (g.vertices[i] == b && g.vertices[(i + 1) % 3] == a)
        d = g.vertices[(i + 2) % 3];
    if (d == UINT_MAX || c == d || edges.count(edge(c, d)))
      return;
    if (!quality_only &&
        length2(sub(vertices[c].position, vertices[d].position)) >=
            length2(sub(vertices[a].position, vertices[b].position)) *
                (1 - 1e-12))
      return;
    std::array<unsigned, 3> x{c, d, b}, y{d, c, a};
    if (!orientation(normal(f.vertices), normal(x)) ||
        !orientation(normal(g.vertices), normal(y)) ||
        std::min(quality(x), quality(y)) <
            .8 * std::min(quality(f.vertices), quality(g.vertices)))
      return;
    if (quality_only &&
        std::min(quality(x), quality(y)) <=
            std::min(quality(f.vertices), quality(g.vertices)) * (1 + 1e-6))
      return;
    remove(first);
    remove(second);
    append(x, f.attributes, f.active);
    append(y, g.attributes, g.active);
    ++result.flips;
  }
  double mixed_area(unsigned v) const {
    double area = 0;
    for (auto id : vertices[v].faces) {
      const auto &f = faces[id].vertices;
      unsigned i = 0;
      while (f[i] != v)
        ++i;
      auto u = sub(vertices[f[(i + 1) % 3]].position, vertices[v].position),
           w = sub(vertices[f[(i + 2) % 3]].position, vertices[v].position);
      double twice = std::sqrt(length2(cross(u, w))), at = dot(u, w),
             other = dot(mul(u, -1), sub(w, u)),
             last = dot(mul(w, -1), sub(u, w));
      if (at < 0)
        area += twice * .25;
      else if (other < 0 || last < 0)
        area += twice * .125;
      else
        area += (length2(u) * last + length2(w) * other) / (8 * twice);
    }
    return area;
  }
  void smooth() {
    if (options.smoothing_alpha == 0)
      return;
    std::vector<Point> old, proposed;
    for (const auto &v : vertices)
      old.push_back(v.position);
    proposed = old;
    for (unsigned v = 0; v < vertices.size(); ++v) {
      if (!vertices[v].live || fixed.count(v) || vertices[v].faces.empty())
        continue;
      auto adjacent = neighbors(v);
      Point center{};
      for (auto u : adjacent)
        center = add(center, vertices[u].position);
      center = mul(center, 1. / adjacent.size());
      double weight = std::min(.5, options.smoothing_alpha / mixed_area(v));
      proposed[v] =
          projection.nearest(add(old[v], mul(sub(center, old[v]), weight)))
              .point;
    }
    for (unsigned retry = 0; retry < 12; ++retry) {
      for (unsigned v = 0; v < vertices.size(); ++v)
        vertices[v].position = proposed[v];
      bool valid = true;
      for (const auto &f : faces)
        if (f.live) {
          auto before = cross(sub(old[f.vertices[1]], old[f.vertices[0]]),
                              sub(old[f.vertices[2]], old[f.vertices[0]]));
          if (!orientation(before, normal(f.vertices))) {
            valid = false;
            break;
          }
        }
      if (valid) {
        for (unsigned v = 0; v < vertices.size(); ++v)
          if (vertices[v].position != old[v]) {
            vertices[v].changed = true;
            ++result.moved;
          }
        return;
      }
      for (unsigned v = 0; v < vertices.size(); ++v) {
        proposed[v] =
            (fixed.count(v) || proposed[v] == old[v])
                ? old[v]
                : projection.nearest(mul(add(old[v], proposed[v]), .5)).point;
        vertices[v].position = old[v];
      }
    }
    for (unsigned v = 0; v < vertices.size(); ++v)
      vertices[v].position = old[v];
  }
  std::vector<Edge> snapshot() const {
    std::vector<Edge> result;
    for (const auto &entry : edges)
      result.push_back(entry.first);
    return result;
  }
  void pass() {
    double maximum2 = options.maximum_edge_length * options.maximum_edge_length;

    check_cancel();
    constraints();
    for (auto key : snapshot()) {
      check_cancel();
      if ((eligible(key) ||
           (options.allow_feature_splits && featureEdges.count(key))) &&
          length2(sub(vertices[key.first].position,
                      vertices[key.second].position)) > maximum2)
        split(key);
    }
    constraints();
    for (auto key : snapshot()) {
      check_cancel();
      if (!eligible(key))
        continue;
      bool shortEdge =
          length2(sub(vertices[key.first].position,
                      vertices[key.second].position)) < .16 * maximum2;
      for (auto id : edges.at(key))
        for (auto v : faces[id].vertices)
          if (v != key.first && v != key.second) {
            auto a = sub(vertices[key.first].position, vertices[v].position),
                 b = sub(vertices[key.second].position, vertices[v].position);
            if (dot(a, b) > std::cos(3.14159265358979323846 / 12) *
                                std::sqrt(length2(a) * length2(b)))
              shortEdge = true;
          }
      if (shortEdge)
        collapse(key);
    }
    constraints();
    for (auto key : snapshot()) {
      check_cancel();
      if (eligible(key))
        flip(key);
    }
    constraints();
    smooth();
  }
  void finish() {
    result.mesh = std::make_unique<Mesh>();
    std::map<unsigned, unsigned> ids;
    for (unsigned i = 0; i < vertices.size(); ++i) {
      const auto &v = vertices[i];
      if (!v.live)
        continue;
      float p[3], n[3];
      Point norm = v.normal;
      if (v.changed) {
        norm = {};
        for (auto f : v.faces)
          norm = add(norm, normal(faces[f].vertices));
        double length = std::sqrt(length2(norm));
        if (length > 0)
          norm = mul(norm, 1 / length);
      }
      for (unsigned k = 0; k < 3; ++k) {
        p[k] = float(v.position[k]);
        n[k] = float(norm[k]);
        if (!std::isfinite(p[k]) || !std::isfinite(n[k]))
          throw std::runtime_error("Remeshing produced non-finite geometry");
      }
      auto id = result.mesh->append_vertex(p, n);
      ids[i] = id;
      auto &out = result.mesh->vertex_pool().record(id);
      out.auxiliary = v.color;
      out.flags = v.flags;
    }
    for (const auto &f : faces)
      if (f.live) {
        auto id = result.mesh->append_triangle(ids.at(f.vertices[0]),
                                               ids.at(f.vertices[1]),
                                               ids.at(f.vertices[2]));
        result.mesh->triangle_pool().record(id).unknown_tail = f.attributes;
        if (f.active)
          result.region.insert(id);
      }
  }
  void run() {
    for (unsigned iteration = 0; iteration < options.iterations; ++iteration)
      pass();
    finish();
  }
};
using Loop = std::vector<unsigned>;
std::vector<Loop> border_loops(const Refinement &mesh) {
  std::map<unsigned, unsigned> next;
  std::map<unsigned, unsigned> incoming;
  for (const auto &[key, incident] : mesh.edges)
    if (incident.size() == 1) {
      const auto &face = mesh.faces[*incident.begin()].vertices;
      for (unsigned i = 0; i < 3; ++i)
        if (edge(face[i], face[(i + 1) % 3]) == key) {
          if (!next.emplace(face[i], face[(i + 1) % 3]).second ||
              ++incoming[face[(i + 1) % 3]] > 1)
            throw std::runtime_error("Zipper boundary contains a bowtie");
          break;
        }
    }
  std::vector<Loop> result;
  while (!next.empty()) {
    unsigned first = next.begin()->first, current = first;
    Loop loop;
    do {
      auto found = next.find(current);
      if (found == next.end())
        throw std::runtime_error("Zipper boundary is open");
      loop.push_back(current);
      current = found->second;
      next.erase(found);
    } while (current != first);
    if (loop.size() < 3)
      throw std::runtime_error("Zipper boundary collapsed");
    result.push_back(std::move(loop));
  }
  return result;
}
unsigned nearest_vertex(const Refinement &mesh, const Loop &loop,
                        const Point &p) {
  unsigned result = loop.front();
  double best = INFINITY;
  for (auto vertex : loop) {
    auto squared = length2(sub(mesh.vertices[vertex].position, p));
    if (squared < best) {
      best = squared;
      result = vertex;
    }
  }
  return result;
}
struct OrderedPairs {
  std::map<unsigned, unsigned> first, second;
};
OrderedPairs ordered_pairs(const Refinement &a, const Loop &left,
                           const Refinement &b, const Loop &right) {
  const unsigned n = left.size(), m = right.size();
  unsigned anchor = nearest_vertex(b, right, a.vertices[left.front()].position);
  unsigned offset =
      std::find(right.begin(), right.end(), anchor) - right.begin();
  auto right_vertex = [&](unsigned j) {
    return right[(offset + m - j % m) % m];
  };
  const unsigned width = std::min(m, 32u + (m + n - 1) / n);
  struct Row {
    unsigned low, high;
    std::vector<unsigned char> directions;
  };
  std::vector<Row> rows;
  rows.reserve(n + 1);
  std::vector<double> previous;
  unsigned previousLow = 0;
  for (unsigned i = 0; i <= n; ++i) {
    unsigned center = unsigned(std::uint64_t(i) * m / n),
             low = center > width ? center - width : 0,
             high = std::min(m, center + width);
    Row row{low, high, std::vector<unsigned char>(high - low + 1, 255)};
    std::vector<double> current(high - low + 1, INFINITY);
    auto prior = [&](unsigned j) {
      return j >= previousLow && j - previousLow < previous.size()
                 ? previous[j - previousLow]
                 : INFINITY;
    };
    for (unsigned j = low; j <= high; ++j) {
      double best = INFINITY;
      unsigned char direction = 255;
      if (i == 0 && j == 0) {
        best = 0;
        direction = 0;
      }
      if (i > 0 && j > 0 && prior(j - 1) < best) {
        best = prior(j - 1);
        direction = 0;
      }
      if (i > 0 && prior(j) < best) {
        best = prior(j);
        direction = 1;
      }
      if (j > low && current[j - low - 1] < best) {
        best = current[j - low - 1];
        direction = 2;
      }
      current[j - low] =
          best + length2(sub(a.vertices[left[i % n]].position,
                             b.vertices[right_vertex(j)].position));
      row.directions[j - low] = direction;
    }
    previous = std::move(current);
    previousLow = low;
    rows.push_back(std::move(row));
  }
  if (m < previousLow || !std::isfinite(previous[m - previousLow]))
    throw std::runtime_error("Ordered boundary correspondence did not connect");
  OrderedPairs result;
  std::map<unsigned, double> distanceA, distanceB;
  unsigned i = n, j = m;
  for (;;) {
    auto x = left[i % n], y = right_vertex(j);
    double distance =
        length2(sub(a.vertices[x].position, b.vertices[y].position));
    if (!distanceA.count(x) || distance < distanceA[x]) {
      distanceA[x] = distance;
      result.first[x] = y;
    }
    if (!distanceB.count(y) || distance < distanceB[y]) {
      distanceB[y] = distance;
      result.second[y] = x;
    }
    if (i == 0 && j == 0)
      break;
    auto direction = rows[i].directions[j - rows[i].low];
    if (direction == 0) {
      --i;
      --j;
    } else if (direction == 1)
      --i;
    else if (direction == 2)
      --j;
    else
      throw std::runtime_error("Ordered correspondence backtracking failed");
  }
  return result;
}
std::vector<unsigned> votes(const Refinement &from,
                            const std::vector<Loop> &loops,
                            const Refinement &to,
                            const std::vector<Loop> &other) {
  std::vector<unsigned> result;
  for (const auto &loop : loops) {
    std::vector<unsigned> count(other.size());
    for (auto v : loop) {
      double best = INFINITY;
      unsigned chosen = 0;
      for (unsigned i = 0; i < other.size(); ++i) {
        auto target = nearest_vertex(to, other[i], from.vertices[v].position);
        auto distance = length2(
            sub(from.vertices[v].position, to.vertices[target].position));
        if (distance < best) {
          best = distance;
          chosen = i;
        }
      }
      ++count[chosen];
    }
    result.push_back(std::max_element(count.begin(), count.end()) -
                     count.begin());
  }
  return result;
}
FaceSelection zipper_region(const Mesh &mesh) {
  std::set<unsigned> boundary;
  for (auto id : mesh.boundary_edge_ids()) {
    const auto &e = mesh.edge_pool().record(id);
    boundary.insert(e.vertices.begin(), e.vertices.end());
  }
  FaceSelection region;
  for (unsigned id = 0; id < mesh.triangle_pool().extent(); ++id) {
    const auto &f = mesh.triangle_pool().record(id);
    if (live(f.reference_count))
      for (auto v : f.vertices)
        if (boundary.count(v)) {
          region.insert(id);
          break;
        }
  }
  return grow_selection(mesh, region);
}
double move_border(Refinement &mesh, const std::map<unsigned, Point> &target) {
  std::vector<Point> old;
  for (const auto &vertex : mesh.vertices)
    old.push_back(vertex.position);
  std::map<unsigned, double> steps;
  std::set<unsigned> incident;
  for (const auto &[v, point] : target) {
    steps[v] = mesh.fixed.count(v) ? 0 : .5;
    incident.insert(mesh.vertices[v].faces.begin(),
                    mesh.vertices[v].faces.end());
  }
  auto update = [&](unsigned v) {
    mesh.vertices[v].position =
        steps[v] == 0 ? old[v]
                      : mesh.project(add(old[v], mul(sub(target.at(v), old[v]),
                                                     steps[v])),
                                     mesh.vertices[v].curve);
  };
  for (const auto &entry : target)
    update(entry.first);
  for (std::size_t trial = 0; trial < 17 + target.size(); ++trial) {
    mesh.check_cancel();
    std::set<unsigned> reduce;
    for (auto id : incident) {
      const auto &face = mesh.faces[id].vertices;
      auto before = cross(sub(old[face[1]], old[face[0]]),
                          sub(old[face[2]], old[face[0]]));
      if (!mesh.orientation(before, mesh.normal(face)))
        for (auto v : face)
          if (steps.count(v) && steps[v] > 0)
            reduce.insert(v);
    }
    if (reduce.empty()) {
      double moved = 0;
      for (const auto &[v, point] : target)
        if (mesh.vertices[v].position != old[v]) {
          mesh.vertices[v].changed = true;
          moved = std::max(moved, std::sqrt(length2(
                                      sub(mesh.vertices[v].position, old[v]))));
        }
      return moved;
    }
    for (auto v : reduce) {
      steps[v] = trial < 16 ? steps[v] * .5 : 0;
      update(v);
    }
  }
  for (const auto &entry : target)
    mesh.vertices[entry.first].position = old[entry.first];
  return 0;
}
std::unique_ptr<Mesh> clean_zipper_slivers(std::unique_ptr<Mesh> mesh,
                                           const ZipperOptions &options) {
  FaceSelection slivers;
  for (unsigned id = 0; id < mesh->triangle_pool().extent(); ++id) {
    const auto &f = mesh->triangle_pool().record(id);
    const auto &a = mesh->vertex_pool().record(f.vertices[0]).position;
    const auto &b = mesh->vertex_pool().record(f.vertices[1]).position;
    const auto &c = mesh->vertex_pool().record(f.vertices[2]).position;
    if (facet_normal(a.data(), b.data(), c.data()) ==
        std::array<float, 3>{0, 0, 0})
      slivers.insert(id);
  }
  if (slivers.empty())
    return mesh;
  RemeshOptions settings;
  settings.maximum_triangles = options.maximum_triangles;
  settings.feature_angle_degrees = 180;
  settings.cancelled = options.cancelled;
  Refinement refinement(*mesh, grow_selection(*mesh, slivers), settings);
  refinement.constraints();
  for (unsigned pass = 0; pass < 16; ++pass) {
    refinement.check_cancel();
    auto changed = refinement.result.flips;
    auto extent = refinement.faces.size();
    for (unsigned id = 0; id < extent; ++id) {
      const auto &face = refinement.faces[id];
      if (!face.live || !face.active ||
          refinement.quality(face.vertices) >
              std::numeric_limits<float>::epsilon())
        continue;
      auto vertices = face.vertices;
      for (unsigned i = 0; i < 3; ++i) {
        auto key = edge(vertices[i], vertices[(i + 1) % 3]);
        if (!refinement.eligible(key))
          continue;
        auto before = refinement.result.flips;
        refinement.flip(key, true);
        if (refinement.result.flips != before)
          break;
      }
    }
    if (refinement.result.flips == changed)
      break;
  }
  refinement.finish();
  return std::move(refinement.result.mesh);
}
std::unique_ptr<Mesh>
merge_zipper(const Refinement &a, const Refinement &b,
             const std::map<unsigned, unsigned> &pairs,
             const std::vector<std::array<unsigned, 3>> &gapsA = {},
             const std::vector<std::array<unsigned, 3>> &gapsB = {}) {
  auto result = std::make_unique<Mesh>();
  std::map<unsigned, unsigned> first, second;
  auto vertex_normal = [&](const Refinement &mesh, unsigned id,
                           bool seam = false) {
    auto n = mesh.vertices[id].normal;
    if (mesh.vertices[id].changed || seam) {
      n = {};
      for (auto face : mesh.vertices[id].faces)
        n = add(n, mesh.normal(mesh.faces[face].vertices));
    }
    return n;
  };
  auto append = [&](const Vertex &v, Point position, Point normal) {
    float p[3], n[3];
    for (unsigned i = 0; i < 3; ++i) {
      p[i] = float(position[i]);
      n[i] = float(normal[i]);
    }
    auto id = result->append_vertex(p, n);
    auto &out = result->vertex_pool().record(id);
    out.flags = v.flags;
    out.auxiliary = v.color;
    return id;
  };
  for (unsigned v = 0; v < a.vertices.size(); ++v)
    if (a.vertices[v].live) {
      auto p = a.vertices[v].position;
      auto found = pairs.find(v);
      if (found != pairs.end())
        p = mul(add(p, b.vertices[found->second].position), .5);
      auto normal = vertex_normal(a, v, found != pairs.end());
      if (found != pairs.end())
        normal = add(normal, vertex_normal(b, found->second, true));
      double length = std::sqrt(length2(normal));
      if (length > 0)
        normal = mul(normal, 1 / length);
      first[v] = append(a.vertices[v], p, normal);
    }
  for (const auto &[x, y] : pairs)
    second[y] = first.at(x);
  for (unsigned v = 0; v < b.vertices.size(); ++v)
    if (b.vertices[v].live && !second.count(v)) {
      auto normal = vertex_normal(b, v);
      double length = std::sqrt(length2(normal));
      if (length > 0)
        normal = mul(normal, 1 / length);
      second[v] = append(b.vertices[v], b.vertices[v].position, normal);
    }
  auto faces = [&](const Refinement &mesh,
                   const std::map<unsigned, unsigned> &ids) {
    for (const auto &f : mesh.faces)
      if (f.live) {
        auto id = result->append_triangle(ids.at(f.vertices[0]),
                                          ids.at(f.vertices[1]),
                                          ids.at(f.vertices[2]));
        result->triangle_pool().record(id).unknown_tail = f.attributes;
      }
  };
  faces(a, first);
  faces(b, second);
  for (const auto &f : gapsA)
    result->append_triangle(first.at(f[0]), first.at(f[1]), first.at(f[2]));
  for (const auto &f : gapsB)
    result->append_triangle(second.at(f[0]), second.at(f[1]), second.at(f[2]));
  return result;
}
std::unique_ptr<Mesh>
merge_corner_gaps(const Refinement &a, const Refinement &b,
                  const std::vector<Loop> &left, const std::vector<Loop> &right,
                  const std::vector<unsigned> &forward,
                  const std::map<unsigned, unsigned> &pairs,
                  const std::map<unsigned, unsigned> &reversePairs,
                  const std::vector<Point> &corners, double tolerance) {
  std::set<unsigned> usedA, usedB, skipA, skipB;
  for (const auto &entry : pairs)
    usedB.insert(entry.second);
  for (const auto &entry : reversePairs)
    usedA.insert(entry.second);
  auto atCorner = [&](const Refinement &mesh, unsigned v) {
    if (mesh.vertices[v].curve >= 0)
      return true;
    for (const auto &point : corners)
      if (length2(sub(mesh.vertices[v].position, point)) <=
          tolerance * tolerance)
        return true;
    return false;
  };
  for (const auto &loop : left)
    for (auto v : loop)
      if (!usedA.count(v) && atCorner(a, v) &&
          b.projection.nearest(a.vertices[v].position).squared_distance <=
              tolerance * tolerance)
        skipA.insert(v);
  for (const auto &loop : right)
    for (auto v : loop)
      if (!usedB.count(v) && atCorner(b, v) &&
          a.projection.nearest(b.vertices[v].position).squared_distance <=
              tolerance * tolerance)
        skipB.insert(v);
  if (skipA.empty() && skipB.empty())
    return {};
  std::vector<Loop> filteredA(left.size()), filteredB(right.size());
  std::vector<std::array<unsigned, 3>> gapsA, gapsB;
  auto filter = [](const std::vector<Loop> &loops,
                   const std::set<unsigned> &skipped,
                   std::vector<Loop> &filtered,
                   std::vector<std::array<unsigned, 3>> &gaps) {
    for (unsigned i = 0; i < loops.size(); ++i)
      for (unsigned k = 0; k < loops[i].size(); ++k) {
        auto v = loops[i][k];
        if (!skipped.count(v)) {
          filtered[i].push_back(v);
          continue;
        }
        auto prev = loops[i][(k + loops[i].size() - 1) % loops[i].size()],
             next = loops[i][(k + 1) % loops[i].size()];
        if (skipped.count(prev) || skipped.count(next))
          return false;
        gaps.push_back({prev, next, v});
      }
    for (const auto &loop : filtered)
      if (loop.size() < 3)
        return false;
    return true;
  };
  if (!filter(left, skipA, filteredA, gapsA) ||
      !filter(right, skipB, filteredB, gapsB))
    return {};
  std::map<unsigned, unsigned> matches;
  for (unsigned i = 0; i < left.size(); ++i) {
    auto j = forward[i];
    if (filteredA[i].size() != filteredB[j].size())
      return {};
    std::map<unsigned, unsigned> nextA, nextB;
    for (unsigned k = 0; k < filteredA[i].size(); ++k)
      nextA[filteredA[i][k]] = filteredA[i][(k + 1) % filteredA[i].size()];
    for (unsigned k = 0; k < filteredB[j].size(); ++k)
      nextB[filteredB[j][k]] = filteredB[j][(k + 1) % filteredB[j].size()];
    for (auto x : filteredA[i]) {
      auto y = nearest_vertex(b, filteredB[j], a.vertices[x].position);
      if (nearest_vertex(a, filteredA[i], b.vertices[y].position) != x ||
          length2(sub(a.vertices[x].position, b.vertices[y].position)) >
              tolerance * tolerance)
        return {};
      auto midpoint =
          mul(add(a.vertices[x].position, b.vertices[y].position), .5);
      for (auto &value : midpoint)
        value = double(float(value));
      if (a.projection.nearest(midpoint).squared_distance >
              tolerance * tolerance ||
          b.projection.nearest(midpoint).squared_distance >
              tolerance * tolerance)
        return {};
      matches[x] = y;
    }
    for (auto x : filteredA[i])
      if (nextB[matches[nextA[x]]] != matches[x])
        return {};
  }
  return merge_zipper(a, b, matches, gapsA, gapsB);
}
} // namespace
RemeshResult remesh_region(const Mesh &source, const FaceSelection &region,
                           const RemeshOptions &options,
                           const Mesh *projection_surface) {
  if (!std::isfinite(options.maximum_edge_length) ||
      options.maximum_edge_length <= 0 ||
      !std::isfinite(options.maximum_edge_length *
                     options.maximum_edge_length) ||
      options.iterations > 100 || !std::isfinite(options.smoothing_alpha) ||
      options.smoothing_alpha < 0 ||
      !std::isfinite(options.feature_angle_degrees) ||
      options.feature_angle_degrees < 0 ||
      options.feature_angle_degrees > 180 ||
      options.maximum_triangles < source.triangle_pool().state().live_count)
    throw std::invalid_argument(
        "Invalid remeshing parameters or triangle budget");
  if (region.empty())
    throw std::invalid_argument("Select a region to remesh");
  for (auto face : region)
    if (face >= source.triangle_pool().extent() ||
        !live(source.triangle_pool().record(face).reference_count))
      throw std::invalid_argument(
          "Remeshing selection contains a missing face");
  if (options.cancelled && options.cancelled())
    throw std::runtime_error("Remeshing cancelled");
  auto before = inspect_mesh(source);
  if (before.nonfinite_faces || before.degenerate_faces ||
      before.duplicate_faces || before.nonmanifold_edges ||
      before.nonmanifold_vertices || before.winding_edges)
    throw std::invalid_argument(
        "Remeshing requires consistently oriented manifold triangles");
  Refinement refinement(source, region, options, projection_surface);
  refinement.run();
  auto after = inspect_mesh(*refinement.result.mesh);
  if (after.nonfinite_faces || after.degenerate_faces ||
      after.duplicate_faces || after.nonmanifold_edges ||
      after.nonmanifold_vertices || after.winding_edges ||
      before.components != after.components ||
      before.boundary_count != after.boundary_count ||
      (before.volume_reliable && std::abs(before.signed_volume) > 0 &&
       before.signed_volume * after.signed_volume <= 0))
    throw std::runtime_error("Remeshing failed topology validation");
  return std::move(refinement.result);
}
std::unique_ptr<Mesh> zipper_meshes(const Mesh &first, const Mesh &second,
                                    const Mesh &first_surface,
                                    const Mesh &second_surface,
                                    const ZipperOptions &options) {
  if (!std::isfinite(options.tolerance) || options.tolerance <= 0 ||
      !std::isfinite(options.maximum_edge_length) ||
      options.maximum_edge_length <= 0 || options.iterations == 0)
    throw std::invalid_argument("Invalid zipper parameters");
  RemeshOptions settings;
  settings.maximum_edge_length = options.maximum_edge_length;
  settings.preserve_boundary = false;
  settings.project_feature_curves = true;
  settings.feature_angle_degrees = 180;
  settings.iterations = 1;
  settings.maximum_triangles = options.maximum_triangles;
  settings.cancelled = options.cancelled;
  Refinement a(first, zipper_region(first), settings, &first_surface),
      b(second, zipper_region(second), settings, &second_surface);
  auto segments = a.projection
                      .intersections(b.projection, options.tolerance * .01,
                                     options.cancelled)
                      .segments;
  auto curve_point = [&](const Point &point) {
    Point result = point;
    double best = INFINITY;
    for (const auto &segment : segments) {
      auto direction = sub(segment.second, segment.first);
      double t = std::clamp(dot(sub(point, segment.first), direction) /
                                length2(direction),
                            0., 1.);
      auto p = add(segment.first, mul(direction, t));
      double distance = length2(sub(p, point));
      if (distance < best) {
        best = distance;
        result = p;
      }
    }
    return result;
  };
  struct CurveGuidance {
    std::vector<Point> points;
    std::vector<std::pair<Point, Point>> segments;
  };
  auto feature_targets = [&](const Refinement &mesh) {
    std::vector<CurveGuidance> targets(mesh.curves.size());
    double threshold = options.tolerance * options.tolerance * .01;
    for (unsigned curve = 0; curve < mesh.curves.size(); ++curve)
      for (const auto &segment : segments) {
        bool continuous = true;
        for (const auto &endpoint : {segment.first, segment.second}) {
          auto projected = mesh.project(endpoint, int(curve));
          if (length2(sub(projected, endpoint)) <= threshold)
            targets[curve].points.push_back(projected);
          else
            continuous = false;
        }
        if (continuous) {
          auto middle = mul(add(segment.first, segment.second), .5);
          if (length2(sub(mesh.project(middle, int(curve)), middle)) <=
              threshold)
            targets[curve].segments.push_back(segment);
        }
      }
    return targets;
  };
  auto featureA = feature_targets(a), featureB = feature_targets(b);
  std::vector<Point> cornerPoints;
  for (const auto &guide : featureA)
    cornerPoints.insert(cornerPoints.end(), guide.points.begin(),
                        guide.points.end());
  for (const auto &guide : featureB)
    cornerPoints.insert(cornerPoints.end(), guide.points.begin(),
                        guide.points.end());
  auto guided_point = [&](const Refinement &mesh, unsigned vertex,
                          const std::vector<CurveGuidance> &targets) {
    auto p = mesh.vertices[vertex].position;
    int curve = mesh.vertices[vertex].curve;
    if (curve < 0 ||
        (targets[curve].points.empty() && targets[curve].segments.empty()))
      return curve_point(p);
    Point result = p;
    double best = INFINITY;
    for (const auto &point : targets[curve].points) {
      double distance = length2(sub(p, point));
      if (distance < best) {
        best = distance;
        result = point;
      }
    }
    for (const auto &segment : targets[curve].segments) {
      auto direction = sub(segment.second, segment.first);
      double t = std::clamp(
          dot(sub(p, segment.first), direction) / length2(direction), 0., 1.);
      auto point = add(segment.first, mul(direction, t));
      double distance = length2(sub(p, point));
      if (distance < best) {
        best = distance;
        result = point;
      }
    }
    return result;
  };
  double lastGap = INFINITY, movedA = 0, movedB = 0;
  std::string diagnostic;
  for (unsigned iteration = 0; iteration < options.iterations; ++iteration) {
    a.check_cancel();
    a.activate_border_region();
    b.activate_border_region();
    a.constraints();
    b.constraints();
    auto left = border_loops(a), right = border_loops(b);
    if (left.empty() || left.size() != right.size())
      throw std::runtime_error("Boolean cut has unmatched boundary loops");
    auto forward = votes(a, left, b, right),
         backward = votes(b, right, a, left);
    if (!segments.empty()) {
      for (const auto &loop : left)
        for (auto v : loop)
          if (a.fixed.count(v) &&
              length2(sub(a.vertices[v].position,
                          curve_point(a.vertices[v].position))) >
                  options.tolerance * options.tolerance)
            throw std::runtime_error("Boolean cut retains a constrained corner "
                                     "away from the intersection curve");
      for (const auto &loop : right)
        for (auto v : loop)
          if (b.fixed.count(v) &&
              length2(sub(b.vertices[v].position,
                          curve_point(b.vertices[v].position))) >
                  options.tolerance * options.tolerance)
            throw std::runtime_error("Boolean cut retains a constrained corner "
                                     "away from the intersection curve");
    }
    std::map<unsigned, unsigned> pairs, reversePairs;
    std::map<unsigned, Point> targetsA, targetsB;
    bool matched = true;
    lastGap = 0;
    for (unsigned i = 0; i < left.size(); ++i) {
      unsigned j = forward[i];
      if (backward[j] != i)
        throw std::runtime_error("Boolean boundary-loop voting is ambiguous");
      auto ordered = ordered_pairs(a, left[i], b, right[j]);
      const auto &back = ordered.second;
      for (const auto &[y, x] : back) {
        reversePairs[y] = x;
        targetsB[y] = a.vertices[x].position;
        lastGap =
            std::max(lastGap, std::sqrt(length2(sub(b.vertices[y].position,
                                                    a.vertices[x].position))));
      }
      std::map<unsigned, unsigned> nextA, nextB;
      for (unsigned k = 0; k < left[i].size(); ++k)
        nextA[left[i][k]] = left[i][(k + 1) % left[i].size()];
      for (unsigned k = 0; k < right[j].size(); ++k)
        nextB[right[j][k]] = right[j][(k + 1) % right[j].size()];
      if (left[i].size() != right[j].size())
        matched = false;
      for (auto x : left[i]) {
        auto y = ordered.first.at(x);
        targetsA[x] = b.vertices[y].position;
        pairs[x] = y;
        lastGap =
            std::max(lastGap, std::sqrt(length2(sub(a.vertices[x].position,
                                                    b.vertices[y].position))));
        if (back.at(y) != x)
          matched = false;
      }
      if (matched)
        for (auto x : left[i]) {
          auto next = nextA[x];
          if (nextB[pairs[next]] != pairs[x]) {
            matched = false;
            break;
          }
        }
    }
    diagnostic = " vertices " + std::to_string(left.front().size()) + "/" +
                 std::to_string(right.front().size()) + " matched " +
                 std::to_string(matched);
    if (matched && lastGap <= options.tolerance)
      for (const auto &[x, y] : pairs) {
        auto midpoint =
            mul(add(a.vertices[x].position, b.vertices[y].position), .5);
        for (auto &coordinate : midpoint)
          coordinate = double(float(coordinate));
        if (a.projection.nearest(midpoint).squared_distance >
                options.tolerance * options.tolerance ||
            b.projection.nearest(midpoint).squared_distance >
                options.tolerance * options.tolerance)
          matched = false;
      }
    if (matched && lastGap <= options.tolerance) {
      auto result = clean_zipper_slivers(merge_zipper(a, b, pairs), options);
      auto report = inspect_mesh(*result);
      if (report.boundary_count || report.nonmanifold_edges ||
          report.nonmanifold_vertices || report.degenerate_faces ||
          report.duplicate_faces || report.winding_edges ||
          report.nonfinite_faces)
        throw std::runtime_error("Zipper output failed manifold validation");
      return result;
    }
    if (!matched && !cornerPoints.empty()) {
      auto candidate =
          merge_corner_gaps(a, b, left, right, forward, pairs, reversePairs,
                            cornerPoints, options.tolerance);
      if (candidate) {
        auto report = inspect_mesh(*candidate);
        if (!report.boundary_count && !report.nonmanifold_edges &&
            !report.nonmanifold_vertices && !report.degenerate_faces &&
            !report.duplicate_faces && !report.winding_edges &&
            !report.nonfinite_faces &&
            candidate->triangle_pool().state().live_count <=
                options.maximum_triangles)
          return clean_zipper_slivers(std::move(candidate), options);
      }
    }
    if (!segments.empty()) {
      for (auto &[v, target] : targetsA)
        target = mul(add(target, guided_point(a, v, featureA)), .5);
      for (auto &[v, target] : targetsB)
        target = mul(add(target, guided_point(b, v, featureB)), .5);
    }
    movedA = move_border(a, targetsA);
    movedB = move_border(b, targetsB);
    Loop verticesB;
    for (const auto &loop : border_loops(b))
      verticesB.insert(verticesB.end(), loop.begin(), loop.end());
    a.boundary_collapse_allowed = [&](unsigned p, unsigned q) {
      auto x = pairs.count(p)
                   ? pairs.at(p)
                   : nearest_vertex(b, verticesB, a.vertices[p].position);
      auto y = pairs.count(q)
                   ? pairs.at(q)
                   : nearest_vertex(b, verticesB, a.vertices[q].position);
      return length2(sub(b.vertices[x].position, b.vertices[y].position)) <=
             options.tolerance * options.tolerance;
    };
    a.pass();
    a.boundary_collapse_allowed = {};
    Loop verticesA;
    for (const auto &loop : border_loops(a))
      verticesA.insert(verticesA.end(), loop.begin(), loop.end());
    b.boundary_collapse_allowed = [&](unsigned p, unsigned q) {
      auto label = [&](unsigned v) {
        auto found = reversePairs.find(v);
        return found != reversePairs.end() && a.vertices[found->second].live
                   ? found->second
                   : nearest_vertex(a, verticesA, b.vertices[v].position);
      };
      auto x = label(p), y = label(q);
      return length2(sub(a.vertices[x].position, a.vertices[y].position)) <=
             options.tolerance * options.tolerance;
    };
    b.pass();
    b.boundary_collapse_allowed = {};
    if (a.faceCount + b.faceCount > options.maximum_triangles)
      throw std::runtime_error("Boolean triangle budget exceeded");
  }
  auto stats = [&](const Refinement &mesh) {
    unsigned shortEdges = 0, locked = 0, links = 0, totalFixed = 0;
    double shortest = INFINITY;
    for (const auto &[key, incident] : mesh.edges)
      if (incident.size() == 1) {
        if (mesh.fixed.count(key.first))
          ++totalFixed;
        double length =
            std::sqrt(length2(sub(mesh.vertices[key.first].position,
                                  mesh.vertices[key.second].position)));
        shortest = std::min(shortest, length);
        if (length < .4 * options.maximum_edge_length) {
          ++shortEdges;
          if (mesh.fixed.count(key.first) || mesh.fixed.count(key.second))
            ++locked;
          auto x = mesh.neighbors(key.first), y = mesh.neighbors(key.second);
          std::vector<unsigned> common;
          std::set_intersection(x.begin(), x.end(), y.begin(), y.end(),
                                std::back_inserter(common));
          if (common.size() != 1)
            ++links;
        }
      }
    return " fixed=" + std::to_string(totalFixed) +
           " short=" + std::to_string(shortEdges) +
           " locked=" + std::to_string(locked) +
           " links=" + std::to_string(links) +
           " min=" + std::to_string(shortest);
  };
  diagnostic += " A" + stats(a) + " B" + stats(b) +
                " moved=" + std::to_string(movedA) + "/" +
                std::to_string(movedB);
  if (const char *debug = std::getenv("MESHLUX_BOOLEAN_DEBUG")) {
    std::ofstream file(std::string(debug) + "/zipper.csv");
    file << "side,vertex,x,y,z,curve,fixed,gap,curve_gap,projected_step,"
            "quality\n";
    auto dump = [&](const Refinement &mesh, const Refinement &other, int side) {
      Loop opposing;
      for (const auto &loop : border_loops(other))
        opposing.insert(opposing.end(), loop.begin(), loop.end());
      for (const auto &loop : border_loops(mesh))
        for (auto v : loop) {
          auto p = mesh.vertices[v].position;
          auto otherVertex = nearest_vertex(other, opposing, p);
          auto c = curve_point(p);
          auto projected = mesh.project(c, mesh.vertices[v].curve);
          double quality = 1;
          for (auto id : mesh.vertices[v].faces)
            quality = std::min(quality, mesh.quality(mesh.faces[id].vertices));
          file << side << ',' << v << ',' << p[0] << ',' << p[1] << ',' << p[2]
               << ',' << mesh.vertices[v].curve << ',' << mesh.fixed.count(v)
               << ','
               << std::sqrt(
                      length2(sub(p, other.vertices[otherVertex].position)))
               << ',' << std::sqrt(length2(sub(p, c))) << ','
               << std::sqrt(length2(sub(p, projected))) << ',' << quality
               << '\n';
        }
    };
    dump(a, b, 0);
    dump(b, a, 1);
  }
  throw std::runtime_error("Adaptive zipper did not converge; remaining gap " +
                           std::to_string(lastGap) + diagnostic);
}
} // namespace meshmixer::recovered
