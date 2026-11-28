# Acceptance evidence and open work

## Surface-intersection diagnosis (2026-11-28)

Analysis → Surface intersections now reports crossings, coplanar overlaps and
non-adjacent contacts, with affected-face selection, cancellation, explicit
incomplete limits, atomic JSON and selection persistence/history. A transformed
closed-shell workflow continues through Boolean repair and filled cuts. FCL
independently checks all 14 reported exported pairs; Trimesh checks repair/cut
geometry. Real-asset scans exposed and fixed false crossings at shared vertices,
with exact rational regression evidence. Both builds compiled; all 123 tests
passed after integration. [Method, evidence and limits](SELF_INTERSECTIONS.md).
Double precision diagnosis is not fabrication certification or complete original
tool parity. Full workflow and all six examinations remain unfinished.


## Region extrusion and sparse project selections (2026-11-28)

Native hard-boundary Extrude now builds cap/wall geometry in world units, with
normal/constant/axis directions, offset/flat ends, previews and tool history.
The recorded original hard planar patch is replayed geometrically. Cube and
repaired-bunny workflows save, reopen, continue, revisit earlier projects and
pass exported geometry into cuts. A sparse-face variant exposed and fixed selection
IDs not being remapped when project geometry was compacted. Both builds compiled;
all 118 tests and the independent exported-geometry checks passed.
[Evidence and limits](EXTRUDE_WORKFLOW.md). Original soft hardening/density, complete
interaction parity and global intersection detection remain unfinished; complete
anchor and examiner acceptance remain pending.

## File-coordinate conversion and project compatibility (2026-11-28)

Implemented the observed Flip Z Y mesh import/export conversion, user preference
persistence and version-2 project storage. Version-1 projects retain direct XYZ;
an archived project reproduces its original STL bytes. Default Plane Cut is now
positive internal Y; file conversion accounts for earlier exported-positive-Z
results. The earlier raw Z default conflated the two coordinate bases.
Box and hollow-bunny workflows cover import, Align, export and fresh-process
reopening. Both builds compiled and all 111 tests passed; independent consumer
checks passed on original comparisons and current native exports.
[Evidence and limits](REFERENCE_COORDINATES.md). Full acceptance
anchors and independent examinations remain unfinished.

## Align assembly workflow (2026-11-26)

Native Align now supports base/centre/picked-surface frames, world origins,
explicit planes, translate/rotate/Flip/Roll, source/destination mouse picks,
preview/cancel, tool-reopening history and fresh-process projects. Cube and
upstream hollow-bunny workflows export, reopen, reimport and cut the aligned
geometry; independent consumers inspect transforms and resulting surfaces.
Both builds compiled and all 107 tests passed after integration.
[Controls, original captures and limits](ALIGN_WORKFLOW.md). Original scribble,
pivot and retained Ground Plane gizmo semantics remain unfinished.

The original import dialog exposed an enabled Flip Z Y setting in earlier
captures. [Coordinate evidence](REFERENCE_COORDINATES.md) qualifies the earlier
exported-positive-Z Plane Cut observation; global internal-axis correspondence
and the matching native file-boundary preference were resolved in the later coordinate checkpoint above.

## Plane Cut history follow-up (2026-11-26)

Undo now restores the source and reopens Plane Cut with its accepted settings.
Active-tool Redo reapplies the previous result; Cancel retains the source and
discards the abandoned branch, matching the recorded original cube paths.
Revising the reopened cut commits a new branch. Dedicated history tests cover
transformed geometry, unrelated edits, repeated traversal and keyboard delivery.
Independent consumers inspect the exported Redo/cancel/revised artifacts.
Both builds compiled and all 102 tests passed after the history/shortcut changes.
[Evidence and remaining history differences](PLANE_CUT_HISTORY.md). Full project
and examiner acceptance remain pending.

## Original Plane Cut comparison (2026-11-26)

Captured original GUI exports for No Fill, Minimal, Remeshed and Fixed Fill on
an analytic cube. Corrected native core/dialog defaults from X to positive Z;
regressions now accept the default and Undo on transformed-cube and hollow-bunny
inputs. Independent exported-geometry checks agree on bounds, area, closure,
volume and sampled orientation; filled triangulations differ. Original Undo
reopens the active cut tool; the history follow-up above now implements this path.
Both builds compiled and all 101 tests passed after the correction.
[Evidence and limits](PLANE_CUT_REFERENCE.md). Full original/rebuilt project and
all six examinations remain pending.

