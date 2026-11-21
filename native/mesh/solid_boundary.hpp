#pragma once
#include "mesh.hpp"
#include <functional>
namespace meshmixer::recovered {
// Original Make Solid preparation: reversed centroid fan, five fixed-rim
// uniform remesh passes, then shortest-neighbor interior contraction.
// Works on a private copy and preserves existing surface positions.
std::unique_ptr<Mesh>
solid_prepare_boundaries(const Mesh &, std::size_t maximum_triangles,
                         const std::function<bool()> &cancelled = {});
} // namespace meshmixer::recovered
