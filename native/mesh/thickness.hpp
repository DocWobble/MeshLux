#pragma once
#include "inspection.hpp"
#include "spatial.hpp"
namespace meshmixer::recovered {
struct ThicknessOptions {
  double threshold = 1, sample_spacing = 1;
  std::size_t maximum_samples = 1000000;
  InspectionTransform transform = identity_inspection_transform;
  std::function<bool()> cancelled;
};
struct FaceThickness {
  unsigned face = 0, opposing_face = UINT32_MAX;
  std::size_t samples = 0, unresolved = 0;
  double minimum = std::numeric_limits<double>::infinity(), maximum = 0;
  bool threshold_ambiguous = false;
  SpatialPoint origin{}, direction{}, opposite{}; // Ray for this face's minimum.
};
struct ThicknessReport {
  std::vector<FaceThickness> faces;
  FaceSelection thin_faces, unresolved_faces;
  std::size_t samples = 0, unresolved_samples = 0;
  double minimum = std::numeric_limits<double>::infinity(), maximum = 0;
  double comparison_tolerance = 0;
};
// Sampled inward normal chords through material, not a continuous minimum bound.
ThicknessReport measure_wall_thickness(const Mesh&,const ThicknessOptions&);
}