The owner-supplied Functional Usage Procedure and Six Hostile Examiners are
preserved verbatim in ACCEPTANCE_ANCHORS.md. They govern practical replacement
acceptance. Material failures found during independent use remain relevant even
when existing tests pass. The complete workflow and the combined examination
are pending. Native surface-editing tests now exercise weld, face selection,
smoothing, erasure, Inspector diagnosis, planar filling, undo/redo, project
persistence and export. These are bounded
development exercises using tetrahedra, grids and extruded polygon fixtures. Original interaction parity
and independently chosen realistic-project coverage remain pending.

## Observed development evidence

### Plane Cut checkpoint (2026-11-21)

Native Plane Cut now provides world-space plane controls, positive/negative/keep-both
results, filled caps and direct No Fill clipping of open surfaces. Transformed-cube
and actual hollow-bunny dialog workflows cover preview invalidation, invalid
normals, cancellation, object identities, history and byte-identical fresh-process
exports. Reimported halves survive Boolean reunion. Independent Trimesh inspection
checks half-space bounds, volume conservation, cap areas, cavity/material probes
and sampled reunion geometry. See [controls and limits](PLANE_CUT_WORKFLOW.md).
All 101 tests passed; original fill/interaction correspondence and full anchor
acceptance remain unfinished.

### Thickness analysis checkpoint (2026-11-21)

Analysis → Wall Thickness now measures sampled inward normal chords in world
coordinates, displays thin/above-threshold/unresolved faces, associates thin
regions with selectable/framed geometry and saves per-face/ray JSON reports.
Native dialog tests cover transformed slabs and the exported hollow bunny,
including cancellation, stale-report invalidation, source preservation, selection
history and separate-process reopening. Independent Trimesh ray casts confirm
recorded minima, including a short chord between edge-adjacent faces near the
escape-hole rim. [Method, evidence and limits](THICKNESS_ANALYSIS.md) distinguish
this sampled diagnostic from global minimum certification and original tool parity.
All 96 tests passed; full functional/examiner acceptance remains unfinished.

### Hollow checkpoint (2026-11-21)

Native Hollow subtracts a recovered Accurate inward offset from the retained outer
surface and drills user-placed escape channels. Sphere/repaired-bunny dialog tests
exercise mouse placement, asynchronous computation, parameter invalidation, failed
short holes, cancellation, source preservation, scene history and fresh-process
byte-identical exports. Trimesh independently checks outer bounds, closure,
winding, cavity material classification, a drain ray and sampled box-wall distance.
See [Hollow evidence and limits](HOLLOW_WORKFLOW.md). Original Hollow correspondence,
arbitrary-model thickness/drainage, supports and full fabrication acceptance remain
unfinished. All 91 tests passed at this checkpoint.

### Sculpt checkpoint (2026-11-21)

Native Inflate, Smooth and Drag brushes now operate through the Sculpt dialog.
Mouse-driven sphere/bunny workflows check source-preserving cancellation,
stroke undo, acceptance, scene Undo/Redo, navigation and transformed/unrelated
object integrity. Saved sculpt projects export identical geometry in separate
processes. The bunny's retained base opening is subsequently repaired through
Inspector, and repaired exports survive an exported-geometry Boolean cut.
See [controls, evidence and limits](SCULPT_WORKFLOW.md). These are native brush
implementations; original brush numerical/interaction parity remains unverified.
The full original/rebuilt project and all six examinations remain pending.

### Viewport depth checkpoint (2026-11-21)

The average-triangle-depth painter has been replaced with orthographic per-pixel
depth testing. The same winning face supplies both rendered color and mouse picking.
Previously, crossing triangles could neither display nor select the nearest surface
correctly on both sides of their intersection with a single whole-face ordering.
The `native-viewport-depth` regression constructs that case, checks both submission
orders, and sends mouse events through the actual viewport for object and face
selection. It also checks hidden objects, wire overlays, resize, reversed winding,
offscreen clipping and invalid triangles. The local screenshot is generated at
`build-alpha/viewport-depth.png`. All 81 tests passed after integration, including
the existing real-asset editing, Make Solid, reopen and downstream Boolean checks.

This closes the known depth-ordering defect affecting Sessions 1, 3 and 4. It does
not establish complete viewport parity, acceptable rendering performance across
large assemblies, or completion of any full anchor or independent examination.

### Earlier development exercises

The native Qt workspace has been compiled, rendered on the desktop and inspected.
An automated UI exercise imports/exports a tetrahedron, drags the camera, toggles
wireframe and visibility, deletes/restores an object and inserts a sphere. The
export matches the standalone native converter byte-for-byte. Eight original-code
differential tests cover selected storage, construction, topology and STL paths.
The native build and UI workflow run in GitHub CI.
These observations establish the scope of those exercises. Transform preview accept/cancel, object undo/redo, project persistence, independent
process reopen, and export of transformed coordinates are also exercised. Reference sessions
against the original application's complete project workflow have yet to be recorded.

