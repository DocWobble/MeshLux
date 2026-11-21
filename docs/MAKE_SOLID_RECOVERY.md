# Recovering Make Solid's actual mathematics

The objective is reconstruction of the original mathematics and application
behavior. A working approximation from another algorithm does not meet that
objective. The current Accurate-mode backend uses the recovered field and
seeded extractor. Historical proxy-status statements below describe earlier
checkpoints and are superseded by the integration status immediately below.
Likewise the closed-mesh Manifold Boolean backend is a temporary fallback, not
recovery of Meshmixer's adaptive Boolean mathematics.


## Combined driver ordering recovered — 2026-11-20

The failing regression in `3c41d70` now passes all 24 combined cases without
loosening geometry or correspondence comparisons. Stable adjacency removal
`0x1405d9f70`, edge detachment `0x1405cfab0`, triangle reconnection
`0x1405d0a90`, and append `0x1405bf2f0` explain the ordering. Native copies and
mutations preserve incident face/edge order and the two primary faces of each
edge. Temporary third-face insertion during collapse spills the previous
second primary face into overflow; primary removal consumes overflow from the
front. Simulating only an ordinary ordered set was insufficient.

The raw stages also now accept degenerate intermediate triangles encountered in
the original driver, retaining finite/topological guards. Final Make Solid
validation is unchanged. Whole flip passes now continue when original mutation
`0x1405c88a0` rejects an otherwise eligible candidate because the new diagonal
already exists. The low-level explicit mutation API still rejects that invalid
operation; the pass interprets it as the original's no-op outcome.

Combined tests execute 772 mutations and two mutation rejections and compare
exact geometry, source slot correspondence, ordered triangles, feature queries,
vertex-face order, vertex-edge order and each edge's primary face order. Raw
split and collapse tests now also compare adjacency, including overflow.
All 61 tests pass. The independently inspected combined export has 9 vertices,
14 faces, one watertight consistently wound component, volume 2.477118049 and
Euler number 2. See the [updated progress report](PROGRESS_REPORT.md).

This establishes the stated single-pass subset. Persistent original contexts,
slot reuse over repeated phases, remaining context policies, full Sharp schedule
and production performance remain unfinished.

## Historical WIP checkpoint `3c41d70` — 2026-11-20

At that checkpoint the composed `solid_remesh_pass` ran the recovered stages in
driver order, but its full original-driver comparison failed on face-slot/order
correspondence in case 6. The build succeeded with 60/61 tests passing. The
regression remained enabled and was subsequently fixed as recorded above.
Sharp was not enabled by that checkpoint.

## Three-face fan cleanup — 2026-11-19

Recovered `0x1406d6ca0`, its collector `0x1406dc510` (vtable
`0x141344e98`) and rim reconstruction `0x1406de690`. This stage runs after
collapse when enabled by the original driver. It collects vertices incident to
exactly three faces, excluding boundary/flagged/frozen/feature vertices. The
current native contract implements the compact, closed, unflagged, whole-mesh
case with optional feature constraints; frozen/region restrictions and observer
meshes remain separate work.

The candidate set is a snapshot, processed by ascending vertex ID. A fan is
skipped if any of its three rim vertices also belongs to that candidate set.
For an eligible fan, the first incident face supplies the first two rim
vertices in winding order and the second face supplies the third. The three
fan faces and center vertex are removed and one rim triangle is inserted.
Native `solid_remesh_three_face_pass` returns the rebuilt mesh, correspondence
maps and remapped feature graph. In these compact-input comparisons the new
triangle occupies the last removed face slot in the preserved executable.

The replacement face's first four tail bytes reset to zero; group/material
fields copy from the first incident face. Initial native code incorrectly
incremented the copied group field. The original comparison failed on seeded
metadata (original 0 versus native 1); disassembly/pseudocode review confirmed
that the increment applies to the mesh's allocation counter after the face
assignment, not to the face group. This was corrected. Native mesh allocation
counter parity remains separate from the matched per-face fields.

270 complete original/native cleanup passes match: cube, bipyramid and
tetrahedron inputs, simple/nested fan insertions, coordinate variations and six
feature thresholds. Cases exercise 172 collected candidates, 152 removals and
20 neighboring-candidate skips. Tests compare live source IDs, exact retained
vertex position/normal/extra/auxiliary values, ordered triangles, seeded face
metadata and all directed feature queries including removed IDs. Cancellation
preserves the source. All 60 tests pass after rebuilding.

An independently inspected cleaned bipyramid export contains 14 vertices and
24 faces (the inserted fan center was removed), one watertight consistently
wound component, volume 2.472776688 and Euler number 2. This verifies an edited
artifact, not the complete Sharp workflow. Combined remesher state/adjacency
order, remaining context policies, final bookkeeping, full driver/projection
composition and production performance still require validation.

## Constrained collapse placement and compaction — 2026-11-19

Integrated the feature-policy subset of `0x1406d4190` into the uniform linear
collapse pass. An incident triangle with all three edges constrained blocks
collapse. Junctions (feature degree > 2) are fixed. If exactly one endpoint
belongs to the feature network, that endpoint is fixed. If both belong but the
edge between them is not constrained, both are fixed. Two fixed endpoints
block collapse. Otherwise a fixed endpoint survives, or the lower edge endpoint
survives when neither is fixed.

Placement uses recovered linear interpolation before mutation. For a fixed
endpoint, its position and extra/auxiliary attributes are retained; the context
still supplies the interpolated normal. The feature map then moves links from
the removed endpoint to the survivor, removes self-links/coalesces duplicates,
and is remapped through the immutable native vertex compaction. The pass
returns the updated feature map alongside source-to-result correspondence.
Input mesh and constraint map remain private-copy inputs. Boundary/frozen/region
flags, other provider policies, position overlays and optional inversion checks
remain outside the current closed, compact, unflagged input contract.

150 complete original/native constrained collapse passes match, exercising
399 collapses, 62 fixed placements and 872 feature-policy rejections across two
shapes, five geometric limits, three coordinate variations and five feature
thresholds. Comparisons include live source IDs, position/normal bits, nonzero
extra/auxiliary vertex attributes, ordered triangles and all directed feature
queries in original ID space, including removed IDs and junction membership.
This verifies the native compaction map against the preserved original mesh's
uncompacted records. All 59 tests pass after rebuilding.

Independent trimesh inspection of the exported constrained-collapse bipyramid
found 6 vertices, 8 faces, one watertight consistently wound component, volume
1.507469508 and Euler number 2. This is a real edited export; it does not establish
full Sharp behavior. The four main default remeshing stages now each have
feature-aware comparisons, while extra cleanup, combined state/order behavior,
full Sharp projection/driver integration and production performance remain
unfinished.

## Constrained flip candidate and complete pass — 2026-11-19

Recovered the feature checks within `0x1406d8550`, using flip-info
`0x1405ca130` to identify the replacement diagonal's endpoints. The candidate
rejects a constrained old edge. It also rejects a replacement diagonal if both
opposite vertices belong to the feature graph, even when that pair is not
already a constrained edge. This second condition is not interchangeable with
checking old-edge membership alone.

Native `solid_remesh_flip_candidate` and `solid_remesh_flip_pass` now accept
an optional feature map and apply both checks during initial collection and
post-mutation rechecks. No feature-map update occurs after an accepted flip,
matching the original `0x1406da2b0` path. The existing scope still excludes
position-cache overlays, frozen/region restrictions and optional inversion
checks beyond the already recovered default geometric checks.

Ninety successive complete original/native constrained passes match counts,
position/normal bits and ordered triangles: cube and irregular bipyramid,
five geometric limits, three feature thresholds and three passes. The test
also compares individual candidate decisions and verifies every directed
feature-map query after each pass. Cases exercise 183 accepted flips,
198 constrained-old-edge rejections and 198 replacement-diagonal rejections
where the old edge itself is not constrained. The full 58-test suite passes
after rebuilding. The private input map remains unchanged.

Split, flip and smoothing passes now enforce their recovered feature policies.
Constrained mesh-collapse decisions/placement, compaction remapping, additional
context policies, cleanup and complete Sharp integration remain unfinished.
Separate passing stages do not establish a working full Sharp pipeline.

## Constraint updates through splits and collapses — 2026-11-19

Recovered split update `0x1406c8620`, bidirectional insertion `0x1406c7d90`
and collapse update `0x1406c7e20`. A constrained split removes the old edge
and inserts its two children. An unconstrained split leaves the map unchanged.
A collapse moves every feature link from the removed vertex to the survivor,
removes the collapsed edge itself, and coalesces duplicate links. These updates
do not rerun initial isolated-edge pruning. The original collapse helper
asserts that the removed vertex is not a junction (`0x1406c86b0`, degree > 2);
the native helper rejects that invalid input explicitly.

`SolidRemeshConstraints::split` and `collapse` reproduce this policy. Tests
execute 6,000 sequential original/native operations across the existing 600
constraint cases, including 2,630 actual graph changes. After every operation,
all directed pairs and vertex/junction queries agree, including inserted IDs.
These helper sequences verify graph mutation; they are not mesh-collapse
integration evidence.

The native uniform linear split pass now accepts a feature map and returns its
updated copy with the resulting mesh. Thirty successive complete constrained
split passes match the original's vertex/normal bits, counts, triangle order,
feature edges, feature-vertex membership and removal of obsolete split edges.
The preserved original pass runs with the actual installed constraint object.
The native input mesh and constraint map remain immutable. All 57 tests pass.

This enables constraint-aware splitting and already recovered constrained
smoothing, but constrained collapse eligibility/placement, flip rejection,
map remapping after native compaction, additional context policies and full
Sharp driver integration remain unfinished. Native graph updates currently
rebuild degree counts and do not claim the original's update performance.

## Feature constraints and constrained smoothing — 2026-11-19

Recovered builder `0x1406d5030`, predicate `0x1405cd560`, constraint
constructor `0x1406c7c10`, pruning `0x1406c8070`, edge query `0x1406c8550`,
vertex membership `0x1406c87b0` and junction query `0x1406def80`.
`solid_remesh_constraints` computes each interior edge's two adjacent face
normals using the recovered `0x1405cb1f0` arithmetic, then applies the strict
float comparison `cosine_threshold > dot(n0,n1)`. Boundary edges do not enter
this feature map. Sharp's setup passes zero; a geometrically exact 90-degree
crease is therefore not selected by this comparison alone.

The original stores both directed orientations. Constructor cleanup removes
an edge if both endpoints have initial feature degree less than two, collecting
all removals before applying them. This is isolated-edge removal, not iterative
leaf pruning. Native code initially omitted this step; a folded two-face case
failed the original vertex-membership comparison, leading to recovery of the
pruning function and the corrected implementation. Membership means at least
one remaining feature edge; a junction means more than two. Canonical native
pairs provide the same bidirectional membership and degree semantics.

600 cube, folded-patch and octahedron cases cover six thresholds and both exact
and perturbed coordinates. All 23,200 directed edge queries match, with 6,296
positive results; all 3,600 vertex queries match (1,843 memberships and 1,692
junctions). A further 400 original/native smoothing comparisons install the
actual original constraint object through `0x1406d2e10` and match all position
bits. Native smoothing now accepts a feature-constraint map and preserves its
vertices while their neighbors continue smoothing. The full 56-test suite
passes after rebuilding. The oracle needed the host CRT `_finite` binding;
no geometric code was replaced for these comparisons.

This is constraint construction plus smoothing enforcement, not complete Sharp
integration. Constraint inheritance/remapping through splits and collapses,
other vertex/frozen/region policies, the additional remesher cleanup phase and
the complete driver still need recovery and combined execution tests. The
cleanup functions `0x1406d9990` and `0x1406d6ca0` were exported locally for the
next stage; their availability is not implementation evidence.

## Default context smoothing pass — 2026-11-19

Recovered the default uniform path of `0x1406d6230`, callback
`0x1406dc240` (vtable `0x141344f58`), neighbor centroid `0x1405f25a0`
and strength modifier `0x1406dae40`. Disassembly of the driver call at
`0x1406d3ed1` sets iterations to one and the area-weight flag to false.
Constructor `+0x10a=0` selects uniform centroids. The later Sharp setup enables
`+0x10a=1`, selecting mean-value centroids (see the wrapper recovery below).
The default modifier is zero without attribute/position providers, so the
callback uses the context strength directly. The context's full mask,
constraint, boundary and overlay paths are still separate work.

