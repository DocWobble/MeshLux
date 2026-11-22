#pragma once
#include "boolean.hpp"
namespace manifold {
class Manifold;
}
namespace meshmixer::recovered {
manifold::Manifold solid_from_mesh(const Mesh &,const BooleanOptions &);
std::unique_ptr<Mesh> closed_mesh_boolean(const Mesh &, const Mesh &,
                                          BooleanOperation,
                                          const BooleanOptions &);
std::unique_ptr<Mesh> mesh_from_solid(const manifold::Manifold &,
                                      const BooleanOptions &);
} // namespace meshmixer::recovered
