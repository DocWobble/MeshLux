# Surface-intersection diagnosis

Analysis → Surface intersections checks one object's world-space surface for
crossings, coplanar overlaps and non-adjacent contacts. It does not change mesh
geometry. A closed, consistently wound mesh can still contain intersecting shells;
the ordinary Inspector topology/volume checks alone cannot exclude that condition.

Analyze builds a triangle BVH and traverses unordered node pairs. Exact coincident
vertex positions and shared geometric edges count as ordinary adjacency, including
an unwelded STL triangle soup. A crossing extending beyond a shared vertex or a
coplanar fold-over extending beyond a shared edge is reported. Duplicate triangles
are overlaps. Non-adjacent point/edge contacts are reported separately.

The viewport highlights reported faces. A finding selects and frames its two
faces; Select All includes every recorded pair. Keep Selection makes that region
available to subsequent editing and records selection history. Close restores the
previous selection. Navigation changes remain visible. Unrelated objects, object
identity, transforms and geometry remain unchanged.

The analysis runs asynchronously and can be cancelled. It records up to the chosen
pair limit (default 10,000), with a separate five-million triangle-test budget.
Hitting either limit explicitly marks the report INCOMPLETE. Finding-list display
is limited to 200 rows; Select All and JSON retain all recorded pairs. Changing a
setting invalidates the result and disables saving/keeping stale findings.

Save Intersection Report writes JSON atomically. It includes object identity,
geometry hash, transform, logical and exported face IDs, pair classifications,
limits, tested-pair count and completion state. Export face IDs refer to this
single object's original triangle order, not an arbitrary multi-object export.

## Numerical scope and a real-asset regression

These are double precision triangle predicates, not exact arithmetic or a
clearance test. Tiny intersections, near-degeneracies and extreme conditioning
remain numerical limitations. Non-finite or zero-area triangles reject analysis
with an error instead of producing a clean report. Completion means the BVH
traversal finished within limits; it does not certify fabrication, wall thickness,
solid orientation, intended material, or the absence of every geometric defect.
Crossings between separate scene objects require combining them for this analysis.
No automatic repair or original Inspector/Repair interaction parity is claimed.

A first scan of the 17,490-triangle hollow bunny reported four suspect pairs.
Exact rational plane cuts of the binary input coordinates proved that all four
meet only at their common vertex. The cause was cancellation in a floating plane
distance computed from another vertex: a known shared point acquired a small
nonzero distance and generated a spurious crossing. Both triangle planes now use
the exact shared vertex as origin for that classification.
[Preserved regression coordinates](../tests/fixtures/self-intersection-shared-vertices.json)
and the [independent receipt](evidence/self-intersections-2026-11-28.json) retain
the rational zero-overlap checks. A permutation regression tests both face orders
and all cyclic vertex orders. Subsequent complete native scans reported zero pairs
for the hollow bunny (17,490 triangles) and extruded bunny (11,708 triangles).
These are bounded observed results, not general production acceptance.

## Workflow and independent checks

The native dialog regression diagnoses two intersecting closed cubes after a
nonuniform scale, rotation and translation. It covers immediate cancellation,
limited reports, stale-result invalidation, individual/all selection, saved JSON,
selection Undo/Redo, project persistence and fresh-process byte-identical export.
An unrelated hidden object retains its geometry and visibility.

The diagnosed object's shells are then separated and repaired with the existing
Boolean Union dialog. The repaired result reports no intersections and continues
through a filled Plane Cut. Independent FCL 0.7.0.8 matches all 14 reported
non-adjacent exported triangle pairs. Trimesh 4.5.3 verifies repaired closure,
winding, one component, analytic union volume, downstream half-space bounds and
cut-volume conservation. FCL's pair comparison in this receipt excludes faces with
shared vertices; the exact rational regression separately checks the four ordinary
shared-vertex cases. Native core regressions additionally cover true crossings
beyond a shared vertex, coplanar fold-over, duplicate faces, T contacts, unwelded
STL adjacency, scaling, translation, cancellation and budgets.

```sh
ctest --test-dir build-alpha --output-on-failure -R '^native-self-intersections' -j 2
uv run --with python-fcl==0.7.0.8 --with trimesh==4.5.3 --with numpy==2.1.3 --with scipy==1.14.1 python tools/verify_self_intersections.py build-alpha --receipt docs/evidence/self-intersections-2026-11-28.json
```

[Native dialog capture](evidence/self-intersections-controls.png).
The complete original/rebuilt project and all six independent examinations remain
unfinished.
