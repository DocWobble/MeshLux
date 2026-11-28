# MeshLux progress report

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

Latest checkpoint: **2026-11-21**. The native viewport now uses per-pixel depth
for rendering and picking. Native Inflate/Smooth/Drag brushes support surface
editing, stroke undo, preview/cancel/accept and scene history. Mouse-driven
sphere/bunny projects continue through saved-project reopening, Inspector repair
and an exported-geometry Boolean cut; Trimesh independently inspects the exports.
Native Hollow now adds inward cavities and mouse-placed escape holes with
asynchronous previews, cancellation, history and independently inspected exports.
Sampled wall-thickness analysis adds world-space rays, heatmaps, region selection
and JSON reports, with independent checks on slabs and the exported hollow bunny.
Native Plane Cut adds filled/No Fill and keep-both workflows, including preserved
cavity sections and independently inspected exported Boolean reunion.
All **101 tests passed**. See [Plane Cut scope and evidence](PLANE_CUT_WORKFLOW.md),
[thickness scope and evidence](THICKNESS_ANALYSIS.md),
[Hollow scope and evidence](HOLLOW_WORKFLOW.md),
[sculpt scope and evidence](SCULPT_WORKFLOW.md) and
[current acceptance status](ACCEPTANCE_STATUS.md). Original brush parity, the
complete original/rebuilt project and all six independent examinations remain
unfinished. The snapshot below records the earlier geometry checkpoint.

Snapshot: **2026-11-20**. Build and all **70 tests pass**. This is a working
development checkpoint, not a production release or a claim of Meshmixer parity.

## Goal and working application

The goal remains rebuilding classic Meshmixer's actual functionality as a native
Linux application. The installed original is the behavioral and mathematical
authority. Make Solid is the priority after basic CSG. The full owner workflow
and six-examiner acceptance standards remain unmet.

The native Qt application now exposes **Fast, Accurate, Blocky and Sharp Edge
Preserve** in Edit → Make Solid. Update computes real geometry off the UI thread.
Preview, parameter invalidation, cancel, accept, undo/redo, project persistence
and STL/OBJ export operate on that geometry. Accept preserves/hides the source
and creates a new result object. The GUI workflow now accepts Sharp, saves it,
undoes/redoes it, reopens it and exports it in a fresh process.

The CLI exposes the same modes through an optional final argument. Omitted mode
retains the previous Accurate behavior:

```sh
build-alpha/meshmixer-core make-solid input.obj output.stl 32 16 0 sharp
build-alpha/meshmixer-linux input.obj
```

Offset Distance remains Accurate-only; Blocky does not use Mesh Density. Current
GUI resolution ranges/defaults and full original parameter semantics still need
broader reference comparison.

## Implemented mathematics

Recovered original occupancy/distance fields and seeded extraction supply the
backends. Fast includes original relaxation/source projection; Blocky uses
original voxel-face emission. Sharp connects occupancy/extraction to three-pass
warm-start, automatic mean-edge radius, feature construction, ten remesh/project
iterations and three final split/flip passes.

Sharp's setup enables **mean-value smoothing**, distinct from constructor-default
uniform mode. Recovered weights, thresholds, float rounding, incidence order,
mutation rules and constraints are connected to native code. Native deletion
history and allocation queues are carried independently; reference pool metadata
is no longer an input to the calculations.

Original raw processing can collapse a fragment to two coincident, opposite
faces enclosing no volume. This initially caused both coarse bunny exports to
fail duplicate-face validation. Native finalization now discards only isolated
two-face opposite shells. It preserves valid components, open sheets and attached
duplicates. This is an explicit historical-defect correction; raw comparisons
retain those faces. Other invalid topology remains rejected. Error messages now
include duplicate faces, nonmanifold vertices and isolated vertices.

## Original comparisons and independent outputs

Current evidence includes 312 individual phase comparisons (1,393 mutations),
24 complete refinement-loop comparisons against `0x140bc4f90`, and 24 complete
post-extraction wrapper comparisons against `0x1409cf990` (459 mutations across
varied scales/aspect ratios). Checks include geometry/attributes, ordered
adjacency, logical IDs, full free lists and pool extents.