Native `solid_remesh_smooth_pass` computes the float sum of neighboring
positions in adjacency order, multiplies by the float reciprocal neighbor
count, then evaluates `(1-strength)*position + centroid*strength` with floating
contraction disabled. All positions commit simultaneously; normals and other
attributes remain unchanged. This differs from the already recovered Fast
relaxation path's sum of weighted coordinate differences, so it is not aliased
to that implementation. Current native scope is compact, closed manifold,
unflagged input without masks, external constraints, overlays or area weights.
Cancellation preserves the source, including after a private iteration commits.

Thirty successive original/native passes match position and normal bits,
counts and triangle order (cube and irregular bipyramid, five strengths,
three iterations each). The bipyramid exercises overflow adjacency storage.
Nonzero extra vertex floats and auxiliary attributes remain identical. While
adding those checks, inspection found `copy_mesh` omitted `unknown32`; it now
copies that field, preserving it through this and other immutable passes.
The full 55-test suite passes after rebuilding. Independent inspection of the
exported three-pass smoothed cube found 8 vertices, 12 faces, one watertight
consistently wound component, volume 0.928396669 and Euler number 2. Shrinkage
is the matched smoothing result, not a volume-preservation claim.

The four default remeshing stages now have separate original-executable pass
comparisons. Full Sharp is still unfinished: context constraint construction,
cleanup, complete driver/projection composition, application integration and
reference-level performance need further recovery and validation. Targeted
constraint-builder `0x1406d5030` / installer `0x1406d2e10` pseudocode was exported
locally as the next lead, not treated as proof of implemented constraints.

## Complete uniform linear collapse pass — 2026-11-19

`solid_remesh_collapse_pass` reconstructs `0x1406d5350` scheduling and the
unconstrained interior/linear-placement subset of `0x1406d4190`. Initial
proposals are face IDs in working-vector order. Each scheduling round selects
faces with disjoint vertex sets, deferring conflicts to another round. The
selected candidates are checked again against current geometry. Rejected or
no-longer-eligible proposals are consumed; newly eligible faces are not added.

Without fixed vertices, boundary flags or external constraints, the context
keeps the lower edge endpoint ID, unlike the default raw-mesh collapse's
lowest-incident-face convention. The native primitive now supports an explicit
surviving endpoint. Context linear placement is computed before mutation and
overrides the raw collapse's position/normal afterwards. Surviving vertex/face
maps preserve correspondence across native immutable compaction. Cancellation
leaves the source intact. The pass currently requires compact closed manifold
inputs with zero vertex flags; frozen sets, sizing providers, overlays,
external constraints, boundary collapse and inversion checks are not ported.

Thirty complete original/native passes match (cube and irregular bipyramid,
five thresholds, three geometric variations), exercising 150 collapses. Tests
compare live original IDs, exact vertex position/normal bits and ordered
triangles. Independent inspection of the exported collapsed bipyramid found
7 vertices, 10 faces, one watertight consistently wound component, volume
1.690356045 and Euler number 2. The full 54-test suite passes.

At deliberately oversized thresholds, the original also reduces a small mesh
to two coincident faces, zero volume, then rejects further collapses with its
"Duplicate triangle" warning. Native output matches this failure mode in the
whole-pass comparisons; matching the remesher does not establish printable
output. Product Make Solid's final geometry validation remains necessary.
The isolated oracle initially crashed trying to print that warning through an
uninitialized Windows iostream. The inspected string-output helper
`0x1400cde70` now forwards the actual warning text to stderr, and its imported
stream-manipulator boundary is adapted. No geometric routine is replaced.

This completes only the stated collapse-pass subset. Per-collapse immutable
rebuilds and edge scans remain substantially different from the original's
in-place pool operations; no performance parity is claimed. Full Sharp still
needs context smoothing, constraint construction and driver integration.

## Interior collapse connectivity and default attributes — 2026-11-19

`solid_remesh_can_collapse` and `solid_remesh_apply_collapse` reconstruct the
interior-edge subset of eligibility `0x1405c30a0` / `0x1405c3c90` and default
mutation `0x1405c3030` / `0x1405c3260`. The native contract excludes boundary
endpoints, nonmanifold edges, observers and custom collapse-info records.
Endpoint neighbor intersections may contain only the two incident faces'
opposite vertices; duplicate opposite vertices are rejected. The endpoint that
appears first in the lowest-ID incident face survives. Its position, extra
float pair and four auxiliary values are averaged; its averaged normal is
normalized with the original threshold. Its flags remain intact. The other
endpoint is replaced in surviving faces without rotating their vertex order,
and the two incident faces are removed. Surviving face metadata is retained.

An original-executable differential test exercises 1,000 perturbed cubes,
bipyramids and small periodic tori: 801 accepted collapses match surviving
vertex/face IDs, endpoint choice, position/normal/auxiliary bits, extra floats,
flags, ordered face vertices and face metadata. Both implementations reject
199 torus edges with excess shared neighbors. Zero and near-zero normals are
included. Native results use immutable rebuilt storage with correspondence maps;
original pool holes, edge IDs and allocation behavior are not reconstructed.

Independent trimesh inspection of an exported collapsed perturbed cube found
7 vertices, 10 faces, one watertight consistently wound component and Euler
number 2 (volume 0.503259578). Collapse changes shape and volume; this inspection
is topology evidence, not a claim of shape preservation. The entire 53-test
suite passes after rebuilding. General boundary collapse, remesher context
constraints, collapse scheduling, placement overrides, context smoothing and
full Sharp integration still remain.

## Uniform collapse proposal and runtime constants — 2026-11-19

Recovered the mode-0 proposal routine `0x1406d7950`. Native
`solid_remesh_collapse_candidate` selects the shortest directed face edge using
float differences/squared sums, double square root followed by float narrowing,
and the original later-edge tie rule. Uniform sizing makes the threshold the
context's minimum length (`+0x174`). Eligibility first uses strict
`minimum > shortest_length`. Otherwise it normalizes the three directed edges
(with FLT_MAX components for a zero-length edge), forms negative adjacent-edge
dots, selects the minimum using the original ordered comparisons, and tests it
strictly against the lazy angle constant. This reproduces the observed branch;
it does not replace it with an assumed conventional small-angle heuristic.
Disassembly through `0x1406d7e7e` was necessary because the existing targeted
pseudocode omitted the final comparison and Boolean return.

The angle constant is `cosf((float(4 * atan(1)) / 180.f) * 15.f)`. The PE image
contains zeros for the radians globals before startup. The test calls the
preserved initializers `0x140011180` and `0x140010f60`, supplies an isolated
Windows TLS epoch through GS, and lets the original lazy initializer execute.
Only CRT math imports, single-thread critical sections and the inspected CRT
initialization notification (`0x140acbbc0`, no waiting threads in this harness)
are adapted. Geometry and constant arithmetic remain original instructions;
application startup and TLS callbacks are not run. GS is restored on exit.

18,000 original/native proposals match, with 7,045 accepted. Cases include
random, collinear, nearly collinear and coincident vertices, shortest-edge ties,
and thresholds exactly at the shortest length and its neighboring floats.
All 52 tests pass after rebuilding. These are proposals, not completed collapses:
`0x1406d4190` still performs further constraints, placement and connectivity
checks before the mesh collapse (`0x1405c30a0` / `0x1405c3030`). Its recovered
call chain is available locally for the next stage. Sharp integration and
performance parity remain unfinished.

## Complete serial geometric flip pass — 2026-11-19

Recovered `0x1406d59f0` and its worker callbacks (`0x1406dc120`,
`0x1406ded10`, `0x1406db5f0`, `0x1406d94a0`). The serial pass gathers
faces whose initial geometric candidate succeeds, orders proposals by face ID,
then reruns candidate selection immediately before each flip. Faces that become
eligible only after another flip wait for a later pass. Native
`solid_remesh_flip_pass` reproduces this sequence using the recovered mode-0
candidate and reconnection helpers, on compact closed manifold inputs without
external constraints, cached positions or optional inversion checks.

The preserved executable's complete pass and native implementation match across
30 successive comparisons (cube and irregular bipyramid, five midpoint limits,
three passes each): 183 applied flips, exact position/normal bits and ordered
triangles. Cancellation preserves the source. Independent trimesh inspection
of the exported repeated-pass unit cube found 8 vertices, 12 faces, one
watertight consistently wound component, volume 1, area 6 and Euler number 2.
The entire 51-test suite passes. The oracle binds the host `_finite` CRT import;
no original geometric function is replaced. Flip rebuilds now also retain the
vertex's two extra floats, consistent with the unchanged vertex records.

This remains an immutable rebuild per flip, not the original in-place pool
implementation or a performance claim. Sharp's collapse, context smoothing,
constraints and complete driver integration remain unfinished; this helper is
not exposed as a completed Sharp tool.

## Complete uniform split pass — 2026-11-19

`solid_remesh_split_pass` now joins split selection, scheduling, connectivity and
linear placement into a complete pass for compact, closed manifold meshes with
uniform sizing and no external constraints or cached-position overlays. It
reconstructs this subset of original `0x1406d5ba0`, `0x1406d9240`, queue insertion
`0x1406cca30` and split application `0x1406ddab0`.

The initial proposals are ordered by decreasing squared edge length, then
lexicographically decreasing canonical endpoint IDs. The original general
metric multiplies squared length by the square root of the mean endpoint sizing
value; uniform sizing is one. Queue membership uses a strict greater-than
threshold. The queued edge is checked again before application. Splitting adds
faces to the context but does not add new edges to the current pass queue;
those edges become candidates on the next pass. The native pass reproduces the
initial snapshot and applies recovered mode-zero position/normal placement.

The original context constructor defaults placement +0x118 to one, whereas
Sharp's iteration wrapper explicitly switches it to zero. An initial test setup
left the constructor default in place and produced a one-bit position mismatch;
setting the original context to the specified linear mode resolves that mismatch.
No numerical comparison tolerance was added.

Original-code tests now run thirty successive pass invocations: cube and
irregular closed bipyramid inputs, five maximum lengths, three passes each,
with varying vertex normals. Original/native vertex counts, position/normal bits
and triangle ordering match after every pass. Triangle-budget and in-flight
cancellation checks preserve the input. A separate unit cube goes through three
complete passes and STL export; independent trimesh inspection reports 50
vertices, 96 faces, one watertight consistently wound component, volume 1, area 6
and Euler characteristic 2. All 50 tests pass.

This pass currently uses immutable rebuilds for individual splits and rejects
noncompact input slots. It is a correctness/reference implementation, not a
production-scale performance result. Nonuniform sizing, region/external
constraints, overlays and general mesh support still need recovery/integration.
Collapse, context smoothing, the complete remesher phase driver and remaining
Make Solid tool requirements are also unfinished; Sharp remains unavailable in
the application UI.

## Edge split connectivity and linear placement — 2026-11-18

`solid_remesh_apply_split` reconstructs the manifold geometry/attribute path of
original `0x1405d14c0`, its interior routine `0x1405d1550` and single-face boundary
routine `0x1405d0f20`. Boundary splitting requires an explicit option, matching
the wrapper gate. Nonmanifold edges are explicitly rejected by this native
subset; the original interior routine's broader incident-face handling is not
claimed reconstructed.

The new vertex uses the core split's endpoint midpoint and normalized sum of
endpoint normals. Each incident face retains its ID correspondence, rotates to
its opposite corner, and becomes `(opposite, nextEndpoint, newVertex)`; a child
`(opposite, newVertex, previousEndpoint)` is appended in sorted incident-face
order. Original face metadata is retained on the replaced face and copied to
the new child as in the original append path. Endpoint attribute averages and
the boundary flag are preserved. The immutable native rebuild returns vertex,
retained-face and child-face correspondence maps; it does not reproduce original
pool/free-list or edge-cache identities and costs a mesh rebuild per operation.
A production performance claim requires a full, appropriately efficient driver.

