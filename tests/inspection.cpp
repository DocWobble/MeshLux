#include "inspection.hpp"
#include "stl.hpp"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace meshmixer::recovered;
void require(bool value, const char *message) {
  if (!value)
    throw std::runtime_error(message);
}
const MeshFinding &opening(const MeshInspection &report) {
  for (const auto &finding : report.findings)
    if (finding.kind == FindingKind::Boundary && finding.closed)
      return finding;
  throw std::runtime_error("Expected a closed boundary finding");
}
std::unique_ptr<Mesh> prism(const std::vector<std::array<float, 2>> &polygon,
                            float height = 2) {
  auto mesh = std::make_unique<Mesh>();
  for (float z : {0.f, height})
    for (const auto &point : polygon) {
      float position[] = {point[0], point[1], z};
      mesh->append_vertex(position);
    }
  unsigned count = polygon.size();
  for (unsigned i = 0; i < count; ++i) {
    unsigned j = (i + 1) % count;
    mesh->append_triangle(i, j, j + count);
    mesh->append_triangle(i, j + count, i + count);
  }
  return mesh;
}
int main(int argc, char **argv) {
  Mesh tetra;
  for (auto p :
       {std::array<float, 3>{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}})
    tetra.append_vertex(p.data());
  for (auto f :
       {std::array<unsigned, 3>{0, 2, 1}, {0, 1, 3}, {1, 2, 3}, {0, 3, 2}})
    tetra.append_triangle(f[0], f[1], f[2]);
  auto report = inspect_mesh(tetra);
  require(report.volume_reliable && report.components == 1 &&
              report.boundary_count == 0,
          "Closed tetrahedron diagnosis incorrect");
  require(std::abs(report.signed_volume - 1. / 6) < 1e-12,
          "Signed volume incorrect");
  auto transform = identity_inspection_transform;
  transform[0] = transform[5] = transform[10] = 2;
  transform[12] = 10;
  report = inspect_mesh(tetra, transform);
  require(report.minimum[0] == 10 && report.maximum[0] == 12 &&
              std::abs(report.signed_volume - 8. / 6) < 1e-12,
          "Inspection ignored scene transform");
  transform[0] = -2;
  report = inspect_mesh(tetra, transform);
  require(report.minimum[0] == 8 && report.maximum[0] == 10 &&
              std::abs(report.signed_volume - 8. / 6) < 1e-12,
          "Reflected inspection disagrees with export orientation");
  auto damaged = copy_mesh(tetra, {0});
  report = inspect_mesh(*damaged);
  require(report.boundary_count == 1 && !report.volume_reliable,
          "Opening not diagnosed");
  require(opening(report).faces.size() == 3,
          "Boundary finding lost adjacent faces");
  auto repaired =
      fill_planar_boundary(*damaged, opening(report).vertices, 1e-6);
  auto fixed = inspect_mesh(*repaired);
  require(fixed.volume_reliable && fixed.boundary_count == 0 &&
              std::abs(fixed.signed_volume - 1. / 6) < 1e-12,
          "Triangular repair did not restore tetrahedron");
  require(damaged->triangle_pool().state().live_count == 3,
          "Repair modified source mesh");
  auto concave = prism({{0, 0}, {2, 0}, {2, 1}, {1, 1}, {1, 2}, {0, 2}});
  require(inspect_mesh(*concave).boundary_count == 2,
          "Prism did not expose two openings");
  for (unsigned i = 0; i < 2; ++i) {
    auto diagnosis = inspect_mesh(*concave);
    concave = fill_planar_boundary(*concave, opening(diagnosis).vertices, 1e-6);
  }
  auto capped = inspect_mesh(*concave);
  require(capped.volume_reliable && capped.boundary_count == 0 &&
              capped.winding_edges == 0 &&
              std::abs(capped.signed_volume - 6) < 1e-10 &&
              std::abs(capped.surface_area - 22) < 1e-10,
          "Concave planar repair changed volume, area or orientation");
  if (argc > 1) {
    std::filesystem::create_directories(argv[1]);
    std::ofstream output(std::filesystem::path(argv[1]) /
                             "concave-repaired.stl",
                         std::ios::binary);
    write_binary_stl(output, {concave.get()});
    require(bool(output), "Concave repair export failed");
  }
  for (auto scale : {1e-10f, 1.f}) {
    auto square =
        prism({{0, 0}, {scale, 0}, {scale, scale}, {0, scale}}, scale);
    for (unsigned i = 0; i < 2; ++i) {
      auto diagnosis = inspect_mesh(*square);
      square = fill_planar_boundary(*square, opening(diagnosis).vertices,
                                    scale * 1e-5);
    }
    require(inspect_mesh(*square).volume_reliable, "Small-scale patch failed");
  }
  for (unsigned count : {16u, 64u, 257u}) {
    std::vector<std::array<float, 2>> polygon;
    for (unsigned i = 0; i < count; ++i) {
      double angle = 2 * 3.14159265358979323846 * i / count;
      float radius = i % 2 ? 1.f : 2.f;
      polygon.push_back(
          {radius * float(std::cos(angle)), radius * float(std::sin(angle))});
    }
    double area = 0;
    for (unsigned i = 0; i < count; ++i)
      area += double(polygon[i][0]) * polygon[(i + 1) % count][1] -
              double(polygon[(i + 1) % count][0]) * polygon[i][1];
    auto star = prism(polygon);
    for (unsigned side = 0; side < 2; ++side) {
      auto diagnosis = inspect_mesh(*star);
      star = fill_planar_boundary(*star, opening(diagnosis).vertices, 1e-6);
    }
    auto diagnosis = inspect_mesh(*star);
    require(diagnosis.volume_reliable &&
                std::abs(diagnosis.signed_volume - area) < 1e-8 &&
                star->triangle_pool().state().live_count == 4 * count - 4,
            "Concave ear updates produced incorrect topology or volume");
  }
  auto collinear = prism({{0, 0}, {.5f, 0}, {1, 0}, {1, 1}, {0, 1}});
  for (unsigned side = 0; side < 2; ++side) {
    auto diagnosis = inspect_mesh(*collinear);
    collinear =
        fill_planar_boundary(*collinear, opening(diagnosis).vertices, 1e-6);
  }
  require(std::abs(inspect_mesh(*collinear).signed_volume - 2) < 1e-12,
          "Collinear boundary triangulation failed");
  auto warped = prism({{0, 0}, {1, 0}, {1, 1}, {0, 1}});
  auto warpedReport = inspect_mesh(*warped);
  auto boundary = opening(warpedReport).vertices;
  warped->vertex_pool().record(boundary[0]).position[2] += .1f;
  bool rejected = false;
  try {
    fill_planar_boundary(*warped, boundary, 1e-6);
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  require(rejected && warped->triangle_pool().state().live_count == 8,
          "Nonplanar patch accepted or changed input");
  auto nested = prism({{0, 0}, {3, 0}, {3, 3}, {0, 3}});
  auto inner = prism({{1, 1}, {2, 1}, {2, 2}, {1, 2}});
  auto offset = nested->vertex_pool().extent();
  for (unsigned id = 0; id < inner->vertex_pool().extent(); ++id)
    nested->append_vertex(inner->vertex_pool().record(id).position.data());
  for (unsigned id = 0; id < inner->triangle_pool().extent(); ++id) {
    auto v = inner->triangle_pool().record(id).vertices;
    nested->append_triangle(v[0] + offset, v[1] + offset, v[2] + offset);
  }
  auto nestedReport = inspect_mesh(*nested);
  rejected = false;
  try {
    fill_planar_boundary(*nested, opening(nestedReport).vertices, 1e-6);
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  require(rejected, "Planar disk filled across a nested boundary");
  Mesh bowtie;
  for (auto p : {std::array<float, 3>{0, 0, 0},
                 {1, 0, 0},
                 {0, 1, 0},
                 {-1, 0, 0},
                 {0, -1, 0}})
    bowtie.append_vertex(p.data());
  bowtie.append_triangle(0, 1, 2);
  bowtie.append_triangle(0, 3, 4);
  report = inspect_mesh(bowtie);
  require(report.nonmanifold_vertices == 1 && report.components == 2,
          "Bowtie or disconnected components not diagnosed");
  Mesh winding;
  for (auto p :
       {std::array<float, 3>{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}})
    winding.append_vertex(p.data());
  winding.append_triangle(0, 1, 2);
  winding.append_triangle(0, 3, 2);
  require(inspect_mesh(winding).winding_edges == 1, "Winding conflict missed");
  Mesh sheet;
  for (auto p : {std::array<float, 3>{0, 0, 0}, {1, 0, 0}, {0, 1, 0}})
    sheet.append_vertex(p.data());
  sheet.append_triangle(0, 1, 2);
  report = inspect_mesh(sheet);
  rejected = false;
  try {
    fill_planar_boundary(sheet, opening(report).vertices, 1e-6);
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  require(rejected, "Patch duplicated the back of a single sheet");
  sheet.append_triangle(2, 1, 0);
  report = inspect_mesh(sheet);
  require(report.duplicate_faces == 1 && !report.volume_reliable,
          "Duplicate coincident face missed");
  Mesh duplicateSoup;
  for (unsigned repeat = 0; repeat < 2; ++repeat) {
    unsigned offset = duplicateSoup.vertex_pool().extent();
    for (auto p : {std::array<float, 3>{0, 0, 0}, {1, 0, 0}, {0, 1, 0}})
      duplicateSoup.append_vertex(p.data());
    duplicateSoup.append_triangle(offset, offset + 1, offset + 2);
  }
  require(inspect_mesh(duplicateSoup).duplicate_faces == 1,
          "Duplicate unwelded facets missed");
  auto orphaned = copy_mesh(tetra);
  float loose[] = {100, 100, 100};
  orphaned->append_vertex(loose);
  auto orphanReport = inspect_mesh(*orphaned);
  require(orphanReport.isolated_vertices == 1 && orphanReport.maximum[0] == 1,
          "Isolated vertex distorted exported-surface dimensions");
  Mesh degenerate;
  for (auto p : {std::array<float, 3>{0, 0, 0}, {1, 0, 0}, {2, 0, 0}})
    degenerate.append_vertex(p.data());
  degenerate.append_triangle(0, 1, 2);
  require(inspect_mesh(degenerate).degenerate_faces == 1,
          "Degenerate face missed");
  degenerate.vertex_pool().record(0).position[0] =
      std::numeric_limits<float>::quiet_NaN();
  require(inspect_mesh(degenerate).nonfinite_faces == 1,
          "Nonfinite face missed");
  std::cout << "Inspection, transformed metrics, concave planar repairs, scale "
               "and invalid-patch rejection passed\n";
}
