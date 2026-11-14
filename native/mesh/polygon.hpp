#pragma once
#include <array>
#include <vector>
namespace meshmixer::recovered {
struct PolygonTriangulation {
  std::vector<std::array<unsigned, 3>> triangles;
  std::array<double, 3> origin{}, normal{};
  unsigned dropped_axis = 0;
};
PolygonTriangulation
triangulate_polygon(const std::vector<std::array<double, 3>> &points,
                    double max_deviation);
} // namespace meshmixer::recovered
