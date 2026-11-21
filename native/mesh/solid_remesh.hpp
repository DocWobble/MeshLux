#pragma once
#include "mesh.hpp"
#include "solid_raster.hpp"
#include <optional>
namespace meshmixer::recovered {
// Persistent storage identities for a split/flip phase over compact geometry.
// Allocation vectors hold free slots in next-allocation order; empty queues
// allocate fresh slots from the corresponding high-water extent.
struct SolidRemeshSlotOrder {
  std::vector<unsigned> vertices, faces;
  std::vector<unsigned> vertex_allocations, face_allocations;
  unsigned vertex_extent = 0, face_extent = 0;
};
struct SolidRemeshConstraints {
  std::set<std::array<unsigned, 2>> edges;
  std::map<unsigned, unsigned> degrees;
  // Original boundary-patch mode: keep the rim fixed and remesh its interior.
  bool preserve_boundary = false;
  bool curved_placement = false;
  std::set<unsigned> fixed_vertices;
  bool contains(unsigned a, unsigned b) const;
  bool has_vertex(unsigned id) const;
  bool junction(unsigned id) const;
  void split(unsigned a, unsigned b, unsigned inserted);
  void collapse(unsigned removed, unsigned retained);
  void remap(const std::map<unsigned, unsigned> &vertex_ids);
};
// Original 0x1406d5030 feature-edge policy; Sharp passes cosine_threshold=0.
// Boundaries are excluded. Normal arithmetic is original 0x1405cb1f0.
SolidRemeshConstraints solid_remesh_constraints(const Mesh &,
                                                float cosine_threshold = 0);
// Original 0x14057e3d0: triangle circumradius / twice its inradius.
float solid_remesh_quality(const SolidPoint &, const SolidPoint &,
                           const SolidPoint &);
// Original 0x1406d7950 uniform-sizing collapse proposal. This only selects
// the shortest directed face edge; topology/placement checks occur later.
std::optional<std::array<unsigned, 2>>
solid_remesh_collapse_candidate(const Mesh &, unsigned face,
                                float minimum_length);
// Closed unflagged extraction meshes: original repeated edge-ID scan.
std::unique_ptr<Mesh>
solid_cull_short_edges(const Mesh &, float threshold,
                       const std::function<bool()> &cancelled = {});
// Original 0x1405e2b00 face-normal guard for a proposed edge contraction.
bool solid_cull_reject_move(const Mesh &, unsigned vertex, unsigned other,
                            const SolidPoint &placement);
struct SolidRemeshCollapseResult {
  std::unique_ptr<Mesh> mesh;
  std::map<unsigned, unsigned> vertex_ids, face_ids;
  unsigned retained_vertex, removed_vertex;
};
// Original manifold interior-edge topology eligibility and default collapse.
// Boundary mode allows one boundary endpoint and keeps the rim intact.
// Nonmanifold edges, observers and custom collapse info are excluded.
bool solid_remesh_can_collapse(const Mesh &, unsigned edge,
                               bool allow_boundary_endpoint = false);
// Returns {retained, removed}; existing pool identities remain unchanged.
std::array<unsigned, 2> solid_remesh_collapse_in_place(
    Mesh &, unsigned edge, unsigned retained_override = ~0u,
    bool allow_boundary_endpoint = false,
    const std::vector<unsigned> *face_order = nullptr);
SolidRemeshCollapseResult
solid_remesh_apply_collapse(const Mesh &, unsigned edge,
                            unsigned retained_vertex = ~0u);
struct SolidRemeshCollapsePass {
  std::unique_ptr<Mesh> mesh;
  std::map<unsigned, unsigned> vertex_ids, face_ids;
  std::vector<unsigned> deleted_vertices, deleted_faces;
  unsigned proposals = 0, batches = 0, applied = 0;
  unsigned fixed_placements = 0, rejected_constraints = 0;
  SolidRemeshConstraints constraints;
};
// Uniform linear-placement pass, closed manifold input, zero vertex flags and
// optional feature/fixed-rim constraints; no observers or cached positions.
SolidRemeshCollapsePass
solid_remesh_collapse_pass(const Mesh &, float minimum_length,
                           const std::function<bool()> &cancelled = {},
                           const SolidRemeshConstraints *constraints = nullptr,
                           const std::vector<unsigned> *face_order = nullptr);
struct SolidRemeshThreeFacePass {
  std::unique_ptr<Mesh> mesh;
  std::map<unsigned, unsigned> vertex_ids, face_ids;
  SolidRemeshConstraints constraints;
  std::vector<unsigned> deleted_vertices, deleted_faces;
  unsigned candidates = 0, applied = 0, rejected_neighbors = 0;
};
// Original 0x1406d6ca0 closed, compact, unflagged three-face fan cleanup.
SolidRemeshThreeFacePass solid_remesh_three_face_pass(
    const Mesh &, const SolidRemeshConstraints *constraints = nullptr,
    const std::function<bool()> &cancelled = {});
// Original context smoothing: simultaneous float centroid blending, default
// uniform or recovered mean-value mode, optional feature constraints; no
// area-weight flag, masks or overlays.
std::unique_ptr<Mesh>
solid_remesh_smooth_pass(const Mesh &, unsigned iterations, float strength,
                         const std::function<bool()> &cancelled = {},
                         const SolidRemeshConstraints *constraints = nullptr,
                         bool mean_value_smoothing = false);
struct SolidRemeshFlip {
  unsigned edge;
  std::array<unsigned, 2> endpoints, opposite;
};
// Original 0x1406d8550 mode-0 geometric candidate with optional feature
// constraints, without cached-position overlays or inversion checking. No
// mutation.
std::optional<SolidRemeshFlip> solid_remesh_flip_candidate(
    const Mesh &, unsigned face, float midpoint_limit = .2f,
    const SolidRemeshConstraints *constraints = nullptr);
struct SolidRemeshFlipResult {
  std::unique_ptr<Mesh> mesh;
  std::map<unsigned, unsigned> vertex_ids, face_ids;
};
// Original 0x1405c88a0 triangle rotation/reconnection, using an immutable
// native rebuild. Maps preserve correspondence across compacted storage slots.
SolidRemeshFlipResult solid_remesh_apply_flip(const Mesh &, unsigned edge);
// Same recovered rotation/reconnection with stable vertex/face storage.
void solid_remesh_flip_in_place(Mesh &, unsigned edge);

struct SolidRemeshFlipPass {
  std::unique_ptr<Mesh> mesh;
  unsigned proposals = 0, applied = 0, mutation_rejections = 0;
};
// Original serial mode-0 proposal/recheck pass, compact closed manifold input.
// Optional feature constraints; position overlays and inversion checks
// excluded.
SolidRemeshFlipPass
solid_remesh_flip_pass(const Mesh &, float midpoint_limit = .2f,
                       const std::function<bool()> &cancelled = {},
                       const SolidRemeshConstraints *constraints = nullptr,
                       const std::vector<unsigned> *face_order = nullptr);

struct SolidRemeshSample {
  SolidPoint position, normal;
  float normal_length;
};
// Original 0x1406da490 linear split placement (mode 0).
SolidRemeshSample solid_remesh_linear_sample(const SolidPoint &,
                                             const SolidPoint &,
                                             const SolidPoint &,
                                             const SolidPoint &, float t = .5f);
// Original 0x1406da950 mode-1 cubic position / quadratic normal sample.
SolidRemeshSample solid_remesh_curved_sample(const SolidPoint &,
                                             const SolidPoint &,
                                             const SolidPoint &,
                                             const SolidPoint &, float t = .5f);
// Original 0x1405e3330 area-weighted incident-face normal.
SolidPoint solid_remesh_vertex_normal(const Mesh &, unsigned vertex);
struct SolidRemeshSplitResult {
  std::unique_ptr<Mesh> mesh;
  std::map<unsigned, unsigned> vertex_ids, face_ids, child_faces;
  unsigned new_vertex;
};
// Original mesh split connectivity/default attributes, rebuilt immutably.
// Manifold interior edges and optionally single-face boundaries are supported.
SolidRemeshSplitResult
solid_remesh_apply_split(const Mesh &, unsigned edge,
                         bool allow_boundary = false,
                         const std::vector<unsigned> *face_order = nullptr);

struct SolidRemeshLocalSplit {
  unsigned new_vertex;
  std::vector<std::pair<unsigned, unsigned>> child_faces;
};
// Stable-storage form of the recovered raw split; only its neighborhood
// changes.
SolidRemeshLocalSplit
solid_remesh_split_in_place(Mesh &, unsigned edge, bool allow_boundary = false,
                            const std::vector<unsigned> *face_order = nullptr);

struct SolidRemeshSplitPass {
  std::unique_ptr<Mesh> mesh;
  std::vector<std::array<unsigned, 2>> split_edges;
  SolidRemeshSlotOrder slot_order;
  SolidRemeshConstraints constraints;
};
// Original uniform-sizing split pass on compact closed manifold meshes, with
// linear placement, optional feature constraints and no cached-position
// overlays.
SolidRemeshSplitPass
solid_remesh_split_pass(const Mesh &, float maximum_length,
                        size_t maximum_triangles = 1000000,
                        const std::function<bool()> &cancelled = {},
                        const SolidRemeshConstraints *constraints = nullptr,
                        const SolidRemeshSlotOrder *slot_order = nullptr);

struct SolidRemeshPass {
  std::unique_ptr<Mesh> mesh;
  SolidRemeshConstraints constraints;
  // Updated persistent order when supplied. Allocation queues are consumed.
  SolidRemeshSlotOrder slot_order;
  // Current compact slots -> original/generated slots within this pass.
  std::vector<unsigned> vertex_keys, face_keys;
  unsigned splits = 0, collapses = 0, cleanups = 0, flips = 0;
  unsigned flip_rejections = 0;
};
// Recovered default subset of original 0x1406d38d0. Combined single-pass
// comparisons cover geometry and adjacency; full Sharp iteration is separate.
// Persistent slot order tracks deletion and reuse. Collapse currently requires
// monotonically ordered logical slots (as in Sharp before its final split
// phase).
SolidRemeshPass
solid_remesh_pass(const Mesh &, float minimum_length, float maximum_length,
                  float smoothing,
                  const SolidRemeshConstraints *constraints = nullptr,
                  size_t maximum_triangles = 1000000,
                  const std::function<bool()> &cancelled = {},
                  const SolidRemeshSlotOrder *slot_order = nullptr,
                  bool mean_value_smoothing = false);

} // namespace meshmixer::recovered