Separately, `solid_remesh_linear_sample` reconstructs original `0x1406da490`,
which the Sharp split-placement helper `0x1406da570` uses in mode zero. It computes
`(1-t)*a + t*b` for positions and normals, normalizes above the float 1e-6 cutoff,
and returns the original pre-normalization length. The remesher overrides the
core split position/normal with this placement. These stages remain separate;
nonlinear placement and cached-position overlays are not implemented.

Original-code comparisons now cover 10,000 linear placements (including cancelling
normals and extrapolation weights) and 2,000 manifold split attempts on closed
meshes and open patches. All 1,467 applied cases match vertex position/normal,
vertex attributes/flags, ordered triangles and face metadata; all 533 boundary
rejections agree. Eight successive closed-cube splits match original positions
and triangle order after each edit. Independent trimesh inspection of the
exported result reports 16 vertices, 28 faces, one watertight consistently wound
component, volume 1, area 6 and Euler characteristic 2. All 49 tests pass.

This adds working geometry dependencies for Sharp, not the complete mode.
Sizing/constraint-aware split scheduling, collapse, context smoothing, remesher
constraint providers and the full phase driver remain unfinished. Sharp remains
unavailable in the application UI.

## Remesher phase trace and edge flips — 2026-11-18

The Sharp remesher dispatcher `0x1406d38d0` is now traced against constructor
`0x1406cf720` and setters. The context's split threshold at +0x178 is float max
until configured; the collapse threshold is at +0x174. `0x140bc50d0` initializes
these to radius times 2/3 and 4/3 respectively. In the ten projection iterations,
`0x140bc4f90` sets smoothing strength to 0.01, sets +0x118 to zero, and replaces
the upper threshold with float max. This suppresses splitting while leaving
collapse/flip/smoothing paths active. The final three context passes set smoothing
to zero, disable collapse with a zero lower threshold, and restore the upper
threshold for splitting. Full dispatcher execution is not yet reconstructed.

`native/mesh/solid_remesh.cpp` now implements these recovered dependencies:

- `0x14057e3d0`: triangle quality `R/(2r)` using double edge lengths and the
  original Heron-expression operation order before float conversion.
- `0x1406d8550` mode-0 geometric flip selection for unrestricted meshes: select
  the longest edge with original tie ordering, obtain both opposite vertices,
  compare average triangle quality before/after, reject nonfinite replacement
  quality, and apply the original midpoint-displacement safeguard when the
  original triangles' quality is at most ten. The normal/inversion option,
  cached-position overlays, region restrictions and external constraint providers
  are separate remaining work. The Sharp constructor's default inversion-check
  byte is off; this is not a claim that every setup preserves that default.
- `0x1405c88a0`: flip triangle rotation/reconnection, rejecting boundaries,
  identical opposite vertices and an already existing replacement diagonal.
  Native application makes an immutable mesh rebuild, preserves vertex attributes
  and triangle metadata, and returns vertex/face ID correspondence maps. It does
  not reproduce original pool allocation/free-list or edge-cache identities.

The differential invokes the original initialized remesher context with region
restriction disabled and no external constraints. On 3,000 perturbed two-face
patches, all 3,000 quality values and 6,000 flip decisions match, including 1,476
accepted candidate identities. Applying every accepted flip matches original
ordered triangles and unchanged position bits. Four successive flips on a closed
cube match original ordered triangles after each operation; native inspection
checks closed topology, one component, unit volume, area six and preserved
vertex attributes. This proves these scoped operations, not the complete
remesher or full Sharp tool. Collapse, split, context smoothing, constraints and
phase integration remain necessary. Independent trimesh inspection of the
exported flipped cube reports 8 vertices, 12 faces, one watertight consistently
wound component, volume 1, area 6 and Euler characteristic 2. All 48 tests pass.

## Sharp source-surface provider — 2026-11-18

`SolidSharpSurface` now reconstructs the provider reached through original
`0x14058a010`: recover the nearest point and winning triangle through the original
immutable octree, then supply that source triangle's flat normal. The source is
immutable and normals are cached. This is not interpolated vertex-normal
projection.

`solid_sharp_triangle_normal` implements original `0x1405cb1f0`. Its double edge
inverse-square-root approximation uses `0x5fe6ec85e7de30da` and one refinement.
The original cross-product calculation interleaves each component with those
normalization factors, then normalizes and converts to float. Its arithmetic is
distinct from simply selecting the rasterizer normal helper or an ordinary
normalized cross product. Degenerate/nonfinite normal lengths return zero as in
the original; a source with no usable nearest triangle is rejected explicitly.

New original-code evidence:

- 10,000 deterministic triangle-normal cases, including degenerate edges and
  scales from 1e-6 through 1e6, match original float bits.
- 10,000 nearest-point/normal queries on a 100-triangle collection and another
  10,000 on the original bunny match the actual original provider's point and
  normal bits. Queries span each source's bounds plus an outside margin.
- Projection passes now run with the actual original target wrapper and the
  reconstructed provider. Sixty editing fixtures receive three successive
  passes each (180 per source), with signed offsets and boundary locking. The
  triangle-collection tests edit boxes; bunny tests edit selected 12-face source
  patches. Position and finite error-statistic bits match after each pass; NaN
  classification agrees when no face participates. The tests also require
  actual vertex movement, preventing empty/no-op comparisons from passing.

This establishes the provider and its connection to the recovered projection
pass. It does **not** establish the complete Sharp Edge Preserve tool: interleaved
`0x1406d38d0` topology processing, final context passes, original culling/repair,
and complete application workflows remain unfinished. No Sharp mode is exposed
in the production UI yet.

## Sharp projection/accumulation pass — 2026-11-18

`native/mesh/solid_sharp.cpp` now reconstructs the numerical mesh projection pass
`0x140bc3830` used by the Sharp wrapper. This is a kernel, **not an enabled Sharp
Edge Preserve tool**. Its target query is explicit and the interleaved topology
processing remains unrecovered.

For each live face, it computes `v2 + (v0 + v1)` times float 1/3, queries a target
point/normal, and offsets the target along that normal. Faces participate only
when their center is within the supplied radius. Each corner is projected onto
the target tangent plane. The computed displacement is normalized only above
`1e-6f`, capped at radius/3, weighted by its uncapped length/radius, and accumulated
in triangle order. Vertices receive the weighted average, subject to optional
boundary locking and a strict final displacement limit. Distance accumulation
and mean error are exposed; no participating corners gives NaN mean as in the
original (the diagnostic is not a success flag).

The distance used to admit a face uses float squared differences before sqrt;
the final vertex displacement gate uses double subtraction/squared distance.
Assembly corrected the decompiler's apparent centroid association, and the
original target-query ABI has separate point/normal output pointers. These
numerical details are retained; contraction is disabled for this source.

`tests/solid_sharp_differential.cpp` executes original `0x140bc3830` on 320 cases
with identical controlled target callbacks: planar and curved targets, closed
and open inputs, boundary locking, signed target offsets, and cases immediately
below/at/above the displacement cutoff and radius boundary. Query traces and
position bits match; finite total/mean error bits match and no-participation NaN
classification agrees. A separate known-plane case verifies that all three
vertices reach the expected plane. This establishes the projection kernel with
those providers, not the original mesh target provider or full mode behavior.

Further source-query tracing: `0x14058a290` constructs a wrapper with vtable
`0x141330818`; its slot +0x10 is `0x14058a010`. That function requests the nearest
source triangle from the scene octree, then obtains its normal via `0x1405cb1f0`.
The latter uses approximate double inverse-square-root edge normalization before
cross-product normalization and float conversion. Exact provider reconstruction
and comparisons remain necessary; substituting a generic interpolated vertex
normal would not establish equivalence. The `0x1406d38d0` topology-changing stage
and complete ten-iteration workflow also remain open.

## Fast smoothing/projection and Sharp Edge Preserve trace — 2026-11-18

The wrapper `0x1409cfb30` performs additional processing after core extraction:
Fast (frontend mode 1) calls `0x1409d0150` with three iterations and strength
0.3. Sharp Edge Preserve (frontend mode 3) invokes `0x1409cf990`, which begins
with the same step. Previous core-only matches did not cover this processing.
Fast production now includes it.

`0x1409d0150` constructs the smoother (`0x14075e740`), assigns the mesh through
`0x14075f420`, invokes `0x14075ea60`, then projects vertices with `0x140b33f30`.
The default weighting mode is zero: `0x1405f5290` gives each edge-neighbor a
normalized uniform weight. Boundary vertices are locked. `0x14075f470` snapshots
neighbor displacements before each simultaneous update:

```
delta[v] = ordered_sum((neighborPosition - position[v]) / neighborCount)
next[v] = position[v] + 0.3f * delta[v]
```

The native implementation preserves the original multiplication/addition order
and adjacency order, including overflow neighbors. It does not mutate global
random state: the original update calls time/srand, but the recovered uniform
weight/displacement path consumes no random draws. `0x140b33850`, reached through
`0x140b33f30`, projects each live vertex using the source octree nearest-surface
query; the native path uses the already recovered query implementation. Tiny-unit
normalization is reversed after smoothing/projection, so queries use one
coordinate system throughout.

The new differential executes the original smoother initialization and update
routines on 48 cases: closed/open boxes and irregular closed/open bipyramids
with 24-neighbor poles, iteration counts 0/1/3/7 and strengths 0.3/-0.2/1.
Every resulting position bit matches. The existing original/native operation
comparison now executes original `0x1409d0150` for Fast as well. Eleven box
operations still match, and Fast matches on the identically prepared bunny and
cut-bunny after projection (cut-bunny volume approximately 20,967.8, 27,160 faces).
This does not incorporate unrecovered edge culling or original cleanup before
the wrapper, and it does not establish full original UI output equivalence.

Independent trimesh inspection of the exported Fast cube reports 3,580 faces,
one watertight consistently wound component, and volume 0.99651684. All 44
CTest cases pass after this integration.

Sharp Edge Preserve is **not enabled**. Its remaining wrapper sequence obtains
source state with `0x14058a290`, configures `0x140bc2e10`/`0x140bc50d0`, and runs
`0x140bc4f90` with ten iterations. That routine interleaves a separate mesh
processing context (`0x1406d38d0`) with `0x140bc3830`, then performs three final
context passes. The mathematics and full behavior of these stages still need
reconstruction and original-code comparisons. Reusing Fast under the Sharp
Edge Preserve label would not implement this contract.

## Blocky voxel mesher — 2026-11-18

`native/mesh/solid_blocky.cpp` reconstructs `0x140747f90`, invoked by the
original dispatcher `0x1406b93b0` for core mode 2. It uses the occupancy field,
not the implicit-function polygonizer. In z/y/x order it tests six axis neighbors
in -X,+X,-Y,+Y,-Z,+Z order. The Make Solid predicate `0x1406ba8a0` is strict
`current < 0 && neighbor > 0`; zero does not satisfy either side. Each crossing
emits four corners with keys `2*cell + cornerSign`, shared globally, then
triangles `(0,2,1)` and `(0,3,2)`. Cell-center multiplication and origin addition
precede the half-cell corner offset on every axis. Original assembly corrected
an apparent reassociation in the decompiler's Y/Z expressions.

A new differential executes original `0x140747f90` on 300 occupancy grids:
vertex bits, shared identity, counts and triangle order match. Single-voxel
geometry, cancellation during traversal, cell and triangle budgets are checked.
Full-operation comparisons now cover eleven bit-identical box operations across
Accurate/Fast/Blocky, plus the two explicitly corrected original seed failures.
Blocky is connected to the UI; its unused Mesh Density and Accurate-only Offset
Distance controls are disabled. A GUI test computes and cancels its preview.
The exported unit-cube fixture has 7,104 faces, consistent winding, one watertight
component and volume 1.04166664 according to independent trimesh inspection.
This quantization is not an assertion of exact original-source dimensions.

The original Blocky core emits 27,180 faces on the identically planar-prepared
bunny, with one nonmanifold edge. On the cut-bunny it emits 31,204 faces with
nineteen nonmanifold edges. Recovered field buffers and raw Blocky geometry
match exactly. Production `make_solid` rejects these invalid results and leaves
the source intact; the differential verifies that rejection instead of relaxing
the validity contract. These are retained limitations requiring repair work,
not successful complete tool runs. Original full-tool repair behavior remains
unverified. Sharp Edge Preserve, original general patching and postprocessing
remain incomplete.