## Functional usage coverage

| Owner session | Current observed implementation | Work still requiring implementation or reference evidence |
| --- | --- | --- |
| 1. Workspace | Qt viewport, orbit/pan/zoom/frame, OBJ/binary/ASCII STL import, object picking/list, visibility, rename, native sphere, object transforms | Reference interaction parity, standard viewpoints and complete spatial assembly |
| 2. Diagnose | Region-associated Inspector findings, transformed metrics, surface-intersection pairs, sampled wall-normal chords with thin/unresolved region selection and JSON rays | Original Inspector/Thickness correspondence, exact/near-degenerate intersection robustness and realistic imperfect-scan acceptance |
| 3. Local editing | Face painting/subtraction, edge-connected selection, grow/shrink/invert, region smoothing preview/cancel, face erasure and geometry undo/redo | Original selection/tool parity, brush selection, sculpting, further local operations and realistic project coverage |
| 4. Restructure | Object transforms/management, duplication/separation/Combine, Booleans, Make Solid offsets, remeshing, native frame Align, hard-boundary Extrude and filled/No Fill Plane Cut with keep-both outputs | Original operation correspondence, complete Align/join/extrusion, bridging and complete assembly workflows |
| 5. Sculpt | Native Inflate/Smooth/Drag, masked surface regions, stroke undo/reset, preview/cancel/accept, geometry history, transformed sphere/bunny projects and repair/Boolean continuation | Original brush semantics/variants, dynamic refinement, symmetry, broad assembly refinement and independent full-project correspondence |
| 6. Fabricate | Planar repair, dimensions/volume, native Hollow/escape holes, sampled wall-thickness diagnostics, cancellation/history/persistence and independently inspected exports | General repair, original tool parity, broader thickness/drainage validation, supports, printing environment and realistic production acceptance |
| 7. State | Object/geometry undo/redo, Transform/Smooth/planar-fill cancellation and navigable previews, atomic MeshLux save/reopen preserving object/view state | Persistent history, legacy project compatibility and substantial accumulated-state recovery |
| 8. Export | OBJ/binary/ASCII STL, repaired bunny exports and reimports | Complete finished-assembly interchange, further applicable formats, independent dimensions/topology/fabrication checks |
| 9. Revisit | Intermediate save/reopen and alternate transform version exercised | Substantial multi-tool redesign and independently validated finished outputs |

## Combined examination

All six independent examinations are pending. A common distributable release
candidate is still required. Current gaps include practical tool completeness,
geometry-operation robustness, clean-environment installation/removal, production
fabrication workflows, sustained reliability/performance and distribution provenance.

The Qt viewport uses orthographic projection and a software per-pixel depth buffer.
Color and face identity share the same depth test. Crossing-surface regression tests
exercise both draw orders and actual object/face mouse picking, hidden objects,
wire overlays and resizing. This fixes the known average-depth ordering defect;
large-scene performance and broad rendering/interaction parity remain unverified.
Scene transforms now export baked coordinates. Reference transform/selection/smoothing parity and further
geometry editing remain unfinished. No production performance equivalence has been
measured.

The private repository release contains original Autodesk reference binaries and
research artifacts. Its uploaded assets are checksum-pinned. Distribution rights
for original proprietary material and reconstructed implementation components
have yet to be established for a public application release. Third-party dependency
attribution, license review and a native distributable inventory remain pending.
The published algorithm references establish technical descriptions. Code and asset
licenses need their own provenance records when components are incorporated.

## Recording real workflow evidence

For each uninterrupted original/rebuilt project run, preserve the input asset
identities and hashes, application builds, actual parameter choices, accepted and
cancelled operations, saved intermediate projects, exported geometry, interaction
recordings and independent consumer results. Report numerical differences with
properties relevant to the performed operation. Record discovered failures and
follow them across subsequent operations and reopen cycles.

Examiner-selected cases and findings belong alongside this evidence. Acceptance
continues to depend on the owner's complete workflow and all six independent
judgments, including findings outside this development table.

## Native real-asset exercise

The optional `native-bunny-workflow` test imports the preserved `bunnyr.obj`
(SHA-256 `2b6027287893ed1c00428c5a372608f022c057f97d45b30b3f13066a078b959d`),
with 5,550 vertices and 10,996 triangles. It inserts and transforms a second object,
selects the bunny component, smooths once at strength 0.02 with boundary locking,
undoes/redoes, fills its planar 102-edge base opening, saves and reopens projects,
exports OBJ and both STL encodings, and revisits an intermediate project for an
alternate transform and repair. Native UI actions drive the editing dialogs.

