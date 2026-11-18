#pragma once
#include "mesh.hpp"
#include <functional>
namespace meshmixer::recovered {
// Uniform, boundary-locked simultaneous relaxation from 0x14075ea60/75f470.
void solid_uniform_relax(Mesh &, unsigned iterations, float strength,
                         const std::function<bool()> &cancelled = {});
} // namespace meshmixer::recovered
