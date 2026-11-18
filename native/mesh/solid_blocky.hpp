#pragma once
#include "solid_polygonizer.hpp"
namespace meshmixer::recovered {
// Original 0x140747f90 with Make Solid's strict negative-to-positive predicate.
SolidPolygonizerMesh solid_blocky(const SolidGridLayout &,
                                  const std::vector<float> &,
                                  const SolidExtractionLimits &limits = {});
} // namespace meshmixer::recovered
