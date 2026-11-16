# Closed-mesh CSG integration for the alpha

The project remains a decompile and rebuild of Meshmixer for native Linux. This
integration supplies real closed-mesh geometry operations while the reconstructed
adaptive zipper remains incomplete. It does not establish complete tool parity or
complete the working-alpha goal. The initial Make Solid path is now described in
[MAKE_SOLID_ALPHA.md](MAKE_SOLID_ALPHA.md).

## Implementation and provenance

Closed, consistently oriented inputs use the native C++ Manifold 3.0.1 Boolean
kernel. This is an explicitly different geometric implementation from Meshmixer's
published adaptive algorithm. Equivalent geometric outcomes are allowed by the
owner's acceptance contract. Original behavior, parameters and downstream usability
still govern reconstruction acceptance.

Source is pinned to commit `98b8142519d35c13e0e25cfa9fd6e3a271403be6` from
https://github.com/elalish/manifold. Unmodified native core, headers, CMake files,
AUTHORS and Apache-2.0 LICENSE are vendored under `third_party/manifold/`.
`UPSTREAM.json` records upstream identities and per-file SHA-256. The core includes
a modified linalg header whose upstream attribution remains in that header.
Optional bindings, test assets, 2D operations and parallel dependencies are excluded.
The configured static build requires no dependency downloads or Python runtime.

The adapter retains interpolated vertex colors, reconstructs topological vertices
from property seams, and recomputes normals from the final orientation (including
reversed cutter faces). Source meshes remain immutable. Exact positional welding
on private copies reconnects ordinary unwelded STL input. Unsupported/non-manifold
geometry and invalid output are rejected rather than committed. Opaque per-face
attributes and vertex flags are not transferred by this adapter.

Open inputs retain the experimental adaptive path. Target edge length and join
tolerance apply to that path; they do not resample the closed-mesh output. Original
parameter semantics remain unverified. `BooleanOptions::adaptive_only` exists for
explicit algorithm comparisons. The old rotated-box adaptive failure remains
unresolved and is preserved on the WIP branch.

## Verification observed

- Native sphere, nested, disjoint, identical, cancellation, aligned/rotated box,
  face-contact, empty-cutter, unwelded STL and three-scale cases pass.
- The adaptive sphere cases run separately; passing closed cases is not attributed
  to the adaptive algorithm.
- Existing GUI exercises cover transformed operands, unrelated hidden objects,
  preview/cancel, commit, undo/redo, save/reopen and export.
- `tools/verify_convex_booleans.py` independently computes rotated-box intersection
  volume by plane-triplet intersections and convex hull construction. It calls no
  Boolean engine. Exported union/intersection/difference were watertight and
  consistently oriented; absolute volume errors were below 1e-8 scene units cubed.
- A repaired 11,096-triangle bundled bunny minus a sphere exported 11,224 triangles.
  ADMesh found one part, zero disconnected/degenerate/reversed facets and zero
  backwards edges. It corrected one stored facet normal. This is bounded evidence,
  not a general robustness or Meshmixer-performance claim.

The previous `verify_boolean_output.py` compares with a Python binding of the same
Manifold algorithm. It is useful for adapter/serialization checks but is no longer
an independent geometric-algorithm oracle for this closed-mesh path.

## Remaining limitations

The library's Boolean computation is monolithic. Cancellation is checked before
and after it and during conversion; an active library call cannot be interrupted.
The UI performs computation off-thread, but closing a computing dialog can wait
for that call. Triangle budgets validate inputs/outputs, not peak internal memory.
These limitations require work before demanding reliability/performance acceptance.

No full original-application project workflow, legacy `.mix` compatibility,
production packaging or combined six-examiner acceptance has been established.
