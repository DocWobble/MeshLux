#pragma once
#include "solid.hpp"
namespace meshmixer::recovered {
struct EscapeHole {
  std::array<float,3> center{}, direction{0,0,-1}; // Surface point and inward axis.
  double radius = 1, depth = 5;
};
struct HollowOptions {
  double wall_thickness = 2;
  unsigned solid_accuracy = 128, mesh_density = 128;
  std::size_t maximum_field_samples = 4000000, maximum_triangles = 1000000;
  std::vector<EscapeHole> holes;
  std::function<bool()> cancelled;
};
struct HollowResult {
  std::unique_ptr<Mesh> mesh;
  double source_volume = 0, cavity_volume = 0;
};
HollowResult hollow_mesh(const Mesh&,const HollowOptions&);
}
