#pragma once
#include "editing.hpp"
#include <functional>
namespace meshmixer::recovered {
enum class SolidType { Accurate, Fast, Blocky, Sharp };
struct SolidOptions {
  SolidType solid_type = SolidType::Accurate;
  unsigned solid_accuracy = 64;
  unsigned mesh_density = 64;
  double offset_distance = 0;
  double minimum_thickness = 0;
  unsigned maximum_thickness_samples = 1000000;
  std::size_t maximum_field_samples = 4000000;
  std::size_t maximum_triangles = 1000000;
  std::function<bool()> cancelled;
};
// Recovered original octree/raycast occupancy or distance field and seeded
// polygonizer. Input is immutable; general original boundary patching and
// remaining mode/ postprocessing semantics are still under reconstruction.
std::unique_ptr<Mesh> make_solid(const Mesh &, const SolidOptions &);
} // namespace meshmixer::recovered
