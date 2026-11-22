# Sampled wall-thickness analysis checkpoint

Analysis → Wall Thickness measures inward normal chords through the selected
object's material. It provides a diagnostic heatmap, connected thin-face findings,
selection that can be retained for editing, and an exportable JSON report.
It does not certify the continuous minimum thickness or fabrication suitability.

## Operation and scope

Thin Threshold and Sample Spacing use world-coordinate units, including scene
rotation, nonuniform scale and reflection. Input must be closed, consistently
wound manifold geometry. Weld STL seams and repair openings before analysis.
Open, invalid or inward-oriented input is rejected rather than reported as thick.

Each triangle is subdivided according to its longest edge and the requested
spacing. Interior centroids supply deterministic samples. A BVH finds the nearest
surface along each inward face normal, excluding the originating face. A valid
measurement must exit material; missing, near-zero and entering intersections are
unresolved. Geometry is normalized in double precision for queries while original
face IDs remain associated with the report. The default operation budget is one
million samples; exhaustion or cancellation produces no successful partial report.

Red marks sampled thin faces, blue marks measured faces above the threshold and
yellow marks unresolved faces. A face can have both thin samples and unresolved
samples; red takes precedence and the JSON retains the unresolved counts. Values
within the numerical comparison band around the threshold are marked unresolved
for classification, avoiding a floating-point rounding false positive at exact
equality. This band is recorded in the report.

Click a Thin Region finding to select and frame it. Select All Sampled Thin Faces
and Select Unresolved Faces also frame their respective regions. Keep Selection
commits the chosen face selection as one undoable scene change. Close or Escape
restores the earlier selection. Geometry, transforms, attributes and unrelated
objects are not modified. The heatmap is temporary; retained face selections
survive project save/reopen. Changing threshold or spacing invalidates the old
report and disables its selection/export controls until analysis runs again.

Save Measurement Report writes JSON with object/geometry identity, transform,
sampling parameters, per-face minima/maxima, unresolved counts and minimum-ray
origins/directions/endpoints. Export-face indices allow those rays to be checked
against the object's STL export. Null measurements indicate missing valid hits;
they do not mean zero thickness. The report explicitly marks continuous minimum
certification false. The finding list displays at most 200 connected regions;
Select All and JSON retain all measured faces.

## Observed evidence

Analytic tests use separate 1-unit and 3-unit slabs. They check exact regional
classification, sampling refinement, nonuniform/reflected/translated world
geometry, source integrity, open-input rejection, numerical threshold equality,
sample budgets and cancellation. A nested outward boundary case verifies that an
entering intersection remains unresolved rather than being treated as a material
exit. Ray primitive checks include small-coordinate geometry.

Native dialog tests exercise asynchronous computation, colors, region association,
selection, the actual JSON Save dialog, stale-report invalidation, cancellation,
Keep Selection, history and saved-project reopening. They run on transformed slabs
and on the actual exported hollow bunny produced by the Hollow workflow.
Separate processes confirm unchanged exported geometry and retained selections.
All 96 tests passed at this checkpoint.

The transformed thin slab measures 1.5 world units and yields the expected four
thin top/bottom faces. Trimesh independently recasts each face's minimum ray on
the 24-face slab fixture, and a stratified set plus the smallest recorded ray on
the hollow bunny. [Independent receipts](evidence/thickness-analysis-2026-11-21.json)
record the exact source/report hashes, ray counts and errors.

The bunny report includes a chord near 0.000037 world units at the escape-hole
rim. Independent ray casting confirms it crosses between edge-adjacent faces;
the source face is a small Boolean triangle. This is an observed local normal
chord, not a measurement of the body's bulk wall thickness. Face IDs and ray
coordinates remain in the receipt for investigation. Watertightness and positive
volume did not establish a useful global wall-thickness guarantee.

```sh
uv run --with trimesh==4.5.3 --with numpy==2.1.3 --with scipy==1.14.1 --with rtree==1.3.0 python tools/verify_thickness_report.py build-alpha/thickness-workflow build-alpha/thickness-hollow-bunny-workflow --receipt docs/evidence/thickness-analysis-2026-11-21.json
```

## Remaining acceptance work

The preserved official mm-api identifies `thickness` with `minThickness` and
`minThicknessWorld`. This native diagnostic has not been matched to the original
Thickness tool. The existing recovered Make Solid Min Thickness relaxation is a
construction stage and does not establish equivalence to this analysis method.

Normal chords depend on local face orientation, triangulation and sample spacing.
Edges, curved transitions and nearby surfaces can produce small values that need
geometric interpretation. Sparse samples can miss thinner features. No continuous
minimum bound, global self-intersection certification, full original diagnostic
parity or independent fabrication acceptance follows from these checks. The
complete modeling project and six independent examinations remain unfinished.
