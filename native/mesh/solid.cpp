#include "solid.hpp"
#include "inspection.hpp"
#include "solid_blocky.hpp"
#include "solid_boundary.hpp"
#include "solid_driver.hpp"
#include "solid_octree.hpp"
#include "solid_polygonizer.hpp"
#include "solid_relax.hpp"
#include "solid_remesh.hpp"
#include "solid_sharp.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
namespace meshmixer::recovered {
std::unique_ptr<Mesh> make_solid(const Mesh &source,
                                 const SolidOptions &options) {
  auto cancel = [&] {
    if (options.cancelled && options.cancelled())
      throw std::runtime_error("Make Solid cancelled");
  };
  cancel();
  if (options.solid_accuracy < 8 || options.solid_accuracy > 256 ||
      options.mesh_density < 8 || options.mesh_density > 256 ||
      !std::isfinite(options.offset_distance) ||
      !std::isfinite(options.minimum_thickness) ||
      options.minimum_thickness < 0 || !options.maximum_thickness_samples ||
      !options.maximum_field_samples || !options.maximum_triangles)
    throw std::invalid_argument("Invalid Make Solid parameters");
  if (options.solid_type != SolidType::Accurate &&
      options.solid_type != SolidType::Fast &&
      options.solid_type != SolidType::Blocky &&
      options.solid_type != SolidType::Sharp)
    throw std::invalid_argument("Unsupported Solid Type");
  const bool distance = options.solid_type == SolidType::Accurate;
  if (!distance && options.offset_distance != 0)
    throw std::invalid_argument("Offset Distance requires Accurate Solid Type");
  if (!distance && options.minimum_thickness != 0)
    throw std::invalid_argument("Min Thickness requires Accurate Solid Type");
  auto report = inspect_mesh(source);
  if (!report.has_bounds || report.nonfinite_faces ||
      !source.triangle_pool().state().live_count)
    throw std::invalid_argument("Make Solid requires finite surface triangles");
  double extent = 0, coordinateScale = 0;
  for (unsigned a = 0; a < 3; ++a) {
    extent = std::max(extent, report.maximum[a] - report.minimum[a]);
    coordinateScale = std::max({coordinateScale, std::abs(report.minimum[a]),
                                std::abs(report.maximum[a])});
  }
  if (!(extent > 0))
    throw std::invalid_argument("Make Solid input has no spatial extent");
  if (8 * std::numeric_limits<float>::epsilon() * coordinateScale >
      extent / options.solid_accuracy * .1)
    throw std::invalid_argument(
        "Coordinates exceed the requested solid precision; move the object "
        "nearer the origin or lower Solid Accuracy");
  // Recovered queries handle degenerate candidates without tearing the input.
  // Welding an already indexed open mesh would discard its imported normals,
  // which the original mode-1 boundary placement uses. Weld only actual seams.
  bool has_seams = false;
  if (report.boundary_count) {
    std::set<SolidPoint> positions;
    for (unsigned id = 0; id < source.vertex_pool().extent(); ++id)
      if (vertex_slot_is_live(source.view(), id) &&
          !positions.insert(source.vertex_pool().record(id).position).second) {
        has_seams = true;
        break;
      }
  }
  auto clean = has_seams ? weld_exact(source) : copy_mesh(source);
  if (inspect_mesh(*clean).boundary_count)
    clean = solid_prepare_boundaries(*clean, options.maximum_triangles,
                                     options.cancelled);
  cancel();
  // Keep the recovered kernels in a useful numerical range for tiny-unit
  // inputs. Ordinary inputs keep their original float coordinates and
  // arithmetic.
  float scale =
      extent / options.solid_accuracy < 1e-5 ? float(1. / extent) : 1.f;
  if (scale != 1)
    for (unsigned id = 0; id < clean->vertex_pool().extent(); ++id)
      for (float &v : clean->vertex_pool().record(id).position)
        v *= scale;
  auto boundsReport = inspect_mesh(*clean);
  std::array<float, 6> bounds;
  for (unsigned a = 0; a < 3; ++a) {
    bounds[a] = float(boundsReport.minimum[a]);
    bounds[a + 3] = float(boundsReport.maximum[a]);
  }
  float offset = float(options.offset_distance * scale);
  auto policy =
      solid_driver_grid(bounds, options.solid_accuracy, options.mesh_density,
                        offset, distance, -1.f, 1.f, true);
  size_t samples = 1;
  for (int n : policy.layout.dimensions) {
    if (n <= 0 || size_t(n) > options.maximum_field_samples / samples)
      throw std::runtime_error("Make Solid field sample budget exceeded");
    samples *= n;
  }
  std::vector<std::array<SolidPoint, 3>> triangles;
  for (unsigned id = 0; id < clean->triangle_pool().extent(); ++id) {
    const auto &face = clean->triangle_pool().record(id);
    if (!triangle_slot_is_live(clean->view(), id))
      continue;
    std::array<SolidPoint, 3> t;
    for (unsigned v = 0; v < 3; ++v)
      t[v] = clean->vertex_pool().record(face.vertices[v]).position;
    triangles.push_back(t);
  }
  SolidQueryTree tree(triangles);
  cancel();
  std::vector<SolidPoint> normals;
  std::vector<SolidDoubleTriangle> doubleTriangles;
  for (const auto &t : triangles) {
    normals.push_back(solid_triangle_normal(t));
    SolidDoubleTriangle d;
    for (unsigned v = 0; v < 3; ++v)
      for (unsigned a = 0; a < 3; ++a)
        d[v][a] = t[v][a];
    doubleTriangles.push_back(d);
  }
  auto axis = [&](const SolidPoint &point, unsigned a) {
    cancel();
    return tree.axis_hits(point, a);
  };
  auto nearest = [&](const SolidPoint &point) {
    cancel();
    auto hit = tree.nearest(point);
    if (hit.triangle == ~0u)
      throw std::runtime_error(
          "Make Solid nearest-surface query found no usable triangle");
    return hit.point;
  };
  std::vector<SolidDoublePoint> exactNormals;
  for (const auto &triangle : doubleTriangles)
    exactNormals.push_back(solid_triangle_normal(triangle));
  auto crossingAxis = [&](const SolidPoint &point, unsigned a) {
    auto hits = axis(point, a);
    std::vector<SolidRayHit> crossings;
    crossings.reserve(hits.size());
    for (const auto &hit : hits) {
      if (!crossings.empty() && hit.point == crossings.back().point &&
          exactNormals[hit.triangle][a] *
                  exactNormals[crossings.back().triangle][a] >
              0)
        continue;
      crossings.push_back(hit);
    }
    return crossings;
  };
  // Per-operation CRT-compatible stream, isolated from other tools/threads.
  unsigned insideRandomState = 1;
  auto insideRandom = [&] {
    insideRandomState = insideRandomState * 214013u + 2531011u;
    return (insideRandomState >> 16) & 32767u;
  };
  auto inside = [&](const SolidPoint &point, unsigned rays, unsigned mode) {
    return solid_classify_inside(
        point, rays, mode, crossingAxis,
        [&](const SolidPoint &p, const SolidPoint &d) {
          cancel();
          return tree.directed_hits(p, d);
        },
        {}, [&](unsigned id) { return doubleTriangles.at(id); }, insideRandom);
  };
  auto field = solid_rasterize_rays(
      policy.layout, policy.band, policy.compute_band, axis,
      [&](unsigned id) { return normals.at(id); }, nearest, inside);
  cancel();
  if (options.minimum_thickness > 0) {
    float requested = float(options.minimum_thickness * scale);
    if (!std::isfinite(requested))
      throw std::invalid_argument("Unrepresentable Min Thickness");
    float radius = std::max(requested, policy.layout.cell_size) * .5f;
    float stampRadius = std::max(radius, policy.layout.cell_size * .75f);
    float inward = solid_sharp_edge_lengths(*clean).minimum * .25f;
    auto surfaceSamples = solid_sample_surface(
        triangles, radius * .1f, 50, options.maximum_thickness_samples,
        insideRandom, options.cancelled, true, radius);
    if (surfaceSamples.size() == options.maximum_thickness_samples)
      throw std::runtime_error("Make Solid thickness sample budget exceeded");
    std::vector<SolidThicknessMeasurement> candidates;
    for (const auto &sample : surfaceSamples) {
      cancel();
      auto p = sample.point;
      for (unsigned a = 0; a < 3; ++a)
        p[a] = p[a] - normals.at(sample.triangle)[a] * inward;
      if (inside(p, 4, 0))
        candidates.push_back({p, inward});
    }
    insideRandomState = 0x12a9ecebu;
    insideRandom();
    for (auto &candidate : candidates) {
      cancel();
      candidate =
          solid_measure_thickness(candidate.center, radius, 30, nearest);
    }
    for (const auto &candidate : candidates) {
      cancel();
      if (candidate.distance > .001f && candidate.distance < radius * .95f &&
          inside(candidate.center, 4, 0))
        solid_stamp_thickness_sphere(policy.layout, field, candidate.center,
                                     stampRadius, policy.band.radius);
    }
  }
  SolidPolygonizerMesh extracted;
  if (options.solid_type == SolidType::Blocky) {
    SolidExtractionLimits limits{options.maximum_field_samples,
                                 options.maximum_triangles, options.cancelled};
    extracted = solid_blocky(policy.layout, field, limits);
  } else {
    std::array<float, 6> extractionBounds;
    for (unsigned a = 0; a < 3; ++a) {
      extractionBounds[a] = policy.layout.origin[a];
      extractionBounds[a + 3] =
          float(policy.layout.dimensions[a]) * policy.layout.cell_size +
          policy.layout.origin[a];
    }
    auto layout =
        solid_polygonizer_layout(extractionBounds, options.mesh_density);
    size_t cells = 1;
    for (unsigned a = 0; a < 3; ++a) {
      size_t n = size_t(layout.maximum_cell[a] - layout.minimum_cell[a]) + 1;
      if (n > options.maximum_field_samples / cells)
        throw std::runtime_error(
            "Make Solid extraction sample budget exceeded");
      cells *= n;
    }
    auto value = [&](const SolidPoint &point) {
      cancel();
      return solid_grid_value(policy.layout, field, point);
    };
    auto gradient = [&](const SolidPoint &point) {
      return SolidFieldGradient{
          solid_grid_gradient(policy.layout, field, point),
          value(point) - offset};
    };
    auto seeds = solid_surface_seeds(*clean, distance ? offset : 0.f);
    // Strict sign brackets cannot start on an exactly represented isosurface.
    // Retry only these contacts from the original positive gradient step.
    auto originalSeeds = seeds;
    for (const auto &seed : originalSeeds)
      if (value(seed) - offset == 0.f) {
        auto g = solid_grid_gradient(policy.layout, field, seed);
        float length =
            float(std::sqrt(double((g[0] * g[0] + g[1] * g[1]) + g[2] * g[2])));
        if (length > 1e-6f) {
          SolidPoint shifted;
          float inverse = 1.f / length, step = layout.cell_size / 1.1f;
          for (unsigned a = 0; a < 3; ++a)
            shifted[a] = (g[a] * inverse) * step + seed[a];
          seeds.push_back(shifted);
        }
      }

    SolidExtractionLimits limits{options.maximum_field_samples,
                                 options.maximum_triangles, options.cancelled,
                                 true};
    // Wrapper flips during emission and reverses the finished mesh: the two
    // orientation reversals cancel. Keep the original ordered final triangles.
    extracted = solid_polygonize(layout, seeds, offset, 10, value, gradient,
                                 false, limits);
    if (extracted.triangles.empty()) {
      // Occupancy plateaus can leave every original surface seed with zero
      // gradient. Visit adjacent cells directly only after original bracketing
      // fails completely; ordinary original traversal/order stays unchanged.
      std::vector<SolidCellIndex> starts;
      for (const auto &seed : originalSeeds) {
        auto cell = solid_polygonizer_cell(layout, seed);
        for (int z = -1; z <= 1; ++z)
          for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x)
              starts.push_back({cell[0] + x, cell[1] + y, cell[2] + z});
      }
      extracted = solid_polygonize_cells(layout, starts, offset, 10, value,
                                         false, limits);
    }
  }
  cancel();
  auto result = std::make_unique<Mesh>();
  for (const auto &p : extracted.vertices) {
    result->append_vertex(p.data());
  }
  for (const auto &f : extracted.triangles)
    result->append_triangle(f[0], f[1], f[2]);
  if (options.solid_type != SolidType::Blocky) {
    SolidPoint step;
    for (unsigned a = 0; a < 3; ++a)
      step[a] = ((float(policy.layout.dimensions[a]) * policy.layout.cell_size +
                  policy.layout.origin[a]) -
                 policy.layout.origin[a]) /
                float(options.mesh_density);
    float threshold = .5f * ((step[1] + step[0] + step[2]) / 3.f);
    result = solid_cull_short_edges(*result, threshold, options.cancelled);
  }
  if (options.solid_type == SolidType::Fast) {
    solid_uniform_relax(*result, 3, .3f, options.cancelled);
    for (unsigned id = 0; id < result->vertex_pool().extent(); ++id) {
      cancel();
      if (!vertex_slot_is_live(result->view(), id))
        continue;
      auto &position = result->vertex_pool().record(id).position;
      position = nearest(position);
    }
  }
  if (options.solid_type == SolidType::Sharp) {
    SolidSharpSurface surface(triangles);
    auto refined = solid_sharp_finish(
        *result, [&](const SolidPoint &p) { return surface(p); },
        options.maximum_triangles, options.cancelled);
    result = std::move(refined.mesh);
  }
  if (scale != 1)
    for (unsigned id = 0; id < result->vertex_pool().extent(); ++id)
      for (float &v : result->vertex_pool().record(id).position)
        v /= scale;
  // Validate the actual float positions that STL consumers will weld.
  result = weld_exact(*result);
  if (options.solid_type == SolidType::Sharp)
    result = solid_strip_collapsed_shells(*result);
  auto after = inspect_mesh(*result);
  if (after.volume_reliable && after.signed_volume > 0 &&
      !after.isolated_vertices)
    return result;
  throw std::runtime_error(
      "Make Solid produced no valid solid: volume " +
      std::to_string(after.signed_volume) + " faces " +
      std::to_string(result->triangle_pool().state().live_count) +
      " boundaries " + std::to_string(after.boundary_count) + " degenerate " +
      std::to_string(after.degenerate_faces) + " winding " +
      std::to_string(after.winding_edges) + " nonmanifold edges " +
      std::to_string(after.nonmanifold_edges) + " nonmanifold vertices " +
      std::to_string(after.nonmanifold_vertices) + " duplicate faces " +
      std::to_string(after.duplicate_faces) + " isolated vertices " +
      std::to_string(after.isolated_vertices) +
      "; increase Solid Accuracy or Mesh Density");
}
} // namespace meshmixer::recovered
