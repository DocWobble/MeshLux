#include "solid_remesh.hpp"
#include <cmath>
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
float solid_remesh_quality(const SolidPoint &p0, const SolidPoint &p1,
                           const SolidPoint &p2) {
  double a = distance(p0, p1), b = distance(p1, p2), c = distance(p2, p0);
  double s = ((b + a) + c) * .5;
  return float(((b * a) * c) / ((((s - a) * 8.) * (s - b)) * (s - c)));
}
std::optional<SolidRemeshFlip>
solid_remesh_flip_candidate(const Mesh &mesh, unsigned face, float limit) {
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
  return SolidRemeshFlip{edge, {a, b}, {c, d}};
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
  return result;
}

} // namespace meshmixer::recovered
