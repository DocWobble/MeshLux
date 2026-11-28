# Selected-region extrusion

Select faces, then choose Select → Extrude Region, Edit → Extrude Region, or D.
The native tool moves a cap and constructs shared boundary walls. Constant Normal
uses the selected area's average oriented normal; Normal uses the selected
incident-face normals at each vertex. X/Y/Z use world axes. Offset moves along
those directions. Flat intersects them with a plane through the selected area's
centre plus the offset. Wall Segments controls subdivisions along the walls.
Native defaults are offset 0.1, Constant Normal, Offset end and three wall
segments. Original default sizing has not been recovered. These are hard-boundary
native operations; the original's soft hardening and
adaptive density controls are not implemented.

Distances are measured in world coordinates, including a pre-existing nonuniform
object scale. Preview bakes the result into world coordinates. Unselected surface
positions and existing vertex colors/flags/opaque attributes are retained; caps
inherit their source attributes. New wall and changed-cap normals are derived
locally. Original shading and face-group correspondence remain unverified.

Change parameters and Update Preview to recompute. A changed parameter invalidates
Accept. Cancel restores source geometry, transform and selection, without a history
step. Accept preserves the object identity, selects the new cap faces and commits
one step. Undo restores the source and reopens the native tool with its prior
controls. Focused Ctrl+Y/Ctrl+Shift+Z reapplies the previous result; cancelling the
reopened tool keeps the source and discards that branch. Persistent project Undo
history and the original's complete nested selection/tool-history sequence remain
unfinished.

## Geometry boundaries

Region holes and disconnected boundaries are supported when their boundary walks
are manifold. Pinched selection boundaries, invalid source topology, degenerate
walls, exhausted budgets, cancellation and nonpositive closed material volume are
reported without committing partial results. Input isolated vertices are rejected
rather than silently discarded.

An entire open patch can be solidified with reversed base faces, an offset cap
and boundary walls. An entire closed surface extruded along its normals forms a
shell. Whole closed-object axis/constant translation is rejected: it does not form
positive extrusion material volume. Deep or concave extrusions can intersect other
surfaces; global geometric self-intersection detection is not implemented. The tool
reports that limitation. Closure/winding checks alone do not certify every model.

## Original observation

The isolated original executable remained responsive on Xvfb `:2`, with its separate
error reporter open offscreen and no report submitted. Its SHA-256 is
`73a5b989e2b5dfae4577f85a15c2d95668249f4759179bf4717d82fdef69e03b`.
The official preserved mm-api `python/doc/tool_params.rst` names offset, harden,
density, directionType and endType. It does not establish their complete math.

Sparse-box brush attempts did not produce a selected patch. A deterministic dense
cube with 32 subdivisions per face then supplied 6,146 vertices and 12,288 triangles.
An actual Sphere Brush drag selected an interior flat region. In the original
Extrusion tool, the captured case uses Offset 0.2, Harden 100, Density 0,
Direction Constant and End Type Offset, with Preserve Groups checked.
[Selection and controls](evidence/extrude-original) are retained with the evidence.
The reference helper now supports bounded drags and held clicks on an explicitly
named display. Main-window focus must be restored when necessary after dialogs.

The committed original export preserves 12,251 original oriented faces and replaces
37 selected faces on X=−1. It has 12,402 triangles, one watertight consistently wound
component and volume approximately 8.0144531285. The selected area is 0.072265625;
its area × offset accounts for the volume increase. There are 19 boundary edges
and three wall segments in this recorded minimum-density case. Native Wall Segments
3 reproduces that geometry. This does not map the full original Density control.
The selected input face IDs are independently rederived from missing original
facets, then replayed natively; they are not inferred from appearance alone.
This is a geometric replay of the changed footprint. The original raw selection
ID state was not queried, so identical brush-selection semantics are not established.

A separate whole closed-box X-axis extrusion accepted by the original produced two
closed shells with signed volumes −192 and +192, totaling zero. That artifact is
preserved as a reference pathology, not a successful fabrication result. Native
whole-axis extrusion rejects the corresponding class of cases. A first native
regression found a tiny positive floating residual passing an exact-zero volume
check; the implementation now uses the direction precondition and a scale-relative
material-volume check.

## State and downstream evidence

The transformed-cube and repaired-bunny dialog workflows exercise preview revision,
invalid zero offset, immediate cancellation, source/hidden-object preservation,
world-unit volume gain, cap selection, native tool reopening and focused Redo.
The bunny is imported from the pinned original asset and its planar base opening
is repaired before the cap is extruded. Actual exported STLs are reimported and
cut into two filled halves. Separate processes reopen the accepted projects,
reproduce STL bytes and continue extruding the saved cap. Other fresh processes
revisit the pre-extrusion project and produce a different 0.75-unit variant.

The cube uses sparse logical face/vertex slots. This exposed a project writer bug:
it compacted mesh records but serialized old selection IDs. The earlier-project
variant reopened a different surface and failed its volume check. The writer now
maps selected live face IDs to the encoded triangle order and rejects missing face
references. The variant test and independent facet comparison require the original
surface region to remain selected after reopening.
[Before/after selection coordinates](evidence/extrude-selection-remap-2026-11-28.json)
record the reproduction. This prevents new incorrect
selections; an already misencoded historical selection cannot be inferred from
compact geometry alone.

Core tests additionally cover an annular cap that retains its central opening,
an interior planar recess, whole-normal shell material, open-patch solidification,
attribute inheritance, budgets and cancellation. [Independent Trimesh receipt](evidence/extrude-2026-11-28.json)
checks original/native changed-region distances, untouched facets, volumes, cavity/
material probes, fresh-process bytes, earlier variants and subsequent cut exports.

```sh
ctest --test-dir build-alpha --output-on-failure -R '^native-extrude' -j 2
uv run --with trimesh==4.5.3 --with numpy==2.1.3 --with scipy==1.14.1 --with rtree==1.3.0 python tools/verify_extrude_output.py build-alpha --receipt docs/evidence/extrude-2026-11-28.json
```

Both builds compiled and all 118 tests passed after integration.
[Native controls](evidence/extrude-native-controls.png) were captured during the
repaired-bunny workflow.

Original curved normal/flat correspondence, soft hardening, adaptive density,
face-group/shading transfer, complete tool-history interaction and global surface
intersection checks remain unfinished. The complete original/rebuilt modeling
project and all six independent examinations remain pending.