New full Sharp field/extraction/finish comparisons cover two boxes and the
installed bunny at 32/16. Raw Sharp geometry is compared before final cleanup.
Production results compare exact oriented triangle coordinates, allowing storage
renumbering. The original/native bunny shares explicit planar hole preparation;
this does not verify the unrecovered general original boundary patcher.
[Address-indexed derivations and limits](MAKE_SOLID_RECOVERY.md).

Independent trimesh inspection of actual exported STL files found:

| Artifact | Vertices / faces | Watertight / consistent winding | Components / Euler | Volume |
| --- | --- | --- | --- | ---: |
| Sharp bunny, 16/8 | 132 / 260 | yes / yes | 1 / 2 | 25463.60905912703 |
| Sharp bunny, 32/16 | 734 / 1,464 | yes / yes | 1 / 2 | 27011.187922744575 |
| Sharp bunny, 64/32 | 3,768 / 7,532 | yes / yes | 1 / 2 | 27577.878699537116 |
| GUI Sharp result | 286 / 568 | yes / yes | 1 / 2 | 7.9814158404703965 |
| Fresh-process export of saved GUI Sharp result | 286 / 568 | yes / yes | 1 / 2 | 7.9814158404703965 |

These establish properties of those artifacts, not broad fabrication acceptance.
The GUI fixture checks world placement and preservation of the damaged source
and unrelated object, including Sharp parameter invalidation and cancellation.

## Performance research

Release CLI observations: **2.211 s** for the 32/16 bunny and **47.492 s** for
64/32. High-density Sharp remains slow despite asynchronous UI/cancellation.
These are single observations, not performance parity measurements.

The 64/32 profile appends 23.1 million triangles and reconstructs ordered adjacency
3,945 times to produce 7,532 triangles. Original recovered operations mutate local
neighborhoods inside stable indexed pools. A same-input isolated post-extraction
comparison took 0.0471632 s originally versus 1.67051 s natively.

[Efficiency research](MESHMIXER_EFFICIENCY_RESEARCH.md) records primary sources,
binary evidence, profiler counts, caveats and reproduction commands. The next
priority is real local mutation and pool reuse while retaining recovered math.
The first implementation change is now in production: flips mutate local
incidence, reuse edge slots and recycle overflow nodes. Direct original
comparisons cover 1,476 applications, including stable record addresses and edge
storage identity. The full GUI and geometry workflow remains passing.

Observed bunny times after local flips are **1.629 s** at 32/16 and **26.944 s** at
64/32. The latter export is byte-identical to the baseline. A 32/16 follow-up
profile removes all 214 per-flip global adjacency restores (854 → 640) and reduces
triangle appends from 941,594 to 674,710. Splits and collapses still rebuild meshes
and are the next implementation priority. Full performance parity is unproven.

The normal desktop MeshLux shortcut referenced an older `build/` binary. That
actual target has now been rebuilt, its GUI smoke and fresh-process Sharp project
reopening checked, and the updated application launched with the bunny source.

## Validation and remaining scope

```sh
cmake --build build-alpha -j 4
ctest --test-dir build-alpha --output-on-failure -j 4
```

Full build passes; all 70 tests pass, including native GUI/state workflow,
fresh-process Sharp reopening, original pipeline comparisons, collapsed-shell
guards and the real bunny CLI regression. Original-code tests require the local
preserved installation. The native program has no Wine/Windows runtime dependency.
Proprietary binaries and decompilation remain excluded from the repository.

Make Solid still needs broad scan/adversarial coverage, general boundary repair,
minimum thickness, additional finishing and attribute/group/color transfer,
original parameter/cell-size behavior and production performance. Collapse with
nonmonotonic logical slots remains explicitly unsupported outside the current
Sharp schedule. The cut-bunny's unwanted island is not resolved as full-tool
parity. Invalid original Blocky contacts can still be rejected.

