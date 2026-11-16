#include "spatial.hpp"
#include "mesh_fixtures.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace meshmixer::recovered;
void require(bool value, const char *message) {
  if (!value)
    throw std::runtime_error(message);
}
int main() {
  try {
    auto cube = fixtures::cube();
    MeshSpatial spatial(*cube);
    require(std::abs(spatial.winding_number({.5, .5, .5}, 0) - 1) < 1e-12,
            "Exact interior winding is incorrect");
    require(std::abs(spatial.winding_number({2, .5, .5}, 0)) < 1e-12,
            "Exact exterior winding is incorrect");
    for (unsigned i = 0; i < 50; ++i) {
      SpatialPoint p{.11 + i * .061, .23 + i * .023, .37 - i * .017};
      require(
          std::abs(spatial.winding_number(p) - spatial.winding_number(p, 0)) <
              .03,
          "Hierarchical winding differs materially from exact solid angles");
    }
    require(spatial.side({.5, .5, .5}, 1e-8) == SurfaceSide::Inside,
            "Cube inside classification failed");
    require(spatial.side({1, 1, 1}, 1e-8) == SurfaceSide::OnSurface,
            "Cube boundary classification failed");
    require(spatial.side({2, .5, .5}, 1e-8) == SurfaceSide::Outside,
            "Cube outside classification failed");
    auto nearest = spatial.nearest({2, .5, .5});
    require(nearest.point == SpatialPoint{1, .5, .5} &&
                nearest.squared_distance == 1,
            "Cube nearest surface query failed");
    auto far = fixtures::cube(3);
    auto overlap = fixtures::cube(.5);
    require(spatial.intersections(MeshSpatial(*far)).first.empty(),
            "Disjoint cube intersection is nonempty");
    auto crossing = spatial.intersections(MeshSpatial(*overlap));
    require(!crossing.first.empty() && !crossing.second.empty(),
            "Intersecting cube faces were missed");
    Mesh first, second;
    for (auto p :
         std::array<std::array<float, 3>, 3>{{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}})
      first.append_vertex(p.data());
    first.append_triangle(0, 1, 2);
    for (auto p :
         std::array<std::array<float, 3>, 3>{{{1, 1, 0}, {2, 1, 0}, {1, 2, 0}}})
      second.append_vertex(p.data());
    second.append_triangle(0, 1, 2);
    require(MeshSpatial(first).intersections(MeshSpatial(second)).first.empty(),
            "Coplanar disjoint triangles overlapped");
    second.vertex_pool().record(0).position = {0, 0, 0};
    require(
        !MeshSpatial(first).intersections(MeshSpatial(second)).first.empty(),
        "Coplanar point contact was missed");
    auto translated = fixtures::cube(1000000, 1000000, 1000000);
    require(MeshSpatial(*translated)
                    .side({1000000.5, 1000000.5, 1000000.5}, 1e-8) ==
                SurfaceSide::Inside,
            "Translated containment is unstable");
    auto tiny = fixtures::cube(0, 0, 0, 1e-6f);
    require(MeshSpatial(*tiny).side({5e-7, 5e-7, 5e-7}, 1e-12) ==
                SurfaceSide::Inside,
            "Small-scale containment is unstable");
    bool cancelled = false;
    try {
      spatial.intersections(MeshSpatial(*overlap), 0, [] { return true; });
    } catch (const std::runtime_error &) {
      cancelled = true;
    }
    require(cancelled, "Spatial cancellation was ignored");
    Mesh empty;
    require(MeshSpatial(empty).side({0, 0, 0}, 0) == SurfaceSide::Outside,
            "Empty surface containment failed");
    std::cout << "Spatial nearest point, classification, coplanarity, "
                 "translation, scale and cancellation passed\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
