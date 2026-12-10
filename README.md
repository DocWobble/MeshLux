# MeshLux

A native C++/Qt mesh-editing workspace for Linux, with interactive scene editing, mesh repair, Boolean operations, remeshing, Make Solid, plane cutting, hollowing, sculpting and inspection. The repository also contains experimental relational geometry and adaptive CSG research.

**Release status:** functional research alpha; an incomplete behavioral reconstruction of classic Meshmixer, not a drop-in replacement. The original executable is used as a development reference. Full workflow and performance parity remain unfinished.

**[Run the native alpha](docs/ALPHA_USAGE.md)** · [Build from source](#build-and-run) · [Progress and validation](docs/PROGRESS_REPORT.md)

Current checkpoint: [progress report](docs/PROGRESS_REPORT.md). The build and
all 123 tests pass. Sharp Edge Preserve is now connected to Make Solid in the
native dialog and CLI, with original-code comparisons and independently inspected
bunny exports. Full functionality and performance parity remain unfinished.
[Measured performance research](docs/MESHMIXER_EFFICIENCY_RESEARCH.md) identifies
per-edit mesh reconstruction as a major implementation gap. Local flips, splits and collapses now cut
the observed 64/32 bunny runtime from 47.5 to 1.48 seconds with byte-identical
output. These are single measurements; full performance parity remains unproven.

Make Solid completes the curved-tear preview/edit/save/export workflow. With
matching input normals, the complete native Fast128 export matches the original
core byte-for-byte on the damaged bunny. Repaired exports also survive a
subsequent Boolean cut and reimport. Original GUI/control correspondence and a
failing Blocky case remain open; see the
[current workflow evidence and limitations](docs/MAKE_SOLID_WORKFLOW.md).

Try the [native alpha workflow](docs/ALPHA_USAGE.md).

Native [Hollow and escape holes](docs/HOLLOW_WORKFLOW.md) now provide asynchronous
cavity previews, mouse-placed drilling, source-preserving acceptance, cancellation,
history and saved-project exports. Nominal wall thickness remains resolution-dependent;
full original Hollow parity and fabrication acceptance remain unfinished.

[Sampled wall-thickness analysis](docs/THICKNESS_ANALYSIS.md) now links inward
normal-ray measurements to heatmapped/selectable regions and JSON reports. It
preserves geometry and distinguishes unresolved findings; it does not certify
a global minimum wall thickness or reproduce the full original Thickness tool.

Analysis → [Surface intersections](docs/SELF_INTERSECTIONS.md) now identifies
crossings and overlaps, selects affected faces and saves bounded, cancellable
reports. A closed surface is not proof that its faces do not intersect; this
double precision diagnostic does not certify fabrication suitability.

File → [Flip Z Y on mesh import/export](docs/REFERENCE_COORDINATES.md) now matches
the observed original file-boundary rotation. Projects preserve that choice;
version-1 projects retain direct XYZ. Default Plane Cut uses internal positive Y,
which exports as positive Z when conversion is enabled.

Native [region extrusion](docs/EXTRUDE_WORKFLOW.md) now builds selected caps and
walls, preserves native tool history and supports saved-project continuation.
The hard planar original case is compared independently; soft hardening, adaptive
density and global intersection checks remain unfinished.

Native [Align](docs/ALIGN_WORKFLOW.md) matches base/centre/surface frames to world
origins, planes or another object's surface, with previews, tool history,
project reopening and exported-geometry continuation. Original scribble/pivot,
Ground Plane state and broader coordinate/view correspondence remain unfinished.

[Plane Cut history](docs/PLANE_CUT_HISTORY.md) now reopens accepted tool settings
on Undo, supports active Redo shortcuts and allows revising the cut. Original
fill variants and broader tool-history correspondence remain unfinished.

Native [Plane Cut](docs/PLANE_CUT_WORKFLOW.md) supports positive/negative/keep-both
results, filled solid sections and No Fill clipping of open surfaces. Preview,
cancellation, history and saved exports are exercised on transformed and hollow
models. Original cut/fill variants and full interaction parity remain unfinished.

Make Solid now runs recovered original Fast/Accurate fields and seeded extraction.
Fast also applies the recovered three-pass smoothing and source-surface projection.
Blocky now uses the recovered voxel-face mesher. Eleven box driver comparisons
match original geometry bits/order. Curved-mesh Blocky results also match the
original core but can be nonmanifold and are rejected. Sharp uses the recovered
warm-start, radius calculation, mean-value smoothing, remeshing and projection.
Accurate now includes an initial recovered Min Thickness workflow in the dialog
and CLI, with independently inspected plate exports. Additional postprocessing remains unfinished. The cut-bunny core has a small unwanted component also
produced by the original core. See [recovery evidence](docs/MAKE_SOLID_RECOVERY.md).

See [project scope and checkpoint](docs/PROJECT_SCOPE.md) and the
[owner-provided acceptance anchors](docs/ACCEPTANCE_ANCHORS.md).

## Build and run

Requires a C++17 compiler, CMake, Ninja and Qt 5 Widgets development files.
On Debian/Ubuntu: `sudo apt install build-essential cmake ninja-build qtbase5-dev`.

```sh
cmake -S . -B build -G Ninja
cmake --build build -j 4
./build/meshmixer-linux --demo
ctest --test-dir build --output-on-failure
```

The historical binary name is currently `meshmixer-linux`; the window is named
MeshLux. Normal launch stays open. `--demo` inserts a sphere; a file path imports
OBJ or binary/ASCII STL. `--smoke-test INPUT OUTPUT_DIR` deliberately closes after testing;
CTest uses Qt offscreen, so tests do not flash a window on the desktop.

## Working now

- Shaded mesh viewport: orbit, pan, zoom, frame, wireframe and grid.
- Object picking, list selection, visibility, rename, duplicate, delete, undo and redo.
- Selected-face separation and edge-connected shell separation into editable objects.
- Object translation, rotation and uniform scale with live preview and Cancel.
- Face painting/subtraction, connected-component selection, grow/shrink and invert.
- Exact vertex welding, region smoothing with boundary locking, and face erasure.
- Copy-on-write geometry changes with preview/cancel and geometry undo/redo.
- Atomic MeshLux project save/reopen with stable object IDs, geometry, transforms,
  visibility, selection and camera state.
- OBJ and binary/ASCII STL import and selected-object export. STL imports are currently unwelded.
- Native sphere insertion and mesh statistics.
- Inspector findings linked to mesh regions, transformed dimensions/area/volume,
  and planar boundary filling with preview, cancel and geometry undo/redo.
- Reconstructed storage, mesh insertion, adjacency, STL conversion and the first
  boundary-repair stages, with optional comparisons against original machine code.

Sculpt now provides native Inflate, Smooth and Drag brushes with stroke undo,
preview/cancel/accept and geometry history. See the [sculpt workflow](docs/SCULPT_WORKFLOW.md)
for controls, evidence and original-parity limits. Additional sculpt variants,
radius-based selection brushes, shader tools and many editing functions remain
unfinished. Unimplemented UI entries are disabled. The software-rendered
viewport now uses per-pixel depth for both shading and picking, including intersecting
surfaces. Large-mesh rendering performance and broader graphics validation remain
unfinished. The new scaffold and sphere generator are
replacement code, not recovered original implementations.

Controls: drag to orbit, middle-drag or Shift-drag to pan, scroll to zoom, F to frame.
Ctrl+O opens a project or imports a mesh; Ctrl+E exports the selected object; Delete removes it and Ctrl+Z
undoes object changes. Ctrl+Shift+Z redoes. T opens Transform. Ctrl+S saves a
`.meshlux` project and Ctrl+Shift+S saves a new version. Double-click an object name
to rename it. Rotation and scale use the object bounding-box center as their pivot.
Translations use world axes and scene units. Export includes the scene transform.

The MeshLux project format is version 1 JSON. It preserves live mesh positions,
normals, vertex color/flags, triangle connectivity, per-object face selections,
object identities, names, visibility, transforms, selection mode and view state. Save uses atomic replacement. Unsupported
or damaged input leaves the existing scene intact. The current file-size limit is
512 MiB. Reopening starts a fresh undo history. Legacy `.mix` interoperability,
persistent editing history and original Transform interaction parity remain pending.

## Surface editing

In Paint Faces mode, Delete erases selected faces. The Object Browser button
deletes an entire object.

Use Edit → Weld exact vertices on an imported STL to establish shared vertex
connectivity. This merges exactly coincident positions through the recovered
conversion stage and averages incident face colors. It clears the face selection.
The original input and earlier undo states remain available.

Press S or the Select rail button to paint individual faces. Drag across faces to
add them, hold Shift to subtract, and double-click for an edge-connected component.
The Select menu provides Select All, Clear, Invert, Grow and Shrink. Grow and Shrink
use one shared-edge adjacency ring. Alt-drag or right-drag orbits while selecting,
and middle-drag pans. Selection is retained per object and saved in projects.

Smooth Region previews uniform Laplacian smoothing with Strength and Iterations.
Keep Boundary Vertices Fixed locks open boundaries and vertices shared with
unselected faces. Unlocking it permits movement of those shared vertices. Lower
strengths and fewer iterations limit shrinkage. The current guard rejects edits
that collapse or reverse an originally nondegenerate face, or collapse or reverse
the signed volume of a closed component. Global
self-intersection detection remains unfinished. Cancel restores the previous mesh.
Accepted changes can be undone and redone without changing earlier mesh snapshots.

Erase Selected Faces creates a real opening and removes orphan vertices. Undo
restores topology and face selection. These editing operations are new native
implementations. Reference selection and smoothing interaction parity remains
pending. Standard sculpt brushes and original smoothing variants remain future work.

The UI test runs a weld/select/smooth/erase/undo/save/reopen/export sequence with a
second object present. Native geometry tests cover region boundaries, unrelated
vertices, component separation at bowties and collapsing parameters. The edited
STL fixture was inspected independently with ADMesh.

## Inspector and planar repair

Open Analysis → Inspector or the Analysis rail button. Refresh scans the selected
object for open boundaries, edge-connected components, nonmanifold edges, bowtie
vertices, zero-area faces, nonfinite face geometry, exact duplicate facets and
isolated vertices. Dimensions and surface area include the scene transform.
Signed enclosed volume is displayed when the scanned topology is closed and
consistently oriented. Findings can describe intentional openings or separate parts.

Click a finding to select its adjacent faces and frame its region. Large result
sets are paginated. Object, geometry and transform changes mark the report stale
and disable repair until refresh. Weld Exact Vertices is available in the panel
for imported meshes with separate facet vertices.

Choose a closed boundary finding and Fill Selected Planar Opening. The tool
previews a triangle patch using the existing boundary vertices. Max Plane Deviation
uses object-coordinate units and accepts scientific notation. Accept adds the
patch, clears the face selection and refreshes inspection. Cancel or Escape in
the viewport restores the source mesh. Undo/redo preserve both geometry and the
selected region. Saved repaired and damaged intermediate projects remain editable.

The current patcher supports simple planar concave or convex loops. It rejects
open/ambiguous walks, excessive nonplanarity, self-touching/intersecting loops,
nested boundary rings, duplicate patches and newly nonmanifold edges. General
nonplanar filling, multi-loop filling, supports and original Inspector parity
remain pending. Surface intersections, sampled wall thickness and Hollow now
have separate native tools with the limitations documented above.

Transform, Smooth and planar-fill previews allow orbit, pan, zoom and framing
while parameters are being adjusted. Document actions are disabled during a
preview. Cancel restores the source geometry, while navigation changes stay visible.

![MeshLux workspace](docs/images/workspace.png)

## Development references

The owner-defined acceptance criteria cover the complete iterative modeling project
and six independent adversarial examinations. Current coverage and unresolved work
are recorded alongside them.

- [Owner acceptance anchors](docs/ACCEPTANCE_ANCHORS.md)
- [Acceptance evidence and open work](docs/ACCEPTANCE_STATUS.md)

- [Algorithm reference sheet](docs/ALGORITHM_REFERENCE.md): published CSG and
  remeshing methods, their relationship to Meshmixer, and implementation priorities.
- [Reconstruction history](docs/RECONSTRUCTION_HISTORY.md): local recovery milestones.
- UI extension points: `native/ui/scene.hpp`, `viewport.hpp`, `window.hpp`.
- Native geometry library: `native/mesh/`.

The default build requires no Autodesk installation or Wine. Installed binaries and large analysis/build artifacts are excluded from Git history.
The private `reference-v3.5` release preserves the original installer, installed-file
snapshot, and analysis snapshot. Checksums are in `reference/original-manifest.json`;
`python3 tools/restore_reference.py` restores the original test input when needed.
Downloaded papers remain local, with source URLs and digests tracked separately.

Original-code differential tests are local-only. With the separately preserved,
hash-verified input at `evidence/installed/meshmixer.exe`, configure with
`-DBUILD_ORIGINAL_CODE_TESTS=ON`; the fixture extractors check its full SHA-256.
These tests call selected original routines on x86-64 Linux, without running PE
startup/TLS callbacks. They do not establish whole-application parity. The optional
upstream API probe additionally needs the official `meshmixer/mm-api` checkout at
`reference/mm-api` pinned to `73c7d69d60952d45938abced877b62ece2d43834`, and
`-DBUILD_REFERENCE_API=ON`. Neither is a native runtime dependency.

## Mesh interchange

OBJ import preserves named objects, indexed positions and optional vertex RGB.
Faces support independent positive/negative position, texture and normal indices,
including concave polygons. Texture coordinates, materials and groups currently
produce persistent import notices. Per-corner normals are averaged into vertex
normals. Unsupported free-form records and invalid faces reject the entire import.
The format basis is the original [Wavefront OBJ specification](https://www.martinreddy.net/gfx/3d/OBJ.spec).

Export offers OBJ, binary STL and ASCII STL for the selected object with scene
transforms baked into coordinates. ASCII STL carries geometry and normals.
The command-line converter combines input objects into one standard STL section.

```sh
./build/meshmixer-core convert input.obj output.stl
./build/meshmixer-core convert input.stl output.obj
./build/meshmixer-core convert input.obj output.stl --ascii-stl
```

Malformed imports leave the scene intact. Project files retain import notices.
Original Meshmixer OBJ/ASCII-STL interaction parity remains unverified.

## Splitting and duplicating objects

Use Edit → Duplicate to create an overlapping copy with a fresh object ID.
The copy preserves placement, visibility, vertex data and selected faces. Editing
it uses the existing copy-on-write geometry history.

Select a proper subset of faces, then use Select → Separate (`Y`) to move those
faces into a new object. Edit → Separate shells creates one object for each
edge-connected face component. Shared split-boundary vertices become independent.
Splitting preserves coordinates, normals, colors, transforms and import notices.
The remainder or first shell retains the original object ID. Other parts receive
new IDs, and face selections are cleared. Isolated vertices stay in the first part.
Undo and redo preserve these object relationships.

These native actions currently commit immediately and support Undo. A whole-object
face selection leaves Separate disabled. Unwelded STL faces form individual shells,
so use Weld exact vertices first when shared topology is intended. Original tool
preview, naming, activation and shell-connectivity parity still require observation.

## Geometry remeshing

Select faces and use Select → Remesh. Set the target maximum edge length,
iteration count and smoothing alpha, then Preview and accept or cancel. Borders,
selection boundaries and feature curves are fixed. The worker supports cancellation.
Accepted geometry and the resulting face selection support Undo/Redo and project
save/reopen. Fixed edges can exceed the requested target length.

The kernel follows the split/collapse/flip/smooth sequence in *Adaptive Mesh
Booleans*, with nearest-source-surface reprojection. It requires consistently
oriented manifold triangles and rejects invalid inputs or failed topology checks.
Triangle budgets and finite iteration counts can limit refinement. Global
self-intersection prevention and original Remesh interaction parity remain pending.

```sh
./build/meshmixer-core remesh input.obj output.stl 1.5 3
```

The CLI remeshes all faces of each imported object, preserves named objects in OBJ
output, and combines them into one standard STL section. It uses smoothing alpha
of `0.01 * target_length²`. The kernel's default triangle budget is one million.

Multi-object selection uses Shift-click in the viewport or Ctrl/Shift selection
in the object browser. Edit → Combine bakes selected objects' transforms into one
editable mesh. Export writes all selected objects, preserving OBJ object names.
Combine, duplication and deletion support multi-object history and saved selection.
The first selected browser row supplies the combined identity. Original Combine
activation and naming parity remain pending.

Independent remesh inspection can be run with optional development dependencies.

```sh
uv run --with trimesh==4.5.3 --with rtree==1.3.0 --with numpy==2.1.3 --with scipy==1.14.1 python tools/verify_remesh_output.py source.obj remeshed.stl receipt.json
```

The script checks topology and reports sampled bidirectional surface distances.
Original-application workflow comparison remains necessary for tool equivalence.

## Booleans and Make Solid

Select two objects and use Edit → Boolean Union, Intersection or Difference.
Closed meshes use a pinned native C++ Manifold kernel. The experimental adaptive
path remains available for open meshes; its sharp-feature failures remain open.
Target edge length and join tolerance apply to that adaptive path.

Select one object and use Edit → Make Solid. Set Solid Accuracy, Mesh Density and
Solid Type (Fast by default), and signed Offset Distance in Accurate mode, then
Update and Accept or Cancel. Accept adds a new solid
object and hides/preserves the source. Both recovered cores support Undo/Redo,
save/reopen and export, and can pass their results to subsequent Booleans. Blocky
is available with voxel-face geometry; Mesh Density is unused in this mode.
Sharp Edge Preserve is enabled with the recovered original pipeline. Its preview,
cancel, accept, undo/redo and saved-project export workflow is exercised in the
native application. Start Sharp at moderate density: large meshes remain slow
because mutation helpers rebuild the mesh per edit. Advanced options, broad model
coverage and full tool/performance parity remain unverified.

[CSG implementation and verification](docs/CSG_ALPHA.md) ·
[Make Solid implementation and limits](docs/MAKE_SOLID_RECOVERY.md)

```sh
./build/meshmixer-core boolean difference a.stl b.stl result.stl 1 .001
./build/meshmixer-core make-solid input.obj solid.stl 64 64 0
./build/meshmixer-core make-solid input.obj sharp.stl 32 16 0 sharp
```
