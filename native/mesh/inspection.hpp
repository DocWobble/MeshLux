#pragma once
#include "editing.hpp"
#include <array>
#include <vector>
namespace meshmixer::recovered {
enum class FindingKind {
  Boundary,
  NonManifoldEdge,
  NonManifoldVertex,
  DegenerateFace,
  NonFiniteFace,
  DuplicateFace,
  InconsistentWinding,
  Component,
  IsolatedVertex
};
struct MeshFinding {
  FindingKind kind;
  std::vector<unsigned> vertices;
  FaceSelection faces;
  bool closed = false;
};
struct MeshInspection {
  std::vector<MeshFinding> findings;
  std::array<double, 3> minimum{}, maximum{};
  double surface_area = 0, signed_volume = 0;
  std::size_t boundary_count = 0, nonmanifold_edges = 0,
              nonmanifold_vertices = 0;
  std::size_t degenerate_faces = 0, nonfinite_faces = 0, duplicate_faces = 0,
              winding_edges = 0, components = 0, isolated_vertices = 0;
  bool has_bounds = false, volume_reliable = false;
};
using InspectionTransform = std::array<double, 16>;
inline constexpr InspectionTransform identity_inspection_transform = {
    1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
MeshInspection inspect_mesh(const Mesh &, const InspectionTransform &transform =
                                              identity_inspection_transform);
// New MeshLux planar patcher. It preserves existing positions and fills one
// simple, closed boundary, rejecting invalid topology and unsupported geometry.
std::unique_ptr<Mesh>
fill_planar_boundary(const Mesh &, const std::vector<unsigned> &vertices,
                     double max_deviation);
} // namespace meshmixer::recovered
