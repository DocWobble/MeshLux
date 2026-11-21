#include "solid_boundary.hpp"
#include "editing.hpp"
#include "inspection.hpp"
#include "solid_remesh.hpp"
#include "solid_sharp.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
namespace meshmixer::recovered {
namespace {
float squared(const SolidPoint &a, const SolidPoint &b) {
  float x = b[0] - a[0], y = b[1] - a[1], z = b[2] - a[2];
  return (y * y + x * x) + z * z;
}
unsigned edge_between(const Mesh &mesh, unsigned a, unsigned b) {
  auto *adj = mesh.vertex_pool().record(a).adjacency;
  unsigned result = ~0u;
  auto check = [&](unsigned id) {
    const auto &e = mesh.edge_pool().record(id);
    if (e.vertices[0] == b || e.vertices[1] == b)
      result = id;
  };
  for (unsigned i = 0; i < std::min(adj->edge_count, 7u); ++i)
    check(adj->edges[i]);
  for (auto *n = adj->edge_overflow; n; n = n->next)
    check(n->id);
  return result;
}
SolidPoint exact_normal(const std::array<SolidPoint, 3> &p) {
  std::array<double, 3> a, b;
  for (unsigned i = 0; i < 3; ++i) {
    a[i] = double(p[1][i]) - double(p[0][i]);
    b[i] = double(p[2][i]) - double(p[0][i]);
  }
  double ia = 1. / std::sqrt((a[1] * a[1] + a[0] * a[0]) + a[2] * a[2]);
  double ib = 1. / std::sqrt((b[1] * b[1] + b[0] * b[0]) + b[2] * b[2]);
  std::array<double, 3> n{((b[2] * ib) * a[1]) * ia - ((b[1] * ib) * a[2]) * ia,
                          ((b[0] * ib) * a[2]) * ia - ((b[2] * ib) * a[0]) * ia,
                          ((b[1] * ib) * a[0]) * ia -
                              ((b[0] * ib) * a[1]) * ia};
  double length = std::sqrt((n[1] * n[1] + n[0] * n[0]) + n[2] * n[2]);
  if (!std::isfinite(length) ||
      length < double(std::numeric_limits<float>::epsilon()))
    return {};
  double inverse = 1. / length;
  return {float(inverse * n[0]), float(inverse * n[1]), float(inverse * n[2])};
}
// 0x140740720: scan live faces and flip the incident diagonal whose new
// face-normal agreement gives the largest nonnegative improvement.
bool improve_patch(Mesh &mesh, const std::function<bool()> &cancelled) {
  bool changed = false;
  for (unsigned id = 0; id < mesh.triangle_pool().extent(); ++id) {
    if (cancelled && cancelled())
      throw std::runtime_error("Make Solid cancelled");
    if (!triangle_slot_is_live(mesh.view(), id))
      continue;
    auto face = mesh.triangle_pool().record(id).vertices;
    std::array<unsigned, 3> edges;
    std::array<float, 3> scores{};
    for (unsigned side = 0; side < 3; ++side) {
      unsigned edge = edge_between(mesh, face[side], face[(side + 1) % 3]);
      edges[side] = edge;
      const auto &e = mesh.edge_pool().record(edge);
      if (e.triangles[1] == ~0u)
        continue;
      std::array<std::array<unsigned, 3>, 2> faces;
      std::array<SolidPoint, 2> before, after;
      for (unsigned k = 0; k < 2; ++k) {
        faces[k] = mesh.triangle_pool().record(e.triangles[k]).vertices;
        std::array<SolidPoint, 3> p;
        for (unsigned v = 0; v < 3; ++v)
          p[v] = mesh.vertex_pool().record(faces[k][v]).position;
        before[k] = solid_sharp_triangle_normal(p);
        while (faces[k][1] == e.vertices[0] || faces[k][1] == e.vertices[1]) {
          auto f = faces[k];
          faces[k] = {f[1], f[2], f[0]};
        }
      }
      if (faces[0][1] == faces[1][1] ||
          edge_between(mesh, faces[0][1], faces[1][1]) != ~0u)
        continue;
      auto a = faces[0][1], b = faces[1][1];
      faces[0][2] = b;
      faces[1][2] = a;
      for (unsigned k = 0; k < 2; ++k) {
        std::array<SolidPoint, 3> p;
        for (unsigned v = 0; v < 3; ++v)
          p[v] = mesh.vertex_pool().record(faces[k][v]).position;
        after[k] = exact_normal(p);
      }
      auto dot = [](const SolidPoint &a, const SolidPoint &b) {
        return (a[0] * b[0] + a[1] * b[1]) + a[2] * b[2];
      };
      float old = dot(before[0], before[1]), next = dot(after[0], after[1]);
      if (old <= next)
        scores[side] = (1.f - old) - (1.f - next);
    }
    unsigned best = (scores[0] <= scores[1] || scores[0] <= scores[2])
                        ? unsigned(scores[1] <= scores[2]) + 1
                        : 0;
    if (scores[best] != 0) {
      solid_remesh_flip_in_place(mesh, edges[best]);
      changed = true;
    }
  }
  return changed;
}

bool folded_edge(const Mesh &mesh, unsigned edge) {
  const auto &e = mesh.edge_pool().record(edge);
  if (e.reference_count <= 0 || e.reference_count == 0x7fffffff ||
      e.triangles[1] == ~0u)
    return false;
  std::array<SolidPoint, 2> normals;
  for (unsigned side = 0; side < 2; ++side) {
    auto f = mesh.triangle_pool().record(e.triangles[side]).vertices;
    std::array<SolidPoint, 3> p;
    for (unsigned v = 0; v < 3; ++v)
      p[v] = mesh.vertex_pool().record(f[v]).position;
    normals[side] = solid_sharp_triangle_normal(p);
  }
  return (normals[0][0] * normals[1][0] + normals[0][1] * normals[1][1]) +
             normals[0][2] * normals[1][2] <
         0;
}
// 0x140740060: try a chain of flips with one remaining folded neighbor at
// each step, avoid diagonals already on the stack, and undo failed chains.
bool repair_fold(Mesh &mesh, unsigned edge,
                 std::vector<std::array<unsigned, 2>> &stack,
                 const std::function<bool()> &cancelled) {
  if (cancelled && cancelled())
    throw std::runtime_error("Make Solid cancelled");
  if (stack.size() >= 19)
    return false;
  auto e = mesh.edge_pool().record(edge);
  if (e.triangles[1] == ~0u)
    return false;
  std::array<unsigned, 2> opposite{~0u, ~0u};
  for (unsigned side = 0; side < 2; ++side)
    for (unsigned v : mesh.triangle_pool().record(e.triangles[side]).vertices)
      if (v != e.vertices[0] && v != e.vertices[1])
        opposite[side] = v;
  if (opposite[0] == opposite[1] ||
      edge_between(mesh, opposite[0], opposite[1]) != ~0u)
    return false;
  solid_remesh_flip_in_place(mesh, edge);
  unsigned diagonal = edge_between(mesh, opposite[0], opposite[1]);
  std::sort(opposite.begin(), opposite.end());
  stack.push_back(opposite);
  std::vector<std::array<unsigned, 2>> candidates;
  unsigned bad_neighbors = 0;
  // 0x140740f70: the other edges of both incident triangles, in face order.
  for (unsigned face : mesh.edge_pool().record(diagonal).triangles) {
    auto f = mesh.triangle_pool().record(face).vertices;
    for (unsigned i = 0; i < 3; ++i) {
      auto neighbor = edge_between(mesh, f[i], f[(i + 1) % 3]);
      if (neighbor == diagonal || !folded_edge(mesh, neighbor))
        continue;
      ++bad_neighbors;
      auto pair = mesh.edge_pool().record(neighbor).vertices;
      if (std::find(stack.begin(), stack.end(), pair) == stack.end())
        candidates.push_back(pair);
    }
  }
  bool success =
      candidates.empty() && !bad_neighbors && !folded_edge(mesh, diagonal);
  if (candidates.size() == 1) {
    auto pair = candidates[0];
    success = repair_fold(mesh, edge_between(mesh, pair[0], pair[1]), stack,
                          cancelled);
  }
  if (!success)
    solid_remesh_flip_in_place(mesh,
                               edge_between(mesh, opposite[0], opposite[1]));
  stack.pop_back();
  return success;
}

} // namespace
std::unique_ptr<Mesh>
solid_prepare_boundaries(const Mesh &source, std::size_t maximum_triangles,
                         const std::function<bool()> &cancelled) {
  auto check = [&] {
    if (cancelled && cancelled())
      throw std::runtime_error("Make Solid cancelled");
  };
  check();
  auto mesh = copy_mesh(source);
  auto loops = mesh->split_boundary_loops(mesh->boundary_loops());
  for (auto rim : loops) {
    check();
    if (rim.size() < 3)
      throw std::runtime_error("Make Solid cannot close an open boundary walk");
    std::reverse(rim.begin(), rim.end());
    auto patch = std::make_unique<Mesh>();
    SolidPoint centre{};
    float perimeter = 0;
    for (unsigned i = 0; i < rim.size(); ++i) {
      check();
      const auto &v = mesh->vertex_pool().record(rim[i]);
      const auto &next = mesh->vertex_pool().record(rim[(i + 1) % rim.size()]);
      patch->append_vertex(v.position.data(), v.normal.data());
      for (unsigned a = 0; a < 3; ++a)
        centre[a] += v.position[a];
      perimeter += float(std::sqrt(double(squared(v.position, next.position))));
    }
    for (auto &v : centre)
      v /= float(rim.size());
    unsigned middle = patch->append_vertex(centre.data());
    for (unsigned i = 0; i < rim.size(); ++i)
      patch->append_triangle(middle, i, (i + 1) % rim.size());
    patch->vertex_pool().record(middle).normal =
        solid_remesh_vertex_normal(*patch, middle);
    SolidRemeshConstraints constraints;
    constraints.preserve_boundary = true;
    constraints.curved_placement = true;
    for (unsigned i = 0; i < rim.size(); ++i)
      constraints.fixed_vertices.insert(i);
    float target = .5f * (perimeter / float(rim.size()));
    if (!(target > 0) || !std::isfinite(target))
      throw std::runtime_error(
          "Make Solid encountered an invalid boundary rim");
    SolidRemeshSlotOrder order;
    for (unsigned id = 0; id < patch->vertex_pool().extent(); ++id)
      order.vertices.push_back(id);
    for (unsigned id = 0; id < patch->triangle_pool().extent(); ++id)
      order.faces.push_back(id);
    order.vertex_extent = unsigned(order.vertices.size());
    order.face_extent = unsigned(order.faces.size());
    for (unsigned pass = 0; pass < 5; ++pass) {
      auto step =
          solid_remesh_pass(*patch, target * .8f, target * (4.f / 3.f), 1.f,
                            &constraints, maximum_triangles, cancelled, &order);
      patch = std::move(step.mesh);
      constraints = std::move(step.constraints);
      order = std::move(step.slot_order);
    }
    // 0x14073f8a0: for each live interior vertex choose its nearest adjacent
    // vertex. A boundary endpoint is retained at its original position;
    // an interior pair uses the recovered default midpoint contraction.
    for (;;) {
      bool changed = false;
      auto extent = patch->vertex_pool().extent();
      for (unsigned id = unsigned(rim.size()); id < extent; ++id) {
        check();
        if (!vertex_slot_is_live(patch->view(), id))
          continue;
        const auto &v = patch->vertex_pool().record(id);
        float best = std::numeric_limits<float>::max();
        unsigned nearest = ~0u;
        auto inspect = [&](unsigned edge) {
          const auto &e = patch->edge_pool().record(edge);
          unsigned other = e.vertices[0] == id ? e.vertices[1] : e.vertices[0];
          float d =
              squared(v.position, patch->vertex_pool().record(other).position);
          if (d < best) {
            best = d;
            nearest = edge;
          }
        };
        auto *adj = v.adjacency;
        for (unsigned i = 0; i < std::min(adj->edge_count, 7u); ++i)
          inspect(adj->edges[i]);
        for (auto *node = adj->edge_overflow; node; node = node->next)
          inspect(node->id);
        if (nearest == ~0u || !solid_remesh_can_collapse(*patch, nearest, true))
          continue;
        auto endpoints = patch->edge_pool().record(nearest).vertices;
        unsigned retained = ~0u;
        for (auto p : endpoints)
          if (p < rim.size())
            retained = p;
        SolidPoint original{};
        if (retained != ~0u)
          original = patch->vertex_pool().record(retained).position;
        solid_remesh_collapse_in_place(*patch, nearest, retained, true);
        if (retained != ~0u)
          patch->vertex_pool().record(retained).position = original;
        changed = true;
      }
      if (!changed)
        break;
      improve_patch(*patch, cancelled);
    }
    for (unsigned i = 0; i < 25 && improve_patch(*patch, cancelled); ++i) {
    }
    // 0x14073ff00 / 0x140740060: attempt the collected folded edges once.
    // The original also allows unresolved folds in this temporary surface;
    // the later implicit reconstruction, not this patch, is the final solid.
    std::vector<std::array<unsigned, 2>> folded;
    for (unsigned edge = 0; edge < patch->edge_pool().extent(); ++edge)
      if (folded_edge(*patch, edge))
        folded.push_back(patch->edge_pool().record(edge).vertices);
    for (auto pair : folded) {
      check();
      unsigned edge = edge_between(*patch, pair[0], pair[1]);
      if (edge != ~0u && folded_edge(*patch, edge)) {
        std::vector<std::array<unsigned, 2>> stack;
        repair_fold(*patch, edge, stack, cancelled);
      }
    }
    for (unsigned i = 0; i < 25 && improve_patch(*patch, cancelled); ++i) {
    }
    std::map<unsigned, unsigned> ids;
    for (unsigned i = 0; i < rim.size(); ++i) {
      if (!vertex_slot_is_live(patch->view(), i) ||
          patch->vertex_pool().record(i).position !=
              mesh->vertex_pool().record(rim[i]).position)
        throw std::runtime_error(
            "Make Solid boundary preparation changed its rim");
      ids[i] = rim[i];
    }
    for (unsigned i = unsigned(rim.size()); i < patch->vertex_pool().extent();
         ++i)
      if (vertex_slot_is_live(patch->view(), i)) {
        auto &v = patch->vertex_pool().record(i);
        ids[i] = mesh->append_vertex(v.position.data(), v.normal.data());
      }
    for (unsigned i = 0; i < patch->triangle_pool().extent(); ++i) {
      check();
      if (!triangle_slot_is_live(patch->view(), i))
        continue;
      if (mesh->triangle_pool().state().live_count >= maximum_triangles)
        throw std::runtime_error("Make Solid triangle budget exceeded");
      auto f = patch->triangle_pool().record(i).vertices;
      mesh->append_triangle(ids.at(f[0]), ids.at(f[1]), ids.at(f[2]));
    }
  }
  auto result = inspect_mesh(*mesh);
  if (result.boundary_count || result.nonmanifold_edges ||
      result.nonmanifold_vertices || result.winding_edges)
    throw std::runtime_error(
        "Make Solid could not prepare a manifold closed surface");
  return mesh;
}
} // namespace meshmixer::recovered
