# Native sculpt workflow checkpoint

The Sculpt rail button, Edit → Sculpt and B open native Inflate, Smooth and Drag
brushes on one selected, visible object. This provides actual surface editing for
the complete project anchor's Sessions 3 and 5. Full original brush behavior and
the complete functional/adversarial acceptance anchors remain unfinished.

## Using the brushes

Radius uses object-coordinate units; Strength ranges from 0 to 1. Drag on the
visible surface to apply the chosen brush. Shift temporarily uses Smooth; Ctrl
inverts Inflate. Alt + left drag or right drag orbits, middle drag pans, scrolling
zooms and F frames the scene. The ring indicates approximate brush extent.

Inflate moves along area-weighted incident-face normals with a compact smooth
falloff. Smooth applies a weighted one-ring Laplacian update. Drag converts cursor
displacement through the inverse camera/object transform before applying falloff.
Distances follow mesh edges from the hit triangle, keeping disconnected nearby
surfaces out of the stroke. This graph distance approximates surface distance and
depends on the input triangulation. It is not a recovered original brush kernel.

An existing face selection restricts editing and fixes vertices shared with
unselected faces. Without a selection, the brush works on the connected surface.
Keep Open Boundaries Fixed is enabled initially. Weld exact imported STL seams
before sculpting. Brushes retain topology; use Remesh for finer surface detail.

Undo Stroke and Reset Strokes operate inside the preview. Accept commits all
remaining strokes as one scene-history step. Cancel or Escape restores the exact
source geometry and face selection. Normal scene Undo/Redo works after acceptance.
Project save/reopen preserves the accepted mesh, attributes, identity, transform,
selection and other objects; it does not persist the active brush session.

Invalid input topology and face-collapsing/inverting stamps are rejected. The
checks do not certify global self-intersection freedom, minimum wall thickness,
printability or robustness over arbitrary models.

## Observed workflow evidence

The `native-sculpt-brushes` test checks brush geometry, inversion, connectivity,
selection masks, untouched geometry, attributes, source integrity and rejection.
`native-sculpt-workflow` and the local-only `native-sculpt-bunny-workflow` drive
actual mouse strokes in the native dialog. They check preview undo, cancellation,
acceptance, scene Undo/Redo, navigation, transformed object identity, unrelated
geometry, saved projects and exported STL bytes.

The bunny workflow starts with the installed open bunny, preserves its base
opening during sculpting, then fills that opening using the Inspector dialog.
Both workflows load their repaired STL into a separate native geometry consumer
and perform a Boolean half cut. This is a library continuation check, not another
Boolean GUI interaction. Separate CTest processes reopen the sculpt projects and
produce byte-identical exports. Local artifacts live in
`build-alpha/sculpt-workflow` and `build-alpha/sculpt-bunny-workflow`.

Independent export inspection uses Trimesh without repair. It checks changed and
untouched faces, source/sculpt topology and winding, repaired/cut closure and
component counts, volume reduction, cut bounds and fresh-process byte equality:

```sh
uv run --with trimesh==4.5.3 --with numpy==2.1.3 --with scipy==1.14.1 python tools/verify_sculpt_output.py build-alpha/sculpt-workflow build-alpha/sculpt-bunny-workflow --receipt docs/evidence/sculpt-workflow-2026-11-21.json
```

## Reference authority and remaining work

The preserved official mm-api `python/doc/tools.rst` identifies `volumeBrush`
and `surfaceBrush`. Its `python/doc/tool_params.rst` identifies strength, size,
boundary and refinement controls. `python/examples/demo_scratch.py` demonstrates
primary Drag and secondary `bubbleSmooth` brush selection. These establish tool
identities and parameter names, not equivalent numerical behavior.

The current kernels and controls are native implementations. Original size and
strength mapping, falloff, brush variants, smoothing semantics, symmetry,
pressure, dynamic refinement and original undo/tool-transition correspondence
still require reconstruction and matched original-application evidence. Larger
mesh performance and extended sessions remain unverified. This checkpoint removes
the completely disabled sculpting path; it does not establish Session 5 acceptance.
