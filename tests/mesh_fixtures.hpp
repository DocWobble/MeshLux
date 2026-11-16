#pragma once
#include "mesh.hpp"
#include <array>
#include <cmath>
namespace fixtures {
inline std::unique_ptr<meshmixer::recovered::Mesh>
cube(float x = 0, float y = 0, float z = 0, float size = 1) {
  auto mesh = std::make_unique<meshmixer::recovered::Mesh>();
  for (const auto &p :
       std::array<std::array<float, 3>, 8>{{{x, y, z},
                                            {x + size, y, z},
                                            {x + size, y + size, z},
                                            {x, y + size, z},
                                            {x, y, z + size},
                                            {x + size, y, z + size},
                                            {x + size, y + size, z + size},
                                            {x, y + size, z + size}}})
    mesh->append_vertex(p.data());
  for (auto f : std::array<std::array<unsigned, 3>, 12>{{{0, 2, 1},
                                                         {0, 3, 2},
                                                         {4, 5, 6},
                                                         {4, 6, 7},
                                                         {0, 1, 5},
                                                         {0, 5, 4},
                                                         {1, 2, 6},
                                                         {1, 6, 5},
                                                         {2, 3, 7},
                                                         {2, 7, 6},
                                                         {3, 0, 4},
                                                         {3, 4, 7}}})
    mesh->append_triangle(f[0], f[1], f[2]);
  return mesh;
}
} // namespace fixtures
