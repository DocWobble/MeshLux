#pragma once
#include "editing.hpp"
#include <functional>
namespace meshmixer::recovered {
struct RemeshOptions {
  double maximum_edge_length = 1;
  unsigned iterations = 5;
  bool preserve_boundary = true;
  bool allow_feature_splits = false;
  bool project_feature_curves = false;
  double smoothing_alpha = 0;
  double feature_angle_degrees = 45;
  std::size_t maximum_triangles = 1000000;
  std::function<bool()> cancelled;
};
struct RemeshResult {
  std::unique_ptr<Mesh> mesh;
  FaceSelection region;
  std::size_t splits = 0, collapses = 0, flips = 0, moved = 0;
};
// Schmidt and Brochu (2016), sections 3.1 and 3.5. Border and feature
// curves are fixed. The input is immutable and the output owns its geometry.
RemeshResult remesh_region(const Mesh &, const FaceSelection &,
                           const RemeshOptions &,
                           const Mesh *projection_surface = nullptr);
} // namespace meshmixer::recovered
