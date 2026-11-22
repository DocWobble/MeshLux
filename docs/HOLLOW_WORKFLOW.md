# Native Hollow and escape-hole checkpoint

Edit → Hollow creates a real inward cavity while retaining the source object's
outer surface. It accepts one selected object and computes geometry off the UI
thread. Closed, outward-oriented manifold input is required; repair open inputs
or use Make Solid before hollowing. STL facet seams are welded privately.

## Controls and editing

Nominal Wall Thickness uses world-coordinate units, including the object's scene
transform. Solid Resolution controls the Accurate signed-distance field; Mesh
Resolution controls its extracted cavity surface. Both range from 8 to 256.
Settings with fewer than two samples across the nominal wall are rejected. This
sampling condition does not certify a global minimum wall thickness.

Update Preview subtracts the inward Accurate offset from the original surface
using the pinned closed-mesh Boolean kernel. With no holes, the result is a sealed
hollow object with an outer and an inward-oriented cavity surface.

Enable Click Surface to Place Escape Holes and click the desired outer surface.
The hole axis follows the inward face normal. Hole Radius and Hole Depth use
world units and apply to all placed holes. Red rings indicate placement; Remove
Last Hole removes the latest placement. Update Preview drills closed 64-sided
cylinders through the wall. Every drill must start outside the source and end
inside the computed cavity; otherwise the preview fails and restores the source.
Change depth or placement if the endpoint does not reach the cavity. Up to 64
holes are supported. Taper and automatic holes-per-component are unfinished.

Changing geometric parameters or placements invalidates the preview and disables
Accept until recomputed. Navigation remains available during preview. Cancel or
Escape restores the source; cancellation propagates to the field/Boolean work.
Accept creates a new result object and hides/preserves the original, including its
identity, transform and geometry. Scene Undo/Redo restores both. Saved projects
preserve accepted geometry and scene relationships; reopening does not restore
live Hollow parameters or hole handles.

## Evidence and remaining acceptance scope

The native geometry test uses a 20-unit box, a nominal 2-unit wall and an escape
hole of radius 2. It checks cavity/wall material classification, nominal volume,
an open drain channel, unchanged source bytes, open-input rejection, undersampled
walls, field budgets and cancellation after work begins.

The mouse-driven sphere and real-bunny workflows place a hole in the viewport,
revise resolution, reject a short hole, recompute, cancel and accept. The bunny
first receives an Inspector base repair. Tests check preserved source/unrelated
objects, transforms, scene history and saved projects. Separate processes produce
byte-identical exports. Local artifacts are in `build-alpha/hollow-exports`,
`build-alpha/hollow-workflow` and `build-alpha/hollow-bunny-workflow`.

[Trimesh inspection receipts](evidence/hollow-workflow-2026-11-21.json) record
watertight, consistently wound outputs with retained outer bounds. The sealed box
has two boundary components; drilling connects them into one. Point and ray
queries confirm wall material and an unobstructed top channel. The measured
inner-vertex/triangle-centroid distance to the original box is approximately
1.999998–2.224284 units for the nominal 2-unit wall. These are samples, not a
continuous thickness bound. The independently inspected bunny retains its outer
bounds and has one connected boundary after drilling.

```sh
uv run --with trimesh==4.5.3 --with numpy==2.1.3 --with scipy==1.14.1 --with rtree==1.3.0 python tools/verify_hollow_output.py build-alpha --receipt docs/evidence/hollow-workflow-2026-11-21.json
```

The preserved official mm-api `python/doc/tool_params.rst` lists Hollow offset,
world hole radius/taper, resolutions and holes-per-component. Those names establish
reference controls, not a recovered Hollow driver or full numerical equivalence.
The native wrapper combines the existing recovered Accurate offset with the pinned
Boolean kernel. Original parameter mapping, placement/handle semantics, taper,
automatic per-component holes and full original workflow correspondence remain
unverified or unfinished.

Global self-intersection checks, full wall-thickness analysis, drainage of every
cavity in arbitrary multi-component models, supports, printing-environment setup
and independent fabrication acceptance remain open. These tests establish usable
native Hollow/escape geometry on the recorded cases; they do not complete the
fabrication session or any independent examination.
