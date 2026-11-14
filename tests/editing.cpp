#include "editing.hpp"
#include "stl_conversion.hpp"
#include <climits>
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace meshmixer::recovered;
void require(bool condition, const char *error) {
  if (!condition)
    throw std::runtime_error(error);
}
std::multiset<std::array<float, 9>> orientedFacets(const Mesh &mesh) {
  std::multiset<std::array<float, 9>> result;
  for (unsigned id = 0; id < mesh.triangle_pool().extent(); ++id) {
    const auto &face = mesh.triangle_pool().record(id);
    if (face.reference_count <= 0 || face.reference_count == INT_MAX)
      continue;
    std::array<float, 9> values;
    for (unsigned corner = 0; corner < 3; ++corner)
      for (unsigned axis = 0; axis < 3; ++axis)
        values[corner * 3 + axis] =
            mesh.vertex_pool().record(face.vertices[corner]).position[axis];
    result.insert(values);
  }
  return result;
}
int main() {
  Mesh grid;
  for (unsigned y = 0; y < 5; ++y)
    for (unsigned x = 0; x < 5; ++x) {
      float position[] = {float(x), float(y), x == 2 && y == 2 ? 1.f : 0.f};
      grid.append_vertex(position);
    }
  FaceSelection region;
  for (unsigned y = 0; y < 4; ++y)
    for (unsigned x = 0; x < 4; ++x) {
      auto a = y * 5 + x;
      auto first = grid.append_triangle(a, a + 1, a + 6);
      auto second = grid.append_triangle(a, a + 6, a + 5);
      if (x >= 1 && x <= 2 && y >= 1 && y <= 2) {
        region.insert(first);
        region.insert(second);
      }
    }
  auto smooth = smooth_region(grid, region, .25f, 1, true);
  require(smooth->vertex_pool().record(12).position[2] == .75f,
          "Laplacian update differs from expected center height");
  require(grid.vertex_pool().record(12).position[2] == 1,
          "Smoothing changed input mesh");
  for (unsigned id = 0; id < 25; ++id)
    if (id != 12) {
      require(smooth->vertex_pool().record(id).position ==
                  grid.vertex_pool().record(id).position,
              "Smoothing moved a locked or unselected vertex");
      require(smooth->vertex_pool().record(id).auxiliary ==
                  grid.vertex_pool().record(id).auxiliary,
              "Smoothing changed unselected attributes");
    }
  require(grow_selection(grid, {10}).size() == 4,
          "Face growth is not one edge ring");
  require(shrink_selection(grid, region).size() < region.size(),
          "Selection shrink did not remove boundary ring");
  require(connected_selection(grid, 0).size() == 32,
          "Connected selection missed a grid face");
  Mesh bowtie;
  for (auto p : {std::array<float, 3>{0, 0, 0},
                 {1, 0, 0},
                 {0, 1, 0},
                 {-1, 0, 0},
                 {0, -1, 0}})
    bowtie.append_vertex(p.data());
  bowtie.append_triangle(0, 1, 2);
  bowtie.append_triangle(0, 3, 4);
  require(connected_selection(bowtie, 0).size() == 1,
          "Connected selection crossed a bowtie vertex");
  StlSoup soup;
  const std::array<std::array<double, 3>, 4> points = {
      {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  for (auto face :
       {std::array<unsigned, 3>{0, 2, 1}, {0, 1, 3}, {1, 2, 3}, {0, 3, 2}}) {
    StlSoupFace expanded;
    for (unsigned corner = 0; corner < 3; ++corner) {
      expanded.vertices[corner] = soup.positions.size();
      soup.positions.push_back(points[face[corner]]);
    }
    soup.faces.push_back(expanded);
  }
  auto unwelded = convert_stl_soup(soup, StlVertexMerge::None);
  require(connected_selection(*unwelded, 0).size() == 1,
          "Unwelded faces unexpectedly connected");
  auto welded = weld_exact(*unwelded);
  require(welded->vertex_pool().state().live_count == 4 &&
              welded->triangle_pool().state().live_count == 4,
          "Exact weld changed tetrahedron counts");
  require(welded->boundary_edge_ids().empty(),
          "Exact weld left tetrahedron open");
  require(connected_selection(*welded, 0).size() == 4,
          "Welded component incomplete");
  auto erased = copy_mesh(*welded, {0});
  require(erased->triangle_pool().state().live_count == 3 &&
              erased->boundary_edge_ids().size() == 3,
          "Erasing face did not create expected boundary");
  auto empty = copy_mesh(*welded, {0, 1, 2, 3});
  require(empty->triangle_pool().state().live_count == 0 &&
              empty->vertex_pool().state().live_count == 0,
          "Erasing all faces retained orphan vertices");
  bool rejected = false;
  try {
    smooth_region(*welded, {0, 1, 2, 3}, .75f, 1, true);
  } catch (const std::runtime_error &) {
    rejected = true;
  }
  require(rejected, "Collapsing smoothing parameters were accepted");
  rejected = false;
  try {
    smooth_region(*welded, {0, 1, 2, 3}, .9f, 1, true);
  } catch (const std::runtime_error &) {
    rejected = true;
  }
  require(rejected, "Closed-component inversion was accepted");
  rejected = false;
  try {
    grow_selection(*welded, {99});
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  require(rejected, "Invalid selection was accepted");
  auto components = face_components(*welded);
  require(components.size() == 1 && components[0].size() == 4,
          "Closed tetrahedron shell partition differs");
  auto partition = partition_faces(*welded, {{0}, {1, 2, 3}});
  require(partition.size() == 2 &&
              partition[0]->triangle_pool().state().live_count == 1 &&
              partition[1]->triangle_pool().state().live_count == 3,
          "Region partition lost faces");
  require(partition[0]->vertex_pool().state().live_count == 3 &&
              partition[1]->vertex_pool().state().live_count == 4,
          "Partition did not split shared boundary vertices");
  auto partitionFacets = orientedFacets(*partition[0]);
  const auto otherFacets = orientedFacets(*partition[1]);
  partitionFacets.insert(otherFacets.begin(), otherFacets.end());
  require(partitionFacets == orientedFacets(*welded),
          "Partition changed winding or face coordinates");
  for (const auto &invalid : std::vector<std::vector<FaceSelection>>{
           {}, {{0}, {0, 1, 2, 3}}, {{0}, {1, 2}}, {{0, 1, 2, 99}}}) {
    bool invalidRejected = false;
    try {
      partition_faces(*welded, invalid);
    } catch (const std::invalid_argument &) {
      invalidRejected = true;
    }
    require(invalidRejected, "Invalid partition was accepted");
  }
  Mesh shells;
  for (unsigned i = 0; i < 8; ++i) {
    float position[] = {float(i), float(i % 2), float(i % 3)};
    auto id = shells.append_vertex(position);
    shells.vertex_pool().record(id).flags = 123 + i;
    shells.vertex_pool().record(id).auxiliary = {.1f, .2f, .3f, .4f};
  }
  shells.append_triangle(0, 1, 2);
  shells.append_triangle(
      0, 3, 4); // Vertex-only contact remains two edge-connected shells.
  shells.append_triangle(5, 6, 7);
  float orphan[] = {42, 43, 44};
  shells.append_vertex(orphan);
  shells.triangle_pool().record(1).unknown_tail[0] = std::byte{37};
  auto shellParts = face_components(shells);
  require(shellParts.size() == 3, "Vertex-only contact merged shells");
  auto separated = partition_faces(shells, shellParts);
  require(separated[0]->vertex_pool().state().live_count == 4 &&
              separated[1]->vertex_pool().state().live_count == 3,
          "Shell partition dropped isolated vertices or retained unrelated "
          "vertices");
  require(separated[1]->vertex_pool().record(0).flags == 123 &&
              separated[1]->vertex_pool().record(0).auxiliary ==
                  shells.vertex_pool().record(0).auxiliary &&
              separated[1]->triangle_pool().record(0).unknown_tail[0] ==
                  std::byte{37},
          "Partition lost mesh attributes");
  std::cout << "Local smoothing boundaries, component selection, weld, erase "
               "and collapse rejection passed\n";
}
