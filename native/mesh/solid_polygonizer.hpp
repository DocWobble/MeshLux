#pragma once
#include "solid_raster.hpp"
#include <vector>
namespace meshmixer::recovered {
using SolidCubeLoops = std::vector<std::vector<unsigned>>;
// Ordered crossing-edge loops recovered from original 0x140746210.
std::array<SolidCubeLoops, 256> solid_cube_topology();
using SolidFieldQuery = std::function<float(const SolidPoint &)>;
// Original edge convergence 0x140745360. Endpoint values are already shifted
// by isovalue. The callback returns the unshifted scalar field.
SolidPoint solid_edge_root(const SolidPoint &, const SolidPoint &, float, float,
                           float isovalue, int iterations,
                           const SolidFieldQuery &);
} // namespace meshmixer::recovered
