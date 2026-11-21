#include "solid_remesh.hpp"
#include "edge_adjacency.hpp"
#include "editing.hpp"
#include "inspection.hpp"
#include "solid_queries.hpp"
#include "solid_sharp.hpp"
#include "triangle_adjacency.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <set>
#include <stdexcept>
namespace meshmixer::recovered {
namespace {
double distance(const SolidPoint &a, const SolidPoint &b) {
  double x = double(a[0]) - double(b[0]), y = double(a[1]) - double(b[1]),
         z = double(a[2]) - double(b[2]);
  return std::sqrt((y * y + x * x) + z * z);
}
float squared(const SolidPoint &a, const SolidPoint &b) {
  float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
  return (x * x + y * y) + z * z;
}
} // namespace
bool SolidRemeshConstraints::contains(unsigned a, unsigned b) const {
  if (b < a)
    std::swap(a, b);
  return edges.count({a, b}) != 0;
}
bool SolidRemeshConstraints::has_vertex(unsigned id) const {
  return degrees.count(id) != 0;
}
bool SolidRemeshConstraints::junction(unsigned id) const {
  auto found = degrees.find(id);
  return found != degrees.end() && found->second > 2;
}
void SolidRemeshConstraints::split(unsigned a, unsigned b, unsigned inserted) {
  if (a == b || inserted == a || inserted == b)
    throw std::invalid_argument("Invalid feature split IDs");
  if (!contains(a, b))
    return;
  if (b < a)
    std::swap(a, b);
  edges.erase({a, b});
  edges.insert({std::min(a, inserted), std::max(a, inserted)});
  edges.insert({std::min(b, inserted), std::max(b, inserted)});
  degrees.clear();
  for (auto edge : edges) {
    ++degrees[edge[0]];
    ++degrees[edge[1]];
  }
}
void SolidRemeshConstraints::collapse(unsigned removed, unsigned retained) {
  if (removed == retained || junction(removed))
    throw std::invalid_argument("Cannot remove a feature junction");
  std::set<std::array<unsigned, 2>> next;
  for (auto edge : edges) {
    for (unsigned &v : edge)
      if (v == removed)
        v = retained;
    if (edge[0] == edge[1])
      continue;
    if (edge[1] < edge[0])
      std::swap(edge[0], edge[1]);
    next.insert(edge);
  }
  edges = std::move(next);
  degrees.clear();
  for (auto edge : edges) {
    ++degrees[edge[0]];
    ++degrees[edge[1]];
  }
}
void SolidRemeshConstraints::remap(const std::map<unsigned, unsigned> &ids) {
  std::set<std::array<unsigned, 2>> next;
  for (auto edge : edges) {
    auto a = ids.find(edge[0]), b = ids.find(edge[1]);
    if (a == ids.end() || b == ids.end() || a->second == b->second)
      throw std::invalid_argument("Invalid feature vertex remap");
    next.insert(
        {std::min(a->second, b->second), std::max(a->second, b->second)});
  }
  edges = std::move(next);
  std::set<unsigned> fixed;
  for (unsigned id : fixed_vertices)
    fixed.insert(ids.at(id));
  fixed_vertices = std::move(fixed);
  degrees.clear();
  for (auto edge : edges) {
    ++degrees[edge[0]];
    ++degrees[edge[1]];
  }
}
SolidRemeshConstraints solid_remesh_constraints(const Mesh &mesh,
                                                float threshold) {
  if (!std::isfinite(threshold))
    throw std::invalid_argument("Nonfinite feature cosine threshold");
  SolidRemeshConstraints result;
  auto normal = [&](unsigned id) {
    std::array<SolidPoint, 3> positions;
    auto f = mesh.triangle_pool().record(id).vertices;
    for (unsigned i = 0; i < 3; ++i)
      positions[i] = mesh.vertex_pool().record(f[i]).position;
    return solid_sharp_triangle_normal(positions);
  };
  for (unsigned id = 0; id < mesh.edge_pool().extent(); ++id) {
    const auto &e = mesh.edge_pool().record(id);
    if (e.reference_count <= 0 || e.reference_count == 0x7fffffff ||
        e.triangles[0] == ~0u || e.triangles[1] == ~0u)
      continue;
    auto a = normal(e.triangles[0]), b = normal(e.triangles[1]);
    float dot = (a[0] * b[0] + a[1] * b[1]) + a[2] * b[2];
    if (threshold > dot && result.edges.insert(e.vertices).second) {
      ++result.degrees[e.vertices[0]];
      ++result.degrees[e.vertices[1]];
    }
  }
  // Original constructor cleanup removes isolated feature edges, using the
  // initial degrees. This is a single collection/removal pass, not leaf
  // pruning.
  for (auto it = result.edges.begin(); it != result.edges.end();) {
    if (result.degrees.at((*it)[0]) < 2 && result.degrees.at((*it)[1]) < 2)
      it = result.edges.erase(it);
    else
      ++it;
  }
  result.degrees.clear();
  for (auto edge : result.edges) {
    ++result.degrees[edge[0]];
    ++result.degrees[edge[1]];
  }
  return result;
}
float solid_remesh_quality(const SolidPoint &p0, const SolidPoint &p1,
                           const SolidPoint &p2) {
  double a = distance(p0, p1), b = distance(p1, p2), c = distance(p2, p0);
  double s = ((b + a) + c) * .5;
  return float(((b * a) * c) / ((((s - a) * 8.) * (s - b)) * (s - c)));
}
std::optional<std::array<unsigned, 2>>
solid_remesh_collapse_candidate(const Mesh &mesh, unsigned face,
                                float minimum_length) {
  if (!std::isfinite(minimum_length) || minimum_length < 0)
    throw std::invalid_argument("Invalid collapse minimum length");
  if (!triangle_slot_is_live(mesh.view(), face))
    return {};
  const auto &f = mesh.triangle_pool().record(face).vertices;
  std::array<SolidPoint, 3> direction;
  float length[3];
  for (unsigned i = 0; i < 3; ++i) {
    const auto &a = mesh.vertex_pool().record(f[i]).position;
    const auto &b = mesh.vertex_pool().record(f[(i + 1) % 3]).position;
    for (unsigned axis = 0; axis < 3; ++axis)
      direction[i][axis] = a[axis] - b[axis];
    const auto &d = direction[i];
    length[i] =
        float(std::sqrt(double((d[0] * d[0] + d[1] * d[1]) + d[2] * d[2])));
  }
  unsigned shortest = (length[1] <= length[0] || length[2] <= length[0])
                          ? unsigned(length[2] <= length[1]) + 1
                          : 0;
  bool eligible = minimum_length > length[shortest];
  if (!eligible) {
    for (unsigned i = 0; i < 3; ++i) {
      if (length[i] == 0)
        direction[i].fill(std::numeric_limits<float>::max());
      else {
        float inverse = 1.f / length[i];
        for (float &v : direction[i])
          v *= inverse;
      }
    }
    float cosines[3];
    for (unsigned i = 0; i < 3; ++i) {
      const auto &a = direction[i], &b = direction[(i + 2) % 3];
      cosines[i] = ((-a[0]) * b[0] + (-a[1]) * b[1]) + (-a[2]) * b[2];
    }
    unsigned smallest = 0;
    if (!(cosines[1] > cosines[0] && cosines[2] > cosines[0]))
      smallest = unsigned(cosines[2] <= cosines[1]) + 1;
    static const float radians = float(4. * std::atan(1.)) / 180.f;
    static const float threshold = std::cos(radians * 15.f);
    eligible = cosines[smallest] > threshold;
  }
  if (!eligible)
    return {};
  return std::array<unsigned, 2>{f[shortest], f[(shortest + 1) % 3]};
}
std::optional<SolidRemeshFlip>
solid_remesh_flip_candidate(const Mesh &mesh, unsigned face, float limit,
                            const SolidRemeshConstraints *constraints) {
  if (!std::isfinite(limit))
    throw std::invalid_argument("Nonfinite remesh midpoint limit");
  if (!triangle_slot_is_live(mesh.view(), face))
    return {};
  const auto &f = mesh.triangle_pool().record(face).vertices;
  std::array<SolidPoint, 3> p;
  for (unsigned v = 0; v < 3; ++v)
    p[v] = mesh.vertex_pool().record(f[v]).position;
  float lengths[3] = {squared(p[0], p[1]), squared(p[1], p[2]),
                      squared(p[2], p[0])};
  unsigned i = (lengths[0] <= lengths[1] || lengths[0] <= lengths[2])
                   ? unsigned(lengths[1] <= lengths[2]) + 1
                   : 0;
  unsigned a = f[i], b = f[(i + 1) % 3], c = f[(i + 2) % 3];
  unsigned edge = ~0u;
  const auto *adj = mesh.vertex_pool().record(a).adjacency;
  auto find = [&](unsigned id) {
    const auto &e = mesh.edge_pool().record(id);
    if ((e.vertices[0] == a && e.vertices[1] == b) ||
        (e.vertices[0] == b && e.vertices[1] == a))
      edge = id;
  };
  for (unsigned k = 0; k < std::min(adj->edge_count, 7u); ++k)
    find(adj->edges[k]);
  for (auto *node = adj->edge_overflow; node; node = node->next)
    find(node->id);
  if (edge == ~0u || mesh.nonmanifold_edges().count(edge))
    return {};
  const auto &e = mesh.edge_pool().record(edge);
  if (e.triangles[0] == ~0u || e.triangles[1] == ~0u)
    return {};
  unsigned other = e.triangles[0] == face ? e.triangles[1] : e.triangles[0];
  unsigned d = ~0u;
  for (unsigned v : mesh.triangle_pool().record(other).vertices)
    if (v != a && v != b)
      d = v;
  if (d == ~0u)
    return {};
  const auto &pa = mesh.vertex_pool().record(a).position;
  const auto &pb = mesh.vertex_pool().record(b).position;
  const auto &pc = mesh.vertex_pool().record(c).position;
  const auto &pd = mesh.vertex_pool().record(d).position;
  float q0 = solid_remesh_quality(pa, pb, pc),
        q1 = solid_remesh_quality(pa, pb, pd),
        q2 = solid_remesh_quality(pa, pc, pd),
        q3 = solid_remesh_quality(pb, pc, pd);
  if (!std::isfinite(q2) || !std::isfinite(q3) ||
      (std::isfinite(q0) && std::isfinite(q1) &&
       (q1 + q0) * .5f < (q3 + q2) * .5f))
    return {};
  if (q0 <= 10 && q1 <= 10 && limit < 1) {
    SolidPoint before, after;
    for (unsigned axis = 0; axis < 3; ++axis) {
      before[axis] = (p[(i + 1) % 3][axis] + p[i][axis]) * .5f;
      after[axis] = (pd[axis] + pc[axis]) * .5f;
    }
    if ((limit * limit) * lengths[i] < squared(before, after))
      return {};
  }
  // Reject a constrained old edge or a new diagonal joining feature vertices.
  if (constraints &&
      (constraints->contains(a, b) ||
       (constraints->has_vertex(c) && constraints->has_vertex(d))))
    return {};
  return SolidRemeshFlip{edge, {a, b}, {c, d}};
}
void solid_remesh_flip_in_place(Mesh &source, unsigned edge) {
  if (edge >= source.edge_pool().extent() ||
      source.nonmanifold_edges().count(edge))
    throw std::invalid_argument("Invalid flip edge");
  const auto &e = source.edge_pool().record(edge);
  if (e.reference_count <= 0 || e.reference_count == 0x7fffffff ||
      e.triangles[0] == ~0u || e.triangles[1] == ~0u ||
      e.triangles[0] == e.triangles[1])
    throw std::invalid_argument("Flip requires two incident faces");
  std::array<std::array<unsigned, 3>, 2> faces;
  std::array<unsigned, 2> opposite;
  for (unsigned side = 0; side < 2; ++side) {
    faces[side] = source.triangle_pool().record(e.triangles[side]).vertices;
    unsigned rotations = 0;
    while (faces[side][1] == e.vertices[0] || faces[side][1] == e.vertices[1]) {
      if (++rotations > 2)
        throw std::invalid_argument("Invalid flip face");
      auto f = faces[side];
      faces[side] = {f[1], f[2], f[0]};
    }
    opposite[side] = faces[side][1];
  }
  if (opposite[0] == opposite[1])
    throw std::invalid_argument("Flip has identical opposite vertices");
  const auto *adj = source.vertex_pool().record(opposite[0]).adjacency;
  auto existing = [&](unsigned id) {
    const auto &v = source.edge_pool().record(id).vertices;
    return v[0] == opposite[1] || v[1] == opposite[1];
  };
  for (unsigned i = 0; i < std::min(adj->edge_count, 7u); ++i)
    if (existing(adj->edges[i]))
      throw std::invalid_argument("Flip diagonal already exists");
  for (auto *n = adj->edge_overflow; n; n = n->next)
    if (existing(n->id))
      throw std::invalid_argument("Flip diagonal already exists");
  faces[0][2] = opposite[1];
  faces[1][2] = opposite[0];
  const auto incident = e.triangles;
  source.replace_triangles({{incident[0], faces[0]}, {incident[1], faces[1]}});
}

SolidRemeshFlipResult solid_remesh_apply_flip(const Mesh &source,
                                              unsigned edge) {
  if (edge >= source.edge_pool().extent() ||
      source.nonmanifold_edges().count(edge))
    throw std::invalid_argument("Invalid flip edge");
  const auto &e = source.edge_pool().record(edge);
  if (e.reference_count <= 0 || e.reference_count == 0x7fffffff ||
      e.triangles[0] == ~0u || e.triangles[1] == ~0u ||
      e.triangles[0] == e.triangles[1])
    throw std::invalid_argument("Flip requires two incident faces");
  std::array<std::array<unsigned, 3>, 2> faces;
  std::array<unsigned, 2> opposite;
  for (unsigned side = 0; side < 2; ++side) {
    faces[side] = source.triangle_pool().record(e.triangles[side]).vertices;
    unsigned rotations = 0;
    while (faces[side][1] == e.vertices[0] || faces[side][1] == e.vertices[1]) {
      if (++rotations > 2)
        throw std::invalid_argument("Invalid flip face");
      auto f = faces[side];
      faces[side] = {f[1], f[2], f[0]};
    }
    opposite[side] = faces[side][1];
  }
  if (opposite[0] == opposite[1])
    throw std::invalid_argument("Flip has identical opposite vertices");
  const auto *adj = source.vertex_pool().record(opposite[0]).adjacency;
  auto existing = [&](unsigned id) {
    const auto &v = source.edge_pool().record(id).vertices;
    return v[0] == opposite[1] || v[1] == opposite[1];
  };
  for (unsigned i = 0; i < std::min(adj->edge_count, 7u); ++i)
    if (existing(adj->edges[i]))
      throw std::invalid_argument("Flip diagonal already exists");
  for (auto *n = adj->edge_overflow; n; n = n->next)
    if (existing(n->id))
      throw std::invalid_argument("Flip diagonal already exists");
  faces[0][2] = opposite[1];
  faces[1][2] = opposite[0];
  SolidRemeshFlipResult result;
  result.mesh = std::make_unique<Mesh>();
  auto view = source.view();
  for (unsigned id = 0; id < source.vertex_pool().extent(); ++id) {
    if (!vertex_slot_is_live(view, id))
      continue;
    const auto &v = source.vertex_pool().record(id);
    auto out = result.mesh->append_vertex(v.position.data(), v.normal.data());
    auto &copy = result.mesh->vertex_pool().record(out);
    copy.unknown32 = v.unknown32;
    copy.auxiliary = v.auxiliary;
    copy.flags = v.flags;
    result.vertex_ids.emplace(id, out);
  }
  for (unsigned id = 0; id < source.triangle_pool().extent(); ++id) {
    if (!triangle_slot_is_live(view, id))
      continue;
    auto f = id == e.triangles[0] ? faces[0]
             : id == e.triangles[1]
                 ? faces[1]
                 : source.triangle_pool().record(id).vertices;
    auto out = result.mesh->append_triangle(result.vertex_ids.at(f[0]),
                                            result.vertex_ids.at(f[1]),
                                            result.vertex_ids.at(f[2]));
    result.mesh->triangle_pool().record(out).unknown_tail =
        source.triangle_pool().record(id).unknown_tail;
    result.face_ids.emplace(id, out);
  }
  auto orders = triangle_adjacency_orders(source);
  EdgeAdjacencyOrder edge_order(source);
  for (unsigned face : e.triangles) {
    auto f = source.triangle_pool().record(face).vertices;
    erase_incident_face(orders, f, face);
    edge_order.erase(face, f);
  }
  for (unsigned side = 0; side < 2; ++side) {
    append_incident_face(orders, faces[side], e.triangles[side]);
    edge_order.append(e.triangles[side], faces[side]);
  }
  remap_triangle_adjacency(*result.mesh, orders, result.vertex_ids,
                           result.face_ids);
  edge_order.restore(*result.mesh, result.vertex_ids, result.face_ids);
  return result;
}

namespace {
float normalize_split(SolidPoint &n) {
  float length =
      float(std::sqrt(double((n[0] * n[0] + n[1] * n[1]) + n[2] * n[2])));
  if (length <= 1e-6f) {
    n = {};
    return 0;
  }
  float inverse = 1.f / length;
  for (float &v : n)
    v *= inverse;
  return length;
}
} // namespace
SolidRemeshSample solid_remesh_linear_sample(const SolidPoint &a,
                                             const SolidPoint &b,
                                             const SolidPoint &na,
                                             const SolidPoint &nb, float t) {
  if (!std::isfinite(t))
    throw std::invalid_argument("Nonfinite split interpolation");
  SolidRemeshSample sample;
  float left = 1.f - t;
  for (unsigned i = 0; i < 3; ++i) {
    sample.position[i] = left * a[i] + t * b[i];
    sample.normal[i] = left * na[i] + t * nb[i];
  }
  sample.normal_length = normalize_split(sample.normal);
  return sample;
}
SolidRemeshSample solid_remesh_curved_sample(const SolidPoint &a,
                                             const SolidPoint &b,
                                             const SolidPoint &na,
                                             const SolidPoint &nb, float t) {
  if (!std::isfinite(t))
    throw std::invalid_argument("Nonfinite curved interpolation");
  float u = 1.f - t;
  SolidPoint delta, sum;
  for (unsigned k = 0; k < 3; ++k) {
    delta[k] = b[k] - a[k];
    sum[k] = nb[k] + na[k];
  }
  float wa = (na[1] * delta[1] + na[0] * delta[0]) + na[2] * delta[2];
  float wb =
      (nb[0] * (a[0] - b[0]) + nb[1] * (a[1] - b[1])) + nb[2] * (a[2] - b[2]);
  float projection =
      (((sum[1] * delta[1] + sum[0] * delta[0]) + sum[2] * delta[2]) /
       ((delta[1] * delta[1] + delta[0] * delta[0]) + delta[2] * delta[2])) *
      2.f;
  SolidPoint middle;
  for (unsigned k = 0; k < 3; ++k)
    middle[k] = sum[k] - delta[k] * projection;
  normalize_split(middle);
  SolidRemeshSample result;
  for (unsigned k = 0; k < 3; ++k) {
    float left = ((b[k] + a[k] * 2.f) - na[k] * wa) * (1.f / 3.f) * 3.f;
    float right = ((a[k] + b[k] * 2.f) - nb[k] * wb) * (1.f / 3.f) * 3.f;
    result.position[k] =
        ((a[k] * t * t * t + b[k] * u * u * u) + left * t * t * u) +
        right * t * u * u;
    result.normal[k] = (na[k] * t * t + nb[k] * u * u) + middle[k] * t * u;
  }
  result.normal_length = normalize_split(result.normal);
  return result;
}
SolidPoint solid_remesh_vertex_normal(const Mesh &mesh, unsigned vertex) {
  std::array<double, 3> sum{};
  for (unsigned face :
       triangle_adjacency_ids(mesh.vertex_pool().record(vertex))) {
    auto f = mesh.triangle_pool().record(face).vertices;
    const auto &p = mesh.vertex_pool().record(f[0]).position;
    const auto &q = mesh.vertex_pool().record(f[1]).position;
    const auto &r = mesh.vertex_pool().record(f[2]).position;
    std::array<double, 3> a, b;
    for (unsigned k = 0; k < 3; ++k) {
      a[k] = double(q[k]) - double(p[k]);
      b[k] = double(r[k]) - double(p[k]);
    }
    double dot = (b[1] * a[1] + b[0] * a[0]) + b[2] * a[2];
    double aa = (a[1] * a[1] + a[0] * a[0]) + a[2] * a[2];
    double bb = (b[2] * b[2] + b[1] * b[1]) + b[0] * b[0];
    double area = std::sqrt(bb * aa - dot * dot) * .5;
    double ia = 1. / std::sqrt(aa);
    double ib = 1. / std::sqrt((b[1] * b[1] + b[0] * b[0]) + b[2] * b[2]);
    std::array<double, 3> n{
        ((b[2] * ib) * a[1]) * ia - ((b[1] * ib) * a[2]) * ia,
        ((b[0] * ib) * a[2]) * ia - ((b[2] * ib) * a[0]) * ia,
        ((b[1] * ib) * a[0]) * ia - ((b[0] * ib) * a[1]) * ia};
    double length = std::sqrt((n[1] * n[1] + n[0] * n[0]) + n[2] * n[2]);
    if (!std::isfinite(length) ||
        length < double(std::numeric_limits<float>::epsilon()))
      n = {};
    else {
      double inverse = 1. / length;
      for (auto &v : n)
        v *= inverse;
    }
    for (unsigned k = 0; k < 3; ++k)
      sum[k] += n[k] * area;
  }
  double length =
      std::sqrt((sum[0] * sum[0] + sum[1] * sum[1]) + sum[2] * sum[2]);
  if (length <= 1e-12)
    return {};
  double inverse = 1. / length;
  return {float(sum[0] * inverse), float(sum[1] * inverse),
          float(sum[2] * inverse)};
}
bool solid_remesh_can_collapse(const Mesh &mesh, unsigned edge,
                               bool allow_boundary_endpoint) {
  if (edge >= mesh.edge_pool().extent() || !mesh.nonmanifold_edges().empty())
    return false;
  const auto &e = mesh.edge_pool().record(edge);
  if (e.reference_count <= 0 || e.reference_count == 0x7fffffff ||
      e.triangles[0] == ~0u || e.triangles[1] == ~0u)
    return false;
  std::set<unsigned> opposite, neighbors[2];
  for (unsigned face : e.triangles)
    for (unsigned v : mesh.triangle_pool().record(face).vertices)
      if (v != e.vertices[0] && v != e.vertices[1])
        if (!opposite.insert(v).second)
          return false;
  unsigned boundary_endpoints = 0;
  for (unsigned side = 0; side < 2; ++side) {
    const auto *adj = mesh.vertex_pool().record(e.vertices[side]).adjacency;
    bool boundary = false;
    auto collect = [&](unsigned id) {
      const auto &incident = mesh.edge_pool().record(id);
      boundary |= incident.triangles[1] == ~0u;
      for (unsigned v : incident.vertices)
        if (v != e.vertices[0] && v != e.vertices[1])
          neighbors[side].insert(v);
    };
    for (unsigned i = 0; i < std::min(adj->edge_count, 7u); ++i)
      collect(adj->edges[i]);
    for (auto *node = adj->edge_overflow; node; node = node->next)
      collect(node->id);
    if (boundary)
      ++boundary_endpoints;
  }
  if (boundary_endpoints > (allow_boundary_endpoint ? 1u : 0u))
    return false;
  for (unsigned v : neighbors[0])
    if (neighbors[1].count(v) && !opposite.count(v))
      return false;
  return true;
}
bool solid_cull_reject_move(const Mesh &mesh, unsigned vertex, unsigned other,
                            const SolidPoint &placement) {
  const auto ids = triangle_adjacency_ids(mesh.vertex_pool().record(vertex));
  for (unsigned id : ids) {
    const auto f = mesh.triangle_pool().record(id).vertices;
    std::array<SolidPoint, 3> old, next;
    unsigned changed = 0;
    for (unsigned v = 0; v < 3; ++v) {
      old[v] = mesh.vertex_pool().record(f[v]).position;
      next[v] = old[v];
      if (f[v] == vertex || f[v] == other) {
        next[v] = placement;
        ++changed;
      }
    }
    if (changed != 1)
      continue;
    auto before = solid_triangle_normal(old);
    auto length = [](const SolidPoint &n) {
      return (n[0] * n[0] + n[1] * n[1]) + n[2] * n[2];
    };
    if (length(before) < .9f)
      continue;
    // 0x140581f30 uses exact reciprocal edge lengths and left-associated
    // products before its final normalized float result.
    std::array<double, 3> a, b;
    for (unsigned axis = 0; axis < 3; ++axis) {
      a[axis] = double(next[1][axis]) - double(next[0][axis]);
      b[axis] = double(next[2][axis]) - double(next[0][axis]);
    }
    double ia = 1. / std::sqrt((a[1] * a[1] + a[0] * a[0]) + a[2] * a[2]);
    double ib = 1. / std::sqrt((b[1] * b[1] + b[0] * b[0]) + b[2] * b[2]);
    std::array<double, 3> cross{
        ((b[2] * ib) * a[1]) * ia - ((b[1] * ib) * a[2]) * ia,
        ((b[0] * ib) * a[2]) * ia - ((b[2] * ib) * a[0]) * ia,
        ((b[1] * ib) * a[0]) * ia - ((b[0] * ib) * a[1]) * ia};
    double n = std::sqrt((cross[1] * cross[1] + cross[0] * cross[0]) +
                         cross[2] * cross[2]);
    SolidPoint after{};
    if (std::isfinite(n) &&
        n >= double(std::numeric_limits<float>::epsilon())) {
      double inv = 1. / n;
      for (unsigned axis = 0; axis < 3; ++axis)
        after[axis] = float(inv * cross[axis]);
    }
    float dot =
        (after[0] * before[0] + after[1] * before[1]) + after[2] * before[2];
    if (length(after) < .9f || dot < .01f)
      return true;
  }
  return false;
}
SolidRemeshCollapseResult
solid_remesh_apply_collapse(const Mesh &source, unsigned edge,
                            unsigned retained_override) {
  if (!solid_remesh_can_collapse(source, edge))
    throw std::invalid_argument(
        "Collapse requires an eligible manifold interior edge");
  const auto &e = source.edge_pool().record(edge);
  const auto &first = source.triangle_pool()
                          .record(std::min(e.triangles[0], e.triangles[1]))
                          .vertices;
  unsigned retained = ~0u;
  for (unsigned v : first)
    if (v == e.vertices[0] || v == e.vertices[1]) {
      retained = v;
      break;
    }
  if (retained_override != ~0u) {
    if (retained_override != e.vertices[0] &&
        retained_override != e.vertices[1])
      throw std::invalid_argument("Retained vertex is not on collapse edge");
    retained = retained_override;
  }
  unsigned removed = e.vertices[0] == retained ? e.vertices[1] : e.vertices[0];
  SolidRemeshCollapseResult result;
  result.mesh = std::make_unique<Mesh>();
  result.retained_vertex = retained;
  result.removed_vertex = removed;
  auto view = source.view();
  for (unsigned id = 0; id < source.vertex_pool().extent(); ++id) {
    if (id == removed || !vertex_slot_is_live(view, id))
      continue;
    auto v = source.vertex_pool().record(id);
    if (id == retained) {
      const auto &other = source.vertex_pool().record(removed);
      for (unsigned axis = 0; axis < 3; ++axis) {
        v.position[axis] = (v.position[axis] + other.position[axis]) * .5f;
        v.normal[axis] = (v.normal[axis] + other.normal[axis]) * .5f;
      }
      normalize_split(v.normal);
      float a[2], b[2];
      std::memcpy(a, v.unknown32.data(), 8);
      std::memcpy(b, other.unknown32.data(), 8);
      for (unsigned i = 0; i < 2; ++i)
        a[i] = (a[i] + b[i]) * .5f;
      std::memcpy(v.unknown32.data(), a, 8);
      for (unsigned i = 0; i < 4; ++i)
        v.auxiliary[i] = (v.auxiliary[i] + other.auxiliary[i]) * .5f;
    }
    unsigned out =
        result.mesh->append_vertex(v.position.data(), v.normal.data());
    auto &copy = result.mesh->vertex_pool().record(out);
    copy.unknown32 = v.unknown32;
    copy.auxiliary = v.auxiliary;
    copy.flags = v.flags;
    result.vertex_ids.emplace(id, out);
  }
  for (unsigned id = 0; id < source.triangle_pool().extent(); ++id) {
    if (id == e.triangles[0] || id == e.triangles[1] ||
        !triangle_slot_is_live(view, id))
      continue;
    const auto &face = source.triangle_pool().record(id);
    auto f = face.vertices;
    for (unsigned &v : f)
      v = result.vertex_ids.at(v == removed ? retained : v);
    unsigned out = result.mesh->append_triangle(f[0], f[1], f[2]);
    result.mesh->triangle_pool().record(out).unknown_tail = face.unknown_tail;
    result.face_ids.emplace(id, out);
  }
  EdgeAdjacencyOrder edge_order(source);
  auto orders = triangle_adjacency_orders(source);
  const auto removed_order = orders[removed];
  for (unsigned face : removed_order) {
    if (face == e.triangles[0] || face == e.triangles[1])
      continue;
    auto old = source.triangle_pool().record(face).vertices, next = old;
    for (unsigned &v : next)
      if (v == removed)
        v = retained;
    edge_order.replace(face, old, next);
    erase_incident_face(orders, old, face);
    append_incident_face(orders, next, face);
  }
  auto incident = e.triangles;
  std::sort(incident.begin(), incident.end());
  for (unsigned face : incident) {
    auto f = source.triangle_pool().record(face).vertices;
    erase_incident_face(orders, f, face);
    edge_order.erase(face, f);
  }
  remap_triangle_adjacency(*result.mesh, orders, result.vertex_ids,
                           result.face_ids);
  edge_order.restore(*result.mesh, result.vertex_ids, result.face_ids);
  return result;
}
std::array<unsigned, 2> solid_remesh_collapse_in_place(
    Mesh &mesh, unsigned edge, unsigned retained_override,
    bool allow_boundary_endpoint, const std::vector<unsigned> *face_order) {
  if (!solid_remesh_can_collapse(mesh, edge, allow_boundary_endpoint))
    throw std::invalid_argument(
        "Collapse requires an eligible manifold interior edge");
  const auto e = mesh.edge_pool().record(edge);
  unsigned retained = ~0u;
  for (unsigned v : mesh.triangle_pool()
                        .record(std::min(e.triangles[0], e.triangles[1]))
                        .vertices)
    if (v == e.vertices[0] || v == e.vertices[1]) {
      retained = v;
      break;
    }
  if (retained_override != ~0u) {
    if (retained_override != e.vertices[0] &&
        retained_override != e.vertices[1])
      throw std::invalid_argument("Retained vertex is not on collapse edge");
    retained = retained_override;
  }
  unsigned removed = e.vertices[0] == retained ? e.vertices[1] : e.vertices[0];
  auto &v = mesh.vertex_pool().record(retained);
  const auto other = mesh.vertex_pool().record(removed);
  for (unsigned axis = 0; axis < 3; ++axis) {
    v.position[axis] = (v.position[axis] + other.position[axis]) * .5f;
    v.normal[axis] = (v.normal[axis] + other.normal[axis]) * .5f;
  }
  normalize_split(v.normal);
  float a[2], b[2];
  std::memcpy(a, v.unknown32.data(), 8);
  std::memcpy(b, other.unknown32.data(), 8);
  for (unsigned i = 0; i < 2; ++i)
    a[i] = (a[i] + b[i]) * .5f;
  std::memcpy(v.unknown32.data(), a, 8);
  for (unsigned i = 0; i < 4; ++i)
    v.auxiliary[i] = (v.auxiliary[i] + other.auxiliary[i]) * .5f;
  std::vector<unsigned> incident;
  auto *adj = other.adjacency;
  for (unsigned i = 0; i < std::min(adj->triangle_count, 7u); ++i)
    incident.push_back(adj->triangles[i]);
  for (auto *node = adj->triangle_overflow; node; node = node->next)
    incident.push_back(node->id);
  for (unsigned face : incident) {
    if (face == e.triangles[0] || face == e.triangles[1])
      continue;
    auto f = mesh.triangle_pool().record(face).vertices;
    for (unsigned &id : f)
      if (id == removed)
        id = retained;
    mesh.replace_triangles({{face, f}});
  }
  auto deleted = e.triangles;
  std::sort(deleted.begin(), deleted.end(), [&](unsigned a, unsigned b) {
    return face_order ? face_order->at(a) < face_order->at(b) : a < b;
  });
  for (unsigned face : deleted)
    mesh.remove_triangle(face);
  mesh.remove_isolated_vertex(removed);
  return {retained, removed};
}
std::unique_ptr<Mesh>
solid_cull_short_edges(const Mesh &source, float threshold,
                       const std::function<bool()> &cancelled) {
  if (!std::isfinite(threshold) || threshold < 0)
    throw std::invalid_argument("Invalid edge cull threshold");
  auto diagnosis = inspect_mesh(source);
  if (diagnosis.boundary_count || diagnosis.nonmanifold_edges ||
      diagnosis.nonmanifold_vertices)
    throw std::invalid_argument("Edge culling requires a closed manifold mesh");
  for (unsigned id = 0; id < source.vertex_pool().extent(); ++id)
    if (vertex_slot_is_live(source.view(), id) &&
        source.vertex_pool().record(id).flags)
      throw std::invalid_argument(
          "Edge culling of flagged vertices is not recovered");
  auto mesh = copy_mesh(source);
  for (;;) {
    auto before = mesh->triangle_pool().state().live_count;
    unsigned extent = mesh->edge_pool().extent();
    for (unsigned id = 0; id < extent; ++id) {
      if (cancelled && cancelled())
        throw std::runtime_error("Make Solid cancelled");
      const auto e = mesh->edge_pool().record(id);
      if (e.reference_count <= 0 || e.reference_count == 0x7fffffff ||
          e.triangles[0] == ~0u || e.triangles[1] == ~0u)
        continue;
      const auto a = mesh->vertex_pool().record(e.vertices[0]);
      const auto b = mesh->vertex_pool().record(e.vertices[1]);
      float dx = a.position[0] - b.position[0],
            dy = a.position[1] - b.position[1],
            dz = a.position[2] - b.position[2];
      if (!((dy * dy + dx * dx) + dz * dz < threshold * threshold))
        continue;
      auto placement = solid_remesh_linear_sample(a.position, b.position,
                                                  a.normal, b.normal);
      if (solid_cull_reject_move(*mesh, e.vertices[0], e.vertices[1],
                                 placement.position) ||
          solid_cull_reject_move(*mesh, e.vertices[1], e.vertices[0],
                                 placement.position) ||
          !solid_remesh_can_collapse(*mesh, id))
        continue;
      auto ids = solid_remesh_collapse_in_place(*mesh, id);
      auto &v = mesh->vertex_pool().record(ids[0]);
      v.position = placement.position;
      v.normal = placement.normal;
    }
    if (before == mesh->triangle_pool().state().live_count)
      return mesh;
  }
}
SolidRemeshSplitResult
solid_remesh_apply_split(const Mesh &source, unsigned edge, bool allow_boundary,
                         const std::vector<unsigned> *face_order) {
  if (edge >= source.edge_pool().extent() ||
      source.nonmanifold_edges().count(edge))
    throw std::invalid_argument("Invalid split edge");
  const auto &e = source.edge_pool().record(edge);
  if (e.reference_count <= 0 || e.reference_count == 0x7fffffff ||
      e.triangles[0] == ~0u || (e.triangles[1] == ~0u && !allow_boundary))
    throw std::invalid_argument("Split requires an allowed manifold edge");
  std::vector<unsigned> incident{e.triangles[0]};
  if (e.triangles[1] != ~0u)
    incident.push_back(e.triangles[1]);
  std::sort(incident.begin(), incident.end(), [&](unsigned a, unsigned b) {
    return face_order ? face_order->at(a) < face_order->at(b) : a < b;
  });
  const auto &a = source.vertex_pool().record(e.vertices[0]);
  const auto &b = source.vertex_pool().record(e.vertices[1]);
  SolidPoint point, normal;
  for (unsigned i = 0; i < 3; ++i) {
    point[i] = (b.position[i] + a.position[i]) * .5f;
    normal[i] = a.normal[i] + b.normal[i];
  }
  normalize_split(normal);
  SolidRemeshSplitResult result;
  result.mesh = std::make_unique<Mesh>();
  const auto view = source.view();
  for (unsigned id = 0; id < source.vertex_pool().extent(); ++id) {
    if (!vertex_slot_is_live(view, id))
      continue;
    const auto &v = source.vertex_pool().record(id);
    auto out = result.mesh->append_vertex(v.position.data(), v.normal.data());
    auto &copy = result.mesh->vertex_pool().record(out);
    copy.auxiliary = v.auxiliary;
    copy.flags = v.flags;
    copy.unknown32 = v.unknown32;
    result.vertex_ids.emplace(id, out);
  }
  result.new_vertex = result.mesh->append_vertex(point.data(), normal.data());
  auto &added = result.mesh->vertex_pool().record(result.new_vertex);
  for (unsigned i = 0; i < 4; ++i)
    added.auxiliary[i] = (a.auxiliary[i] + b.auxiliary[i]) * .5f;
  for (unsigned i = 0; i < 2; ++i) {
    float va, vb;
    std::memcpy(&va, a.unknown32.data() + 4 * i, 4);
    std::memcpy(&vb, b.unknown32.data() + 4 * i, 4);
    float mean = (va + vb) * .5f;
    std::memcpy(added.unknown32.data() + 4 * i, &mean, 4);
  }
  if (e.triangles[1] == ~0u)
    added.flags |= 2;
  std::map<unsigned, std::array<unsigned, 3>> retained, children;
  for (unsigned id : incident) {
    const auto &f = source.triangle_pool().record(id).vertices;
    unsigned i = 0;
    while (i < 3 && (f[i] == e.vertices[0] || f[i] == e.vertices[1]))
      ++i;
    if (i == 3)
      throw std::invalid_argument("Invalid split face");
    retained[id] = {result.vertex_ids.at(f[i]),
                    result.vertex_ids.at(f[(i + 1) % 3]), result.new_vertex};
    children[id] = {result.vertex_ids.at(f[i]), result.new_vertex,
                    result.vertex_ids.at(f[(i + 2) % 3])};
  }
  for (unsigned id = 0; id < source.triangle_pool().extent(); ++id) {
    if (!triangle_slot_is_live(view, id))
      continue;
    std::array<unsigned, 3> f;
    if (retained.count(id))
      f = retained.at(id);
    else
      for (unsigned i = 0; i < 3; ++i)
        f[i] =
            result.vertex_ids.at(source.triangle_pool().record(id).vertices[i]);
    auto out = result.mesh->append_triangle(f[0], f[1], f[2]);
    result.mesh->triangle_pool().record(out).unknown_tail =
        source.triangle_pool().record(id).unknown_tail;
    result.face_ids.emplace(id, out);
  }
  for (unsigned id : incident) {
    const auto &f = children.at(id);
    auto out = result.mesh->append_triangle(f[0], f[1], f[2]);
    auto &tail = result.mesh->triangle_pool().record(out).unknown_tail;
    std::copy(source.triangle_pool().record(id).unknown_tail.begin() + 4,
              source.triangle_pool().record(id).unknown_tail.end(),
              tail.begin() + 4);
    result.child_faces.emplace(id, out);
  }
  auto initial = triangle_adjacency_orders(source);
  std::vector<std::vector<unsigned>> orders(
      result.mesh->vertex_pool().extent());
  for (auto [old, out] : result.vertex_ids)
    for (unsigned face : initial[old])
      orders[out].push_back(result.face_ids.at(face));
  EdgeAdjacencyOrder edge_order(source);
  auto vertices = result.vertex_ids, face_ids = result.face_ids;
  const unsigned inserted = source.vertex_pool().extent();
  vertices[inserted] = result.new_vertex;
  std::map<unsigned, unsigned> reverse;
  for (auto [old, out] : vertices)
    reverse[out] = old;
  unsigned child_id = source.triangle_pool().extent();
  for (unsigned face : incident) {
    auto old = source.triangle_pool().record(face).vertices;
    auto next =
        result.mesh->triangle_pool().record(result.face_ids.at(face)).vertices;
    auto child = result.mesh->triangle_pool()
                     .record(result.child_faces.at(face))
                     .vertices;
    auto mapped_old = old, logical_next = next, logical_child = child;
    for (unsigned &v : mapped_old)
      v = result.vertex_ids.at(v);
    for (unsigned &v : logical_next)
      v = reverse.at(v);
    for (unsigned &v : logical_child)
      v = reverse.at(v);
    erase_incident_face(orders, mapped_old, result.face_ids.at(face));
    append_incident_face(orders, next, result.face_ids.at(face));
    append_incident_face(orders, child, result.child_faces.at(face));
    edge_order.replace(face, old, logical_next);
    edge_order.append(child_id, logical_child);
    face_ids[child_id++] = result.child_faces.at(face);
  }
  restore_triangle_adjacency(*result.mesh, orders);
  edge_order.restore(*result.mesh, vertices, face_ids);
  return result;
}

SolidRemeshLocalSplit
solid_remesh_split_in_place(Mesh &mesh, unsigned edge, bool allow_boundary,
                            const std::vector<unsigned> *face_order) {
  if (edge >= mesh.edge_pool().extent() || mesh.nonmanifold_edges().count(edge))
    throw std::invalid_argument("Invalid split edge");
  const auto &record = mesh.edge_pool().record(edge);
  if (record.reference_count <= 0 || record.reference_count == 0x7fffffff ||
      record.triangles[0] == ~0u ||
      (record.triangles[1] == ~0u && !allow_boundary))
    throw std::invalid_argument("Split requires an allowed manifold edge");
  const auto endpoints = record.vertices;
  bool boundary = record.triangles[1] == ~0u;
  std::vector<unsigned> incident{record.triangles[0]};
  if (!boundary)
    incident.push_back(record.triangles[1]);
  std::sort(incident.begin(), incident.end(), [&](unsigned a, unsigned b) {
    return face_order ? face_order->at(a) < face_order->at(b) : a < b;
  });
  const auto &a = mesh.vertex_pool().record(endpoints[0]);
  const auto &b = mesh.vertex_pool().record(endpoints[1]);
  SolidPoint point, normal;
  for (unsigned i = 0; i < 3; ++i) {
    point[i] = (b.position[i] + a.position[i]) * .5f;
    normal[i] = a.normal[i] + b.normal[i];
  }
  normalize_split(normal);
  SolidRemeshLocalSplit result;
  result.new_vertex = mesh.append_vertex(point.data(), normal.data());
  auto &added = mesh.vertex_pool().record(result.new_vertex);
  for (unsigned i = 0; i < 4; ++i)
    added.auxiliary[i] = (a.auxiliary[i] + b.auxiliary[i]) * .5f;
  for (unsigned i = 0; i < 2; ++i) {
    float x, y;
    std::memcpy(&x, a.unknown32.data() + 4 * i, 4);
    std::memcpy(&y, b.unknown32.data() + 4 * i, 4);
    float mean = (x + y) * .5f;
    std::memcpy(added.unknown32.data() + 4 * i, &mean, 4);
  }
  if (boundary)
    added.flags |= 2;
  for (unsigned face : incident) {
    auto f = mesh.triangle_pool().record(face).vertices;
    auto tail = mesh.triangle_pool().record(face).unknown_tail;
    unsigned i = 0;
    while (i < 3 && (f[i] == endpoints[0] || f[i] == endpoints[1]))
      ++i;
    if (i == 3)
      throw std::invalid_argument("Invalid split face");
    mesh.replace_triangles({{face, {f[i], f[(i + 1) % 3], result.new_vertex}}});
    unsigned child =
        mesh.append_triangle(f[i], result.new_vertex, f[(i + 2) % 3]);
    auto &out = mesh.triangle_pool().record(child).unknown_tail;
    std::copy(tail.begin() + 4, tail.end(), out.begin() + 4);
    result.child_faces.emplace_back(face, child);
  }
  return result;
}

SolidRemeshSplitPass
solid_remesh_split_pass(const Mesh &source, float maximum,
                        size_t maximum_triangles,
                        const std::function<bool()> &cancelled,
                        const SolidRemeshConstraints *constraints,
                        const SolidRemeshSlotOrder *slot_order) {
  if (!(maximum > 0) || !std::isfinite(maximum))
    throw std::invalid_argument("Invalid split-pass maximum length");
  auto cancel = [&] {
    if (cancelled && cancelled())
      throw std::runtime_error("Make Solid cancelled");
  };
  cancel();
  const auto diagnosis = inspect_mesh(source);
  if ((diagnosis.boundary_count &&
       !(constraints && constraints->preserve_boundary)) ||
      diagnosis.nonmanifold_edges || diagnosis.nonmanifold_vertices ||
      diagnosis.nonfinite_faces || diagnosis.winding_edges)
    throw std::invalid_argument(
        "Uniform split pass requires closed manifold geometry");
  auto view = source.view();
  for (unsigned id = 0; id < source.vertex_pool().extent(); ++id)
    if (!vertex_slot_is_live(view, id))
      throw std::invalid_argument(
          "Split-pass input vertex slots must be compact");
  for (unsigned id = 0; id < source.triangle_pool().extent(); ++id)
    if (!triangle_slot_is_live(view, id))
      throw std::invalid_argument(
          "Split-pass input face slots must be compact");
  if (source.triangle_pool().extent() > maximum_triangles)
    throw std::runtime_error("Make Solid triangle budget exceeded");
  struct Proposal {
    float metric;
    std::array<unsigned, 2> vertices;
  };
  auto descending = [&](const Proposal &a, const Proposal &b) {
    if (a.metric != b.metric)
      return a.metric > b.metric;
    if (!slot_order)
      return a.vertices > b.vertices;
    auto keys = [&](const auto &v) {
      std::array<unsigned, 2> k{slot_order->vertices.at(v[0]),
                                slot_order->vertices.at(v[1])};
      std::sort(k.begin(), k.end());
      return k;
    };
    return keys(a.vertices) > keys(b.vertices);
  };
  std::set<Proposal, decltype(descending)> queue(descending);
  for (unsigned id = 0; id < source.edge_pool().extent(); ++id) {
    cancel();
    const auto &edge = source.edge_pool().record(id);
    if (edge.reference_count <= 0 || edge.reference_count == 0x7fffffff)
      continue;
    float metric =
        squared(source.vertex_pool().record(edge.vertices[0]).position,
                source.vertex_pool().record(edge.vertices[1]).position);
    if (constraints && constraints->preserve_boundary &&
        edge.triangles[1] == ~0u)
      continue;
    if (maximum * maximum < metric)
      queue.insert({metric, edge.vertices});
  }
  SolidRemeshSplitPass result;
  if (slot_order) {
    if (slot_order->vertices.size() != source.vertex_pool().extent() ||
        slot_order->faces.size() != source.triangle_pool().extent())
      throw std::invalid_argument("Remesh slot order extent differs");
    result.slot_order = *slot_order;
    for (auto id : result.slot_order.vertices)
      result.slot_order.vertex_extent =
          std::max(result.slot_order.vertex_extent, id + 1);
    for (auto id : result.slot_order.faces)
      result.slot_order.face_extent =
          std::max(result.slot_order.face_extent, id + 1);
  }
  if (constraints)
    result.constraints = *constraints;
  result.mesh = copy_mesh(source);
  for (const auto &proposal : queue) {
    cancel();
    auto &mesh = *result.mesh;
    unsigned edge = ~0u;
    const auto *adj = mesh.vertex_pool().record(proposal.vertices[0]).adjacency;
    auto find = [&](unsigned id) {
      if (mesh.edge_pool().record(id).vertices == proposal.vertices)
        edge = id;
    };
    for (unsigned i = 0; i < std::min(adj->edge_count, 7u); ++i)
      find(adj->edges[i]);
    for (auto *node = adj->edge_overflow; node; node = node->next)
      find(node->id);
    if (edge == ~0u)
      continue;
    const auto &a = mesh.vertex_pool().record(proposal.vertices[0]),
               &b = mesh.vertex_pool().record(proposal.vertices[1]);
    if (squared(a.position, b.position) < maximum * maximum)
      continue;
    if (mesh.triangle_pool().extent() > maximum_triangles ||
        maximum_triangles - mesh.triangle_pool().extent() < 2)
      throw std::runtime_error("Make Solid triangle budget exceeded");
    auto placement = constraints && constraints->curved_placement
                         ? solid_remesh_curved_sample(a.position, b.position,
                                                      a.normal, b.normal)
                         : solid_remesh_linear_sample(a.position, b.position,
                                                      a.normal, b.normal);
    auto split = solid_remesh_split_in_place(
        mesh, edge, false, slot_order ? &result.slot_order.faces : nullptr);
    if (slot_order) {
      auto &order = result.slot_order;
      auto allocate = [](auto &free, unsigned &extent) {
        if (free.empty())
          return extent++;
        auto id = free.front();
        free.erase(free.begin());
        return id;
      };
      order.vertices.push_back(
          allocate(order.vertex_allocations, order.vertex_extent));
      for (unsigned i = 0; i < split.child_faces.size(); ++i)
        order.faces.push_back(
            allocate(order.face_allocations, order.face_extent));
    }
    auto &v = mesh.vertex_pool().record(split.new_vertex);
    v.position = placement.position;
    v.normal = placement.normal;
    result.constraints.split(proposal.vertices[0], proposal.vertices[1],
                             split.new_vertex);
    result.split_edges.push_back(proposal.vertices);
  }
  return result;
}

SolidRemeshFlipPass
solid_remesh_flip_pass(const Mesh &source, float limit,
                       const std::function<bool()> &cancelled,
                       const SolidRemeshConstraints *constraints,
                       const std::vector<unsigned> *face_order) {
  auto cancel = [&] {
    if (cancelled && cancelled())
      throw std::runtime_error("Make Solid cancelled");
  };
  cancel();
  if (!std::isfinite(limit) || limit < 0)
    throw std::invalid_argument("Invalid flip midpoint limit");
  auto diagnosis = inspect_mesh(source);
  if ((diagnosis.boundary_count &&
       !(constraints && constraints->preserve_boundary)) ||
      diagnosis.nonmanifold_edges || diagnosis.nonmanifold_vertices ||
      diagnosis.nonfinite_faces || diagnosis.winding_edges)
    throw std::invalid_argument("Flip pass requires closed manifold geometry");
  auto view = source.view();
  for (unsigned id = 0; id < source.vertex_pool().extent(); ++id)
    if (!vertex_slot_is_live(view, id))
      throw std::invalid_argument("Flip-pass vertex slots must be compact");
  std::vector<unsigned> proposals;
  for (unsigned id = 0; id < source.triangle_pool().extent(); ++id) {
    cancel();
    if (!triangle_slot_is_live(view, id))
      throw std::invalid_argument("Flip-pass face slots must be compact");
    if (solid_remesh_flip_candidate(source, id, limit, constraints))
      proposals.push_back(id);
  }
  if (face_order)
    std::sort(proposals.begin(), proposals.end(), [&](unsigned a, unsigned b) {
      return face_order->at(a) < face_order->at(b);
    });
  SolidRemeshFlipPass result;
  result.proposals = proposals.size();
  result.mesh = copy_mesh(source);
  for (unsigned id : proposals) {
    cancel();
    if (auto candidate =
            solid_remesh_flip_candidate(*result.mesh, id, limit, constraints)) {
      // Original 0x1405c88a0 can reject a geometrically eligible flip if
      // the replacement diagonal already exists. The driver then continues.
      bool exists = false;
      const auto *adj =
          result.mesh->vertex_pool().record(candidate->opposite[0]).adjacency;
      auto check = [&](unsigned edge) {
        auto vertices = result.mesh->edge_pool().record(edge).vertices;
        exists |= vertices[0] == candidate->opposite[1] ||
                  vertices[1] == candidate->opposite[1];
      };
      for (unsigned i = 0; i < std::min(adj->edge_count, 7u); ++i)
        check(adj->edges[i]);
      for (auto *node = adj->edge_overflow; node; node = node->next)
        check(node->id);
      if (exists) {
        ++result.mutation_rejections;
        continue;
      }
      solid_remesh_flip_in_place(*result.mesh, candidate->edge);
      ++result.applied;
    }
  }
  return result;
}

SolidRemeshCollapsePass
solid_remesh_collapse_pass(const Mesh &source, float minimum,
                           const std::function<bool()> &cancelled,
                           const SolidRemeshConstraints *constraints,
                           const std::vector<unsigned> *face_order) {
  if (!std::isfinite(minimum) || minimum < 0)
    throw std::invalid_argument("Invalid collapse-pass minimum length");
  auto cancel = [&] {
    if (cancelled && cancelled())
      throw std::runtime_error("Make Solid cancelled");
  };
  cancel();
  const auto diagnosis = inspect_mesh(source);
  if ((diagnosis.boundary_count &&
       !(constraints && constraints->preserve_boundary)) ||
      diagnosis.nonmanifold_edges || diagnosis.nonmanifold_vertices ||
      diagnosis.nonfinite_faces || diagnosis.winding_edges)
    throw std::invalid_argument(
        "Collapse pass requires closed manifold geometry");
  SolidRemeshCollapsePass result;
  if (constraints)
    result.constraints = *constraints;
  result.mesh = copy_mesh(source);
  auto view = source.view();
  for (unsigned id = 0; id < source.vertex_pool().extent(); ++id) {
    if (!vertex_slot_is_live(view, id) || source.vertex_pool().record(id).flags)
      throw std::invalid_argument(
          "Collapse pass requires compact unflagged vertices");
    result.vertex_ids.emplace(id, id);
  }
  std::vector<unsigned> pending;
  for (unsigned id = 0; id < source.triangle_pool().extent(); ++id) {
    cancel();
    if (!triangle_slot_is_live(view, id))
      throw std::invalid_argument("Collapse-pass faces must be compact");
    result.face_ids.emplace(id, id);
    if (solid_remesh_collapse_candidate(source, id, minimum))
      pending.push_back(id);
  }
  result.proposals = pending.size();
  while (!pending.empty()) {
    cancel();
    std::set<unsigned> used;
    std::vector<unsigned> batch, deferred;
    for (unsigned key : pending) {
      auto face = result.face_ids.find(key);
      if (face == result.face_ids.end())
        continue;
      auto f = result.mesh->triangle_pool().record(face->second).vertices;
      if (used.count(f[0]) || used.count(f[1]) || used.count(f[2])) {
        deferred.push_back(key);
        continue;
      }
      used.insert(f.begin(), f.end());
      batch.push_back(key);
    }
    ++result.batches;
    for (unsigned key : batch) {
      cancel();
      auto face = result.face_ids.find(key);
      if (face == result.face_ids.end())
        continue;
      auto candidate =
          solid_remesh_collapse_candidate(*result.mesh, face->second, minimum);
      if (!candidate)
        continue;
      unsigned edge = ~0u;
      for (unsigned id = 0; id < result.mesh->edge_pool().extent(); ++id) {
        const auto &e = result.mesh->edge_pool().record(id);
        if (e.reference_count > 0 && e.reference_count != 0x7fffffff &&
            ((e.vertices[0] == (*candidate)[0] &&
              e.vertices[1] == (*candidate)[1]) ||
             (e.vertices[1] == (*candidate)[0] &&
              e.vertices[0] == (*candidate)[1]))) {
          edge = id;
          break;
        }
      }
      if (!solid_remesh_can_collapse(*result.mesh, edge,
                                     result.constraints.preserve_boundary))
        continue;
      auto endpoints = result.mesh->edge_pool().record(edge).vertices;
      auto &features = result.constraints;
      bool blocked = false;
      for (unsigned incident :
           result.mesh->edge_pool().record(edge).triangles) {
        const auto &f = result.mesh->triangle_pool().record(incident).vertices;
        if (features.contains(f[0], f[1]) && features.contains(f[1], f[2]) &&
            features.contains(f[2], f[0]))
          blocked = true;
      }
      bool on0 = features.has_vertex(endpoints[0]),
           on1 = features.has_vertex(endpoints[1]);
      bool fixed0 = features.junction(endpoints[0]) ||
                    features.fixed_vertices.count(endpoints[0]),
           fixed1 = features.junction(endpoints[1]) ||
                    features.fixed_vertices.count(endpoints[1]);
      if (on0 && !on1)
        fixed0 = true;
      if (on1 && !on0)
        fixed1 = true;
      if (on0 && on1 && !features.contains(endpoints[0], endpoints[1]))
        fixed0 = fixed1 = true;
      if (blocked || (fixed0 && fixed1)) {
        ++result.rejected_constraints;
        continue;
      }
      unsigned retained = fixed1 ? endpoints[1] : endpoints[0];
      const auto &a = result.mesh->vertex_pool().record(endpoints[0]),
                 &b = result.mesh->vertex_pool().record(endpoints[1]);
      auto placement = features.curved_placement
                           ? solid_remesh_curved_sample(a.position, b.position,
                                                        a.normal, b.normal)
                           : solid_remesh_linear_sample(a.position, b.position,
                                                        a.normal, b.normal);
      if (fixed0)
        placement.position = a.position;
      if (fixed1)
        placement.position = b.position;
      auto deleted_faces = result.mesh->edge_pool().record(edge).triangles;
      std::sort(deleted_faces.begin(), deleted_faces.end(),
                [&](unsigned a, unsigned b) {
                  return face_order ? face_order->at(a) < face_order->at(b)
                                    : a < b;
                });
      for (unsigned removed : deleted_faces)
        for (auto [initial, current] : result.face_ids)
          if (current == removed)
            result.deleted_faces.push_back(initial);
      unsigned removed = endpoints[0] == retained ? endpoints[1] : endpoints[0];
      for (auto [initial, current] : result.vertex_ids)
        if (current == removed)
          result.deleted_vertices.push_back(initial);
      const auto original = result.mesh->vertex_pool().record(retained);
      solid_remesh_collapse_in_place(*result.mesh, edge, retained,
                                     features.preserve_boundary, face_order);
      auto &v = result.mesh->vertex_pool().record(retained);
      if (fixed0 || fixed1) {
        v.unknown32 = original.unknown32;
        v.auxiliary = original.auxiliary;
        ++result.fixed_placements;
      }
      v.position = placement.position;
      v.normal = placement.normal;
      features.collapse(removed, retained);
      result.vertex_ids.erase(removed);
      for (unsigned id : deleted_faces)
        result.face_ids.erase(id);
      ++result.applied;
    }
    pending = std::move(deferred);
  }
  // Keep stable sparse pool IDs throughout the batch schedule. Compact once
  // at the phase boundary, preserving logical IDs through the returned maps.
  std::map<unsigned, unsigned> compact_vertices;
  unsigned next = 0;
  for (auto &[initial, current] : result.vertex_ids) {
    compact_vertices.emplace(current, next);
    current = next++;
  }
  next = 0;
  for (auto &[initial, current] : result.face_ids)
    current = next++;
  result.constraints.remap(compact_vertices);
  result.mesh = copy_mesh(*result.mesh);
  return result;
}

namespace {
SolidPoint mean_value_centroid(const Mesh &mesh, unsigned vertex,
                               const std::vector<unsigned> &neighbors) {
  const auto &p = mesh.vertex_pool().record(vertex).position;
  std::vector<float> weights;
  double total = 0;
  for (unsigned other : neighbors) {
    auto q = mesh.vertex_pool().record(other).position;
    std::array<double, 3> d;
    for (unsigned a = 0; a < 3; ++a)
      d[a] = double(q[a]) - double(p[a]);
    double length = std::sqrt((d[1] * d[1] + d[0] * d[0]) + d[2] * d[2]);
    float weight = 0;
    if (length > 1e-12 && length >= 1e-5) {
      double inv = 1. / length;
      for (auto &x : d)
        x *= inv;
      unsigned edge = ~0u;
      auto *adj = mesh.vertex_pool().record(vertex).adjacency;
      auto find = [&](unsigned id) {
        auto v = mesh.edge_pool().record(id).vertices;
        if (v[0] == other || v[1] == other)
          edge = id;
      };
      for (unsigned i = 0; i < std::min(adj->edge_count, 7u); ++i)
        find(adj->edges[i]);
      for (auto *node = adj->edge_overflow; node; node = node->next)
        find(node->id);
      double sum = 0;
      for (unsigned face : mesh.edge_pool().record(edge).triangles) {
        if (face == ~0u)
          continue;
        unsigned opposite = ~0u;
        for (unsigned v : mesh.triangle_pool().record(face).vertices)
          if (v != vertex && v != other)
            opposite = v;
        auto r = mesh.vertex_pool().record(opposite).position;
        std::array<double, 3> e;
        for (unsigned a = 0; a < 3; ++a)
          e[a] = double(r[a]) - double(p[a]);
        double el = std::sqrt((e[0] * e[0] + e[1] * e[1]) + e[2] * e[2]);
        if (el <= 1e-12)
          e = {};
        else {
          double inv = 1. / el;
          for (auto &x : e)
            x *= inv;
        }
        double dot = (e[1] * d[1] + e[0] * d[0]) + e[2] * d[2];
        double x = e[1] * d[2] - e[2] * d[1], y = e[2] * d[0] - e[0] * d[2],
               z = e[0] * d[1] - e[1] * d[0];
        double cross = std::sqrt((y * y + x * x) + z * z);
        double contribution = cross / (std::clamp(dot, -1., 1.) + 1.);
        if (std::isfinite(contribution))
          sum += contribution;
      }
      weight = float(sum / length);
      total += double(weight);
    }
    weights.push_back(weight);
  }
  if (total < .0001) {
    std::fill(weights.begin(), weights.end(), 1.f);
    total = double(float(neighbors.size()));
  }
  SolidPoint result{};
  for (unsigned i = 0; i < neighbors.size(); ++i) {
    float weight = weights[i] / float(total);
    auto q = mesh.vertex_pool().record(neighbors[i]).position;
    for (unsigned a = 0; a < 3; ++a)
      result[a] = q[a] * weight + result[a];
  }
  return result;
}
} // namespace
std::unique_ptr<Mesh>
solid_remesh_smooth_pass(const Mesh &source, unsigned iterations,
                         float strength, const std::function<bool()> &cancelled,
                         const SolidRemeshConstraints *constraints,
                         bool mean_value_smoothing) {
  if (!std::isfinite(strength))
    throw std::invalid_argument("Invalid remesher smoothing strength");
  auto cancel = [&] {
    if (cancelled && cancelled())
      throw std::runtime_error("Make Solid cancelled");
  };
  cancel();
  auto report = inspect_mesh(source);
  if ((report.boundary_count &&
       !(constraints && constraints->preserve_boundary)) ||
      report.nonmanifold_edges || report.nonmanifold_vertices ||
      report.nonfinite_faces || report.winding_edges)
    throw std::invalid_argument(
        "Context smoothing requires closed manifold geometry");
  auto view = source.view();
  std::vector<std::vector<unsigned>> neighbors(source.vertex_pool().extent());
  for (unsigned id = 0; id < source.vertex_pool().extent(); ++id) {
    cancel();
    if (!vertex_slot_is_live(view, id) || source.vertex_pool().record(id).flags)
      throw std::invalid_argument(
          "Context smoothing requires compact unflagged vertices");
    const auto *adj = source.vertex_pool().record(id).adjacency;
    auto add = [&](unsigned edge) {
      const auto &e = source.edge_pool().record(edge);
      neighbors[id].push_back(e.vertices[0] == id ? e.vertices[1]
                                                  : e.vertices[0]);
    };
    for (unsigned i = 0; i < std::min(adj->edge_count, 7u); ++i)
      add(adj->edges[i]);
    for (auto *node = adj->edge_overflow; node; node = node->next)
      add(node->id);
  }
  for (unsigned id = 0; id < source.triangle_pool().extent(); ++id)
    if (!triangle_slot_is_live(view, id))
      throw std::invalid_argument("Context smoothing requires compact faces");
  auto mesh = copy_mesh(source);
  std::vector<SolidPoint> next(neighbors.size());
  for (unsigned pass = 0; pass < iterations; ++pass) {
    for (unsigned id = 0; id < neighbors.size(); ++id) {
      cancel();
      if (constraints && (constraints->has_vertex(id) ||
                          constraints->fixed_vertices.count(id))) {
        next[id] = mesh->vertex_pool().record(id).position;
        continue;
      }
      SolidPoint centroid{};
      for (unsigned other : neighbors[id])
        for (unsigned axis = 0; axis < 3; ++axis)
          centroid[axis] =
              centroid[axis] + mesh->vertex_pool().record(other).position[axis];
      if (neighbors[id].empty())
        centroid.fill(std::numeric_limits<float>::max());
      else {
        float inverse = 1.f / float(neighbors[id].size());
        for (float &v : centroid)
          v = inverse * v;
      }
      if (mean_value_smoothing)
        centroid = mean_value_centroid(*mesh, id, neighbors[id]);
      const auto &p = mesh->vertex_pool().record(id).position;
      for (unsigned axis = 0; axis < 3; ++axis)
        next[id][axis] = (1.f - strength) * p[axis] + centroid[axis] * strength;
    }
    for (unsigned id = 0; id < neighbors.size(); ++id)
      mesh->vertex_pool().record(id).position = next[id];
  }
  return mesh;
}

SolidRemeshThreeFacePass
solid_remesh_three_face_pass(const Mesh &source,
                             const SolidRemeshConstraints *constraints,
                             const std::function<bool()> &cancelled) {
  auto cancel = [&] {
    if (cancelled && cancelled())
      throw std::runtime_error("Make Solid cancelled");
  };
  cancel();
  auto report = inspect_mesh(source);
  if ((report.boundary_count &&
       !(constraints && constraints->preserve_boundary)) ||
      report.nonmanifold_edges || report.nonmanifold_vertices ||
      report.nonfinite_faces || report.winding_edges)
    throw std::invalid_argument(
        "Three-face cleanup requires closed manifold input: boundaries=" +
        std::to_string(report.boundary_count) +
        " nonmanifold=" + std::to_string(report.nonmanifold_edges) + "," +
        std::to_string(report.nonmanifold_vertices) +
        " degenerate=" + std::to_string(report.degenerate_faces) +
        " winding=" + std::to_string(report.winding_edges));
  auto view = source.view();
  std::set<unsigned> candidates;
  for (unsigned id = 0; id < source.vertex_pool().extent(); ++id) {
    cancel();
    if (!vertex_slot_is_live(view, id) || source.vertex_pool().record(id).flags)
      throw std::invalid_argument(
          "Three-face cleanup requires compact unflagged vertices");
    if (source.vertex_pool().record(id).adjacency->triangle_count == 3 &&
        (!constraints || (!constraints->has_vertex(id) &&
                          !constraints->fixed_vertices.count(id))))
      candidates.insert(id);
  }
  for (unsigned id = 0; id < source.triangle_pool().extent(); ++id)
    if (!triangle_slot_is_live(view, id))
      throw std::invalid_argument("Three-face cleanup requires compact faces");
  SolidRemeshThreeFacePass result;
  result.candidates = candidates.size();
  result.mesh = std::make_unique<Mesh>();
  if (constraints)
    result.constraints = *constraints;
  auto orders = triangle_adjacency_orders(source);
  EdgeAdjacencyOrder edge_order(source);
  std::set<unsigned> removed_vertices, removed_faces;
  struct Replacement {
    std::array<unsigned, 3> vertices;
    std::array<std::byte, 12> tail;
  };
  std::map<unsigned, Replacement> replacements;
  for (unsigned vertex : candidates) {
    cancel();
    const auto *adj = source.vertex_pool().record(vertex).adjacency;
    auto first = source.triangle_pool().record(adj->triangles[0]).vertices;
    unsigned index = 0;
    while (first[index] != vertex)
      ++index;
    std::array<unsigned, 3> triangle = {first[(index + 1) % 3],
                                        first[(index + 2) % 3], ~0u};
    for (unsigned v : source.triangle_pool().record(adj->triangles[1]).vertices)
      if (v != vertex && v != triangle[0] && v != triangle[1])
        triangle[2] = v;
    if (triangle[2] == ~0u)
      throw std::runtime_error("Invalid three-face fan");
    if (candidates.count(triangle[0]) || candidates.count(triangle[1]) ||
        candidates.count(triangle[2])) {
      ++result.rejected_neighbors;
      continue;
    }
    auto tail = source.triangle_pool().record(adj->triangles[0]).unknown_tail;
    std::fill(tail.begin(), tail.begin() + 4, std::byte{});
    // Original removes all three in adjacency order and immediately allocates
    // the replacement, consuming the last deleted slot.
    result.deleted_vertices.push_back(vertex);
    result.deleted_faces.push_back(adj->triangles[0]);
    result.deleted_faces.push_back(adj->triangles[1]);
    replacements.emplace(adj->triangles[2], Replacement{triangle, tail});
    removed_vertices.insert(vertex);
    for (unsigned i = 0; i < 3; ++i)
      removed_faces.insert(adj->triangles[i]);
    for (unsigned i = 0; i < 3; ++i) {
      unsigned face = adj->triangles[i];
      auto f = source.triangle_pool().record(face).vertices;
      erase_incident_face(orders, f, face);
      edge_order.erase(face, f);
    }
    append_incident_face(orders, triangle, adj->triangles[2]);
    edge_order.append(adj->triangles[2], triangle);
    ++result.applied;
  }
  for (unsigned id = 0; id < source.vertex_pool().extent(); ++id) {
    cancel();
    if (removed_vertices.count(id))
      continue;
    const auto &v = source.vertex_pool().record(id);
    unsigned out =
        result.mesh->append_vertex(v.position.data(), v.normal.data());
    auto &copy = result.mesh->vertex_pool().record(out);
    copy.unknown32 = v.unknown32;
    copy.auxiliary = v.auxiliary;
    copy.flags = v.flags;
    result.vertex_ids.emplace(id, out);
  }
  for (unsigned id = 0; id < source.triangle_pool().extent(); ++id) {
    cancel();
    auto replacement = replacements.find(id);
    if (removed_faces.count(id) && replacement == replacements.end())
      continue;
    auto f = source.triangle_pool().record(id).vertices;
    auto tail = source.triangle_pool().record(id).unknown_tail;
    if (replacement != replacements.end()) {
      f = replacement->second.vertices;
      tail = replacement->second.tail;
    }
    unsigned out = result.mesh->append_triangle(result.vertex_ids.at(f[0]),
                                                result.vertex_ids.at(f[1]),
                                                result.vertex_ids.at(f[2]));
    result.mesh->triangle_pool().record(out).unknown_tail = tail;
    result.face_ids.emplace(id, out);
  }
  remap_triangle_adjacency(*result.mesh, orders, result.vertex_ids,
                           result.face_ids);
  edge_order.restore(*result.mesh, result.vertex_ids, result.face_ids);
  result.constraints.remap(result.vertex_ids);
  return result;
}

namespace {
struct ReorderedRemesh {
  std::unique_ptr<Mesh> mesh;
  std::map<unsigned, unsigned> vertices, faces;
};
// Dense native storage may be relabeled without changing original logical
// identity. Collapse batches and retained endpoints use ascending original IDs.
ReorderedRemesh reorder_remesh(const Mesh &source,
                               const SolidRemeshSlotOrder &order,
                               bool sort_faces = true) {
  ReorderedRemesh out;
  out.mesh = std::make_unique<Mesh>();
  auto sorted = [](const std::vector<unsigned> &keys) {
    std::vector<unsigned> ids;
    for (unsigned i = 0; i < keys.size(); ++i)
      ids.push_back(i);
    std::sort(ids.begin(), ids.end(),
              [&](unsigned a, unsigned b) { return keys[a] < keys[b]; });
    return ids;
  };
  for (unsigned id : sorted(order.vertices)) {
    const auto &v = source.vertex_pool().record(id);
    unsigned next = out.mesh->append_vertex(v.position.data(), v.normal.data());
    auto &copy = out.mesh->vertex_pool().record(next);
    copy.unknown32 = v.unknown32;
    copy.auxiliary = v.auxiliary;
    copy.flags = v.flags;
    out.vertices[id] = next;
  }
  auto faces = sorted(order.faces);
  if (!sort_faces)
    for (unsigned i = 0; i < faces.size(); ++i)
      faces[i] = i;
  for (unsigned id : faces) {
    const auto &f = source.triangle_pool().record(id);
    unsigned next = out.mesh->append_triangle(out.vertices.at(f.vertices[0]),
                                              out.vertices.at(f.vertices[1]),
                                              out.vertices.at(f.vertices[2]));
    out.mesh->triangle_pool().record(next).unknown_tail = f.unknown_tail;
    out.faces[id] = next;
  }
  remap_triangle_adjacency(*out.mesh, triangle_adjacency_orders(source),
                           out.vertices, out.faces);
  EdgeAdjacencyOrder(source).restore(*out.mesh, out.vertices, out.faces);
  return out;
}
} // namespace

SolidRemeshPass solid_remesh_pass(const Mesh &source, float minimum,
                                  float maximum, float smoothing,
                                  const SolidRemeshConstraints *constraints,
                                  size_t maximum_triangles,
                                  const std::function<bool()> &cancelled,
                                  const SolidRemeshSlotOrder *slot_order,
                                  bool mean_value_smoothing) {
  SolidRemeshSlotOrder order;
  if (slot_order) {
    order = *slot_order;
    if (order.vertices.size() != source.vertex_pool().extent() ||
        order.faces.size() != source.triangle_pool().extent())
      throw std::invalid_argument("Persistent slot order extent differs");
    for (auto id : order.vertices)
      order.vertex_extent = std::max(order.vertex_extent, id + 1);
    for (auto id : order.faces)
      order.face_extent = std::max(order.face_extent, id + 1);
  }
  if (!std::isfinite(minimum) || minimum < 0 || !std::isfinite(maximum) ||
      maximum <= 0 || !std::isfinite(smoothing) || smoothing < 0)
    throw std::invalid_argument("Invalid combined remesher settings");
  if (cancelled && cancelled())
    throw std::runtime_error("Make Solid cancelled");
  SolidRemeshPass result;
  if (constraints)
    result.constraints = *constraints;
  result.mesh = copy_mesh(source);
  for (unsigned id = 0; id < source.vertex_pool().extent(); ++id)
    result.vertex_keys.push_back(id);
  for (unsigned id = 0; id < source.triangle_pool().extent(); ++id)
    result.face_keys.push_back(id);
  auto remap = [](auto &keys, const auto &ids, size_t size) {
    std::vector<unsigned> next(size, ~0u);
    for (auto [old, out] : ids)
      next[out] = keys.at(old);
    keys = std::move(next);
  };
  if (maximum < std::numeric_limits<float>::max()) {
    auto stage = solid_remesh_split_pass(
        *result.mesh, maximum, maximum_triangles, cancelled,
        &result.constraints, slot_order ? &order : nullptr);
    if (slot_order)
      order = std::move(stage.slot_order);
    result.splits = stage.split_edges.size();
    for (unsigned id = result.vertex_keys.size();
         id < stage.mesh->vertex_pool().extent(); ++id)
      result.vertex_keys.push_back(id);
    for (unsigned id = result.face_keys.size();
         id < stage.mesh->triangle_pool().extent(); ++id)
      result.face_keys.push_back(id);
    result.mesh = std::move(stage.mesh);
    result.constraints = std::move(stage.constraints);
  }
  if (minimum > 0) {
    if (slot_order &&
        (!std::is_sorted(order.vertices.begin(), order.vertices.end()) ||
         !std::is_sorted(order.faces.begin(), order.faces.end()))) {
      auto sorted = reorder_remesh(*result.mesh, order, false);
      remap(order.vertices, sorted.vertices,
            sorted.mesh->vertex_pool().extent());
      remap(order.faces, sorted.faces, sorted.mesh->triangle_pool().extent());
      remap(result.vertex_keys, sorted.vertices,
            sorted.mesh->vertex_pool().extent());
      remap(result.face_keys, sorted.faces,
            sorted.mesh->triangle_pool().extent());
      result.constraints.remap(sorted.vertices);
      result.mesh = std::move(sorted.mesh);
    }
    auto stage = solid_remesh_collapse_pass(
        *result.mesh, minimum, cancelled, &result.constraints,
        slot_order ? &order.faces : nullptr);
    if (slot_order) {
      for (auto id : stage.deleted_vertices)
        order.vertex_allocations.insert(order.vertex_allocations.begin(),
                                        order.vertices.at(id));
      for (auto id : stage.deleted_faces)
        order.face_allocations.insert(order.face_allocations.begin(),
                                      order.faces.at(id));
      remap(order.vertices, stage.vertex_ids,
            stage.mesh->vertex_pool().extent());
      remap(order.faces, stage.face_ids, stage.mesh->triangle_pool().extent());
    }
    result.collapses = stage.applied;
    remap(result.vertex_keys, stage.vertex_ids,
          stage.mesh->vertex_pool().extent());
    remap(result.face_keys, stage.face_ids,
          stage.mesh->triangle_pool().extent());
    result.mesh = std::move(stage.mesh);
    result.constraints = std::move(stage.constraints);
    // Original sorts the active face snapshot after collapse, not before it:
    // newly split/reused face IDs participate in collapse in creation order.
    if (slot_order && !std::is_sorted(order.faces.begin(), order.faces.end())) {
      auto sorted = reorder_remesh(*result.mesh, order);
      remap(order.vertices, sorted.vertices,
            sorted.mesh->vertex_pool().extent());
      remap(order.faces, sorted.faces, sorted.mesh->triangle_pool().extent());
      remap(result.vertex_keys, sorted.vertices,
            sorted.mesh->vertex_pool().extent());
      remap(result.face_keys, sorted.faces,
            sorted.mesh->triangle_pool().extent());
      result.constraints.remap(sorted.vertices);
      result.mesh = std::move(sorted.mesh);
    }
    auto cleanup = solid_remesh_three_face_pass(*result.mesh,
                                                &result.constraints, cancelled);
    if (slot_order) {
      for (auto id : cleanup.deleted_vertices)
        order.vertex_allocations.insert(order.vertex_allocations.begin(),
                                        order.vertices.at(id));
      for (auto id : cleanup.deleted_faces)
        order.face_allocations.insert(order.face_allocations.begin(),
                                      order.faces.at(id));
      remap(order.vertices, cleanup.vertex_ids,
            cleanup.mesh->vertex_pool().extent());
      remap(order.faces, cleanup.face_ids,
            cleanup.mesh->triangle_pool().extent());
    }
    result.cleanups = cleanup.applied;
    remap(result.vertex_keys, cleanup.vertex_ids,
          cleanup.mesh->vertex_pool().extent());
    remap(result.face_keys, cleanup.face_ids,
          cleanup.mesh->triangle_pool().extent());
    result.mesh = std::move(cleanup.mesh);
    result.constraints = std::move(cleanup.constraints);
  }
  auto flip =
      solid_remesh_flip_pass(*result.mesh, .2f, cancelled, &result.constraints,
                             slot_order ? &order.faces : nullptr);
  result.flip_rejections = flip.mutation_rejections;
  result.flips = flip.applied;
  result.mesh = std::move(flip.mesh);
  if (smoothing > 0)
    result.mesh =
        solid_remesh_smooth_pass(*result.mesh, 1, smoothing, cancelled,
                                 &result.constraints, mean_value_smoothing);
  if (slot_order)
    result.slot_order = std::move(order);
  return result;
}

} // namespace meshmixer::recovered
