# Make Solid workflow status

The objective is a functional, usable native reconstruction of the original
Make Solid pipeline. Actual application workflows and independently inspected
exports govern acceptance; routine comparisons support that work.

## Working application path

Native Make Solid now closes the curved tear using the original mode-1 boundary
placement, area-weighted centre normal, five remesh passes, logical slot reuse,
contraction and flip preparation. Imported normals survive preparation of an
already indexed open mesh. Actual duplicate-coordinate seams still use the
existing exact-welding path. The separate Inspector planar-fill tool retains
its existing scope.

`meshmixer-linux --solid-workflow INPUT DIRECTORY` operates the actual dialog:
import two objects, hide the unrelated object, automatically preview/cancel Fast,
revise and accept Sharp, preserve serialized source/unrelated geometry,
undo/redo, save/reopen/export, then revisit the intermediate project and make an
Accurate 0.2 offset variant. It writes projects, STLs, a workspace image and a
receipt. `--check-solid-asset-project PROJECT OUTPUT` independently reopens and
exports in a fresh process.

The public curved fixture, installed bunny and damaged bunny complete that
workflow. On the damaged bunny, the Sharp result has 3,648 vertices, 7,292 faces
and volume 27578.953365734153. Its fresh-process export is byte-identical. The
offset variant has 1,885 vertices, 3,766 faces and volume 28469.26568830316.
ADMesh and Trimesh find closed, consistently oriented usable output. An Accurate
64/32 Min Thickness 1 CLI run also exports a closed mesh (1,864 vertices, 3,724
faces); its actual minimum wall thickness has not been certified independently.
Both build directories produce identical workflow exports. All 80 tests pass.

```sh
QT_QPA_PLATFORM=offscreen build-alpha/meshmixer-linux --solid-workflow tests/fixtures/curved-opening.obj build-alpha/solid-curved-workflow
QT_QPA_PLATFORM=offscreen build-alpha/meshmixer-linux --solid-workflow build-alpha/damaged-bunny.obj build-alpha/solid-matched-state-workflow
QT_QPA_PLATFORM=offscreen build-alpha/meshmixer-linux --check-solid-asset-project build-alpha/solid-matched-state-workflow/solid.meshlux build-alpha/solid-matched-state-workflow/fresh-process.stl
```

## Original math and matched input state

The original boundary context defaults placement +0x118 to mode 1; Sharp's
wrapper explicitly selects mode 0. Mode 1 uses cubic position and quadratic
normal interpolation. Ten thousand strict mode-1 comparisons match the original,
alongside existing linear comparisons and area-weighted vertex-normal checks.

The original collapses split faces in creation order and sorts its active face
snapshot only after collapse. Native dense storage now preserves that sequence
and original logical vertex/face identities through reuse. On the curved fixture,
the five remesh-pass snapshots match original positions and face identities.

The earlier reference capture silently replaced imported normals with the
original mesh constructor's default normal. Native Make Solid also unnecessarily
welded indexed open meshes through an STL conversion that discarded normals.
Those were not matched input states for mode-1 sampling. The capture now preserves
normals; native welds only actual seams. Earlier measurement files remain as
historical records, but their cap-shape comparison is superseded as matched-state
evidence.

With matching positions and normals, complete prepared STL bytes match on:

- Public curved fixture: 33 vertices, 62 faces, volume 3.0024330355552444.
- Damaged bunny: 5,513 vertices, 11,022 faces, volume 27576.759978714836.

The **complete Fast128 pipeline** on the damaged bunny also produces identical
original-core/native STL bytes: 40,421 vertices, 80,838 faces, volume
27566.195466256646. This includes boundary preparation, field construction,
extraction, default culling and Fast smoothing/projection. Feeding the exported
original GUI source into both cores also produces identical STL output.
[Current matched-state evidence](evidence/native-matched-state-2026-11-21.json).

`capture-solid-reference` is reference-only, requires the local original-code
fixture, and is never linked into the native editor. `--verify-native` enforces
strict STL byte equality; `--full` extends that check through complete Fast128.

```sh
build-alpha/capture-solid-reference build-alpha/image-oracle tests/fixtures/curved-opening.obj /tmp/original-curved.stl --verify-native
build-alpha/capture-solid-reference build-alpha/image-oracle build-alpha/damaged-bunny.obj /tmp/original-fast.stl --full --verify-native
```

Strict preparation-byte verification on the uncut installed bunny still reports
a difference: its oriented float triangle geometry matches exactly, but triangle
ordering differs. That strict failure remains visible; it is not a geometry
failure or proof of universal ordering equivalence.

## Continuing to another geometry operation

The repaired export was then reimported and Boolean-cut with the public
`halfspace-cutter.obj`. This initially failed final validation: casting a valid
double-precision Boolean result directly to float made one triangle collinear.
The adapter now uses Manifold's float MeshGL export/reimport contract, which
carries a precision-scaled tolerance and removes quantization degeneracies.
Final topology validation remains unchanged.

The same damaged-bunny cut now exports 22,304 vertices and 44,604 faces, volume
14297.624954796302, with maximum X exactly 0. ADMesh reports one part and zero
degenerate facets, backward edges or normal corrections; Trimesh confirms a
watertight consistently wound result. The volume change from the invalid raw
float conversion is approximately 3.0e-7 model units cubed. Native integration
regressions now exercise Make Solid → export → reimport → Boolean → export →
reimport on both the public curved fixture and the installed bunny. The uncut
bunny reproduced the failure before the adapter fix too.

```sh
build-alpha/meshmixer-core make-solid build-alpha/damaged-bunny.obj build-alpha/native-matched-state-fast128.stl 128 128 0 fast
build-alpha/meshmixer-core boolean difference build-alpha/native-matched-state-fast128.stl tests/fixtures/halfspace-cutter.obj build-alpha/continued-half.stl 3
```

## Remaining scope

- The live original GUI's earlier Fast128 export has 40,465 vertices and 80,926
  faces. GUI-to-core settings/import-state correspondence is still unresolved;
  core equality does not establish complete GUI equivalence. The original crash
  popup remains open and defocused; the original scene was restored after source
  export for normal inspection.
- Default culling works in Fast, Accurate and Sharp. Original culling and color-transfer controls,
  broader parameter ranges and all tool transitions are not yet reconstructed.
- Blocky 64/32 on the damaged bunny still produces one nonmanifold edge and is
  rejected without a successful export. This remains a failed supported-tool
  case, even though earlier original-core comparisons also produced invalid
  curved Blocky geometry.
- Full original Min Thickness behavior, arbitrary damaged/degenerate inputs,
  global self-intersection certification, attribute handling through seam
  welding and extended interactive reliability remain unproven.

The native pipeline is materially more usable and its math is now directly
verified on these complete cases. Full Make Solid and application parity remain
unfinished.
