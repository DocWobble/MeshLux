#pragma once
#include "boolean.hpp"
namespace meshmixer::recovered {
std::unique_ptr<Mesh> closed_mesh_boolean(const Mesh &, const Mesh &,
                                          BooleanOperation,
                                          const BooleanOptions &);
}
