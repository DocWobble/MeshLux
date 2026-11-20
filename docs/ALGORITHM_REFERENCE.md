# MeshLux algorithm reference sheet

Primary sources checked 2026-11-13. Published algorithms guide the rebuild;
installed-version parameter parity and performance still require measurement.

**Performance follow-up, 2026-11-20:** [measured efficiency research](MESHMIXER_EFFICIENCY_RESEARCH.md)
connects original indexed mutation/pool behavior, primary publications and native
profiles. The largest demonstrated gap is per-edit global mesh reconstruction.

## Core CSG reference

**Ryan Schmidt and Tyson Brochu, Adaptive Mesh Booleans (2016).**
[Autodesk publication](https://www.research.autodesk.com/publications/adaptive-mesh-booleans/)
· [Full paper](https://arxiv.org/html/1605.01760)
· [PDF](https://damassets.autodesk.net/content/dam/autodesk/research/publications-assets/pdf/adaptive-mesh-booleans.pdf)

Section 4.4 explicitly identifies a version in Meshmixer since 2011. The paper
also distinguishes that contemporary implementation from its newer enhancements;
it does not establish every behavior of our installed 3.5 binary.

Implementation map from sections 3–4:

| Stage | Method |
| --- | --- |
| Broad phase | Sparse triangle octree identifies intersecting regions. |
| Remeshing | Split, collapse, flip, then smooth; preserve feature constraints. |
| Cut/classify | Delete intersection strips, resolve bowties, select retained patches. |
| Pair loops | Nearest-loop voting. |
| Join | Iterative nearest-vertex zippering with local remeshing. |
| Precision | Reproject moved vertices to original surfaces; constrain sharp curves. |
| Difficult cases | Refine/retry and use intersection-segment guidance near coplanarity. |
| Finish | Simplify the affected region. |

Performance discussion: zipper work depends on boundary size; reprojection is
costly and join/projection work can run in parallel. Copying and deletion journals
also contribute. These are historical observations, not MeshLux benchmarks.

## Supporting algorithms and code

| Reference | Use in MeshLux | Evidence and limits |
| --- | --- | --- |
| **Dunyach, Vanderhaeghe, Barthe, Botsch, Adaptive Remeshing for Real-Time Mesh Deformation (2013)** — [author-hosted PDF](https://ls7-gv.cs.tu-dortmund.de/publications/2013-remeshing.pdf) | Shared local remeshing machinery for CSG and later sculpting. | Curvature-dependent sizing, local edge operations, tangential relaxation and optional surface projection. Cited as reference 25 by the Boolean paper. |
| **Barill, Dickson, Schmidt, Levin, Jacobson, Fast Winding Numbers for Soups and Clouds (2018)** — [project and code](https://www.dgp.toronto.edu/projects/fast-winding-numbers/) | Candidate acceleration for containment and solidification. | Hierarchical approximation to winding fields; useful for imperfect geometry. A later enhancement candidate, not proof of the original Boolean implementation. |
| **Ryan Schmidt, geometry3Sharp** — [repository](https://github.com/gradientspace/geometry3Sharp) | Readable reference implementations of mutable meshes, remeshing, spatial queries and constraints. | Boost-licensed C#. Its README explicitly warns that `MeshBoolean` is not robust. That cut-and-match class is not the adaptive zipper Boolean described above. |
| **Ryan Schmidt, Implicit Surface Modeling (2018)** — [author tutorial](https://www.gradientspace.com/tutorials/2018/2/20/implicit-surface-modeling) | Separate implicit modeling/solidification path. | Distance fields and isosurface extraction are useful tools; this is a distinct pipeline from the published adaptive Boolean. |

## Mutable mesh implementation references

Ryan Schmidt's [DMesh3 design article](https://www.gradientspace.com/tutorials/dmesh3)
and [pinned edge operators](https://github.com/gradientspace/geometry3Sharp/blob/ece336493111ffe372a4bfc7fee5026d4127dade/mesh/DMesh3_edge_operators.cs)
provide readable design/code references for stable IDs, local mutation and pool
reuse. The same author's [geometry3cpp](https://github.com/gradientspace/geometry3cpp)
contains a C++ dynamic-mesh port; it is a reference, not an adopted dependency or
proof of installed-version numerical behavior. Preserve recovered scheduling,
float order and adjacency semantics when replacing the native rebuild helpers.

## Planar boundary repair reference

**David Eberly, Triangulation by Ear Clipping**, Geometric Tools, last modified
August 3, 2024. MeshLux implements simple-polygon ear clipping in
`native/mesh/polygon.cpp`, after boundary validation and local plane projection.
Candidate ears are cached and adjacent candidates are updated after clipping.
The current repair rejects nested loops and retains existing vertex positions.
The algorithmic reference describes both simple polygons and more general hole
hierarchies. [Author-hosted document](https://www.geometrictools.com/Documentation/TriangulationByEarClipping.pdf)

## MeshLux implementation order — engineering decisions

The owner prioritizes functioning geometry over further UI work. Complete basic
CSG first, then prioritize Make Solid above the remaining tools.

1. Keep the working Qt scaffold and connect future operations through document
   commands with preview, cancel, commit and undo; run expensive geometry off the UI thread.
2. Build validated remove/split/collapse/flip and weld operations on the mutable
   mesh core, with feature/group constraints and local change reporting.
3. Add accelerated intersection and nearest-surface queries; measure construction,
   query and update costs separately.
4. Implement the published Boolean stages behind union/intersection/difference
   commands. Expose tolerance, target edge length and iteration budget.
5. Benchmark end-to-end on dense scanned meshes and adversarial cases: near
   coplanarity, thin features, open boundaries, containment, tangency and disjoint inputs.
   Record input/output counts, topology checks, deviation, runtime and memory.

Performance equivalence is not yet established. Local remeshing and cached spatial
queries are implementation priorities; a fast UI alone is not evidence of CSG speed.

## Local source preservation

The three downloaded PDFs remain local under `reference/papers/`; their source URLs,
byte sizes and SHA-256 values are in `reference/papers/manifest.json`. Only that
manifest and this reference sheet belong in Git; paper files and proprietary
analysis evidence are excluded. No Boolean implementation was added by this research.

## Native remeshing implementation

`native/mesh/remesh.cpp` implements the section 3.1 pass order with midpoint splits,
short-edge/acute-opposite-angle collapse candidates, flip-to-shorter, mixed-area
inverse weighting and source-surface reprojection. The collapse threshold is
`0.4 * maximum_edge_length`. A static triangle BVH accelerates nearest-point
projection. Local edge/face adjacency is updated after each topology operation.
Link-condition, duplicate-face and orientation checks guard local changes.

Current engineering choices fix mesh borders, region boundaries and edges whose
dihedral exceeds 45 degrees by default. Relaxation weight is capped at 0.5 with
backtracking on face inversion. Projection uses the selected source triangles.
These choices limit the current kernel and require comparison with the installed
application. Input/output manifold checks and component/boundary counts are
validated before a result is committed. Self-intersections remain outside those
checks. The kernel supports cancellation and a triangle budget.

This implements a geometric dependency of adaptive Booleans. Intersection-strip
classification, adaptive zippering, Boolean composition and Make Solid remain
unfinished. The presence of a functioning remesher does not establish CSG or
Make Solid acceptance.
