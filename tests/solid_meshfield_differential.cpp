#include "original_solid_scene.hpp"
#include "solid_driver.hpp"
#include <iostream>
using namespace meshmixer::recovered;
std::vector<std::array<SolidPoint, 3>> cube(float scale) {
  std::array<SolidPoint, 8> vertices{{{-1, -1, -1},
                                      {1, -1, -1},
                                      {1, 1, -1},
                                      {-1, 1, -1},
                                      {-1, -1, 1},
                                      {1, -1, 1},
                                      {1, 1, 1},
                                      {-1, 1, 1}}};
  for (auto &p : vertices) {
    p[0] = p[0] * scale + .31f;
    p[1] = p[1] * scale * .7f - .27f;
    p[2] = p[2] * scale * .5f + .17f;
  }
  std::array<std::array<unsigned, 3>, 12> faces{{{0, 2, 1},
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
                                                 {3, 4, 7}}};
  std::vector<std::array<SolidPoint, 3>> result;
  for (const auto &f : faces)
    result.push_back({vertices[f[0]], vertices[f[1]], vertices[f[2]]});
  return result;
}
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    unsigned count = 0, driverCount = 0;
    for (float scale : {.01f, 1.f, 100.f})
      for (unsigned resolution : {8u, 13u, 20u}) {
        auto triangles = cube(scale);
        SolidQueryTree tree(triangles);
        std::vector<SolidPoint> normals;
        std::vector<SolidDoubleTriangle> doubles;
        for (const auto &t : triangles) {
          normals.push_back(solid_triangle_normal(t));
          SolidDoubleTriangle d;
          for (unsigned v = 0; v < 3; ++v)
            for (unsigned a = 0; a < 3; ++a)
              d[v][a] = t[v][a];
          doubles.push_back(d);
        }
        std::array<float, 6> bounds;
        for (unsigned a = 0; a < 3; ++a) {
          bounds[a] = bounds[a + 3] = triangles[0][0][a];
          for (const auto &t : triangles)
            for (const auto &p : t) {
              bounds[a] = std::min(bounds[a], p[a]);
              bounds[a + 3] = std::max(bounds[a + 3], p[a]);
            }
        }
        auto layout = solid_grid_layout(bounds, resolution, 5);
        SolidBandOptions options;
        options.radius = 1;
        options.inside_fill = -1;
        options.outside_fill = 1;
        {
          solid_test::OriginalSolidScene original(image, triangles);
          auto reference = original.raster(layout, options);
          auto axis = [&](const SolidPoint &p, unsigned a) {
            return tree.axis_hits(p, a);
          };
          auto triangle = [&](unsigned id) { return doubles.at(id); };
          auto nearest = [&](const SolidPoint &p) {
            return tree.nearest(p).point;
          };
          auto inside = [&](const SolidPoint &p, unsigned n, unsigned mode) {
            return solid_classify_inside(p, n, mode, axis, {}, {}, triangle,
                                         {});
          };
          auto native = solid_rasterize_rays(
              layout, options, true, axis,
              [&](unsigned id) { return normals.at(id); }, nearest, inside);
          if (reference.size() != native.size() ||
              std::memcmp(reference.data(), native.data(), native.size() * 4)) {
            size_t differences = 0;
            for (size_t i = 0; i < native.size(); ++i)
              if (std::memcmp(&reference[i], &native[i], 4))
                ++differences;
            throw std::runtime_error(
                "Original/native real-mesh field differs in " +
                std::to_string(differences) + " cells at scale " +
                std::to_string(scale) + " resolution " +
                std::to_string(resolution));
          }
        }
        for (unsigned density : {8u, 40u})
          for (float offset : {0.f, .7f * scale, -.7f * scale})
            for (bool distance : {false, true}) {
              solid_test::OriginalSolidScene original(image, triangles);
              auto policy = solid_driver_grid(bounds, resolution, density,
                                              offset, distance, -1, 1, true);
              auto reference = original.driver(bounds, resolution, density,
                                               offset, distance, -1, 1);
              if (std::memcmp(policy.layout.origin.data(),
                              reference.layout.origin.data(), 12) ||
                  std::memcmp(&policy.layout.cell_size,
                              &reference.layout.cell_size, 4) ||
                  policy.layout.dimensions != reference.layout.dimensions ||
                  policy.band.radius != reference.radius)
                throw std::runtime_error(
                    "Original/native driver layout or band policy differs");
              float bandDistance =
                  float(policy.band.radius - 1) * policy.layout.cell_size;
              if (std::memcmp(&bandDistance, &reference.band_distance, 4))
                throw std::runtime_error(
                    "Original/native driver band extent differs");
              auto axis = [&](const SolidPoint &p, unsigned a) {
                return tree.axis_hits(p, a);
              };
              auto triangle = [&](unsigned id) { return doubles.at(id); };
              auto inside = [&](const SolidPoint &p, unsigned n,
                                unsigned mode) {
                return solid_classify_inside(p, n, mode, axis, {}, {}, triangle,
                                             {});
              };
              auto actual = solid_rasterize_rays(
                  policy.layout, policy.band, policy.compute_band, axis,
                  [&](unsigned id) { return normals.at(id); },
                  [&](const SolidPoint &p) { return tree.nearest(p).point; },
                  inside);
              if (reference.values.size() != actual.size() ||
                  std::memcmp(reference.values.data(), actual.data(),
                              actual.size() * 4))
                throw std::runtime_error(
                    "Original/native driver signed-field bits differ");
              ++driverCount;
            }
        for (void *p : original_test::allocations)
          std::free(p);
        original_test::allocations.clear();
        ++count;
      }
    std::cout << count << " real-mesh fields and " << driverCount
              << " original/native driver runs match bit-for-bit "
                 "using recovered octree, intersection, nearest, normals, "
                 "inside voting and band sampling\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
