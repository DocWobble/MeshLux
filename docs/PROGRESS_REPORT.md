# MeshLux progress report

Snapshot: **2026-11-20, 07:37 UTC**. This report accompanies a WIP source checkpoint,
not a release candidate. The last fully passing checkpoint is `d556a35` (60/60
tests). The checkpoint containing this report includes the unfinished combined
remesher and its failing regression.

## Objective and overall status

The objective remains a decompile and rebuild of classic Meshmixer as a native
Linux application, recreating its functionality and practical workflows. The
installed original executable is the behavioral and mathematical reference.
Make Solid parity is the current priority after basic CSG.

**The native application is incomplete. Make Solid is not at full parity, Sharp
Edge Preserve is not enabled, and the project has not passed the owner's complete
functional workflow or six-examiner acceptance standard.** Individual recovered
routines and passing development tests do not establish that acceptance.

## What is implemented

The repository contains the native C++/Qt workspace, mesh storage and processing,
import/export, object and geometry history, project save/reopen, preview/cancel/
accept workflows, and bounded editing/repair exercises. Existing native workflow
and reopening tests still pass in the current suite. Broad original interaction
parity remains unproven; see [acceptance status](ACCEPTANCE_STATUS.md).

Make Solid's product code exposes **Fast, Accurate and Blocky**. Recovered original
field construction and extraction supply the current backends. Fast includes
recovered smoothing and source projection; Blocky uses the recovered voxel-face
mesher. These modes still have documented limitations, including invalid Blocky
outputs that are rejected by final validation. Basic closed-mesh CSG uses a
fallback backend; original adaptive CSG parity remains unfinished.

Sharp's source-surface query and projection math are reconstructed, along with
its main remeshing stages. Recent work has moved from isolated arithmetic helpers
to complete stage comparisons against the original executable:

| Recovered stage | Recorded comparison evidence | Scope/limit |
| --- | --- | --- |
| Uniform linear split scheduling | 30 successive whole passes; another 30 with feature constraints | Compact closed manifold meshes; native immutable rebuilds |
| Collapse proposal math | 18,000 original decisions | Uniform sizing; proposal selection only |
| Interior collapse mutation | 801 matching mutations and 199 matching topology rejections | Interior manifold subset |
| Constrained collapse pass | 150 complete runs, 399 collapses and 62 fixed placements | Includes attribute retention and feature-ID compaction |
| Constrained flip pass | 90 successive passes, 183 flips; both feature rejection rules exercised | Default geometric mode; optional inversion/other context policies unfinished |
| Context smoothing | 30 successive unconstrained passes and 400 constrained runs | Default uniform path; driver disables area weighting |
| Feature classification | 23,200 directed edge queries and 3,600 vertex queries | Includes isolated-feature-edge pruning and junction membership |
| Feature-map mutation | 6,000 sequential operations, including 2,630 graph changes | Split/collapse link updates |
| Three-face fan cleanup | 270 runs, 152 removals and 20 neighbor-candidate skips | Includes seeded face metadata and feature protection |

These counts describe scoped differential tests, not independent acceptance of
the complete application. The address-indexed derivations, fixture limitations
and earlier evidence are in [Make Solid recovery](MAKE_SOLID_RECOVERY.md).

Independent mesh consumers have also inspected exported results from these
stages. The most recent cleaned bipyramid contained 14 vertices and 24 faces,
one watertight consistently wound component, volume 2.472776688 and Euler number
2. Earlier constrained-collapse and smoothing exports likewise passed their
recorded topology inspections. Those observations apply to those artifacts.

## Work pushed in this checkpoint

The WIP `solid_remesh_pass` composes the original default sequence:

1. Split edges above the maximum length.
2. Collapse edges below the minimum length.
3. Perform the enabled three-face fan cleanup.
4. Flip eligible edges.
5. Apply context smoothing.

It carries feature constraints and vertex/face correspondence through these
steps. The new `solid-remesh-pass-original-differential` test invokes the actual
original driver, `0x1406d38d0`, against the composed native path. This path is
not connected to the product's Make Solid UI.

**This new comparison currently fails.** In failing case 6, the native sequence
reports 18 splits, 16 collapses, one cleanup and zero flips. Vertex checks pass
up to the face comparison. The original replacement triangle occupies face slot
10 with ordered vertices `(9,13,4)`; native correspondence assigns slot 23 with
`(4,9,13)`. Those particular triangles are cyclically equivalent, but the
face-slot/order contract is not reproduced. Execution stops there; later cases
and the complete combined sequence are not verified.

The leading explanation is adjacency ordering retained by the original's
in-place mutations versus ordering recreated by native immutable rebuilds.
That is a **working hypothesis**, not a completed diagnosis. Relevant original
mutation routines `0x1405d0a90` and `0x1405cf7d0` were exported locally for tracing;
no ordering fix has been implemented. The failing test remains enabled and
retains the original/native face trace.

## Validation of this checkpoint

Commands run locally against the current source:

```sh
cmake --build build-alpha -j 4
ctest --test-dir build-alpha --output-on-failure -j 4
```

- Build: **passed**.
- Tests: **60 passed, 1 failed**; total 61.
- Failure: `solid-remesh-pass-original-differential`, case 6,
  `Collapse pass live face differs case 6` (inherited diagnostic wording).
- The prior 60 tests, including the native GUI/workflow exercises and individual
  original-code comparisons, still pass.

To reproduce the new failure directly:

```sh
build-alpha/solid-remesh-pass-differential build-alpha/image-oracle
```

Original-code tests require the locally preserved installation and extracted
oracle fixture; those proprietary binaries and decompiler outputs are not added
to this checkpoint. See the existing extraction tooling and recovery notes.

## Remaining work

The immediate task is to establish and reproduce mutation/adjacency ordering,
then rerun the combined driver comparison without discarding the failing case
or relaxing correspondence checks to hide it.

After that, the Sharp driver must interleave remeshing and recovered projection
with the correct phase settings and repeated state changes, then be integrated
into Make Solid and exercised through preview, parameter changes, cancel,
accept, undo/redo, save/reopen and actual export. Broader context policies,
bookkeeping and pool behavior remain to be verified.

Performance parity is **not established**. Native per-operation mesh rebuilds,
edge scans and degree recomputation differ materially from the original's
in-place operations. These must be addressed and measured on demanding assets.

The broader Make Solid gaps also remain: general boundary repair, additional
field/postprocessing options, minimum thickness, complete attribute/group
transfer, original cell-size/parameter behavior, and broad damaged-scan and
fabrication validation. The full project additionally requires legacy project
compatibility, missing tools and sculpting workflows, distribution/reliability
validation, and the complete [owner acceptance anchors](ACCEPTANCE_ANCHORS.md).
