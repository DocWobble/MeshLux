#include "remesh.hpp"
#include "inspection.hpp"
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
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
Point nearest_triangle(const Point &p, const std::array<Point, 3> &t) {
  const auto ab = sub(t[1], t[0]), ac = sub(t[2], t[0]), ap = sub(p, t[0]);
  double d1 = dot(ab, ap), d2 = dot(ac, ap);
  if (d1 <= 0 && d2 <= 0)
    return t[0];
  const auto bp = sub(p, t[1]);
  double d3 = dot(ab, bp), d4 = dot(ac, bp);
  if (d3 >= 0 && d4 <= d3)
    return t[1];
  double vc = d1 * d4 - d3 * d2;
  if (vc <= 0 && d1 >= 0 && d3 <= 0)
    return add(t[0], mul(ab, d1 / (d1 - d3)));
  const auto cp = sub(p, t[2]);
  double d5 = dot(ab, cp), d6 = dot(ac, cp);
  if (d6 >= 0 && d5 <= d6)
    return t[2];
  double vb = d5 * d2 - d1 * d6;
  if (vb <= 0 && d2 >= 0 && d6 <= 0)
    return add(t[0], mul(ac, d2 / (d2 - d6)));
  double va = d3 * d6 - d5 * d4;
  if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0)
    return add(t[1], mul(sub(t[2], t[1]), (d4 - d3) / ((d4 - d3) + (d5 - d6))));
  double denominator = 1 / (va + vb + vc);
  return add(t[0], add(mul(ab, vb * denominator), mul(ac, vc * denominator)));
}
// Static nearest-surface BVH. Only the chosen source region is projected onto.
class Projection {
  struct Node {
    Point low, high;
    unsigned begin, end, left = UINT_MAX, right = UINT_MAX;
  };
  std::vector<std::array<Point, 3>> triangles;
  std::vector<unsigned> order;
  std::vector<Node> nodes;
  unsigned build(unsigned begin, unsigned end) {
    Point low{INFINITY, INFINITY, INFINITY},
        high{-INFINITY, -INFINITY, -INFINITY};
    for (unsigned i = begin; i < end; ++i)
      for (const auto &p : triangles[order[i]])
        for (unsigned k = 0; k < 3; ++k) {
          low[k] = std::min(low[k], p[k]);
          high[k] = std::max(high[k], p[k]);
        }
    unsigned index = nodes.size();
    nodes.push_back({low, high, begin, end});
    if (end - begin > 8) {
      unsigned axis = 0;
      for (unsigned k = 1; k < 3; ++k)
        if (high[k] - low[k] > high[axis] - low[axis])
          axis = k;
      auto middle = begin + (end - begin) / 2;
      std::nth_element(order.begin() + begin, order.begin() + middle,
                       order.begin() + end, [&](unsigned a, unsigned b) {
                         return triangles[a][0][axis] + triangles[a][1][axis] +
                                    triangles[a][2][axis] <
                                triangles[b][0][axis] + triangles[b][1][axis] +
                                    triangles[b][2][axis];
                       });
      auto left = build(begin, middle), right = build(middle, end);
      nodes[index].left = left;
      nodes[index].right = right;
    }
    return index;
  }
  double distance(unsigned index, const Point &p) const {
    double result = 0;
    for (unsigned k = 0; k < 3; ++k) {
      auto delta = std::max(
          {nodes[index].low[k] - p[k], 0., p[k] - nodes[index].high[k]});
      result += delta * delta;
    }
    return result;
  }

public:
  Projection(const Mesh &source, const FaceSelection &region) {
    for (auto id : region) {
      std::array<Point, 3> triangle;
      for (unsigned corner = 0; corner < 3; ++corner) {
        const auto &p =
            source.vertex_pool()
                .record(source.triangle_pool().record(id).vertices[corner])
                .position;
        triangle[corner] = {p[0], p[1], p[2]};
      }
      triangles.push_back(triangle);
    }
    order.resize(triangles.size());
    std::iota(order.begin(), order.end(), 0u);
    build(0, order.size());
  }
  Point nearest(const Point &p) const {
    double best = INFINITY;
    Point result = p;
    std::priority_queue<std::pair<double, unsigned>,
                        std::vector<std::pair<double, unsigned>>,
                        std::greater<std::pair<double, unsigned>>>
        queue;
    queue.push({distance(0, p), 0});
    while (!queue.empty()) {
      auto [lower, index] = queue.top();
      queue.pop();
      if (lower > best)
        continue;
      const auto &node = nodes[index];
      if (node.left != UINT_MAX) {
        for (auto child : {node.left, node.right}) {
          auto bound = distance(child, p);
          if (bound <= best)
            queue.push({bound, child});
        }
        continue;
      }
      for (unsigned i = node.begin; i < node.end; ++i) {
        auto q = nearest_triangle(p, triangles[order[i]]);
        auto squared = length2(sub(p, q));
        if (squared < best) {
          best = squared;
          result = q;
        }
      }
    }
    return result;
  }
};
struct Vertex {
  Point position, normal;
  std::array<float, 4> color;
  unsigned flags;
  bool live = true, changed = false;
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
  std::set<unsigned> fixed;
  std::set<Edge> constrained;
  std::size_t faceCount = 0;
  const RemeshOptions &options;
  Projection projection;
  RemeshResult result;
  Refinement(const Mesh &source, const FaceSelection &region,
             const RemeshOptions &settings)
      : options(settings), projection(source, region) {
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
  void constraints() {
    fixed.clear();
    constrained.clear();
    double cosine =
        std::cos(options.feature_angle_degrees * 3.14159265358979323846 / 180);
    for (const auto &[key, incident] : edges) {
      bool lock = incident.size() != 2;
      for (auto id : incident)
        if (!faces[id].active)
          lock = true;
      if (!lock) {
        auto first = normal(faces[*incident.begin()].vertices),
             second = normal(faces[*incident.rbegin()].vertices);
        lock = dot(first, second) <
               cosine * std::sqrt(length2(first) * length2(second));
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
    v.position = projection.nearest(
        mul(add(vertices[a].position, vertices[b].position), .5));
    v.normal = mul(add(vertices[a].normal, vertices[b].normal), .5);
    v.flags |= vertices[b].flags;
    for (unsigned k = 0; k < 4; ++k)
      v.color[k] = (vertices[a].color[k] + vertices[b].color[k]) * .5f;
    v.faces.clear();
    v.changed = true;
    return v;
  }
  void split(Edge key) {
    auto incident = edges.at(key);
    if (faceCount + incident.size() > options.maximum_triangles)
      throw std::runtime_error("Remeshing triangle budget exceeded");
    auto vertex = midpoint(key.first, key.second);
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
    if (fixed.count(key.first) || fixed.count(key.second) ||
        edges.at(key).size() != 2)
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
    auto merged = midpoint(key.first, key.second);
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
    ++result.collapses;
  }
  double quality(const std::array<unsigned, 3> &f) const {
    double sum = 0;
    for (unsigned i = 0; i < 3; ++i)
      sum += length2(
          sub(vertices[f[i]].position, vertices[f[(i + 1) % 3]].position));
    return std::sqrt(length2(normal(f))) / sum;
  }
  void flip(Edge key) {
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
    if (length2(sub(vertices[c].position, vertices[d].position)) >=
        length2(sub(vertices[a].position, vertices[b].position)) * (1 - 1e-12))
      return;
    std::array<unsigned, 3> x{c, d, b}, y{d, c, a};
    if (!orientation(normal(f.vertices), normal(x)) ||
        !orientation(normal(g.vertices), normal(y)) ||
        std::min(quality(x), quality(y)) <
            .8 * std::min(quality(f.vertices), quality(g.vertices)))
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
          projection.nearest(add(old[v], mul(sub(center, old[v]), weight)));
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
                : projection.nearest(mul(add(old[v], proposed[v]), .5));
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
  void run() {
    double maximum2 = options.maximum_edge_length * options.maximum_edge_length;
    for (unsigned iteration = 0; iteration < options.iterations; ++iteration) {
      check_cancel();
      constraints();
      for (auto key : snapshot()) {
        check_cancel();
        if (eligible(key) &&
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
};
} // namespace
RemeshResult remesh_region(const Mesh &source, const FaceSelection &region,
                           const RemeshOptions &options) {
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
  Refinement refinement(source, region, options);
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
} // namespace meshmixer::recovered
