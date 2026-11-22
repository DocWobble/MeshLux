#include "solid_boolean.hpp"
#include <climits>
#include <cmath>
#include <manifold/manifold.h>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>
namespace meshmixer::recovered {
namespace {
void check_cancel(const BooleanOptions &options) {
  if (options.cancelled && options.cancelled())
    throw std::runtime_error("Boolean cancelled");
}
} // namespace
manifold::Manifold solid_from_mesh(const Mesh &source,
                                const BooleanOptions &options) {
  manifold::MeshGL64 mesh;
  mesh.numProp = 10;
  std::map<unsigned, uint64_t> ids;
  for (unsigned v = 0; v < source.vertex_pool().extent(); ++v) {
    check_cancel(options);
    const auto &vertex = source.vertex_pool().record(v);
    if (vertex.reference_count <= 0 || vertex.reference_count == INT_MAX)
      continue;
    ids[v] = mesh.NumVert();
    for (auto x : vertex.position)
      mesh.vertProperties.push_back(x);
    for (auto x : vertex.normal)
      mesh.vertProperties.push_back(x);
    for (auto x : vertex.auxiliary)
      mesh.vertProperties.push_back(x);
  }
  for (unsigned f = 0; f < source.triangle_pool().extent(); ++f) {
    const auto &face = source.triangle_pool().record(f);
    if (face.reference_count <= 0 || face.reference_count == INT_MAX)
      continue;
    for (auto v : face.vertices)
      mesh.triVerts.push_back(ids.at(v));
  }
  manifold::Manifold result(mesh);
  if (result.Status() != manifold::Manifold::Error::NoError)
    throw std::runtime_error(
        "Closed-mesh Boolean input could not be represented as a solid");
  return result;
}
std::unique_ptr<Mesh> closed_mesh_boolean(const Mesh &first, const Mesh &second,
                                          BooleanOperation operation,
                                          const BooleanOptions &options) {
  auto a = solid_from_mesh(first, options), b = solid_from_mesh(second, options);
  check_cancel(options);
  auto op = operation == BooleanOperation::Union ? manifold::OpType::Add
            : operation == BooleanOperation::Intersection
                ? manifold::OpType::Intersect
                : manifold::OpType::Subtract;
  auto solid = a.Boolean(b, op);
  return mesh_from_solid(solid, options);
}
std::unique_ptr<Mesh> mesh_from_solid(const manifold::Manifold &solid,
                                      const BooleanOptions &options) {
  check_cancel(options);
  if (solid.Status() != manifold::Manifold::Error::NoError)
    throw std::runtime_error("Closed-mesh Boolean failed");
  // Native positions and exports are float. The library's float MeshGL carries
  // its precision-scaled tolerance; importing it collapses triangles that
  // became degenerate during quantization while preserving manifold topology.
  // Directly casting a MeshGL64 can flatten a sliver into a zero-area native
  // face.
  manifold::Manifold quantized(solid.GetMeshGL());
  check_cancel(options);
  if (quantized.Status() != manifold::Manifold::Error::NoError)
    throw std::runtime_error(
        "Boolean result could not be represented at native precision");
  auto data = quantized.GetMeshGL();
  if (data.NumTri() > options.maximum_triangles)
    throw std::runtime_error("Boolean triangle budget exceeded");
  // Reconstruct topological vertices from property seams before creating edges.
  std::vector<uint64_t> parent(data.NumVert());
  std::iota(parent.begin(), parent.end(), uint64_t(0));
  auto root = [&](uint64_t v) {
    while (parent[v] != v) {
      parent[v] = parent[parent[v]];
      v = parent[v];
    }
    return v;
  };
  for (size_t i = 0; i < data.mergeFromVert.size(); ++i)
    parent[root(data.mergeFromVert[i])] = root(data.mergeToVert[i]);
  auto result = std::make_unique<Mesh>();
  std::map<uint64_t, unsigned> ids;
  std::set<uint64_t> referenced;
  for (auto v : data.triVerts)
    referenced.insert(root(v));
  for (auto key : referenced) {
    check_cancel(options);
    const auto *p = data.vertProperties.data() + key * data.numProp;
    float position[3], normal[3];
    double length = data.numProp >= 6
                        ? std::sqrt(p[3] * p[3] + p[4] * p[4] + p[5] * p[5])
                        : 0;
    for (unsigned k = 0; k < 3; ++k) {
      position[k] = float(p[k]);
      normal[k] = length > 0 ? float(p[k + 3] / length) : 0;
    }
    auto id = result->append_vertex(position, normal);
    ids[key] = id;
    for (unsigned k = 0; k < 4 && data.numProp >= 10; ++k)
      result->vertex_pool().record(id).auxiliary[k] = float(p[k + 6]);
  }
  for (size_t f = 0; f < data.triVerts.size(); f += 3) {
    check_cancel(options);
    result->append_triangle(ids.at(root(data.triVerts[f])),
                            ids.at(root(data.triVerts[f + 1])),
                            ids.at(root(data.triVerts[f + 2])));
  }
  // Difference reverses cutter faces. Derive normals from the resulting
  // orientation rather than interpolating the cutter's original normals.
  std::vector<std::array<double, 3>> normals(result->vertex_pool().extent());
  for (unsigned f = 0; f < result->triangle_pool().extent(); ++f) {
    const auto &face = result->triangle_pool().record(f).vertices;
    const auto &a = result->vertex_pool().record(face[0]).position;
    const auto &b = result->vertex_pool().record(face[1]).position;
    const auto &c = result->vertex_pool().record(face[2]).position;
    double u[3], v[3];
    for (unsigned k = 0; k < 3; ++k) {
      u[k] = double(b[k]) - a[k];
      v[k] = double(c[k]) - a[k];
    }
    std::array<double, 3> n{u[1] * v[2] - u[2] * v[1],
                            u[2] * v[0] - u[0] * v[2],
                            u[0] * v[1] - u[1] * v[0]};
    for (auto id : face)
      for (unsigned k = 0; k < 3; ++k)
        normals[id][k] += n[k];
  }
  for (unsigned id = 0; id < normals.size(); ++id) {
    const auto &n = normals[id];
    double length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (length > 0)
      for (unsigned k = 0; k < 3; ++k)
        result->vertex_pool().record(id).normal[k] = float(n[k] / length);
  }
  return result;
}
} // namespace meshmixer::recovered
