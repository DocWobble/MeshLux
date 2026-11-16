#pragma once
#include "remesh.hpp"
namespace meshmixer::recovered {
struct ZipperOptions {
  double maximum_edge_length = 1;
  double tolerance = .001;
  unsigned iterations = 100;
  std::size_t maximum_triangles = 1000000;
  std::function<bool()> cancelled;
};
std::unique_ptr<Mesh> zipper_meshes(const Mesh &first, const Mesh &second,
                                    const Mesh &first_surface,
                                    const Mesh &second_surface,
                                    const ZipperOptions &);
} // namespace meshmixer::recovered