## Fast mode and curved-mesh original comparison — 2026-11-18

Fast is now exposed in the native tool and selected by default. Accurate remains
available; Offset Distance is enabled only for Accurate. The native Fast path
uses core mode 1: occupancy field (no distance-band computation), the same
recovered field grid/interpolation and polygonizer, and unshifted surface seeds.
The original extraction-driver test adapter now sets core mode explicitly.
Eight box operations (six Accurate, two Fast) match final vertex bits and triangle
ordering. Two symmetric-box cases return no triangles from the original driver;
native extraction produces valid geometry with decreasing volume error as
resolution increases. Besides the zero-contact retry already described below,
when seeded extraction produces no triangles the native implementation tries
cells immediately neighboring the original seeds. This handles flat occupancy
plateaus; it is an explicit robustness departure, not original-code equivalence.

The operation differential accepts an optional mesh path. For open input, the
test prepares planar boundaries identically before invoking either core; this
isolates the recovered stages and **does not validate original hole patching**.
The original bunny gives bit-identical results in both modes with this shared
preparation: Accurate 22,996 faces, Fast 23,568. A dedicated local CTest retains
this comparison (the original executable/assets remain test-only).

On `build-alpha/bunny-solid64-cut.stl` at 64/64, the original field/extraction
core produces exactly the same unwanted second component as the native core.
All vertices and triangle order match: Accurate 26,308 faces, Fast 27,160.
The prior island finding is therefore not a mismatch in these reconstructed
stages. Whether full original Make Solid culling/repair removes it remains
unverified; full-tool parity and desired topology are still open.

Reproduce locally with the preserved hash-checked oracle image:

```sh
./build-alpha/solid-operation-differential build-alpha/image-oracle
./build-alpha/solid-operation-differential build-alpha/image-oracle evidence/installed/meshmixer/models/bunnyr.obj
./build-alpha/solid-operation-differential build-alpha/image-oracle build-alpha/bunny-solid64-cut.stl
```

## Production integration — 2026-11-18

`native/mesh/solid.cpp` now connects the recovered driver grid/band policy,
immutable octree queries, raycast distance raster, component-ordered surface
seeds, scalar interpolation/gradients and seeded polygonizer. The product no
longer uses the winding-number field or Manifold LevelSet for Make Solid.
`tests/solid_operation_differential.cpp` executes original drivers
`0x1406b6d40` and `0x1406b7d80` against the same meshes: six translated-box
cases at two accuracies and three signed offsets match final vertex bits and
triangle order after exact welding. This covers the core Accurate path, not
original UI postprocessing or every input class.

Explicit numerical/robustness departures:

- Exact coincident same-orientation axis crossings are counted once for inside
  voting. Raw field ray interval processing retains recovered behavior.
- Exactly zero-valued seeds receive a positive-gradient retry and may bracket a
  zero negative endpoint. A symmetric size-two box at resolution 16 returns no
  triangles from the original extraction driver; native output is closed with
  bounds x=3..5 and volume 7.72738 (ideal 8). Doubling resolution reduces volume
  error. This departure is tested separately from bit-equivalence cases.
- Very small coordinate units are normalized before recovered kernels and
  transformed back. Insufficient world-coordinate precision is rejected.
- Exact welding on a private input copy handles STL triangle soup. General hole
  closing still uses the existing planar patcher, not recovered original patch
  mathematics. Source geometry remains immutable.

GUI Accept now appends a new solid object and hides/preserves its source.
Tests exercise preview, cancellation, Accept, undo/redo, save/reopen and later
editing. Cancellation and sample/triangle budgets protect the native extraction.

The reported cut-bunny now exports at accuracy/density 64 in about one second
on this workstation: 13,158 vertices, 26,308 faces. Independent trimesh inspection
of the exported STL reports consistent winding and watertight geometry, volume
20,896.28896 versus input 21,014.98655. It also finds **two components**, including
an unwanted eight-face island of volume 0.17042; the input has one component.
This is an unresolved topology artifact, not a complete parity pass. No island
was silently deleted to make the result appear correct.

Still missing: Sharp Edge Preserve mode, original general boundary patching,
minimum thickness, field smoothing, edge culling, repair/attribute transfer,
robust directed-ray traversal, full original GUI comparisons and broad damaged
scan coverage. These remain requirements of the active goal.

## Direct executable evidence

Input PE SHA-256:
`73a5b989e2b5dfae4577f85a15c2d95668249f4759179bf4717d82fdef69e03b`.
`tools/locate_solid.py` maps RIP-relative diagnostic/parameter references to PE
unwind function ranges. `tools/recover-solid.sh` exports only those explicitly
selected functions from the existing read-only Ghidra project. Proprietary
pseudocode remains local under `analysis/make-solid/`, outside Git/distributions.
Seventeen functions were successfully exported in this pass.

| Address | Evidence | Current interpretation |
| --- | --- | --- |
| `0x1406b6fb0` | GenerateVoxelSolid diagnostic reference and grid-sizing call | Bounding-box preparation, optional expansion, target-resolution validation, grid layout with five padding cells |
| `0x140741d00` | Original pseudocode and direct original-code comparisons | Float cell size, padded origin and integer grid dimensions; recovered below |
| `0x140581a70` | Original pseudocode | Longest nonnegative bounding-box side |
| `0x140581020` | Original pseudocode | Axis extent, maximum minus minimum |
| `0x140742450` | RaycastSolidRasterize / find-surface-voxels / compute-thin-band diagnostics | Calls initial rasterizer, examines six axis-neighbor sign products, collects surface voxels, then processes a thin band |
| `0x140743140` | Original pseudocode | Loops over grid columns, invokes a virtual ray-intersection query, processes intersections into paired intervals and writes grid samples; hit cleanup and rounding semantics still need recovery |
| `0x140742a70` | RasterizeVolume_TriangleBoxes diagnostic | Alternate rasterization/distance path; mode dispatch and complete mathematics not yet established |
| `0x140743950` | Original pseudocode | Initializes scalar grid storage |
| `0x1408756d0` | Constructor references solidResolution/solidCellSize/meshResolution/meshCellSize | Parameter registration; mapping to computation still needs tracing |

These are address-indexed observations and interpretations, not completed recovery
of the full pipeline. Decompiled signatures and guessed names are not authoritative
by themselves. The original executable remains the comparison oracle.

## First reconstructed mathematical component

For finite ordered bounds, positive resolution R, nonnegative padding P and
representable dimensions, original function `0x140741d00` computes in float:

```
e = maximum - minimum
h = max(e.x, e.y, e.z) / float(R)
origin = minimum - h * float(P)             # subtraction omitted when P = 0
N[i] = 2*P + 1 + trunc_to_integer(e[i] / h)
```

`native/mesh/solid_grid.cpp` reproduces this operation order. In particular, it
uses truncation after float division, not the ceil-based layout used by the
experimental proxy. The GenerateVoxelSolid caller supplies P = 5 in the recovered
call path.

`solid-grid-original-differential` directly invokes the preserved machine-code
function through the existing test-only PE adapter. It compared cell-size bits,
origin-coordinate bits and integer dimensions for 10,000 deterministic valid
cases, including flat axes, resolutions 1–1024 and padding 0–8. All matched
bit-for-bit. The PE entrypoint, TLS callbacks and Windows GUI are not executed.
This establishes the tested grid-layout component only. It is not yet wired into
a recovered production Make Solid pipeline.

## Next mathematics to recover and compare

Trace original ray directions, sample positions, intersection deduplication and
inside intervals; then narrow-band distances, propagation/filtering, Accurate-mode
field construction, surface extraction and edge/repair processing. Compare grid
values and intermediate meshes with original-code execution before integration.
Recover tool state semantics separately, including retaining/hiding the source on
Accept. Public implementations may assist only where their mathematical stages
can be tied to the original evidence; they do not replace that evidence.

The reported alpha failure remains unresolved. No completed Make Solid recovery,
mathematical equivalence or successful fix is claimed by this work.

## Narrow-band and field evaluation recovery

A subsequent pass exported 49 selected functions successfully. New original-code
comparisons cover these components, independently of the winding-field proxy:

- `0x140743de0`: narrow-band sampling around a surface cell. Samples are at
  `origin + (index + 0.5f) * h`. The clipped cubic neighborhood is visited in
  z/y/x order. Only inside/outside sentinel values or zero-valued cells are
  updated. Distance is computed from float points using double coordinate
  differences and a y²+x²+z² sum, then rounded to float and signed.
- The inside-query call has two explicit configurations: `(rays=1, mode=3)` or
  `(rays=5, mode=2)`. The fourth argument is absent from the initial decompilation
  but is explicit in assembly at `0x140743ffe`–`0x140744014`. Both arguments are
  now checked by the differential test. Five hundred updates match all output
  float bits, query order and mode/count arguments. Geometric query providers are
  controlled callbacks; their own spatial mathematics remains unrecovered.
- `0x1406b9670`, using `0x1406b7120`: cell-centred scalar interpolation. Grid
  indices use `floorf`, an interior clamp, then a centre-based neighbor choice.
  The trilinear terms and additions have a specific float operation order.
  Ten thousand evaluations, including out-of-grid queries, match original bits.
  This differs from the node-based, coordinate-clamped interpolation in the proxy.
- `0x1407444f0` / `0x140743d00`: oriented ray-hit interval construction, including
  adjacent same-orientation hit suppression at the original thresholds and
  carrying interval state through a negative-count retry. Of 10,000 synthetic
  cases, 8,884 defined cases matched original endpoint records exactly. Another
  1,116 reached an unseeded-interval path; the native routine explicitly rejects
  this path. Assembly loads an uninitialized interval seed at `0x140744550`,
  `0x14074458f`, `0x14074459f` and `0x1407445af`. Those cases are reported as
  rejected, not claimed as matching. Their relevance to complete original-tool
  inputs/preprocessing remains to be established. The reported GUI failure is
  not attributed to this finding.

These components live in `native/mesh/solid_raster.cpp`; the geometric providers,
full ray rasterization, complete field construction and product integration are
still required. They do not change the proxy's actual algorithm or fix its failure.

## Original polygonizer and second-grid mathematics

`0x140744ca0` creates the polygonizer. For extents ex/ey/ez and resolution R,
its float arithmetic is:

```
h_mesh = (ey/R + ex/R + ez/R) / 3
center[i] = extent[i] * 0.5f + minimum[i]
max_cell[i] = trunc(extent[i] / h_mesh) / 2 + 1  # integer division
min_cell[i] = -max_cell[i]
```

This second grid uses mean axis extent rather than the voxel grid's longest
extent. One thousand original constructors matched cell size, centre bits and
integer bounds exactly, including anisotropic and flat-axis cases.

The local executable identifies `ImplicitPolygonizer.cpp` and a `nextcwedge`
function. All 72 edge/face transitions at `0x140746610` match the recovered native
routine. The same edge numbering and traversal occur in Jules Bloomenthal's
published 1994 polygonizer, available from the author's page:
https://www.bloomenthal.com/JBloom/papers.html

The author's source was saved locally from
https://www.bloomenthal.com/JBloom/code/polygonizer.c with SHA-256
`a3cbb7262a899e4e97a986ced57b607b5512736fc2a22892132b404c874d1809`.
Its permission/attribution notice remains intact. This is a concrete source-lineage
lead, not proof that the entire original extractor is unchanged. Seed traversal and original modifications still need direct comparison before
integration. The recovered pieces below are not yet the product extractor.


## Edge convergence and complete cube topology

The portable `solid_edge_root` in `native/mesh/solid_polygonizer.cpp` reconstructs
`0x140745360`. It orders the endpoints by scalar value and uses the secant
fraction `(0 - low)/(high - low)`, followed by float coordinate interpolation.
After each field evaluation it replaces the endpoint of the same sign. The
original checks the previous residual against `1e-5f` before another iteration;
this evaluation order is preserved. This is not midpoint bisection.
Ten thousand deterministic nonlinear-field cases matched the original machine
code bit for bit, including output coordinates and the complete query trace,
with reversed endpoints, shifted isovalues and varied iteration counts.

