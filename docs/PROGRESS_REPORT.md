# MeshLux progress report

Snapshot: **2026-11-20**. This is a development checkpoint, not a
release candidate. Build and all **66 tests pass**. The combined-pass regression
pushed in WIP `3c41d70` is now resolved with its strict comparison retained and
expanded to cover adjacency order.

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

## Combined remesher status

`solid_remesh_pass` composes the original default sequence:

1. Split edges above the maximum length.
2. Collapse edges below the minimum length.
3. Perform the enabled three-face fan cleanup.
4. Flip eligible edges.
5. Apply context smoothing.

It carries feature constraints and vertex/face correspondence through these
steps. The new `solid-remesh-pass-original-differential` test invokes the actual
original driver, `0x1406d38d0`, against the composed native path. This path is
not connected to the product's Make Solid UI.

**The combined comparison now passes all 24 cases**, covering two shapes, two
minimum lengths, three coordinate variations and two feature thresholds, with
maximum length 1.5 and smoothing strength 0.01. These runs exercise 772 mutations
and two mutation-time flip rejections. Checks cover exact vertex/normal bits,
retained attributes, live original IDs, ordered triangles, feature queries,
ordered vertex-face adjacency, ordered vertex-edge adjacency, and the primary
face order on each edge. Raw split and collapse comparisons also now inspect
adjacency directly.

The original case-6 failure was caused by losing mutation history while
rebuilding incidence lists. The fix preserves stable erasure, reconnection and
append order through copies, splits, collapses, cleanup and flips. A further
ordering difference came from temporary nonmanifold edge storage during
collapse: a third face replaces the second primary face and spills that old
second face into overflow. Removing a primary face then consumes the overflow
front. That ordering now matches the original.

Combined case 11 exposed premature rejection of a degenerate intermediate
triangle. The raw remeshing stages now allow that intermediate state, consistent
with the original; final Make Solid validation remains unchanged. Case 20
exposed a geometrically eligible flip whose new diagonal already exists. The
original rejects that mutation and continues, and the native pass now does too.

Independent inspection of the combined exported result found 9 vertices and
14 faces, one watertight consistently wound component, volume 2.477118049 and
Euler number 2. This is evidence for this edited artifact and the scoped
single-pass comparison. It does not establish the full repeated Sharp workflow.

## Validation of this checkpoint

Commands run locally against the current source:

```sh
cmake --build build-alpha -j 4
ctest --test-dir build-alpha --output-on-failure -j 4
```

- Build: **passed**.
- Tests: **66 passed, 0 failed**, including the retained phase-schedule regression.
- The combined regression remains enabled, with strict comparisons and the
  original failing fixture retained.
- Existing native GUI/workflow exercises and individual original-code
  comparisons also pass.

To run the combined comparison and produce an edited export:

```sh
build-alpha/solid-remesh-pass-differential build-alpha/image-oracle build-alpha/solid-remesh-pass.stl
```

Add `--repeat` to the comparison command (and choose another export path) to
run the ten-call persistent-context comparison with splitting disabled.

`--schedule` checks each of 13 passes and native pool history. `--driver` compares
the native refinement function with the original complete refinement-loop call.
`--wrapper` compares warm-start, automatic radius and Sharp-specific configuration
against the original post-extraction wrapper.

Original-code tests require the locally preserved installation and extracted
oracle fixture; those proprietary binaries and decompiler outputs are not added
to this checkpoint. See the existing extraction tooling and recovery notes.

## Remaining work

Repeated no-split remeshing now matches the persistent original context across
24 fixtures and ten calls each (240 passes, 87 mutations). This retains original
sparse slots and compares live identities, float bits, attributes, feature graph
and ordered adjacency after every pass. The exported first fixture after ten
passes has 8 vertices, 12 faces, consistent winding, a watertight surface, volume
3.835755761 and Euler number 2 by independent trimesh inspection.

A further 240 passes now interleave original remeshing and actual source-surface
projection, matching positions, attributes, distance statistics and ordered
adjacency after each call (84 mutations). The tenth-pass projected export is
watertight and consistently wound: 8 vertices, 12 faces, volume 5.188578293,
Euler 2. This remains a scoped fixture comparison, not full Make Solid acceptance.

The enabled `--schedule` regression now matches 312 passes (24 fixtures x 13)
and 1,393 mutations. It adds three final passes with minimum 0, smoothing 0 and
restored maximum length, using radius = 1.5 * minimum and maximum = 2 * minimum.
The case-36 failure in WIP `0d8d7a8` came from using compact storage IDs where
original processing uses persistent IDs, including reused slots. The failing
input has live vertex slots 1..6 and live face slots 0,2,5,6,7,8,10,11; its next
face allocations are 9,3,4,1. The native split now sorts incident faces by logical
slot, resolves equal-length proposals by logical endpoint IDs, and orders flip
proposals by logical face slot. The exact comparisons remain unchanged.

The phase test now starts with fresh native identity state and **no
reference-derived allocation inputs**. Collapse records removed faces in sorted
logical order; cleanup records adjacency-order removals and immediate reuse of
the last removed face. Both feed native LIFO free-slot queues. Splits consume
free slots before growing pool extents. The harness compares both complete free
lists and extents with the original after every pass, in addition to geometry,
attributes, constraints and ordered adjacency. All 312 passes match.

A callable native `solid_sharp_refine` now performs the ten remesh/project passes
and three final split/flip passes with the recovered radius ratios. A separate
comparison invokes original `0x140bc4f90` directly: all 24 complete refinement-loop
runs match, totaling 1,393 mutations. The output independently has 98 vertices,
192 faces, one watertight consistently wound component, volume 5.188579553 and
Euler 2. These are scoped fixture results, not full Make Solid acceptance.

The native post-extraction `solid_sharp_finish` now includes original warm-start,
automatic radius selection and the complete refinement path. The new `--wrapper`
comparison invokes original `0x1409cf990` directly: 24 runs across cube/bipyramid
variations, two scales (1 and .001), and two aspect ratios match exact geometry,
attributes, ordered adjacency and pool history (459 mutations). Separate checks
compare warm-start positions and edge-length statistics before and after it.

This exposed a missing setup detail: `0x14050ed60` enables context `+0x10a`,
selecting mean-value centroids. Earlier direct-loop comparisons correctly matched
the constructor-default uniform path, but did not establish that Sharp setting.
The native finish now enables recovered mean-value weights. The first wrapper
export independently has 26 vertices, 48 faces, one watertight consistently wound
component, volume 4.653102508 and Euler 2. Some more difficult wrapper fixtures
produce duplicate-triangle warnings in the original and matching raw native
intermediates; these are not claims of printable output.

The next integration work is the field/extractor-to-Sharp path, broader asset
verification, performance and the full Make Solid tool lifecycle. Collapse with nonmonotonic logical slots is
still explicitly unsupported; Sharp's initial no-split phase keeps monotonic
live identities. Broader contexts require further work.

The Sharp driver must interleave remeshing and recovered projection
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
