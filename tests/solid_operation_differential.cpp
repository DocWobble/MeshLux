#include "inspection.hpp"
#include "mesh_fixtures.hpp"
#include "mesh_io.hpp"
#include "original_solid_scene.hpp"
#include "original_windows_tls.hpp"
#include "solid.hpp"
#include "solid_blocky.hpp"
#include "solid_driver.hpp"
#include "solid_remesh.hpp"
#include <chrono>
#include <iostream>
using namespace meshmixer::recovered;
double __attribute__((ms_abi)) remesh_atan(double x) { return std::atan(x); }
float __attribute__((ms_abi)) remesh_cos(float x) { return std::cos(x); }
double __attribute__((ms_abi)) remesh_acos(double x) { return std::acos(x); }
double __attribute__((ms_abi)) remesh_sin(double x) { return std::sin(x); }
double __attribute__((ms_abi)) remesh_cos_double(double x) {
  return std::cos(x);
}
void __attribute__((ms_abi)) remesh_notify() {}
void *__attribute__((ms_abi)) remesh_warning(void *s, const char *m) {
  std::cerr << m << '\n';
  return s;
}
void *__attribute__((ms_abi)) remesh_manipulator(void *s, void *) { return s; }
int main(int argc, char **argv) {
  if (argc != 2 && argc != 3 && argc != 4)
    return 2;
  try {
    bool sharp = argc >= 3 && std::string(argv[2]) == "--sharp";
    bool asset = sharp ? argc == 4 : argc == 3;
    if (argc == 4 && !sharp)
      return 2;
    original_test::Image image(argv[1]);
    static float nan = std::numeric_limits<float>::quiet_NaN();
    if (sharp) {
      image.bind_import("_FNan", &nan);
      image.bind_import("atan", &remesh_atan);
      image.bind_import("cosf", &remesh_cos);
      image.bind_import("acos", &remesh_acos);
      image.bind_import("sin", &remesh_sin);
      image.bind_import("cos", &remesh_cos_double);
      image.bind_import("DeleteCriticalSection", &solid_test::critical);
      image.replace_platform_helper(0xacbbc0, &remesh_notify);
      using Init = void(__attribute__((ms_abi)) *)();
      image.function<Init>(0x11180)();
      image.function<Init>(0x10f60)();
    }
    image.replace_platform_helper(0x0cde70, &remesh_warning);
    image.bind_import("??6?$basic_ostream@DU?$char_traits@D@std@@@std@@"
                      "QEAAAEAV01@P6AAEAV01@AEAV01@@Z@Z",
                      &remesh_manipulator);
    original_test::WindowsTls tls;
    unsigned cases = 0, corrected = 0;
    for (SolidType type :
         (sharp ? std::vector<SolidType>{SolidType::Sharp}
                : std::vector<SolidType>{SolidType::Accurate, SolidType::Fast,
                                         SolidType::Blocky}))
      for (unsigned resolution : (sharp && asset ? std::vector<unsigned>{32}
                                  : sharp        ? std::vector<unsigned>{13, 21}
                                  : asset        ? std::vector<unsigned>{64}
                                          : std::vector<unsigned>{13, 21, 16}))
        for (float offset :
             ((sharp || asset) ? std::vector<float>{0}
                               : std::vector<float>{0, .07f, -.07f})) {
          if ((resolution == 16 && offset != 0) ||
              (type != SolidType::Accurate && offset != 0))
            continue;
          bool distance = type == SolidType::Accurate;
          unsigned density = sharp              ? (asset ? 16 : 9)
                             : asset            ? 64
                             : resolution == 16 ? 16
                                                : 17;
          auto source = resolution == 16
                            ? fixtures::cube(3, 0, 0, 2)
                            : fixtures::cube(.31f, -.27f, .17f, 1.7f);
          if (asset) {
            auto imported = read_mesh_file(sharp ? argv[3] : argv[2]);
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
          auto geometry = type == SolidType::Blocky
                              ? original.blocky(field)
                              : original.extract(originalSource, field, offset,
                                                 density, distance);
          auto nativePost = std::make_unique<Mesh>();
          for (const auto &p : geometry.vertices)
            nativePost->append_vertex(p.data());
          for (const auto &f : geometry.triangles)
            nativePost->append_triangle(f[0], f[1], f[2]);
          original_test::Mesh post(image);
          for (const auto &p : geometry.vertices)
            post.vertex(p.data());
          for (const auto &f : geometry.triangles)
            post.triangle(f[0], f[1], f[2]);
          if (type != SolidType::Blocky && !geometry.triangles.empty()) {
            SolidPoint step;
            for (unsigned a = 0; a < 3; ++a)
              step[a] =
                  ((float(field.layout.dimensions[a]) * field.layout.cell_size +
                    field.layout.origin[a]) -
                   field.layout.origin[a]) /
                  float(density);
            float threshold = .5f * ((step[1] + step[0] + step[2]) / 3.f);
            original.cull(post, threshold);
            nativePost = solid_cull_short_edges(*nativePost, threshold);
          }
          if (type == SolidType::Fast && !geometry.triangles.empty())
            original.smooth_project(post);
          auto capture = [&]() {
            auto mesh = std::make_unique<Mesh>();
            const auto &v =
                *reinterpret_cast<const VertexStorageHeader *>(post.data());
            std::map<unsigned, unsigned> ids;
            for (unsigned id = 0; id < vertex_storage_extent(v); ++id)
              if (vertex_slot_is_live(v, id)) {
                float p[3], n[3];
                read_vertex(v, id, p, n);
                ids[id] = mesh->append_vertex(p, n);
              }
            for (unsigned id = 0; id < triangle_storage_extent(v); ++id)
              if (triangle_slot_is_live(v, id)) {
                unsigned f[3];
                read_triangle(v, id, f);
                mesh->append_triangle(ids.at(f[0]), ids.at(f[1]), ids.at(f[2]));
              }
            return mesh;
          };
          auto referenceRaw = capture();
          std::unique_ptr<Mesh> sharpRaw;
          if (sharp) {
            SolidSharpSurface surface(triangles);
            auto native_start = std::chrono::steady_clock::now();
            sharpRaw =
                solid_sharp_finish(*nativePost, [&](const SolidPoint &p) {
                  return surface(p);
                }).mesh;
            auto native_seconds =
                std::chrono::duration<double>(std::chrono::steady_clock::now() -
                                              native_start)
                    .count();
            auto original_start = std::chrono::steady_clock::now();
            original.sharp_finish(post);
            auto original_seconds =
                std::chrono::duration<double>(std::chrono::steady_clock::now() -
                                              original_start)
                    .count();
            std::cout << "Sharp post-extraction timing (private-copy "
                         "preparation included): input "
                      << geometry.vertices.size() << " vertices "
                      << geometry.triangles.size() << " faces; original "
                      << original_seconds << " s; native " << native_seconds
                      << " s\n";
            referenceRaw = capture();
          }
          auto canonical = [](const Mesh &mesh) {
            std::vector<std::array<SolidPoint, 3>> faces;
            auto view = mesh.view();
            for (unsigned id = 0; id < mesh.triangle_pool().extent(); ++id) {
              if (!triangle_slot_is_live(view, id))
                continue;
              auto f = mesh.triangle_pool().record(id).vertices;
              std::array<SolidPoint, 3> t;
              for (unsigned i = 0; i < 3; ++i)
                t[i] = mesh.vertex_pool().record(f[i]).position;
              auto best = t;
              for (unsigned i = 0; i < 2; ++i) {
                std::rotate(t.begin(), t.begin() + 1, t.end());
                best = std::min(best, t);
              }
              faces.push_back(best);
            }
            std::sort(faces.begin(), faces.end());
            return faces;
          };
          if (sharp && canonical(*sharpRaw) != canonical(*referenceRaw))
            throw std::runtime_error(
                "Sharp raw original/native oriented geometry differs");
          auto reference = weld_exact(*referenceRaw);
          if (sharp)
            reference = solid_strip_collapsed_shells(*reference);
          auto referenceReport = inspect_mesh(*reference);
          std::cout << "Original stage result: "
                    << reference->triangle_pool().state().live_count
                    << " faces, " << referenceReport.components
                    << " components, volume " << referenceReport.signed_volume
                    << std::endl;
          SolidOptions options;
          options.solid_type = type;
          options.solid_accuracy = resolution;
          options.mesh_density = density;
          options.offset_distance = offset;
          std::unique_ptr<Mesh> native;
          if (type == SolidType::Blocky && !referenceReport.volume_reliable) {
            // Keep original invalid voxel topology visible in the comparison;
            // production must reject it rather than weaken its solid contract.
            auto policy = solid_driver_grid(box, resolution, density, 0, false,
                                            -1, 1, true);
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
            auto axis = [&](const SolidPoint &p, unsigned a) {
              return tree.axis_hits(p, a);
            };
            auto inside = [&](const SolidPoint &p, unsigned n, unsigned mode) {
              return solid_classify_inside(
                  p, n, mode, axis, {}, {},
                  [&](unsigned id) { return doubles.at(id); }, {});
            };
            auto values = solid_rasterize_rays(
                policy.layout, policy.band, false, axis,
                [&](unsigned id) { return normals.at(id); },
                [&](const SolidPoint &p) { return tree.nearest(p).point; },
                inside);
            if (values != field.values)
              throw std::runtime_error(
                  "Blocky original/native field bits differ");
            auto raw = solid_blocky(policy.layout, values);
            Mesh candidate;
            for (const auto &p : raw.vertices)
              candidate.append_vertex(p.data());
            for (const auto &f : raw.triangles)
              candidate.append_triangle(f[0], f[1], f[2]);
            native = weld_exact(candidate);
            bool rejected = false;
            try {
              make_solid(*source, options);
            } catch (const std::runtime_error &e) {
              rejected = std::string(e.what()).find("nonmanifold edges") !=
                         std::string::npos;
            }
            if (!rejected)
              throw std::runtime_error(
                  "Invalid Blocky result was not rejected");
            std::cout << "Original Blocky has "
                      << referenceReport.nonmanifold_edges
                      << " nonmanifold edges; native core compared and "
                         "production rejection verified\n";
          } else
            native = make_solid(*source, options);
          if (resolution == 16 && type != SolidType::Blocky) {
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
            if (sharp) {
              if (canonical(*reference) != canonical(*native))
                throw std::runtime_error("Sharp oriented geometry bits differ");
            } else {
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
          }
          if (sharp && !referenceReport.volume_reliable)
            throw std::runtime_error("Sharp reference is not a valid solid");
          ++cases;
          for (void *p : original_test::allocations)
            std::free(p);
          original_test::allocations.clear();
        }
    std::cout
        << cases - corrected
        << (sharp
                ? " original/native operations match oriented geometry bits; "
                : " original/native operations match geometry bits and order; ")
        << corrected
        << " original seed failures corrected and refinement checked\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