`solid_cube_topology` reconstructs table builder `0x140746210` using the recovered
corner, incident-face and clockwise-edge tables. It preserves linked-list
prepending order for both loops and their edges. All 256 sign configurations
were compared with tables allocated by the original function; every loop and
edge matched in order. These tests establish these two components, not complete
Make Solid parity. Seed traversal, vertex attributes, full field generation and
application integration remain outstanding; the reported proxy failure remains
unresolved.


## Seeded surface extraction

`native/mesh/solid_polygonizer.cpp` now assembles the recovered extractor:

- `0x140745a70`: normalize the seed gradient, step by `cell_size / 1.1f`
  towards the opposite sign, then take at most ten gradient-following steps.
  The first normalization sums x/y/z squared terms; subsequent normalizations
  sum y/x/z, with a double square root converted to float and a `1e-6f`
  length cutoff. Brackets require strictly negative and positive endpoints.
- `0x140745950`: convert world coordinates to cell indices using
  `sign(delta) * ceil(floor(abs(delta)/(h*0.5f))*0.5f)`, preserving float
  arithmetic and the original zero/sign branch.
- `0x140746f50`: cache lattice corners; evaluate at
  `(float(index)-0.5f)*h + center`, subtracting the implicit isovalue.
- `0x1407474e0`, `0x140745ef0`, `0x140747120`: share edge vertices by the
  lexicographically ordered endpoint lattice indices, converging each new edge
  once. Native storage uses keyed containers rather than original memory pools.
- `0x140745600`: emit the recovered ordered polygon loops as triangle fans,
  respecting the orientation flag.
- `0x140747220`, `0x140746790`: follow sign-changing faces in -X,+X,-Y,+Y,-Z,+Z
  push order using a stack, cache corner values, skip visited cells and locate
  further components from remaining surface seeds.

Observed original-code comparisons:

- 10,000 seed searches and cell mappings matched, including 7,938 successful
  brackets, failed searches and all gradient-query traces.
- 512 single-cube cases (256 signs in both orientations) matched vertex bits,
  triangle order and repeated-edge reuse.
- 18 traversals driven from explicit starting cells matched vertices,
  triangles and the complete scalar-query sequence.
- 54 **complete seeded extractor** invocations matched the unmodified original
  `0x140746790`, with controlled implicit providers for a sphere, an ellipsoid
  and two disconnected spheres. Three resolutions, three convergence counts,
  both orientations, duplicate-component seeds, zero-gradient seeds and an
  out-of-bounds seed were exercised. Result vertex bits, ordered triangle
  indices and scalar/gradient query sequences matched. Separate output checks
  found two incident, oppositely directed triangles per edge and the expected
  Euler characteristic (2 or 4).

These comparisons do not establish original mesh-to-field provider mathematics,
attributes/colors, sharp-feature processing, mode semantics, resource/cancel
behavior or complete Make Solid tool parity. The production tool still uses the
experimental proxy and its reported failure remains unresolved. Native seeded
extraction is available for integrating the recovered field stages; it has not
been substituted for those stages or installed as a finished tool.


## Serial raycast field construction and interpolant gradient

`solid_fill_rays` reconstructs `0x140743140`: scan z then y, with X-ray
origins `(origin.x - 100*h, (y+0.5f)*h+origin.y,
h*(z+0.5f)+origin.z)`. Compute the oriented normal dot and recovered hit
intervals, floor their endpoint/grid coordinates and fill the inclusive X-cell
range with the inside sentinel. Untouched cells remain unchanged. The native
routine explicitly rejects intervals outside storage rather than performing
unchecked writes.

`solid_rasterize_rays` reconstructs the serial `0x140742450` path. It initializes
the entire grid to the outside sentinel, performs the above ray fill, then
optionally gathers interior surface cells in z/y/x order. A cell qualifies when
it differs from the outside sentinel and its value times any of its six face
neighbors is strictly negative. The complete surface list is built before any
narrow-band updates, then processed in order through `solid_sample_band_cell`.

One hundred original/native ray-fill grids and ray-origin sequences matched bit
for bit. Forty complete original serial rasterization calls matched grid bits,
ray queries, nearest-point queries and requested inside-classification ray counts
and modes, exercising band on/off, both sentinel signs, three band radii and
robust classification. The original computed triangle normals from supplied
mesh storage; its ray, nearest and inside providers were controlled callbacks.
Only timing/debug/CRT imports were supplied by the test host. This does not
establish original spatial-query or full mesh-to-field parity.

`solid_grid_gradient` reconstructs `0x1406b8400`. It uses the same cell-centered
interpolation neighborhood as the scalar evaluator and analytically differentiates
the trilinear weights, preserving the original float operation order. The
returned vector is **not divided by h**. Ten thousand interior/extrapolated
queries matched all three gradient components bit for bit; the existing 10,000
scalar-value comparisons still pass after sharing the neighborhood calculation.
The implicit wrapper at `0x1406b7470` obtains its scalar value from its Value
method and subtracts the isovalue separately, then requests this gradient.

Spatial-query recovery continues through original octree routines
`0x140670a40` (axis rays), `0x1406726f0` (nearest triangle), and their double
precision triangle intersection/distance kernels. The current production proxy
and its reported failure are unchanged.


## Original spatial primitive and leaf mathematics

`native/mesh/solid_queries.cpp` reconstructs these original stages:

- `0x140a3b520`: double-sided forward ray/triangle intersection. The signed
  normal/direction denominator uses the original `1e-12` parallel threshold;
  unnormalized barycentrics and the forward parameter are tested before reciprocal
  scaling. Edge inclusion and signed zero behavior are retained.
- `0x140a6b550`: double point/triangle distance using its original region branches
  and expression order, returning squared distance, barycentrics and closest point.
  The native entry point explicitly rejects a zero/nonfinite determinant. These
  rejected degenerate distance cases are not claimed equivalent to the original's
  unchecked arithmetic; their complete mesh-query handling remains to establish.
- `0x14067a4c0` and the triangle processing in `0x140670a40`: axis-ray triangle
  bounds filtering, double intersection, conversion of the parameter to float,
  then float hit coordinates. The result retains the triangle ID.
- Triangle processing in `0x1406726f0`: compare the distance after conversion to
  float against the current float distance squared; compute `sqrtf`; accumulate
  barycentric vertex products after individually converting each to float. Merely
  casting the double closest point would give a different numerical contract.
- `0x1405d82f0`: float-input rasterizer normals. Each double edge is normalized
  with `0x140a30460`, the bit seed `0x5fe6ec85e7de30da` followed by one Newton
  inverse-square-root step. Cross the already normalized edges, normalize the
  result with double sqrt, then convert to float.
- `0x140582220`: separate double-input classification normals. Normalize edges
  with reciprocal double sqrt before crossing and normalizing the result. Both
  normal paths return zero when the final length is nonfinite or below float
  epsilon. Assembly, rather than the decompiler's flattened product expressions,
  established that each edge component is multiplied by its inverse length
  **before** the cross-product multiplication. An initial double-normal mismatch
  was corrected using this evidence.

Observed comparisons against unchanged original machine code:

- 20,000 ray and point queries: exact squared-distance, closest-point, barycentric
  and hit-parameter bits, with 2,079 ray hits.
- 40 ray parallel-threshold and edge/vertex boundary cases, including adjacent
  representable directions around +/-`1e-12` and signed zero.
- 10,000 float and double normal pairs matched bit for bit, including repeated
  vertices and float coordinate scales from `1e-8` through `1e8`.
- 10,000 original spatial leaf invocations using supplied leaf membership and
  triangle geometry: all float nearest-point/distance/triangle results and 2,167
  axis-ray hit records matched. These calls execute the original leaf routines,
  not a synthetic replacement for their geometry kernels.

This proves primitive and leaf processing for the exercised inputs, not complete
original octree construction/traversal, robust inside voting, performance or
production Make Solid integration. Inside direction generation also references a
runtime-initialized angle constant (`0x1417c2508`), which is zero in the raw PE image.
Its initializer at `0x140011240` doubles `0x1417c2500`; raw-image tests must recover
that prerequisite before claiming original random-direction behavior.


## Inside voting, recovered octree and real-mesh signed fields

`solid_random_direction` reconstructs the three-dimensional path at `0x140a3f2c0`:
two CRT-range integer draws, azimuth in `[0,2*pi]`, X component in `[-1,1]`,
and the remaining radius `sqrt(abs(1-x*x))` times cosine/sine. The raw PE angle
prerequisite was recovered: `0x1400111b0` stores `4*atan(1)` at `0x1417c2500`,
then `0x140011240` doubles it at `0x1417c2508`. The test executes those two
original initializers; it does not silently use the raw zero angle.

`solid_classify_inside` reconstructs `0x1406766d0` for all four internal query
modes: parity of all random-ray hits (0), first-hit normal direction (1), signed
votes from all random-ray hit normals (2), and positive-axis ray normal votes
with the ray count capped at three (3). Random directions are normalized in
double, rounded to float for the ray provider, but retained in double for the
normal-dot vote. Zero/tangent normal dots vote negative; an inside result needs
strictly more than half of the float-divided votes. Ten thousand direction
samples and ten thousand classifications matched original results, complete ray
and triangle query sequences, and random draw consumption. Controlled integer
and hit providers establish the math, not Windows CRT random-state equivalence.

`native/mesh/solid_octree.cpp` implements immutable construction and nearest/axis
traversal from `IMeshOctree`:

- The original default constructor at `0x14066d320` uses padding factor 4 and
  maximum depth 12. Root bounds use the original center/longest-extent helpers;
  root width is `(4*2)*longest_extent`, independently of rounded root corners.
- `0x140674dd0` determines each triangle's centroid and three max-component
  vertex radii, updates visited node bounds, then uses the recovered clearance
  test to keep it in the node or descend. Child XYZ bits follow the signs of
  the centroid's offsets from its indexed cell center.
- `0x140673e50` establishes child depth/indices and initial cell bounds.
  Native ownership and membership containers replace the original pools/sets.
- `0x1406726f0` visits children by the original float point-to-box distance,
  prunes against current float nearest distance squared, then processes the
  node's own triangles. The native eight-child insertion ordering uses stack
  storage without per-node query allocations.
- `0x140670a40` uses the original positive-axis box test, processes a node's
  triangles, then its children in index order. Axis hit records can be returned
  in traversal order or sorted along the ray.

One hundred original root/insertion layouts matched all node bounds, depths,
indices and memberships. Root setup used original center/extent helpers and
constructor defaults; node allocation/insertion executed unchanged original
code. Ten thousand queries over those hierarchies matched original nearest
float points/distances/IDs and both raw and sorted axis-hit records.

Nine **real-mesh signed fields** now match bit for bit across three translated,
anisotropic box scales and three resolutions. The original side executes its
own tree insertion, nearest/axis traversal, float normals, internal mode-3
inside classifier, serial ray rasterization and narrow-band sampling on actual
triangle geometry. The native side assembles the corresponding recovered
components. Spatial callbacks are no longer fabricated hit/nearest/inside
results in this comparison. These are field-stage comparisons, not complete
Make Solid tool runs, curved/damaged scan coverage or evidence of all-mode parity.

General directed-ray octree traversal, production driver/seed setup and mode/UI
integration remain incomplete. The original serial field driver at
`0x1406b6d40` and polygonizer wrappers at `0x140744c00`/`0x140744f30` have now been
located for the next integration step. The polygonizer wrapper supplies ten
edge-convergence iterations. The existing product proxy and reported failure
remain unchanged.


## Driver layout/band policy and extraction seed preparation

`solid_driver_grid` in `native/mesh/solid_driver.cpp` reconstructs the policy
in `0x1406b6d40` and `0x1406b6fb0`. The distance-field path expands input bounds
only for positive offsets, then uses the recovered five-cell padded grid.
The narrow-band radius is `clamp(solid_resolution / mesh_resolution + 1, 2, 10)`
with unsigned integer division. If the offset magnitude exceeds `(radius-1)*h`,
raise the radius to `ceil(abs(offset)/h)+1`. The reported band extent is
`float(radius-1)*h`. Internal mode zero enables distance sampling; nonzero modes
retain occupancy sentinels at this stage. These are internal field modes, not a
claim that all four user-visible modes have been integrated.

