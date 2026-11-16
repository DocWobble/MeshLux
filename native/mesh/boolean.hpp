#pragma once
#include "zipper.hpp"
namespace meshmixer::recovered {
enum class BooleanOperation { Union, Intersection, Difference };
struct BooleanOptions {
  // Retain the published adaptive path for open surfaces and direct
  // comparisons.
  bool adaptive_only = false;
  double maximum_edge_length = 1;
  double tolerance = .001;
  unsigned refinement_levels = 5;
  unsigned zipper_iterations = 200;
  std::size_t maximum_triangles = 1000000;
  std::function<bool()> cancelled;
};
std::unique_ptr<Mesh> mesh_boolean(const Mesh &, const Mesh &, BooleanOperation,
                                   const BooleanOptions &);
} // namespace meshmixer::recovered
