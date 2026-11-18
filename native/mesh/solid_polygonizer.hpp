#pragma once
#include "solid_raster.hpp"
#include <limits>
#include <map>
#include <optional>
#include <vector>
namespace meshmixer::recovered {
using SolidCubeLoops = std::vector<std::vector<unsigned>>;
// Ordered crossing-edge loops recovered from original 0x140746210.
std::array<SolidCubeLoops, 256> solid_cube_topology();
using SolidFieldQuery = std::function<float(const SolidPoint &)>;
// Original edge convergence 0x140745360. Endpoint values are already shifted
// by isovalue. The callback returns the unshifted scalar field.
SolidPoint solid_edge_root(const SolidPoint &, const SolidPoint &, float, float,
                           float isovalue, int iterations,
                           const SolidFieldQuery &);
struct SolidFieldGradient {
  SolidPoint gradient;
  float shifted_value;
};
using SolidGradientQuery =
    std::function<SolidFieldGradient(const SolidPoint &)>;
struct SolidSeedBracket {
  SolidPoint negative, positive;
  float negative_value, positive_value;
};
std::optional<SolidSeedBracket>
solid_seed_bracket(float cell_size, const SolidPoint &,
                   const SolidGradientQuery &,
                   bool accept_zero_negative = false);
using SolidCellIndex = std::array<int, 3>;
struct SolidPolygonizerMesh {
  std::vector<SolidPoint> vertices;
  std::vector<std::array<unsigned, 3>> triangles;
};
struct SolidExtractionLimits {
  size_t maximum_cells = std::numeric_limits<size_t>::max();
  size_t maximum_triangles = std::numeric_limits<size_t>::max();
  std::function<bool()> cancelled;
  bool accept_zero_negative = false;
};
// Incremental original cube emission with shared lattice-edge vertex identity.
class SolidCubeEmitter {
public:
  SolidCubeEmitter(
      float isovalue, int iterations, SolidFieldQuery field, bool flip = false,
      size_t maximum_triangles = std::numeric_limits<size_t>::max());
  void add_cell(const SolidCellIndex &, const std::array<SolidPoint, 8> &,
                const std::array<float, 8> &shifted_values);
  const SolidPolygonizerMesh &mesh() const { return mesh_; }

private:
  float level_;
  int iterations_;
  SolidFieldQuery field_;
  bool flip_;
  size_t maximum_triangles_;
  std::map<std::array<SolidCellIndex, 2>, unsigned> edges_;
  SolidPolygonizerMesh mesh_;
};
SolidCellIndex solid_polygonizer_cell(const SolidPolygonizerLayout &,
                                      const SolidPoint &);
// Original surface-following flood from already located starting cells.
// Finding these cells from the implicit function's surface seeds is separate.
SolidPolygonizerMesh
solid_polygonize_cells(const SolidPolygonizerLayout &,
                       const std::vector<SolidCellIndex> &starting_cells,
                       float isovalue, int iterations, const SolidFieldQuery &,
                       bool flip = false,
                       const SolidExtractionLimits &limits = {});
// Original seeded surface extraction, including bracket/refinement and
// traversal.
SolidPolygonizerMesh
solid_polygonize(const SolidPolygonizerLayout &,
                 const std::vector<SolidPoint> &surface_seeds, float isovalue,
                 int iterations, const SolidFieldQuery &,
                 const SolidGradientQuery &, bool flip = false,
                 const SolidExtractionLimits &limits = {});
} // namespace meshmixer::recovered