The real-mesh field differential now also executes **108 original driver calls**
on the nine box cases, varying two mesh densities, zero/positive/negative offsets,
and distance versus occupancy mode. Layout bits, dimensions, radius, band extent
and the complete resulting scalar buffers match the native policy plus recovered
field stages. The original constructor at `0x1406b5c50` establishes inside=-1,
outside=+1, solid/mesh resolution 128, zero offset and quick/closed-input flag true.

`solid_surface_seeds` reconstructs the input ordering used at `0x1406b9bc0`:
collect live face components with a stack traversal, using the three edge-neighbor
slots in order; choose each component's face ordinals 0, 500, 1000, ...; compute
its centroid and optionally move it by the signed offset along the normal from
`0x140581f30` (exact double edge normalization, then float normal).
Assembly at `0x1406b9d09` through `0x1406b9d40` establishes the centroid grouping
`vertex2 + (vertex0 + vertex1)` before multiplying by float one-third. An initial
one-bit mismatch from flattened pseudocode grouping was corrected at this point.
Nine component-ordered seed sets matched original point bits on two disconnected
curved grids at each of three sizes and three offsets; the larger components
exercise sampling beyond the 500th and 1000th faces.

The extraction driver at `0x1406b7d80` derives polygonizer bounds from the padded
field origin through `origin + dimensions*h`, supplies mesh resolution and ten
root iterations, seeds with the input mesh, and uses offset only for distance
mode. It passes `0x101` to the polygonizer wrapper, then reverses result orientation
and normals via `0x1405d06f0`. Boundary preparation (`0x1406b75d0`), optional field
filter/thickness stages and post-extraction culling are still separate requirements.
The default boundary option does close input holes on a copy before fast queries;
its general patch mathematics is not established by the planar MeshLux patcher.

`tools/trace_solid_calls.py` now locates direct-call leads from the hash-verified
original PE and follows chained x64 unwind records to the parent function. This
corrected misleading fragment owners such as `0x1406b6d7b` to `0x1406b6d40`.
It is a read-only locator, not runtime proof of the discovered call chains.
The production proxy has not been replaced in this pass; complete Make Solid
parity and the reported cut-bunny failure remain unresolved.

## Persistent original-context remeshing comparison (2026-11-20)

`solid-remesh-pass-differential --repeat` retains one original mesh and context
for ten calls to `0x1406d38d0` per fixture. Maximum length is FLT_MAX, minimum
length is 0.4 or 0.9, smoothing is 0.01, linear sizing is configured, and feature
thresholds are 0 or 0.75. The same 24 cube/bipyramid variations produce 240
matching passes and 87 split/collapse/cleanup/flip mutations (splits disabled).
Native compact IDs are composed back to persistent original slots after each
call; comparisons include positions/normals bitwise, auxiliary attributes,
ordered triangles, feature membership and ordered adjacency. Original allocation
state survives all ten calls.

The first fixture exported after its tenth call is independently watertight and
consistently wound: 8 vertices, 12 faces, volume 3.8357557607104416, Euler 2.
All 62 tests pass. This test excludes interleaved Sharp projection and the final
three split-enabled passes. It does not establish general pool-reuse parity,
full Sharp behavior or performance.

## Interleaved Sharp projection and final-phase regression (2026-11-20)

The combined harness `--project` retains an original context and source-surface
provider over ten remesh/project iterations on each of 24 fixtures. All 240
passes match vertex bits, auxiliary attributes, constraints, ordered adjacency
and projection distance statistics; 84 remeshing mutations occur. The projected
tenth-pass first fixture independently has 8 vertices, 12 faces, watertight
consistent winding, volume 5.188578292568431 and Euler 2.

`--schedule` restores split thresholds for three final passes after ten projected
iterations (radius=1.5*minimum, maximum=2*minimum). The harness reads the original
vertex/face free lists before each call to compose correspondence for newly
allocated slots; those maps do not control native geometry calculations. The
enabled CTest regression fails at case 36, face 26, corner 0: original vertex 0
versus native vertex 7. Vertex float bits and liveness comparisons pass first.
Temporarily disabling final-pass flips on both original and native sides yields
the same discrepancy; those diagnostic edits were reverted. This narrows the
failure to split-stage processing/correspondence, but does not yet prove its
cause. Original raw split `0x1405d1550` sorts incident face IDs via
`0x1405931c0`; native raw split sorts compact IDs. Storage order is a lead for
further investigation.

Build passes; 63/64 tests pass, with the new full phase-schedule test left enabled
and failing. Sharp remains unavailable. Original warm-start/extraction, broader
assets and production performance remain outside this comparison.

## Persistent slot ordering resolves final-phase regression (2026-11-20)

The earlier case-36 failure is resolved without changing the exact comparisons.
Its first final-pass input has live vertex slots 1,2,3,4,5,6 and live face slots
0,2,5,6,7,8,10,11; the original face free-list allocation order starts 9,3,4,1.
Using compact IDs to sort incident faces changes which child receives each
reused slot, and affects subsequent processing.

`SolidRemeshSlotOrder` retains logical vertex/face IDs and ordered allocation
queues over compact native meshes. Raw split orders incident faces by logical
ID; whole split orders equal-length proposals by logical canonical endpoints;
flip proposals are processed by logical face ID. The split/flip-only combined
pass consumes allocation queues and returns updated identity state. Supplying
this state with collapse enabled is rejected explicitly: native deletion history
is a separate unfinished part of the owning context.

The schedule harness initializes the final phase once from the reference pool
state, then carries only native identities/remaining queues for three calls.
This is a valid supplied sparse-state differential test, not evidence of native
free-list reconstruction across earlier collapses. All 312 passes and 1,393
mutations match; all 64 tests pass. The thirteenth-pass export independently has
98 vertices, 192 faces, one watertight consistently wound component, volume
5.188579553302744 and Euler 2. Sharp remains disabled pending independent native
deletion tracking, warm-start integration, broader verification and performance.

## Native deletion history and complete refinement loop (2026-11-20)

The reference-supplied final-phase snapshot used in the preceding checkpoint
is removed. Native state now starts with identity maps and empty free lists.
Original raw collapse `0x1405c3260` sorts incident faces with `0x1405931c0`,
then removes them via `0x1405cf7d0`. The native collapse pass records that removal
sequence in input identities. Cleanup removes three faces in adjacency order and
immediately reuses the last, leaving the first two on the free list. Removed
vertex identities and remaining face identities are pushed onto native LIFO
queues; splits consume queues before allocating fresh high-water slots.

`--schedule` compares both full free lists and pool extents after every one of
312 passes, alongside geometry/attributes/constraints/adjacency. No oracle pool
metadata is passed to native calculations. All comparisons pass (1,393 mutations).
Collapse with nonmonotonic logical IDs remains explicitly rejected; Sharp's
initial no-split phase keeps monotonic identities, followed only by split/flip.

`solid_sharp_refine` now implements original `0x140bc4f90`: ten remesh/project
iterations at radius*(2/3), maximum FLT_MAX, smoothing .01, then three iterations
with minimum/smoothing zero and maximum radius*(4/3). It owns native identity and
allocation state, constraints and cancellation/triangle-budget forwarding.
`--driver` invokes the actual original `0x140bc4f90` against the same configured
source provider, mesh and feature graph. All 24 complete calls match (1,393
mutations), including pool history. Independent output inspection: 98 vertices,
192 faces, one watertight consistently wound component, volume 5.188579553302744,
Euler 2. Full build and all 65 tests pass.

The full Make Solid Sharp wrapper `0x1409cf990` still needs warm-start and
automatic-radius integration and comparison before product enablement. The
fixture comparison does not establish performance or broader geometry behavior.

## Complete post-extraction Sharp wrapper and mean-value mode (2026-11-20)

Native `solid_sharp_finish` now follows original `0x1409cf990`: three uniform
relaxation passes at .3, nearest-source projection (`0x1409d0150`), automatic
mean-edge radius (`0x1405ed880`), feature construction and full refinement. Edge
statistics sample all three edges of every live triangle in storage order; each
float length is divided by 3 before accumulation, then divided by triangle count.
It is not a unique-edge average. The minimum starts at FLT_MAX and maximum at
FLT_MIN, preserving the original empty/degenerate statistics behavior.

The original wrapper first failed exact positions despite matching warm-start
and radius statistics. Recovering `0x14050ed60`, called by `0x140bc50d0`, showed
that Sharp enables context `+0x10a=1`. The earlier direct-loop tests used the
constructor default zero and therefore validated uniform centroids, not Sharp's
enabled mode. `0x1405f2c00` obtains neighbor order through `0x1405d2e40`, then
weights through `0x1405f0ac0`. These are mean-value weights, not cotangents:

- Normalize the center-to-neighbor vector in double precision. Edge lengths below
  1e-5 get zero weight; normalization uses a 1e-12 cutoff.
- For the opposite vertex of each incident edge face, normalize center-to-opposite
  and compute cross magnitude divided by 1+clamped dot: the half-angle tangent.
  Add finite contributions, divide by edge length, and round that weight to float.
- Sum float weights in double. Below total .0001, replace with uniform weights.
  Normalize by dividing each float weight by float(total).
- Accumulate weighted neighbor positions in float adjacency order, then use the
  existing simultaneous strength blend. Feature vertices remain locked.

After implementing this mode, all 24 `--wrapper` runs match the actual original
`0x1409cf990`, including pool history, exact positions/normals/attributes and
ordered adjacency (459 mutations). Fixtures vary source scale (1/.001) and aspect
ratio as well as geometry. Warm-start positions and raw/warmed edge statistics
are separately checked. Some fixtures reproduce original duplicate-triangle
warnings; matching raw geometry does not imply a valid final solid.

The first wrapper export independently has 26 vertices, 48 faces, one watertight
consistently wound component, volume 4.653102507581433, Euler 2. Full build and
all 66 tests pass. `DeleteCriticalSection` is now bound to the isolated harness's
single-thread platform adapter for original context cleanup; geometry is unpatched.
Sharp still needs full field/extractor/product integration, real-asset coverage
and performance work before enablement.

## Working Sharp Make Solid integration and efficiency research (2026-11-20)

`SolidType::Sharp` now connects recovered occupancy/extraction to
`solid_sharp_finish`, final welding/validation, and the existing native tool
transaction. The Qt combo exposes Sharp Edge Preserve and the CLI accepts an
optional final `sharp` argument. GUI automation now exercises Sharp immediate
cancel, preview cancel, density-change invalidation, accept, undo/redo, save,
reopen and export. The saved Sharp result also reopens/exports in a fresh process.

Full Sharp pipeline comparisons cover two box cases and the installed bunny
at 32/16. The original/native bunny uses identically prepared planar boundaries;
general original hole repair is not established. Raw Sharp geometry is compared
before finalization, and complete production output is compared as exact
oriented coordinate triangles (allowing storage renumbering). All 70 tests pass.

Two coarse bunny attempts originally failed duplicate-face validation. The
remesher left isolated opposite-face components enclosing no volume, a raw
behavior also produced by the original. Native-only finalization now removes
exactly isolated two-face opposite shells, leaving open sheets, attached
duplicates and all valid components untouched. Tests protect those boundaries.
It does not suppress other invalid topology or change the raw oracle stages.
Full Make Solid failure messages now expose duplicate faces, isolated vertices
and nonmanifold vertices as well as the previous counts.

Independently inspected Sharp exports are one watertight consistently wound
component, Euler 2: bunny 16/8 (132 vertices, 260 faces, volume
25463.60905912703), 32/16 (734,1464,27011.187922744575), and 64/32
(3768,7532,27577.878699537116). GUI and fresh-process saved-project exports
both have 286 vertices, 568 faces and volume 7.9814158404703965.

Performance is still a major gap. Release CLI observations are 2.211 s for
32/16 and 47.492 s for 64/32. A separate gprof build and primary-source research
show repeated whole-mesh reconstruction dominates: see
[measured efficiency research](MESHMIXER_EFFICIENCY_RESEARCH.md). This research
does not implement the next mutable-storage optimization or establish parity.

## Local flip mutation in the working program (2026-11-20)

`RecordPool::release` now retires unshared slots into the actual native free list.
`Mesh::replace_triangles` detaches all replaced faces first, then reconnects in
caller order, preserving original primary edge-face and vertex incidence order.
It updates reference counts, edge lookup, inline/overflow lists and nonmanifold
overflow state locally. Detached adjacency nodes are recycled. No other vertex
or face records are recreated. `solid_remesh_flip_in_place` retains the original
rotation/eligibility math, and production flip passes use it. The previous
immutable helper remains for reference/correspondence consumers.

