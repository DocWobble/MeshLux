# Native Align workflow

Edit → Align moves one selected object by matching a source frame to a destination
frame. The source mesh, vertex attributes, face selections and object identity
remain intact; only its scene transform changes. Targets and unrelated objects
are preserved. The tool previews parameter changes, allows navigation, accepts
one history step and restores the source on Cancel.

## Controls

Source can be Base Point, Center Point or Surface Point. Base and center use the
local mesh bounds, transformed into the scene. Source Up Axis chooses Y, Z or X
for those frames; Y is the default. Base uses the minimum along that axis and the
centre along the other two. Surface Point uses the picked triangle's outward face
normal and actual depth-buffer hit point. Click the selected mesh to pick a source.

Destination can be a world origin with Y-, Z- or X-up; an explicit plane frame;
or a Surface Point. Shift-click a different visible object to pick a surface
destination. A plain click on another object or Shift-click on the source does
not replace the wrong frame. No source/destination pick is invented when absent.
Clear Picked Points invalidates those frames and disables Accept until repicked.

Translate Only preserves the entire existing linear transform. Translate and
Rotate uses the shortest rotation between normals, followed by the chosen Roll
about the destination normal. Flip reverses that normal. Both rotation and roll
act about the selected source point before it is translated to the destination.
Normal magnitude does not affect the rotation; normalization uses double-precision
lengths to avoid underflow/overflow for finite nonzero inputs. Plane specifies a
world-space origin and normal. A zero or nonfinite normal is
rejected without leaving a stale acceptable preview. Plane is an explicit native
frame control; it does not recover the original Ground Plane's retained gizmo
state automatically.

Undo restores the source and reopens Align with its accepted settings and picked
frames. Redo from that reopened tool, including focused Ctrl+Y/Ctrl+Shift+Z,
restores the accepted transform. Cancel keeps the source and discards the abandoned
branch. Accepting a revision commits a new branch. The settings are in-memory
history metadata; project files still do not contain persistent Undo history.

## Captured original authority

The original installed executable SHA-256 remains
`73a5b989e2b5dfae4577f85a15c2d95668249f4759179bf4717d82fdef69e03b`.
Captures used the isolated Wine prefix and Xvfb `:2` described in
[Plane Cut reference](PLANE_CUT_REFERENCE.md). The separate vendor error reporter
remained open offscreen; no report was submitted. This is reference tool observation,
not a clean-session stability pass. Screenshots are in [original Align evidence](evidence/align-original).

The GUI exposes Source Base Point, Center Point, Surface Point, Surface Scribble
and Pivot; Destination world-origin axes, Ground Plane, Surface Point, Surface
Scribble and Pivot; Transformation Translate Only or Translate and Rotate; and
Flip. Native scribble/pivot sources/destinations and original gizmo interactions
are not implemented. Native surface picking uses face normals; original numerical
surface-frame correspondence remains unverified.

The first centred-cube captures had **Flip Z Y on Import/Export enabled**. Their
OBJ geometry can be replayed with native Source Up Z and destination X-up. This
is an exported-coordinate comparison, not proof that original internal world
axes match native world axes. The non-centred box was then imported with that
conversion disabled. Its original import/export bounds are exactly (5,8,9) to
(9,14,17), and Base Point → World Origin / Y-up produces bounds (−2,0,−4) to
(2,6,4), within float rounding. Native Source Up Y reproduces this result.

The retained original Ground Plane frame produced another result: bounds
(−6,−4,−2) to (0,4,2). The matching native explicit plane has origin zero,
normal (−1,0,0) and Roll 90°, with Source Up Y. Matching that captured frame's
geometry does not establish the original Ground Plane's context/gizmo semantics.
[Reference coordinates](REFERENCE_COORDINATES.md) now document the implemented
file-boundary conversion and corrected internal Plane Cut default.

## Workflow and consumer evidence

`native-align-workflow` and `native-align-hollow-bunny-workflow` use actual native
dialogs and mouse events to pick source/destination surfaces. They check translated,
rotated, nonuniformly scaled geometry; centre/base controls; translation-only;
Flip; invalid plane rejection; cancellation; hidden/unrelated objects; preserved
identities; tool reopening; focused Redo; and project persistence.
The real-asset input is the exact upstream Hollow bunny export. Separate processes
reopen the aligned projects and reproduce their STL exports byte-for-byte.

The actual aligned STL is independently reimported, welded by exact coordinates,
and cut into two filled halves. [Trimesh/NumPy measurements](evidence/align-2026-11-26.json)
check closure, winding, volume conservation, a rigid relative transform,
picked-point/normal correspondence, fresh-process byte equality and both subsequent
cut exports. Original/native reference fixtures agree in bounds, area, volume and
bidirectional sampled surface distance within the stated tolerances.

For the native workflow exports, ordered triangle correspondence provides a
stronger check: the maximum corresponding vertex displacement after applying the
recorded rigid transform is below 0.000001 world units. Because each corresponding
triangle uses barycentric interpolation, this also bounds every point on those
paired surfaces. The receipt separately retains Trimesh proximity diagnostics.
On tiny bunny triangles, that routine reported sampled distances around 0.0000105
despite the available corresponding vertices/triangles being within 0.0000006.
An initial threshold on that diagnostic failed; it was replaced by the full
ordered-triangle bound rather than treating the overestimated nearest distance
as a native geometry error or loosening a success threshold.

```sh
ctest --test-dir build-alpha --output-on-failure -R '^native-align' -j 2
uv run --with trimesh==4.5.3 --with numpy==2.1.3 --with scipy==1.14.1 --with rtree==1.3.0 python tools/verify_align_output.py build-alpha --receipt docs/evidence/align-2026-11-26.json
```

Both builds compiled and all 107 tests passed after integration.
[Native picked-frame controls](evidence/align-native-controls.png) were captured
during the hollow-bunny workflow.

This is a working native assembly operation with recorded original comparisons.
Complete Align correspondence, broader format/coordinate/view correspondence,
persistent history and the complete nine-session project and six independent
examinations remain unfinished.
