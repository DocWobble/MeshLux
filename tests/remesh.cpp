#include "remesh.hpp"
#include "inspection.hpp"
#include "stl.hpp"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace meshmixer::recovered;
void require(bool value, const char *message) {
  if (!value)
    throw std::runtime_error(message);
}
FaceSelection all(const Mesh &mesh) {
  FaceSelection result;
  for (unsigned i = 0; i < mesh.triangle_pool().extent(); ++i)
    result.insert(i);
  return result;
}
int main(int argc, char **argv) {
  try {
    Mesh quad;
    for (const auto &p : std::vector<std::array<float, 3>>{
             {0, 0, 0}, {3, 0, 0}, {2, 1, 0}, {0, 1, 0}})
      quad.append_vertex(p.data());
    quad.append_triangle(0, 1, 3);
    quad.append_triangle(1, 2, 3);
    RemeshOptions options;
    options.maximum_edge_length = 10;
    options.iterations = 1;
    auto flipped = remesh_region(quad, all(quad), options);
    require(flipped.flips == 1 && flipped.splits == 0 && flipped.collapses == 0,
            "Flip-to-shorter did not replace long diagonal");
    require(std::abs(inspect_mesh(*flipped.mesh).surface_area - 2.5) < 1e-12,
            "Flip changed planar area");
    Mesh grid;
    const float x[] = {0, 1, 2, 2.01f, 3, 4, 5, 6, 7};
    for (unsigned y = 0; y < 9; ++y)
      for (unsigned i = 0; i < 9; ++i) {
        float p[] = {x[i], float(y), 0};
        grid.append_vertex(p);
      }
    FaceSelection region;
    for (unsigned y = 0; y < 8; ++y)
      for (unsigned i = 0; i < 8; ++i) {
        auto a = y * 9 + i;
        grid.append_triangle(a, a + 1, a + 10);
        grid.append_triangle(a, a + 10, a + 9);
      }
    options.maximum_edge_length = .8;
    options.iterations = 3;
    options.smoothing_alpha = .02;
    auto result = remesh_region(grid, all(grid), options);
    auto report = inspect_mesh(*result.mesh);
    require(result.splits > 0 && result.collapses > 0 && result.moved > 0,
            "Remeshing did not exercise split/collapse/smoothing");
    require(report.components == 1 && report.boundary_count == 1 &&
                !report.nonmanifold_edges && !report.degenerate_faces,
            "Remeshing changed planar topology");
    require(std::abs(report.surface_area - 56) < 1e-5,
            "Remeshing changed planar surface area");
    for (unsigned id = 0; id < result.mesh->vertex_pool().extent(); ++id)
      require(result.mesh->vertex_pool().record(id).position[2] == 0,
              "Reprojection left original plane");
    require(grid.vertex_pool().state().live_count == 81 &&
                grid.triangle_pool().state().live_count == 128,
            "Remeshing mutated input");
    // Remesh a strict interior patch. Every unselected oriented face remains
    // exact.
    region = {54, 55, 56, 57, 70, 71, 72, 73};
    auto partial = remesh_region(grid, region, options);
    using Facet = std::array<std::array<float, 3>, 3>;
    auto outside = [](const Mesh &mesh, const FaceSelection &selected) {
      std::multiset<Facet> facets;
      for (unsigned id = 0; id < mesh.triangle_pool().extent(); ++id)
        if (!selected.count(id)) {
          const auto &f = mesh.triangle_pool().record(id);
          Facet p;
          for (unsigned k = 0; k < 3; ++k)
            p[k] = mesh.vertex_pool().record(f.vertices[k]).position;
          facets.insert(p);
        }
      return facets;
    };
    require(outside(grid, region) == outside(*partial.mesh, partial.region),
            "Remeshing changed unselected geometry");
    for (const auto &bad : std::vector<RemeshOptions>{[] {
                                                        RemeshOptions o;
                                                        o.maximum_edge_length =
                                                            0;
                                                        return o;
                                                      }(),
                                                      [] {
                                                        RemeshOptions o;
                                                        o.maximum_triangles = 1;
                                                        return o;
                                                      }()}) {
      bool rejected = false;
      try {
        remesh_region(grid, all(grid), bad);
      } catch (const std::invalid_argument &) {
        rejected = true;
      }
      require(rejected, "Invalid remesh parameters accepted");
    }
    unsigned cancellationChecks = 0;
    options.cancelled = [&] { return ++cancellationChecks > 50; };
    bool cancelled = false;
    try {
      remesh_region(grid, all(grid), options);
    } catch (const std::runtime_error &) {
      cancelled = true;
    }
    require(cancelled, "Remesh cancellation was ignored");
    options.cancelled = {};
    options.maximum_triangles = 128;
    bool budget = false;
    try {
      remesh_region(grid, all(grid), options);
    } catch (const std::runtime_error &) {
      budget = true;
    }
    require(budget, "Remesh triangle budget was ignored");
    auto damaged = copy_mesh(quad);
    damaged->append_triangle(0, 1, 3);
    options.maximum_triangles = 1000;
    bool invalidTopology = false;
    try {
      remesh_region(*damaged, all(*damaged), options);
    } catch (const std::invalid_argument &) {
      invalidTopology = true;
    }
    require(invalidTopology, "Duplicate-face input was accepted for remeshing");
    if (argc > 1) {
      std::filesystem::create_directories(argv[1]);
      std::ofstream output(std::filesystem::path(argv[1]) /
                               "plane-remeshed.stl",
                           std::ios::binary);
      write_binary_stl(output, {result.mesh.get()});
    }
    std::cout << "Remesh split/collapse/flip/smoothing, surface projection, "
                 "topology, selection scope, budget and cancellation passed\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