All 1,476 direct accepted original flips now additionally compare the local
operator's ordered adjacency and edge-slot geometry/counts/free-head. Vertex/face
addresses and edge extent remain stable. The original comparison includes boundary
quads; full repeated and real bunny workflows cover more complex neighborhoods.
Full build and all 70 tests pass, including native GUI/project history and export.

The 64/32 bunny Release run changes from 47.492 to 26.944 seconds, with a
byte-identical 3,768-vertex/7,532-face STL. Independent inspection retains one
watertight consistently wound component, Euler 2 and volume 27577.878699537116.
The 32/16 run changes from 2.211 to 1.629 seconds. Single-run timing limits still
apply. A new profile removes exactly 214 whole-mesh adjacency restores and cuts
triangle appends from 941,594 to 674,710. See the efficiency research follow-up.

The desktop `MeshLux` launcher still referenced an older `build/meshmixer-linux`
binary; that target and its core executable have now been rebuilt. GUI smoke and
fresh-process Sharp reopening passed against that exact target. The updated
native executable was launched with the bunny source for direct use. Local split
and collapse migration, broader parity and performance remain unfinished.

## Local split follow-up (2026-11-20)

Sharp now applies recovered edge splits directly to its private working mesh.
Existing vertex and face records stay in place; only affected incidence and new
records change. The original executable comparison covers 2,000 attempts (1,467
accepted, 533 rejected), including ordered adjacency, edge-slot identities,
record attributes and stable existing record addresses. All 70 checks passed.

Single Release bunny observations are 0.704 s at accuracy/density 32/16 and
7.625 s at 64/32, compared with baseline 2.211 s and 47.492 s. Both exported STLs
are byte-identical to their baseline. The 64/32 output remains one watertight,
consistently wound component, Euler 2, volume 27577.878699537116.

The 64/32 profile now records 736 global adjacency restores rather than 3,945:
1,600 flips and 1,609 splits no longer require a whole-mesh restore. Triangle
appends fall from 23,087,486 to 3,725,492. Local collapse is still pending.
These observations do not establish end-to-end performance parity with Meshmixer.

The normal desktop target in `build/` was rebuilt. Its offscreen GUI workflow
receipt reports success, and a separate process reopened/exported the saved
Sharp project successfully. An already running process retains its loaded build;
reopening the application uses the updated binary.
[Measurement record](evidence/sharp-local-split-2026-11-20.json).

## Local collapse follow-up (2026-11-20)

The production Sharp collapse pass now rewires affected faces, removes the two
incident faces and releases the removed vertex locally. Sparse IDs remain stable
through the batch schedule; compaction and constraint remapping happen once at
the phase boundary. Fixed-position metadata is captured before mutation.
The immutable reference helper remains available for comparisons.

All 70 checks passed, including constrained and repeated original-code
comparisons. The expanded direct collapse comparison also matches live edge
slot identities, incidence, pool live count and free-head. Dead-slot reference
encoding differs (original terminal sentinel 0x7fffffff versus native complemented
free-list sentinel); no claim of identical dead-record bytes is made.

One Release 64/32 bunny run took **1.477 seconds**, compared with 7.625 seconds
after local splits and 47.492 seconds at baseline. Its STL is byte-identical to
the baseline: 3,768 vertices, 7,532 triangles, one watertight consistently wound
component, Euler 2, volume 27577.878699537116. These are single timing observations;
complete end-to-end original performance parity remains unproven.

The normal desktop binary was rebuilt. Its offscreen GUI workflow passed and a
fresh process reopened/exported its saved Sharp project. Existing running
processes retain their loaded version. Full Make Solid functionality, advanced
parameters and owner-anchor workflow parity remain unfinished.

## Advanced controls and thickness field update (2026-11-20)

Extended the diagnostic locator to include `minThicknessWorld`,
`edgeCollapseThresh`, `closeHoles`, `autoRepair`, `transferFaceGroups` and
`colorTransferMode`. Original tool registration maps thickness through vtable
slots +0x250/+0x258; these convert between scene/world units and internal units.
Edge-cull threshold maps through +0x1f8/+0x200 and internal state +0x2c8.
The Make Solid controller copies minimum thickness to +0x1c, culling to +0x20,
close boundaries to +0x24, repair to +0x25, transfer groups to +0x26.
Reset `0x1409cf730` sets thickness 0, cull threshold 0.5, close true, repair false,
transfer groups true, and resolutions 128. Native defaults/ranges still require
separate tool-level reconciliation.

The main controller `0x1409cfb30` sends thickness to `0x1406b8a60` (field context
+0xc4) and culling to `0x1406b8a50` (+0xd4). Orchestrator `0x1406b93b0` applies
thickness only when +0xc4 > 0 and distance mode +0x54 == 0, after field generation
and before optional field smoothing and extraction. Blocky bypasses this path.

`0x1406b8c20` computes a target half-thickness from max(requested thickness,
cell size), obtains source samples and measures local thickness, applies inside
queries, then invokes `0x1406baa30`. This last kernel unions a sphere into the
cell-centred distance field: clipped floor-index bounds include caller padding;
visitation is z/y/x; distance uses float squared terms in y/x/z order, double
sqrt rounded to float, then subtracts radius. It changes a cell only when this
sphere distance is smaller than its previous value.

Native `solid_stamp_thickness_sphere` now reproduces this kernel. A direct
original-code comparison checks all float bits on 1,000 randomized grids with
varied centres, radii, padding, dimensions and pre-existing signed field values.
The first oracle attempt aborted because floorf was unbound; binding the actual
floorf import fixed the test setup. The 1,000 comparisons then passed.

This is a recovered building block, **not an implemented minimum-thickness
feature**. Sample generation, measurement, acceptance thresholds, cancellation
and sphere sequencing still need recovery and full-tool validation before
production integration. No proxy thickness control was added to the GUI.
Original pseudocode remains ignored local analysis, outside distributed code.

## Thickness centre measurement (2026-11-20)

Recovered task callbacks behind vtables `0x141341a00` and `0x1413419b0`.
The first worker `0x1406b7fd0` reads each 24-byte source surface sample, obtains
its triangle normal via `0x1405cb0f0`, offsets the sample inward by one quarter
of the source minimum triangle-edge length, and keeps candidates passing the
original inside query (four rays). The second worker `0x1406b8170` invokes
`0x1406ba610` for each 16-byte centre/distance candidate with 30 iterations.

Native `solid_measure_thickness` now reproduces `0x1406ba610`. Each iteration
queries the nearest source point, subtracts the current centre and computes
float y²+x²+z² followed by double sqrt rounded to float. Length <= 1e-6 zeros
the direction and length; otherwise float reciprocal normalization applies.
If distance is below target radius, move away by
`min((radius-distance)*0.25f, radius*0.2f)` and retain that distance. The stored
distance is the most recent short-distance iteration, not an unconditional
final query or minimum over the iterations. Zero iterations produces distance 0.

The direct executable comparison checks 1,000 measurements across 0–34
iterations, varied positions/radii, coincident and near-coincident nearest
points, and a nonuniform affine nearest-point provider. Final centre/distance
float bits and the entire ordered query sequence match. Geometric nearest
provider correctness remains covered separately by the existing query oracles.

Additional dispatch evidence: target radius is
`max(requestedThickness, cellSize)*0.5f`; stamp radius is
`max(targetRadius, cellSize*0.75f)`. Post-measurement candidates require strict
`distance > 0.001f` and `distance < targetRadius*0.95f`, then another inside
query before the sphere field union. Surface sampling uses original
`0x140751440`: random triangle choice and barycentrics with rejection, minimum
spacing and termination rules. Replacing it with every vertex or arbitrary
uniform samples would change tool results; this stage is still pending.
Minimum thickness remains unexposed until that stage and integration work.

## Thickness source sampling schedule (2026-11-20)

Native `solid_sample_surface` now reproduces `0x140751440` for explicit finite
triangles, positive sample radius, positive failure limit and sample ceiling.
Each proposal consumes exactly three CRT-range random integers. The first
selects a triangle uniformly by index (not area weighting), with endpoint
clamping. The next two produce `root=sqrtf(float(r1/32767.0))` and
`split=float(r2/32767.0)`, then barycentric weights
`1-root`, `(1-split)*root`, and `root*split`. Float coordinate sums preserve the
original two-add order.

Reject a proposal if float distance to any accepted sample is strictly less
than the sum of sample radii. Distance uses y²+x²+z² float arithmetic, double
sqrt rounded to float. An accepted proposal resets the consecutive rejection
count; rejected proposals increment it. Stop at the failure limit or sample
ceiling. The original uses spatial buckets when enabled; the native helper
currently evaluates the same predicate by linear traversal. It supports
cancellation and validates its explicit random source. It does not silently
truncate a production tool operation because it is not yet wired into one.

One hundred direct original sampler runs compare every accepted point bit,
triangle provenance, sample count and total random-call count. Inputs vary
triangle coordinates, spacing radii, sample ceilings, rejection limits and CRT
streams. These use the original non-accelerated predicate path; accelerated
original sampling and large-input performance remain unverified. The existing
1,000 measurement and 1,000 sphere-field comparisons also remain in this test.

Before enabling minimum thickness, connect the sampling stage to the recovered
inward offset, inside queries, measurement and sphere update, with production
resource bounds. The general directed inside-query traversal needed by those
queries remains an integration requirement; substituting axis-only queries
would change the reference behavior. No GUI control was added at this stage.

## Directed octree and geometric inside queries (2026-11-20)

Added native `SolidQueryTree::directed_hits` from `0x1406712e0` and its wrapper
`0x140671600`. The ray object `0x14066d5a0` stores float inverse direction and
sign choices. Node traversal first accepts an origin within the bounds;
otherwise the float slab predicate `0x14062d440` tests X/Y overlap, narrows
that interval, and tests Z overlap. It does not add an unrelated positive-ray
box cutoff. Each node visits its triangle IDs then child slots in index order.
The existing recovered double triangle predicate supplies a parameter rounded
to float before float direction multiplication and origin addition.

Expanded the octree original-code comparison with 10,000 raw directed rays.
Hit counts, order, triangle IDs and point bits match. The geometry includes
random triangles at several scales and closed cubes; queries include deliberate
interior cube points and rays aimed through triangle centres. Another 20,000
comparisons run the complete original tree-backed inside classifier with four
rays, both parity mode 0 and oriented-normal mode 2, against native traversal
and voting. Classification and random-call consumption agree. The existing
nearest and axis comparisons remain in that test.

Production Make Solid now supplies directed traversal and a per-operation
CRT-compatible random stream to its recovered inside classifier. Fixed-axis
mode 3 remains unchanged. The stream is isolated from concurrent tools; the
original application's global random state after arbitrary unrelated tools is
not claimed to match. First-hit mode 1 and sorted directed-hit tie semantics
remain separate requirements, not covered by this raw traversal comparison.
The minimum-thickness workflow itself still needs the recovered stages
connected, resource limits and real geometry/output validation.

## Integrated Min Thickness checkpoint (2026-11-20)

Accurate Make Solid now exposes Min Thickness in the native dialog and as the
optional CLI argument after Solid Type. It runs recovered sampling (spacing
0.1*target radius, 50 consecutive rejections), inward candidate generation,
four-ray parity inside queries, 30 nearest-point relaxation iterations, strict
distance filtering and padded sphere field unions before surface extraction.
The source stays immutable and the output is actual mesh geometry. Zero keeps
the previous behavior; other modes reject nonzero thickness at the core boundary
and disable the GUI control. Parameter changes invalidate the preview.

Corrected the earlier source-statistic interpretation: `0x1405ed880` writes
minimum, maximum and mean to its second, third and fourth arguments respectively.
The thickness caller uses the **minimum** times 0.25 for its inward offset.
The earlier mean-edge description was wrong and is corrected above.

Native sampling starts with an isolated CRT-compatible stream. After candidate
generation it resets to original seed 0x12a9eceb and discards one draw before
measurement/final containment. This reproduces the recovered reseed point,
while arbitrary prior application-global random state is not reproduced.
A configurable sample ceiling defaults to 100,000. Reaching it throws rather
than committing a silently truncated sample set. Sampling remains linear in
previous accepted samples, so large-source performance still needs work.

