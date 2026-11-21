# Make Solid workflow status

The objective is a functional, usable native reconstruction of the original
Make Solid pipeline. Routine comparisons support the work; acceptance requires
operating the application and independently inspecting saved geometry.

## Current working workflow

The curved-tear planarity failure is removed from native Make Solid. Its private
input preparation now follows the original's reversed centroid fan, five
fixed-rim uniform remesh passes, nearest-neighbor interior contractions,
dihedral-improving flips and bounded recursive flip-repair attempts. The source
surface is preserved. This is specific to Make Solid preparation; the separate
Inspector planar-fill tool retains its existing scope.

`meshmixer-linux --solid-workflow INPUT DIRECTORY` operates the actual dialog:
import two objects, hide the unrelated object, automatically preview/cancel Fast,
revise and accept Sharp, preserve source/unrelated geometry, undo/redo,
save/reopen/export, then revisit the intermediate project and create an Accurate
0.2 offset variant. It writes projects, STLs, a workspace image and a receipt.
The workflow checks serialized source/unrelated geometry as well as object
identity. A separate process can reopen/export the saved result using
`--check-solid-asset-project PROJECT OUTPUT`.

The public generated `tests/fixtures/curved-opening.obj`, installed bunny and
locally damaged bunny complete that workflow. The public curved workflow and
fresh-process reopen are CTest regressions. Original-derived assets and exports
stay outside the repository.

```sh
QT_QPA_PLATFORM=offscreen build-alpha/meshmixer-linux --solid-workflow tests/fixtures/curved-opening.obj build-alpha/solid-curved-workflow
QT_QPA_PLATFORM=offscreen build-alpha/meshmixer-linux --solid-workflow build-alpha/damaged-bunny.obj build-alpha/solid-damaged-workflow
QT_QPA_PLATFORM=offscreen build-alpha/meshmixer-linux --check-solid-asset-project build-alpha/solid-damaged-workflow/solid.meshlux build-alpha/solid-damaged-workflow/fresh-process.stl
build-alpha/meshmixer-core make-solid build-alpha/damaged-bunny.obj build-alpha/native-damaged-fast128.stl 128 128 0 fast
```

On the damaged bunny, the accepted Sharp result has 5,854 vertices, 11,704 faces
and volume 27578.50863474434. Its reopened export is byte-identical, including
from a fresh process. The offset variant has 2,816 vertices, 5,628 faces and
volume 28512.136543263525. Trimesh finds one watertight consistently wound
component in both. ADMesh reports zero disconnected or degenerate facets,
backward edges, added/removed/reversed facets and normal corrections. An Accurate
64/32 Min Thickness 1 CLI run also exports a connected valid mesh; that result
has not been compared to the original's thickness outcome.

## Matching-settings original comparison

The original GUI opened the exact damaged-bunny file, ran Fast 128/128 at its
default settings, accepted and exported OBJ. Its crash popup remains open and
was defocused, as instructed. The original export has 40,465 vertices, 80,926
faces, one watertight consistently wound component and volume
27562.942061874495. Before this change, native rejected the same input with
`Boundary exceeds the planarity tolerance`.
[Original observation and input hashes](evidence/original-curved-tear-2026-11-20.json).

Native Fast 128/128 now exports 54,272 vertices, 108,540 faces, one watertight
consistently wound component and volume 27567.878339580595 (about 0.018% above
the live original). ADMesh finds no repairs needed. With 5,000 reproducible
surface samples in each direction, the 95th-percentile distances to the other
surface are 0.01442 and 0.01508 model units; maximum sampled distances are
0.13775 and 0.23026. These are sampled comparisons, not a global distance bound
or proof of functional equivalence.
[Native workflow and comparison measurements](evidence/native-curved-tear-2026-11-20.json).

## Remaining fidelity and usability gaps

- Boundary preparation is not bit-identical. The original curved fixture has
  63 temporary vertices before interior cleanup; native has 66. Both end at
  33 vertices/62 faces after joining the cap, but their triangulation differs.
  Prepared volume is 3.061467337763309 in the original and approximately 2.86204
  natively. The synthetic symmetric case therefore remains a material cap-shape
  comparison issue. The earliest measured discrepancy is a tiny first-pass
  position difference, followed by diverging remesh ordering/geometry.
- Original preparation itself can retain folds in its temporary patch. The
  bounded repair attempts are followed by implicit reconstruction. An added
  intermediate fold rejection broke real bunny workflows and was removed after
  independently finding folds in the original's prepared bunny too. Final
  geometry validation remains enabled.
- Recovered edge culling is still not connected to production: its adjacency,
  sparse-slot and normal handoff remains unresolved. This accounts for an
  important tessellation difference; successful exports do not prove parity.
- Blocky 64/32 on the damaged bunny produces one nonmanifold edge and is
  rejected without an export. Earlier original-core comparisons already found
  nonmanifold curved Blocky results. This is not a supported successful workflow.
- Global self-intersection certification, broad damaged-input coverage, exact
  original parameter/control behavior and extended interactive reliability
  remain unproven. The complete Make Solid reconstruction is not finished.

Next work must reduce these observed original/native differences while
preserving the now-operating preview, acceptance, source preservation,
persistence and export workflow. Passing the routine suite alone does not close
any of these gaps.

## Reproducible original capture

`capture-solid-reference` is a local reference-only executable built with
`BUILD_ORIGINAL_CODE_TESTS`. It invokes unchanged original boundary preparation;
`--full` also invokes original Fast field generation, extraction, culling and
projection at 128/128. It is never linked into the native editor.

```sh
build-alpha/capture-solid-reference build-alpha/image-oracle tests/fixtures/curved-opening.obj /tmp/original-prepared.stl
build-alpha/capture-solid-reference build-alpha/image-oracle build-alpha/damaged-bunny.obj /tmp/original-fast.stl --full
```

The prepared damaged bunny has 5,513 vertices and 11,022 faces, one watertight
consistently wound component, volume 27575.7211459688. Its two rims have 28 and
102 vertices. Captured full Fast output has 40,417 vertices, 80,830 faces and
volume 27565.195018951494. This differs from the live GUI export, so exact
capture/GUI import-state correspondence is still unresolved. On the small public
curved fixture, the capture tool's `--full` path returned empty geometry; only
its boundary-preparation capture is established there.
[Original capture measurements](evidence/original-boundary-pipeline-2026-11-20.json).
