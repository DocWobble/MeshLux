# Native Plane Cut checkpoint

Edit → Plane Cut operates on one selected object. Plane Origin uses world
coordinates, including the object's scene transform. The normal defines the
positive side; its magnitude does not matter. The default normal is positive world Y. When Flip Z Y on import/export is
enabled, positive internal Y exports as positive file Z
([coordinate evidence](REFERENCE_COORDINATES.md)). Axis presets and Flip Normal
change orientation. A red outline and normal segment show the plane as an
overlaid guide; they are not geometry in the output.

## Cut, fill and state behavior

Keep Positive Side and Keep Negative Side retain their respective half-spaces.
Keep Both Halves creates two independently editable objects when the plane
intersects the model. The first result retains the original object identity;
the second receives a new identity. The source can be restored through Undo.
The accepted geometry is baked into world coordinates, selections are cleared,
and unrelated objects retain their identities, transforms and geometry.

Fill Cut Surfaces uses the pinned Manifold half-space split and the existing
native-precision conversion/validation path. It requires closed, outward-oriented
manifold input. Section caps can contain nested rings, preserving a hollow
object's cavity instead of covering its entire outer section with solid material.

No Fill directly clips triangles and supports open, consistently wound manifold
surfaces as well as closed inputs. Canonical shared-edge intersections prevent
separate cracks from adjacent triangle calculations. Retained original vertices
keep their attributes; cut vertices interpolate normals and colors. Coplanar
faces belong to the side opposite their outward normal, avoiding an isolated
surface-only result when the plane is tangent to a solid boundary.

Update Preview computes off the UI thread. Changing the plane, fill or keep mode
invalidates the old preview and disables Accept. Navigation remains available.
Cancel restores the original geometry, transforms, selection and history. Accept
commits one scene-history step. Undo restores the source and reopens the tool
with its prior controls. Redo from the reopened tool restores both output identities;
Cancel keeps the source and discards the abandoned branch. See
[history controls, tests and limits](PLANE_CUT_HISTORY.md).
Saved projects retain both halves and independently exported geometry. The live
plane parameters/guide are not restored when a saved project is reopened.

An empty chosen side, invalid normal, exhausted triangle budget or invalid output
is reported without committing partial geometry. Cancellation is checked during
native conversion/clipping and between library operations; an in-progress library
split is not interrupted internally. Both halves share a total triangle budget.
Keep Both leaves their cut surfaces touching in place; export them individually
or move them apart when separate manufacturing parts are intended.

## Observed verification

Analytic tests check equal-volume halves of a cube, oblique cuts, cut-side bounds,
open No Fill surface area, tangent ownership, retained attributes, source bytes,
invalid parameters, budgets and cancellation after work begins.

Native dialog tests operate on a transformed cube and the actual hollow-bunny
export. They preview positive/negative/keep-both and fill modes, invalidate a
successful preview, reject a zero normal, cancel, accept, undo/redo, save and
export. Separate processes reopen projects and reproduce both STL exports
byte-for-byte. The exported halves are reimported and passed into Boolean Union;
their reunion remains closed and agrees with the source's volume and sampled
surface geometry. All 101 tests passed at this checkpoint.

[Independent Trimesh receipts](evidence/plane-cut-2026-11-21.json) record hashes,
volumes, bounds, cap areas and sampled reunion distances without geometry repair.
The analytic cube's two volumes are 4 units cubed each. Its No Fill positive half
has area 12 units squared and remains open. The oblique filled half has volume 4.

The hollow-bunny run preserves the exact upstream Hollow export as input. Its
positive and negative cap areas agree. Ninety independently chosen section probes
within the existing cavity remain clear on both sides of the plane; 146 material
probes remain filled. The measured reunion volume difference is approximately
0.00001 cubic world units and sampled reunion surface distances are below
0.000001 world units on that recorded run. Sampling does not bound the continuous
surface error.

```sh
uv run --with trimesh==4.5.3 --with numpy==2.1.3 --with scipy==1.14.1 --with rtree==1.3.0 python tools/verify_plane_cut_output.py build-alpha --receipt docs/evidence/plane-cut-2026-11-21.json
```

## Reference authority and remaining work

The preserved official mm-api `python/doc/tool_params.rst` identifies `planeCut`
origin, normal, rotation, cutType, fillType and hardEdge controls. The native
filled and No Fill modes do not establish equivalence to its centroid/Delaunay
fill variants or the original geometric slice/attachment modes.

Original gizmo interactions, selected-region cutting, fill variants, hard-edge
attribute behavior and broad original-tool correspondence remain unfinished or
unverified. General nonmanifold inputs, difficult near-tangent/degenerate cases,
global self-intersections, large-scene performance and the complete comparative
modeling project still require work. This checkpoint establishes usable native
cutting and downstream geometry on the recorded cases; it does not complete any
full acceptance anchor or independent examination.

[Original GUI capture and remaining differences](PLANE_CUT_REFERENCE.md) document
the corrected default and four captured fill choices. The
[history follow-up](PLANE_CUT_HISTORY.md) addresses the observed Undo/tool reopening
difference. Geometric agreement on the cube does not establish the
distinct original fill algorithms.