Real output experiment on `tests/fixtures/thin-plate.obj` (2 by 2 by 0.1):
accuracy/density 64/64, zero offset, requested Min Thickness 0.4. One CLI run
took 0.245 s (baseline 0.113 s). Independent trimesh inspection reports one
watertight consistently wound component, volume 2.174918165245724 (baseline
0.3964732666527351), Z bounds -0.22946205735206604 to 0.2295057773590088.
Three off-seam vertical ray thicknesses were 0.44501739286911346,
0.4430644656081053 and 0.445510888709733. The exact centre ray yielded one
reported intersection, so it is not used as thickness evidence.

The GUI workflow now accepts a thickness operation, verifies changed geometric
volume, saves project/STL, and a separate process checks reopening/export byte
identity. Core checks include real thin-plate growth, source preservation and
explicit budget failure. Full original-tool end-to-end comparison, accelerated
original sampling and broad scan coverage remain unproven. This is a working
initial thickness integration, not full Make Solid parity.

## Accelerated thickness sampler discrepancy (2026-11-20)

Extended the executable experiment to original `0x140753680` spatial-grid setup
and `0x140751440` with acceleration enabled. The initial harness crashed in
`0x1405ecbbc` with a null mesh vtable after providing only 0xc0 bytes for the
sampler context. Increasing the constructor-owned scratch context to 0x400
bytes stopped that crash; no native application code was implicated.

A reproducible discrepancy then appeared in trial 11 of the existing seeded
sampler corpus (radius 0.065, 31-sample ceiling). Original accelerated sampling
consumes 108 draws and yields a closest pair approximately 0.0927674 apart.
Original linear/native sampling consumes 111 draws and applies radius sum 0.13.
The original accelerated candidate search at `0x140753ca0` uses max sample
radius times global `0x14127ac18` (float bits 0x3f8ccccd = 1.1), while its exact
pair rejection checks the sum of both radii. Thus accelerated and linear
schedules cannot be claimed equivalent. The test preserves this observed
characterization separately, then still checks all 100 linear comparisons.
This is not a passing accelerated-equivalence claim. Exact bucket membership
and query ranges must be recovered before matching the production sampling
schedule; merely replacing linear traversal with a mathematically complete
2-radius search would preserve the current mismatch.

A real bunny attempt at accuracy 64, density 32, Accurate, Min Thickness 1
returned `Make Solid thickness sample budget exceeded` after one observed
7.234-second run. No result was committed. Current default budget is 100,000
samples. Larger-source sampling performance and the accelerated schedule are
remaining functional/performance gaps in the exposed initial thickness workflow.

## Recovered accelerated sampling (2026-11-20)

Recovered bucket insertion `0x140753850` and range enumeration `0x140750230`.
Setup origin is the minimum bounds of selected face vertices. Cell width is
`max(longestExtent*0.0078125f, setupRadius)`; the production setup radius is the
thickness target radius, distinct from the sample radius (target*0.1f).
Insertion keys use floorf((point-origin)/width). Query lower/upper keys use
floorf(((point +/- searchRadius)-origin)/width), retaining float operation order.
Cells enumerate X fastest, then Y, then Z; samples within each cell retain
insertion order. Search radius is 1.1 times maximum accepted sample radius.
The exact radius-sum predicate remains unchanged.

Native sampling now implements this accelerated schedule with a sparse map of
buckets. The linear path remains explicitly selectable for reference callers.
Expanded to 1,000 direct original runs: 500 accelerated and 500 linear. Accepted
point bits, provenance, counts and random consumption agree on each path,
including the former trial-11 mismatch. The corpus now varies coordinate scale
from 1/256 to 65536, exercising both setup-radius and extent-derived cell widths.
This resolves the observed bucket-schedule gap on that corpus, not every
possible original tool workflow.

The default thickness sample ceiling is now one million. The original 100,000
ceiling remains explicitly testable via SolidOptions; reaching any ceiling still
throws and preserves input. Under the old ceiling the bucketed bunny attempt
reported the budget error in 0.604 s versus the earlier linear 7.234 s; these
paths have different sample traces, so this is not an equal-work speed ratio.

With the new ceiling, bunny Accurate 64/32, Min Thickness 1 completed in one
13.115-second run (concurrent with suite verification), producing 2,772 vertices
and 5,540 triangles. Independent inspection: one watertight consistently wound
component, Euler 2, volume 27262.963596348633 versus zero-thickness baseline
27262.281380544493. The STLs differ. This demonstrates completion and geometric
effect, not a global wall-thickness guarantee over the bunny.

The plate 64/64 with Min Thickness 0.4 now exports 21,370 vertices and 42,736
faces, one watertight consistently wound component, Euler 2, volume
2.17431326109538. Three inspected vertical thicknesses are 0.4465538307680921,
0.4430644656081053 and 0.445374991751752. Normal desktop build, GUI thickness
workflow and separate-process reopening/export passed. Full original thickness
phase/tool comparison and broad damaged-scan testing remain pending.

## Edge-culling recovery and integration gate (2026-11-20)

Recovered `0x14074c1e0`: repeatedly scan live edge slots in increasing ID order,
skip nonmanifold/boundary candidates under the default preserve-boundary policy,
compare float y²+x²+z² with strict threshold², apply acceptance checks and local
collapse, then repeat until triangle count no longer changes.
Default cull factor is 0.5. Driver `0x1406b81c0` converts it to world length using
the Y/X/Z mean padded-field extent divided by mesh density. Blocky bypasses it.

Implemented native `solid_cull_short_edges` for closed, unflagged meshes.
It preserves sparse pool IDs during repeated scans and uses recovered midpoint
placement, normal interpolation and local collapse. It rejects unrecovered
flagged/boundary input contracts explicitly. It is not yet connected to the
production Make Solid pipeline or a GUI control.

Implemented `solid_cull_reject_move` from `0x1405e2b00`. For each incident face
with exactly one endpoint changed, compare the original approximate-edge normal
with the proposed exact-edge normalized normal. Original normal length² must
be at least 0.9 to activate the guard. Reject if proposed length² is below 0.9
or dot product below 0.01. Two thousand endpoint/move comparisons agree with
the original. Two hundred whole closed culling runs additionally agree on
live vertex/face IDs, face corner ordering and position/normal values.

Original harness work: bound single-thread critical-section imports; inspected
`0x14074cbe0` as diagnostic formatting plus OutputDebugStringA and admitted it
to the existing platform-only replacement whitelist. The first complete-pass
attempts aborted or crashed in missing critical-section/debug/iostream setup.
Binding these non-geometric paths allowed the original culling geometry code to
run. Geometry routines were not replaced.

A trial production integration produced a valid Sharp bunny STL (2,359 vertices,
4,714 faces; independently watertight, consistently wound, one component, Euler
2, volume 27586.791150910805), but four full-stage original comparisons failed.
Extending the original reference side to execute culling resolved the initial
count mismatch for several Accurate cases, while Fast/Sharp still diverged.
The existing reference reconstruction rebuilds the culled mesh, losing original
ordered adjacency. Original post-cull `0x1405e3650` also recomputes live-vertex
normals; it does not compact storage. Sparse-ID/adjacency/normal handoff therefore
needs explicit recovery and comparison before production integration.

The trial production/GUI/CLI integration was removed; the working pipeline and
its existing reference tests remain intact. The matching closed culling kernel
and direct original comparisons are retained. The observed standalone success
does not establish complete Make Solid culling parity.


## Culling connected to complete Make Solid workflows (2026-11-20)

Connected default factor-0.5 world-length culling to Fast, Accurate and Sharp;
Blocky retains its original bypass. Threshold arithmetic uses the Y/X/Z mean
padded field extent divided by mesh density. Fast projection now visits only
live vertices after culling. The native culling result retains its own sparse
mesh and ordered incidence until the following operation uses it.

Corrected the whole-operation original comparison to retain the same original
mesh from culling through Fast smoothing or Sharp refinement. The previous
comparison rebuilt that mesh before the later operation. No geometric original
routine is replaced. The expanded complete comparisons pass for controlled
prepared boxes/bunny inputs, including exact ordered Fast/Accurate positions
and faces and canonical oriented Sharp geometry. This closes the earlier
comparison/integration gate for those inputs, not general Make Solid parity.

The damaged-bunny dialog workflow passes preview/cancel, parameter revision,
accept, source/unrelated serialization checks, undo/redo, save/reopen/export and
an offset variant. Fresh-process export is identical. Independent ADMesh and
Trimesh checks validate the produced artifacts. Fast128 has 40,413 vertices,
80,822 faces, volume 27566.179336225305; captured original has 40,417/80,830 and
live original GUI has 40,465/80,926. Boundary preparation remains different.
All 77 tests pass after integration. See MAKE_SOLID_WORKFLOW.md for scope and
remaining failures; original culling UI controls are not yet reconstructed.

Boundary follow-up: original context constructor 0x1406cf720 sets placement
+0x118 to 1. The boundary wrapper leaves that default in place, whereas Sharp's
wrapper explicitly sets 0. Original sample dispatcher 0x1406da570 chooses
0x1406da950 when mode 1 is eligible, falling back to linear 0x1406da490 at
boundaries under default flags. Mode 1 uses a cubic position expression and
quadratic normal interpolation. Native boundary preparation currently uses
linear sampling. This is an observed configuration mismatch; its contribution
to the cap-shape discrepancy still needs a whole-patch comparison. Local
pseudocode exports are analysis artifacts, not distributed source.


## Mode-1 boundary placement and full-state correspondence (2026-11-21)

Recovered mode-1 sampler 0x1406da950: cubic positions and quadratic normals,
including original float operation order and normalization. Original boundary
context 0x1406cf720 leaves +0x118 at 1 and +0x10f enabled; Sharp explicitly uses
mode 0. Added area-weighted centre normal 0x1405e3330 / 0x140582220. Ten thousand
curved samples and area-weighted normals on the split test meshes compare
strictly against unchanged original code.

Traced original active face snapshots: after splitting, reused child face IDs
are appended in creation order. Collapse uses that sequence; sorting occurs
only after collapse. Native remeshing now preserves logical identity/free lists
and this ordering while relabeling dense storage. Five matched-input curved-rim
remesh snapshots agree on positions and face IDs. Complete prepared STL files
match byte-for-byte for the public fixture and damaged bunny.

Two input-state bugs were corrected. The original capture helper copied only
positions, leaving default normals instead of imported normals. Production
Make Solid also welded every open input through an STL soup conversion, dropping
normals even without actual seams. Capture now copies normals, and native only
welds duplicate-coordinate seams. Old cap metrics compared different normal
states and are superseded as matched-state evidence.

Full Fast128 original-core/native output now matches STL bytes on the damaged
bunny (40,421 vertices, 80,838 faces, volume 27566.195466256646), including
preparation, field, extraction, culling and postprocessing. The GUI-exported
source also gives byte-identical core results. Actual original GUI output still
has 80,926 faces; its settings/input-state correspondence remains unresolved.
The uncut bunny has identical oriented prepared geometry but different triangle
ordering, so strict byte verification still fails there.

## Make Solid output continued into CSG (2026-11-21)

A real repaired bunny exported/reimported into a half-box Boolean initially
failed final topology validation. Inspection found exactly one zero-area face
introduced by double-to-float coordinate conversion, despite valid double
Manifold topology. The same continuation failed on the uncut bunny too.

The native adapter now uses the library's float MeshGL export/reimport path.
Pinned source GetMeshGLImpl<float> in third_party/manifold/src/manifold.cpp sets
float epsilon times bounding-box scale as a minimum tolerance; its Manifold
constructor documents removal of degenerate triangles and unnecessary vertices.
The final native validator is unchanged. The repaired half exports 44,604 faces,
watertight and consistently wound, with zero degenerate faces and X maximum 0;
ADMesh independently reports one part with no corrections. Its volume differs
from the raw invalid float mesh by about 3.0e-7. Added full export/reimport/CSG
continuation regressions. All 80 tests pass; complete workflow evidence is in
MAKE_SOLID_WORKFLOW.md. Global intersection certification and full tool parity
are not implied.
