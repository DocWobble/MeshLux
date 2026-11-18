#include "inspection.hpp"
#include "mesh_fixtures.hpp"
#include "mesh_io.hpp"
#include "original_solid_scene.hpp"
#include "solid.hpp"
#include <iostream>
using namespace meshmixer::recovered;
int main(int argc, char **argv) {
  if (argc != 2 && argc != 3)
    return 2;
  try {
    original_test::Image image(argv[1]);
    unsigned cases = 0, corrected = 0;
    for (bool distance : {true, false})
      for (unsigned resolution :
           (argc == 3 ? std::vector<unsigned>{64}
                      : std::vector<unsigned>{13, 21, 16}))
        for (float offset : (argc == 3 ? std::vector<float>{0}
                                       : std::vector<float>{0, .07f, -.07f})) {
          if ((resolution == 16 && offset != 0) || (!distance && offset != 0))
            continue;
          unsigned density = argc == 3 ? 64 : resolution == 16 ? 16 : 17;
          auto source = resolution == 16
                            ? fixtures::cube(3, 0, 0, 2)
                            : fixtures::cube(.31f, -.27f, .17f, 1.7f);
          if (argc == 3) {
            auto imported = read_mesh_file(argv[2]);
            if (imported.size() != 1)
              throw std::runtime_error("Expected one input mesh");
            source = weld_exact(*imported[0].mesh);
            // Compare the field/extractor on identical prepared input. This
            // explicitly does not compare the unrecovered original hole
            // patcher.
            for (;;) {
              auto diagnosis = inspect_mesh(*source);
              if (!diagnosis.boundary_count)
                break;
              auto boundary = std::find_if(
                  diagnosis.findings.begin(), diagnosis.findings.end(),
                  [](const auto &f) {
                    return f.kind == FindingKind::Boundary && f.closed;
                  });
              if (boundary == diagnosis.findings.end())
                throw std::runtime_error("Open fixture boundary walk");
              double extent = 0;
              for (unsigned a = 0; a < 3; ++a)
                extent = std::max(extent,
                                  diagnosis.maximum[a] - diagnosis.minimum[a]);
              source = fill_planar_boundary(*source, boundary->vertices,
                                            extent * 1e-5);
              std::cout << "Fixture planar boundary prepared identically for "
                           "both cores\n";
            }
          }
          original_test::Mesh originalSource(image);
          for (unsigned id = 0; id < source->vertex_pool().extent(); ++id)
            originalSource.vertex(
                source->vertex_pool().record(id).position.data());
          std::vector<std::array<SolidPoint, 3>> triangles;
          for (unsigned id = 0; id < source->triangle_pool().extent(); ++id) {
            const auto &f = source->triangle_pool().record(id).vertices;
            originalSource.triangle(f[0], f[1], f[2]);
            triangles.push_back({source->vertex_pool().record(f[0]).position,
                                 source->vertex_pool().record(f[1]).position,
                                 source->vertex_pool().record(f[2]).position});
          }
          auto bounds = inspect_mesh(*source);
          std::array<float, 6> box;
          for (unsigned a = 0; a < 3; ++a) {
            box[a] = float(bounds.minimum[a]);
            box[a + 3] = float(bounds.maximum[a]);
          }
          solid_test::OriginalSolidScene original(image, triangles);
          auto field = original.driver(box, resolution, density, offset,
                                       distance, -1, 1);
          auto geometry = original.extract(originalSource, field, offset,
                                           density, distance);
          Mesh referenceRaw;
          for (const auto &p : geometry.vertices)
            referenceRaw.append_vertex(p.data());
          for (const auto &f : geometry.triangles)
            referenceRaw.append_triangle(f[0], f[1], f[2]);
          auto reference = weld_exact(referenceRaw);
          auto referenceReport = inspect_mesh(*reference);
          std::cout << "Original core: "
                    << reference->triangle_pool().state().live_count
                    << " faces, " << referenceReport.components
                    << " components, volume " << referenceReport.signed_volume
                    << std::endl;
          SolidOptions options;
          options.solid_type = distance ? SolidType::Accurate : SolidType::Fast;
          options.solid_accuracy = resolution;
          options.mesh_density = density;
          options.offset_distance = offset;
          auto native = make_solid(*source, options);
          if (resolution == 16) {
            ++corrected;
            if (!geometry.triangles.empty())
              throw std::runtime_error(
                  "Original exact-contact failure fixture changed");
            auto report = inspect_mesh(*native);
            if (!report.volume_reliable ||
                // Twelve rounded edges, length 2, with a one-cell-square
                // cross-section bound at h = 2/16. Also require convergence
                // below.
                std::abs(report.signed_volume - 8) >
                    (distance ? 12 * 2 * std::pow(2. / 16, 2)
                              : 24 * (2. / 16)) ||
                report.minimum[0] < (distance ? 2.99 : 2.85) ||
                report.maximum[0] > (distance ? 5.01 : 5.15))
              throw std::runtime_error(
                  "Native exact-contact/shared-edge correction failed");
            options.solid_accuracy = options.mesh_density = 32;
            auto refined = make_solid(*source, options);
            auto refinedReport = inspect_mesh(*refined);
            if (!refinedReport.volume_reliable ||
                std::abs(refinedReport.signed_volume - 8) >=
                    std::abs(report.signed_volume - 8))
              throw std::runtime_error(
                  "Exact-contact refinement failed to converge");
          } else {

            if (reference->vertex_pool().extent() !=
                    native->vertex_pool().extent() ||
                reference->triangle_pool().extent() !=
                    native->triangle_pool().extent())
              throw std::runtime_error(
                  "Original/native complete field+extraction counts differ");
            for (unsigned id = 0; id < native->vertex_pool().extent(); ++id)
              if (reference->vertex_pool().record(id).position !=
                  native->vertex_pool().record(id).position)
                throw std::runtime_error(
                    "Original/native complete operation vertex bits differ");
            for (unsigned id = 0; id < native->triangle_pool().extent(); ++id)
              if (reference->triangle_pool().record(id).vertices !=
                  native->triangle_pool().record(id).vertices)
                throw std::runtime_error("Original/native complete operation "
                                         "triangle order differs");
          }
          ++cases;
          for (void *p : original_test::allocations)
            std::free(p);
          original_test::allocations.clear();
        }
    std::cout << cases - corrected
              << " original/native operations match geometry bits and order; "
              << corrected
              << " original seed failures corrected and refinement checked\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