The repaired bunny has 11,096 triangles and zero open boundaries. ADMesh 0.98.5
reported one connected part, zero disconnected or degenerate facets, zero reversed
facets and zero normal corrections for both final binary STL variants. Reported
volumes were 27,584.535156 and 36,720.308594 cubic coordinate units. These exports
contain the selected bunny. The sphere remains a separate object in the saved
projects. OBJ reimport reproduced the exported STL facet bytes.

Receipts, intermediate projects, exports and a workspace capture are generated in
`build/bunny-workflow`. This native regression exercise has no matched original
application recording. Full Anchor II and all six examinations remain pending.

## Duplicate and separation evidence

The pinned official mm-api names the `duplicate`, `separate` and `separateShells`
tools. Its transform example duplicates an object before a Boolean operation.
The preserved executable's RTTI contains `DuplicateSOTool`, `SeparateTool` and
`SeparateShellsTool`. These establish reference tool identities. Their full runtime
interaction contracts remain unobserved. See the pinned sources in
`reference/mm-api/python/doc/tools.rst` and
`reference/mm-api/python/examples/demo_08_transform_obj.py`.

Native tests exercise overlapping duplication, editing a duplicate independently,
partial face splitting, disconnected shell splitting, shared-boundary duplication,
vertex-only contacts, isolated vertices, invalid/overlapping/incomplete partitions,
transformed placement, geometry attributes, export, save/reopen and undo/redo IDs.
The bunny exercise now duplicates the repaired model and separates its 100-face
base cap, leaving an untouched repaired source, a 10,996-face body, a 100-face cap
and the secondary sphere. A separate Python read of the saved JSON confirmed that
the body and cap's oriented facet multiset, including vertex attributes, equals
the repaired source exactly, with identical transforms. Local results are in
`build/bunny-workflow/separated.meshlux` and `separation-consumer.json`.

Native splitting currently commits immediately, retains the original identity for
the remainder/first shell, and clears face selections. Naming and activation rules,
preview behavior and edge-versus-vertex shell semantics require original comparison.
The complete functional anchor and independent examinations remain pending.

## Geometry priority and current remeshing evidence

The owner clarified that the existing UI is sufficient for now. Implementation
priority is functioning geometry, with basic CSG followed by Make Solid. The
published algorithms guide implementation. Native regression tests and selected
original-code tests establish limited results, while the complete original/rebuilt
functional project and all six independent examinations remain pending.

The native remesher now performs local split, collapse, flip and projected
inverse-area smoothing. A three-iteration run on the repaired bunny at target
maximum edge length 1.5 and smoothing alpha 0.0225 performed 551 splits, 320
collapses, 359 flips and 16,369 vertex moves. It produced 11,558 triangles.
ADMesh 0.98.5 reported one connected part, zero disconnected or degenerate facets,
zero backward edges and no reversed facets or corrected normals. Reported volume
was 27,582.427734 cubic coordinate units, compared with 27,584.535156 before
remeshing. The local output is `analysis/samples/bunny-remeshed.stl`.

Tests cover planar area and surface preservation, unselected faces, topology,
flip-to-shorter, invalid parameters, cancellation after work begins, triangle
budgets, preview/cancel, accept, geometry undo/redo and project persistence.
Native Combine exports also preserve selected world-space facets byte-for-byte
and can feed Separate Shells. Multi-selection persists by object identity and
legacy projects retain their primary selection.

The live original process and UDP listener were observed again, and another
read-only ListObjects request timed out. Original interaction parity remains
unestablished. The original error popup was left open.

An independent Trimesh 4.5.3 check loaded and welded only exact duplicate
coordinates, without mesh repair. It reported watertight geometry, consistent
winding and Euler characteristic 2 before and after remeshing. Maximum sampled
source-to-result distance was 0.197712, and result-to-source distance was 0.147338
in model coordinate units, using vertices and triangle centroids. These sampled
distances do not bound the continuous Hausdorff distance. The reproducible consumer
script is `tools/verify_remesh_output.py`; pinned dependencies are development tools.

## Active alpha geometry update

Closed-mesh CSG now uses a pinned native C++ Manifold backend with input/output
validation and independent convex-volume export checks. The reconstructed adaptive
sharp-feature failure remains unresolved. An initial Accurate Make Solid path
handles open/damaged triangle soups through sampled winding/signed-distance fields.
Its geometry, offsets, density, cancellation, undo/redo, persistence, exported
round trips and reuse in CSG have bounded tests. Earlier coverage rows above
pre-date this update; full original-workflow and combined-examiner acceptance
remain pending. See [CSG](CSG_ALPHA.md) and [Make Solid](MAKE_SOLID_ALPHA.md).
