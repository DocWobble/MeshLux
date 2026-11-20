#include "editing.hpp"
#include "edge_adjacency.hpp"
#include "stl_conversion.hpp"
#include "triangle_adjacency.hpp"
#include <algorithm>
#include <climits>
#include <cmath>
#include <limits>
#include <map>
#include <stdexcept>

namespace meshmixer::recovered {
namespace {
bool live(std::int32_t count) { return count > 0 && count != INT_MAX; }
std::vector<std::vector<std::uint32_t>> incident_faces(const Mesh &mesh) {
  std::vector<std::vector<std::uint32_t>> result(mesh.vertex_pool().extent());
  for (unsigned id = 0; id < mesh.triangle_pool().extent(); ++id) {
    const auto &face = mesh.triangle_pool().record(id);
    if (live(face.reference_count))
      for (auto vertex : face.vertices)
        result[vertex].push_back(id);
  }
  return result;
}
std::vector<FaceSelection> face_adjacency(const Mesh &mesh) {
  std::map<std::pair<unsigned, unsigned>, std::vector<unsigned>> edges;
  std::vector<FaceSelection> result(mesh.triangle_pool().extent());
  for (unsigned id = 0; id < mesh.triangle_pool().extent(); ++id) {
    const auto &face = mesh.triangle_pool().record(id);
    if (!live(face.reference_count))
      continue;
    for (unsigned corner = 0; corner < 3; ++corner) {
      auto endpoints =
          std::minmax(face.vertices[corner], face.vertices[(corner + 1) % 3]);
      edges[{endpoints.first, endpoints.second}].push_back(id);
    }
  }
  for (const auto &entry : edges)
    for (auto face : entry.second) {
      if (entry.second.size() == 1)
        result[face].insert(UINT_MAX);
      else
        for (auto neighbor : entry.second)
          if (neighbor != face)
            result[face].insert(neighbor);
    }
  return result;
}
void validate(const Mesh &mesh, const FaceSelection &selection) {
  for (auto id : selection)
    if (id >= mesh.triangle_pool().extent() ||
        !live(mesh.triangle_pool().record(id).reference_count))
      throw std::invalid_argument("Selection contains a missing face");
}
} // namespace

std::unique_ptr<Mesh> copy_mesh(const Mesh &source,
                                const FaceSelection &omitted) {
  validate(source, omitted);
  auto result = std::make_unique<Mesh>();
  std::set<unsigned> retained;
  if (!omitted.empty())
    for (unsigned id = 0; id < source.triangle_pool().extent(); ++id) {
      const auto &face = source.triangle_pool().record(id);
      if (live(face.reference_count) && !omitted.count(id))
        retained.insert(face.vertices.begin(), face.vertices.end());
    }
  std::map<unsigned, unsigned> vertices;
  for (unsigned id = 0; id < source.vertex_pool().extent(); ++id) {
    const auto &vertex = source.vertex_pool().record(id);
    if (!live(vertex.reference_count) ||
        (!omitted.empty() && !retained.count(id)))
      continue;
    auto added =
        result->append_vertex(vertex.position.data(), vertex.normal.data());
    vertices.emplace(id, added);
    auto &copy = result->vertex_pool().record(added);
    copy.unknown32 = vertex.unknown32;
    copy.auxiliary = vertex.auxiliary;
    copy.flags = vertex.flags;
  }
  std::map<unsigned, unsigned> faces;
  for (unsigned id = 0; id < source.triangle_pool().extent(); ++id) {
    const auto &face = source.triangle_pool().record(id);
    if (!live(face.reference_count) || omitted.count(id))
      continue;
    auto added = result->append_triangle(vertices.at(face.vertices[0]),
                                         vertices.at(face.vertices[1]),
                                         vertices.at(face.vertices[2]));
    faces.emplace(id, added);
    result->triangle_pool().record(added).unknown_tail = face.unknown_tail;
  }
  remap_triangle_adjacency(*result, triangle_adjacency_orders(source), vertices,
                           faces);
  if (source.nonmanifold_edges().empty())
    EdgeAdjacencyOrder(source).restore(*result, vertices, faces);
  return result;
}
std::unique_ptr<Mesh> combine_meshes(const std::vector<const Mesh *> &meshes) {
  auto result = std::make_unique<Mesh>();
  for (const auto *mesh : meshes) {
    std::map<unsigned, unsigned> ids;
    for (unsigned id = 0; id < mesh->vertex_pool().extent(); ++id) {
      const auto &vertex = mesh->vertex_pool().record(id);
      if (!live(vertex.reference_count))
        continue;
      auto added =
          result->append_vertex(vertex.position.data(), vertex.normal.data());
      ids[id] = added;
      auto &copy = result->vertex_pool().record(added);
      copy.auxiliary = vertex.auxiliary;
      copy.flags = vertex.flags;
    }
    for (unsigned id = 0; id < mesh->triangle_pool().extent(); ++id) {
      const auto &face = mesh->triangle_pool().record(id);
      if (!live(face.reference_count))
        continue;
      auto added = result->append_triangle(ids.at(face.vertices[0]),
                                           ids.at(face.vertices[1]),
                                           ids.at(face.vertices[2]));
      result->triangle_pool().record(added).unknown_tail = face.unknown_tail;
    }
  }
  return result;
}
std::vector<FaceSelection> face_components(const Mesh &mesh,
                                           const FaceSelection &excluded) {
  validate(mesh, excluded);
  const auto adjacent = face_adjacency(mesh);
  std::vector<bool> visited(mesh.triangle_pool().extent());
  std::vector<FaceSelection> result;
  for (unsigned seed = 0; seed < visited.size(); ++seed) {
    if (visited[seed] || excluded.count(seed) ||
        !live(mesh.triangle_pool().record(seed).reference_count))
      continue;
    FaceSelection component{seed};
    visited[seed] = true;
    std::vector<unsigned> queue{seed};
    for (std::size_t index = 0; index < queue.size(); ++index)
      for (auto neighbor : adjacent[queue[index]])
        if (neighbor != UINT_MAX && !visited[neighbor] &&
            !excluded.count(neighbor)) {
          visited[neighbor] = true;
          component.insert(neighbor);
          queue.push_back(neighbor);
        }
    result.push_back(std::move(component));
  }
  return result;
}

std::vector<std::unique_ptr<Mesh>>
partition_faces(const Mesh &source, const std::vector<FaceSelection> &parts) {
  if (parts.empty())
    throw std::invalid_argument("A mesh partition requires at least one part");
  FaceSelection assigned;
  for (const auto &part : parts) {
    validate(source, part);
    for (auto face : part)
      if (!assigned.insert(face).second)
        throw std::invalid_argument("Mesh partitions overlap");
  }
  if (assigned.size() != source.triangle_pool().state().live_count)
    throw std::invalid_argument("Mesh partition omits faces");
  std::vector<bool> referenced(source.vertex_pool().extent());
  for (auto face : assigned)
    for (auto vertex : source.triangle_pool().record(face).vertices)
      referenced[vertex] = true;
  std::vector<std::unique_ptr<Mesh>> result;
  for (std::size_t index = 0; index < parts.size(); ++index) {
    auto mesh = std::make_unique<Mesh>();
    std::set<unsigned> vertices;
    for (auto face : parts[index]) {
      const auto &triangle = source.triangle_pool().record(face);
      vertices.insert(triangle.vertices.begin(), triangle.vertices.end());
    }
    if (index == 0)
      for (unsigned id = 0; id < referenced.size(); ++id)
        if (!referenced[id] &&
            live(source.vertex_pool().record(id).reference_count))
          vertices.insert(id);
    std::map<unsigned, unsigned> ids;
    for (auto id : vertices) {
      const auto &vertex = source.vertex_pool().record(id);
      auto added =
          mesh->append_vertex(vertex.position.data(), vertex.normal.data());
      ids[id] = added;
      auto &copy = mesh->vertex_pool().record(added);
      copy.auxiliary = vertex.auxiliary;
      copy.flags = vertex.flags;
    }
    for (auto id : parts[index]) {
      const auto &face = source.triangle_pool().record(id);
      auto added = mesh->append_triangle(ids.at(face.vertices[0]),
                                         ids.at(face.vertices[1]),
                                         ids.at(face.vertices[2]));
      mesh->triangle_pool().record(added).unknown_tail = face.unknown_tail;
    }
    result.push_back(std::move(mesh));
  }
  return result;
}

FaceSelection grow_selection(const Mesh &mesh, const FaceSelection &selected) {
  validate(mesh, selected);
  const auto adjacent = face_adjacency(mesh);
  FaceSelection result = selected;
  for (auto id : selected)
    for (auto neighbor : adjacent[id])
      if (neighbor != UINT_MAX)
        result.insert(neighbor);
  return result;
}
FaceSelection shrink_selection(const Mesh &mesh,
                               const FaceSelection &selected) {
  validate(mesh, selected);
  const auto adjacent = face_adjacency(mesh);
  FaceSelection result;
  for (auto id : selected) {
    bool interior = true;
    for (auto neighbor : adjacent[id])
      if (!selected.count(neighbor))
        interior = false;
    if (interior)
      result.insert(id);
  }
  return result;
}
FaceSelection connected_selection(const Mesh &mesh, std::uint32_t seed) {
  FaceSelection result{seed};
  validate(mesh, result);
  const auto adjacent = face_adjacency(mesh);
  std::vector<unsigned> queue{seed};
  for (std::size_t index = 0; index < queue.size(); ++index)
    for (auto neighbor : adjacent[queue[index]])
      if (neighbor != UINT_MAX && result.insert(neighbor).second)
        queue.push_back(neighbor);
  return result;
}
std::unique_ptr<Mesh> smooth_region(const Mesh &mesh,
                                    const FaceSelection &selected,
                                    float strength, unsigned iterations,
                                    bool fix_boundaries) {
  validate(mesh, selected);
  if (!std::isfinite(strength) || strength < 0 || strength > 1 ||
      iterations > 100)
    throw std::invalid_argument("Invalid smoothing parameters");
  const auto incident = incident_faces(mesh);
  std::vector<std::set<unsigned>> neighbors(mesh.vertex_pool().extent());
  std::vector<bool> active(mesh.vertex_pool().extent()),
      boundary(active.size());
  for (auto id : selected)
    for (auto vertex : mesh.triangle_pool().record(id).vertices)
      active[vertex] = true;
  for (unsigned id = 0; id < mesh.edge_pool().extent(); ++id) {
    const auto &edge = mesh.edge_pool().record(id);
    if (!live(edge.reference_count))
      continue;
    auto a = edge.vertices[0], b = edge.vertices[1];
    neighbors[a].insert(b);
    neighbors[b].insert(a);
    if (edge.triangles[1] == UINT_MAX)
      boundary[a] = boundary[b] = true;
  }
  if (fix_boundaries)
    for (unsigned id = 0; id < active.size(); ++id) {
      for (auto face : incident[id])
        if (!selected.count(face))
          boundary[id] = true;
      if (boundary[id])
        active[id] = false;
    }
  // Double-buffered uniform Laplacian updates avoid vertex-order dependence.
  std::vector<std::array<float, 3>> positions(active.size()), next;
  for (unsigned id = 0; id < positions.size(); ++id)
    positions[id] = mesh.vertex_pool().record(id).position;
  for (unsigned iteration = 0; iteration < iterations; ++iteration) {
    next = positions;
    for (unsigned id = 0; id < active.size(); ++id)
      if (active[id] && !neighbors[id].empty()) {
        for (unsigned axis = 0; axis < 3; ++axis) {
          double sum = 0;
          for (auto neighbor : neighbors[id])
            sum += positions[neighbor][axis];
          next[id][axis] = float(
              positions[id][axis] +
              strength * (sum / neighbors[id].size() - positions[id][axis]));
          if (!std::isfinite(next[id][axis]))
            throw std::runtime_error(
                "Smoothing produced a non-finite position");
        }
      }
    positions.swap(next);
  }
  for (unsigned id = 0; id < mesh.triangle_pool().extent(); ++id) {
    const auto &face = mesh.triangle_pool().record(id);
    if (!live(face.reference_count))
      continue;
    auto cross = [&](bool edited) {
      std::array<double, 3> edgeA{}, edgeB{}, normal{};
      const auto &a =
          edited ? positions[face.vertices[0]]
                 : mesh.vertex_pool().record(face.vertices[0]).position;
      const auto &b =
          edited ? positions[face.vertices[1]]
                 : mesh.vertex_pool().record(face.vertices[1]).position;
      const auto &c =
          edited ? positions[face.vertices[2]]
                 : mesh.vertex_pool().record(face.vertices[2]).position;
      for (unsigned axis = 0; axis < 3; ++axis) {
        edgeA[axis] = double(b[axis]) - a[axis];
        edgeB[axis] = double(c[axis]) - a[axis];
      }
      for (unsigned axis = 0; axis < 3; ++axis)
        normal[axis] = edgeA[(axis + 1) % 3] * edgeB[(axis + 2) % 3] -
                       edgeA[(axis + 2) % 3] * edgeB[(axis + 1) % 3];
      return normal;
    };
    auto before = cross(false), after = cross(true);
    double oldArea = 0, newArea = 0, alignment = 0;
    for (unsigned axis = 0; axis < 3; ++axis) {
      oldArea += before[axis] * before[axis];
      newArea += after[axis] * after[axis];
      alignment += before[axis] * after[axis];
    }
    if (oldArea > 0 && (newArea <= oldArea * 1e-16 || alignment <= 0))
      throw std::runtime_error("Smoothing would collapse or invert a face. "
                               "Reduce strength or iterations.");
  }
  const auto adjacent = face_adjacency(mesh);
  FaceSelection visited;
  for (unsigned seed = 0; seed < mesh.triangle_pool().extent(); ++seed) {
    if (!live(mesh.triangle_pool().record(seed).reference_count) ||
        visited.count(seed))
      continue;
    std::vector<unsigned> component{seed};
    visited.insert(seed);
    bool closed = true;
    for (std::size_t index = 0; index < component.size(); ++index) {
      for (auto neighbor : adjacent[component[index]]) {
        if (neighbor == UINT_MAX)
          closed = false;
        else if (visited.insert(neighbor).second)
          component.push_back(neighbor);
      }
    }
    if (!closed)
      continue;
    auto anchor = mesh.vertex_pool()
                      .record(mesh.triangle_pool().record(seed).vertices[0])
                      .position;
    auto signedVolume = [&](bool edited) {
      double volume = 0;
      for (auto faceId : component) {
        const auto &face = mesh.triangle_pool().record(faceId).vertices;
        std::array<std::array<double, 3>, 3> vertices{};
        for (unsigned corner = 0; corner < 3; ++corner) {
          const auto &point =
              edited ? positions[face[corner]]
                     : mesh.vertex_pool().record(face[corner]).position;
          for (unsigned axis = 0; axis < 3; ++axis)
            vertices[corner][axis] = double(point[axis]) - anchor[axis];
        }
        for (unsigned axis = 0; axis < 3; ++axis)
          volume += vertices[0][axis] *
                    (vertices[1][(axis + 1) % 3] * vertices[2][(axis + 2) % 3] -
                     vertices[1][(axis + 2) % 3] * vertices[2][(axis + 1) % 3]);
      }
      return volume / 6;
    };
    double before = signedVolume(false), after = signedVolume(true);
    if (before != 0 &&
        (before * after <= 0 || std::abs(after) <= std::abs(before) * 1e-12))
      throw std::runtime_error("Smoothing would collapse or reverse a closed "
                               "component. Reduce strength or iterations.");
  }
  auto result = copy_mesh(mesh);
  unsigned output = 0;
  for (unsigned id = 0; id < positions.size(); ++id)
    if (live(mesh.vertex_pool().record(id).reference_count)) {
      auto &vertex = result->vertex_pool().record(output++);
      vertex.position = positions[id];
      if (!active[id])
        continue;
      std::array<double, 3> normal{};
      for (auto faceId : incident[id]) {
        const auto &face = mesh.triangle_pool().record(faceId).vertices;
        const auto &a = positions[face[0]];
        const auto &b = positions[face[1]];
        const auto &c = positions[face[2]];
        for (unsigned axis = 0; axis < 3; ++axis)
          normal[axis] += (double(b[(axis + 1) % 3]) - a[(axis + 1) % 3]) *
                              (double(c[(axis + 2) % 3]) - a[(axis + 2) % 3]) -
                          (double(b[(axis + 2) % 3]) - a[(axis + 2) % 3]) *
                              (double(c[(axis + 1) % 3]) - a[(axis + 1) % 3]);
      }
      double length = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] +
                                normal[2] * normal[2]);
      if (length > 0 && std::isfinite(length))
        for (unsigned axis = 0; axis < 3; ++axis)
          vertex.normal[axis] = float(normal[axis] / length);
    }
  return result;
}
std::unique_ptr<Mesh> weld_exact(const Mesh &mesh) {
  StlSoup soup;
  std::map<unsigned, unsigned> vertices;
  for (unsigned id = 0; id < mesh.vertex_pool().extent(); ++id) {
    const auto &vertex = mesh.vertex_pool().record(id);
    if (!live(vertex.reference_count))
      continue;
    vertices[id] = soup.positions.size();
    soup.positions.push_back(
        {vertex.position[0], vertex.position[1], vertex.position[2]});
  }
  soup.has_colors = true;
  for (unsigned id = 0; id < mesh.triangle_pool().extent(); ++id) {
    const auto &triangle = mesh.triangle_pool().record(id);
    if (!live(triangle.reference_count))
      continue;
    StlSoupFace face;
    face.color = {0, 0, 0, 1};
    for (unsigned corner = 0; corner < 3; ++corner) {
      auto vertex = triangle.vertices[corner];
      face.vertices[corner] = vertices.at(vertex);
      for (unsigned channel = 0; channel < 3; ++channel)
        face.color[channel] +=
            mesh.vertex_pool().record(vertex).auxiliary[channel] / 3.f;
    }
    soup.faces.push_back(face);
  }
  return convert_stl_soup(soup, StlVertexMerge::Exact);
}
} // namespace meshmixer::recovered
