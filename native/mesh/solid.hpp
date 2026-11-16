#pragma once
#include "editing.hpp"
#include <functional>
namespace meshmixer::recovered {
struct SolidOptions {
  unsigned solid_accuracy = 64;
  unsigned mesh_density = 64;
  double offset_distance = 0;
  std::size_t maximum_field_samples = 4000000;
  std::size_t maximum_triangles = 1000000;
  std::function<bool()> cancelled;
};
// Generalized winding classification, sampled signed-distance field and
// isosurface extraction. Input is immutable, including damaged/open surfaces.
std::unique_ptr<Mesh> make_solid(const Mesh &, const SolidOptions &);
} // namespace meshmixer::recovered