The wider application remains incomplete: adaptive CSG parity, sculpting,
hollowing, supports, wall thickness, legacy `.mix` projects, distribution and
reliability acceptance, and the complete owner anchors remain unfinished. A
feature list or green test count does not establish the native replacement goal.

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

## Minimum-thickness recovery checkpoint

Recovered advanced-control routing and the original thickness sphere union
kernel. Native field updates match 1,000 original-code randomized comparisons
bitwise. Minimum thickness remains unavailable in the program until the original
sample selection and measurement stages are recovered and integrated; this
checkpoint does not claim a working thickness feature. Details are in
[Make Solid recovery](MAKE_SOLID_RECOVERY.md#advanced-controls-and-thickness-field-update-2026-11-20).

Build and all 71 checks passed after this recovery addition, including GUI
workflows and independent-process project reopening.

## Thickness measurement recovery

Added the original iterative centre-motion and distance measurement math.
One thousand direct original-code comparisons match final float bits and all
nearest-query sequences, including zero/near-zero directions. Source sample
generation and full minimum-thickness tool integration remain unfinished.

## Thickness surface sampler recovery

Implemented the original random triangle/barycentric proposal schedule,
spacing rejection and consecutive-failure termination. One hundred direct
original-code runs match accepted point bits, triangle IDs and random-call
counts. The helper currently uses linear spacing queries. Complete thickness
processing still requires integration and directed inside-query traversal;
minimum thickness remains unavailable in the GUI.

## Directed geometry queries

Connected recovered directed octree rays to Make Solid's inside-query provider.
Ten thousand raw ray comparisons match original records; 20,000 geometric
inside classifications match the original with equal random consumption,
including closed-cube interior queries. Full thickness stage integration remains
unfinished; this checkpoint does not enable its GUI control.

## Working Min Thickness integration

Accurate Make Solid now includes Min Thickness in the native dialog and CLI.
A real 0.1-unit plate exported with requested thickness 0.4 is independently
watertight, consistently wound, one component, with inspected vertical
thicknesses around 0.443–0.446 units. The GUI workflow verifies geometric growth
and saves/reopens the result. Sampling budget exhaustion reports an error.
The minimum-edge inward offset was corrected during call-chain verification.
End-to-end original-tool parity and broad damaged-scan validation remain open.

Normal desktop target rebuilt; its GUI thickness export independently contains
1,086 vertices and 2,168 triangles in one watertight consistently wound component
(volume 16.89174148823837). Fresh-process project reopening/export passed.
Build and all 72 checks passed after integration.

## Thickness parity gap found by original acceleration

The accelerated original sampler is not equivalent to its linear path: a
reproduced case has 108 versus 111 random draws and a minimum pair spacing
0.0927674 versus linear radius sum 0.13. The broad-phase search factor is 1.1
while the exact pair predicate uses radius sums. This invalidates any implied
claim that current linear native sampling matches the full original tool.
The characterization is retained; faithful bucket-query recovery is pending.
A bunny request at Min Thickness 1 also reached the explicit sample budget,
so large-source thickness performance remains incomplete.

## Accelerated sampler integrated

Recovered and implemented original bucket keys, search ranges and enumeration.
Five hundred accelerated-original runs and 500 linear-original runs match their
native counterparts, including point bits and random consumption. Sampling uses
the accelerated path in Make Solid. The one-million-sample default ceiling lets
the previous bunny thickness request finish: one observed 13.115-second run,
5,540 triangles, independently one watertight consistently wound component with
changed geometry. Desktop workflow and fresh-process export passed. Complete
original-tool thickness parity remains unproven.

## Edge-culling mathematics recovered

Added the original face-change guard and repeated short-edge culling kernel for
closed unflagged meshes. Two thousand guard comparisons and 200 whole culling
runs match original geometry/state. Trial integration exposed unresolved
sparse-ID, adjacency and normal handoff differences in Fast/Sharp comparisons.
The trial integration was removed pending that recovery; no culling GUI control
is exposed. The current working Make Solid pipeline remains the prior version.

## Workflow focus and live original reference

New work is driven by [operating Make Solid workflows](MAKE_SOLID_WORKFLOW.md).
The real bunny now has a dialog-driven edit/save/reopen/variant workflow and
separate-process export check. The native dialog starts in Fast at 128/128 and
automatically previews, matching directly observed original behavior.
A curved-tear case fails natively but succeeds in the original GUI, whose
export was independently verified. An improvised projected-cap experiment was
removed at the owner's correction; no general-hole repair is claimed.
This observed original/native discrepancy is the next implementation target.

## Complete original pipeline capture for the failing workflow

Added a reference-only capture executable that runs the original boundary
preparation and optionally the complete original Fast 128/128 pipeline. Both
public curved opening and damaged-bunny references export watertight geometry.
The captured Fast result differs slightly from the live GUI result, recorded
as an unresolved input/state correspondence gap. Native curved-tear repair
remains unfixed; no substitute cap algorithm was introduced.


## Native curved-tear Make Solid workflow

Replaced Make Solid's planar-only input patching with the recovered original
centroid-fan/remesh/contraction/flip preparation. Added fixed-rim open-patch
support to the existing native remesher. The public curved opening and damaged
bunny now complete the actual dialog workflow, including preview/cancel,
parameter revision, accept, undo/redo, save/reopen/export and an offset variant
from the earlier intermediate. Separate-process exports are identical.
Independent ADMesh and Trimesh inspection validates the resulting geometry.
Both native build directories were rebuilt; 77 tests passed after integration.

This does not establish original equivalence. Native default Fast has 108,540
faces versus the live original's 80,926; edge-cull handoff is still missing.
Boundary remeshing/triangulation differs, materially on the synthetic curved
fixture. Blocky 64/32 still fails final nonmanifold validation. An intermediate
fold guard was tried and removed after inspection found folds in the original
prepared surface too; bounded recursive flip attempts now precede the implicit
reconstruction. Global intersection certification and original thickness parity
remain unproven. See [current workflow status](MAKE_SOLID_WORKFLOW.md) and its
linked measurement record for precise results and limits.


## Default culling connected to the working pipeline

Fast, Accurate and Sharp now apply the recovered default culling stage before
postprocessing. The full original reference comparison retains the original
culled mesh through the subsequent operation, preserving sparse state and
adjacency. Expanded prepared-input comparisons pass, as does the full 77-test
suite. The damaged-bunny dialog workflow and fresh-process reopen/export pass;
ADMesh/Trimesh independently inspect Fast, Sharp, offset and thickness outputs.
Fast128 output falls from 108,540 to 80,822 faces; captured original is 80,830 and
live GUI original is 80,926. This is closer correspondence, not full parity.

The original culling control is still absent from the native dialog. Boundary
shape differences and Blocky failure remain open. Original boundary preparation
also retains constructor-default placement mode 1; native currently uses linear
mode 0. The recovered dispatcher and cubic/quadratic interpolation expression
provide the next concrete reference path for the cap discrepancy.


## Matched-state Make Solid and downstream edit (2026-11-21)

Implemented original mode-1 boundary sampling, the area-weighted centre normal
and logical slot/face creation ordering through repeated split/collapse passes.
Corrected reference capture to retain imported normals, and avoided unnecessary
normal-destroying welding of already indexed open input. Complete prepared STLs
now match original bytes on the public curved fixture and damaged bunny. Full
Fast128 on the damaged bunny also matches original-core STL bytes (80,838 faces).
The original GUI wrapper still exports 80,926 faces; that correspondence remains
unresolved. Uncut bunny prepared geometry matches, but file ordering differs.

The actual dialog/save/reopen/variant workflow passes with source geometry
preserved. A subsequent repaired-export Boolean exposed a float conversion
zero-area triangle; the adapter now uses Manifold's documented float-precision
round-trip before unchanged native validation. The downstream half cut now
exports independently validated geometry. Both public and bunny continuation
regressions pass, alongside the full 80-test suite. Blocky 64/32 still fails,
original controls/ranges remain incomplete, and full parity is not claimed.
