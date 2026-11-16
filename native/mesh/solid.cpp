#include "solid.hpp"
#include "inspection.hpp"
#include "solid_boolean.hpp"
#include "spatial.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <manifold/manifold.h>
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
      !options.maximum_field_samples || !options.maximum_triangles)
    throw std::invalid_argument("Invalid Make Solid parameters");
  auto report = inspect_mesh(source);
  if (!report.has_bounds || report.nonfinite_faces ||
      !source.triangle_pool().state().live_count)
    throw std::invalid_argument("Make Solid requires finite surface triangles");
  // Degenerate faces have no solid angle. Remove them from the private index,
  // without requiring manifold input or changing the document's source mesh.
  FaceSelection faces;
  for (const auto &finding : report.findings)
    if (finding.kind == FindingKind::DegenerateFace)
      faces.insert(finding.faces.begin(), finding.faces.end());
  auto clean = copy_mesh(source, faces);
  if (!clean->triangle_pool().state().live_count)
    throw std::invalid_argument(
        "Make Solid input has no nondegenerate surface triangles");
  MeshSpatial spatial(*clean);
  double extent = 0;
  for (unsigned k = 0; k < 3; ++k)
    extent = std::max(extent, report.maximum[k] - report.minimum[k]);
  if (!(extent > 0))
    throw std::invalid_argument("Make Solid input has no spatial extent");
  double cell = extent / options.solid_accuracy;
  double edge = extent / options.mesh_density;
  double sourceScale = extent;
  for (unsigned k = 0; k < 3; ++k)
    sourceScale = std::max({sourceScale, std::abs(report.minimum[k]),
                            std::abs(report.maximum[k])});
  if (8 * std::numeric_limits<float>::epsilon() * sourceScale > cell * .1)
    throw std::invalid_argument(
        "Coordinates exceed the requested solid precision; move the object "
        "nearer the origin or lower Solid Accuracy");
  double padding = std::abs(options.offset_distance) + 3 * std::max(cell, edge);
  SpatialPoint low, high, spacing;
  std::array<size_t, 3> size;
  size_t samples = 1;
  for (unsigned k = 0; k < 3; ++k) {
    low[k] = report.minimum[k] - padding;
    high[k] = report.maximum[k] + padding;
    double count = std::ceil((high[k] - low[k]) / cell) + 1;
    if (!std::isfinite(count) || count > options.maximum_field_samples ||
        count < 2 || samples > options.maximum_field_samples / size_t(count))
      throw std::runtime_error("Make Solid field sample budget exceeded");
    size[k] = size_t(count);
    samples *= size[k];
    spacing[k] = (high[k] - low[k]) / (size[k] - 1);
  }
  // Bound the extraction lattice as well as the cached accuracy field.
  double extractionSamples = 1;
  for (unsigned k = 0; k < 3; ++k)
    extractionSamples *= std::ceil((high[k] - low[k]) / edge) + 3;
  if (extractionSamples > options.maximum_field_samples)
    throw std::runtime_error("Make Solid extraction sample budget exceeded");
  std::vector<float> field(samples);
  auto index = [&](size_t x, size_t y, size_t z) {
    return (z * size[1] + y) * size[0] + x;
  };
  for (size_t z = 0; z < size[2]; ++z)
    for (size_t y = 0; y < size[1]; ++y)
      for (size_t x = 0; x < size[0]; ++x) {
        cancel();
        SpatialPoint p{low[0] + x * spacing[0], low[1] + y * spacing[1],
                       low[2] + z * spacing[2]};
        double winding = spatial.winding_number(p);
        // The first-order far-field approximation is insufficient to decide
        // near the classification threshold. Resolve those samples exactly.
        if (std::abs(std::abs(winding) - .5) < .1)
          winding = spatial.winding_number(p, 0);
        double distance = std::sqrt(spatial.nearest(p).squared_distance);
        field[index(x, y, z)] =
            float(std::abs(winding) > .5 ? distance : -distance);
      }
  auto sdf = [&](manifold::vec3 p) {
    cancel();
    size_t base[3];
    double t[3];
    for (unsigned k = 0; k < 3; ++k) {
      double coordinate =
          std::clamp((p[k] - low[k]) / spacing[k], 0., double(size[k] - 1));
      base[k] = std::min(size_t(coordinate), size[k] - 2);
      t[k] = coordinate - base[k];
    }
    double value = 0;
    for (unsigned z = 0; z < 2; ++z)
      for (unsigned y = 0; y < 2; ++y)
        for (unsigned x = 0; x < 2; ++x)
          value += (x ? t[0] : 1 - t[0]) * (y ? t[1] : 1 - t[1]) *
                   (z ? t[2] : 1 - t[2]) *
                   field[index(base[0] + x, base[1] + y, base[2] + z)];
    return value + options.offset_distance;
  };
  double coordinateScale = extent;
  for (unsigned k = 0; k < 3; ++k)
    coordinateScale =
        std::max({coordinateScale, std::abs(low[k]), std::abs(high[k])});
  // The document stores float positions. Collapse features below that storage
  // precision before conversion so distinct double vertices cannot coincide.
  double storageTolerance =
      8 * std::numeric_limits<float>::epsilon() * coordinateScale;
  BooleanOptions conversion;
  conversion.maximum_triangles = options.maximum_triangles;
  conversion.cancelled = options.cancelled;
  std::string failure;
  for (unsigned attempt = 0; attempt < 3; ++attempt) {
    cancel();
    // A different phase of the extraction lattice avoids critical grid/field
    // coincidences while evaluating the same cached field at the same density.
    manifold::vec3 shift(attempt * .173 * edge, attempt * .317 * edge,
                         attempt * .419 * edge);
    auto solid =
        manifold::Manifold::LevelSet(
            sdf,
            manifold::Box(manifold::vec3(low[0], low[1], low[2]) + shift,
                          manifold::vec3(high[0], high[1], high[2]) + shift),
            edge, storageTolerance, -1, false)
            .SetTolerance(storageTolerance);
    cancel();
    auto converted = mesh_from_solid(solid, conversion);
    // STL preserves positions rather than vertex identity. Validate precisely
    // the connectivity an independent consumer reconstructs from those
    // positions.
    auto result = weld_exact(*converted);
    auto after = inspect_mesh(*result);
    if (after.volume_reliable && after.signed_volume > 0 &&
        !after.isolated_vertices)
      return result;
    failure = "Make Solid produced no valid solid: volume " +
              std::to_string(after.signed_volume) + " faces " +
              std::to_string(result->triangle_pool().state().live_count) +
              " boundaries " + std::to_string(after.boundary_count) +
              " degenerate " + std::to_string(after.degenerate_faces) +
              " winding " + std::to_string(after.winding_edges) +
              " nonmanifold " + std::to_string(after.nonmanifold_vertices) + " isolated " + std::to_string(after.isolated_vertices) + " duplicate " + std::to_string(after.duplicate_faces) + " nonmanifold edges " + std::to_string(after.nonmanifold_edges);
  }
  throw std::runtime_error(failure +
                           "; increase Solid Accuracy or Mesh Density");
}
} // namespace meshmixer::recovered
