#include "editing.hpp"
#include "inspection.hpp"
#include "mesh_fixtures.hpp"
#include "solid_sharp.hpp"
#include <iostream>
using namespace meshmixer::recovered;
int main() {
  try {
    auto cube = fixtures::cube();
    Mesh pair;
    float a[3] = {3, 0, 0}, b[3] = {4, 0, 0}, c[3] = {3, 1, 0};
    pair.append_vertex(a);
    pair.append_vertex(b);
    pair.append_vertex(c);
    pair.append_triangle(0, 1, 2);
    pair.append_triangle(0, 2, 1);
    auto combined = combine_meshes({cube.get(), &pair});
    auto clean = solid_strip_collapsed_shells(*combined);
    auto report = inspect_mesh(*clean);
    if (clean->vertex_pool().extent() != 8 ||
        clean->triangle_pool().extent() != 12 || !report.volume_reliable ||
        report.signed_volume != inspect_mesh(*cube).signed_volume)
      throw std::runtime_error(
          "Collapsed shell cleanup altered volume or retained shell");
    for (unsigned i = 0; i < 8; ++i)
      if (clean->vertex_pool().record(i).position !=
          cube->vertex_pool().record(i).position)
        throw std::runtime_error("Valid component positions changed");
    auto sheet = copy_mesh(pair, {1});
    if (solid_strip_collapsed_shells(*sheet)->triangle_pool().extent() != 1)
      throw std::runtime_error("An open sheet was removed");
    pair.append_triangle(0, 1, 2);
    if (solid_strip_collapsed_shells(pair)->triangle_pool().extent() != 3)
      throw std::runtime_error(
          "Attached duplicate faces were silently removed");
    std::cout << "Only isolated opposite-face collapsed shells removed\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
