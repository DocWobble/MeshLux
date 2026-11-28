# Original Plane Cut observation — November 26, 2026

The November 28 [coordinate follow-up](REFERENCE_COORDINATES.md) supersedes the
intermediate native Z default below. Native Plane Cut now uses positive internal
Y, with explicit file conversion reproducing the earlier positive exported-Z
observation. The old cube fixture replays choose Z explicitly.

The captured original default Plane Cut retains positive Z in the exported OBJ
coordinate frame through the source bounds centre. Native core and dialog defaults previously used X; both now use Z for this
exported-coordinate exercise. The original import/export Flip Z Y setting was
later observed enabled; [coordinate qualifications](REFERENCE_COORDINATES.md)
limit claims about original internal world axes.
The dialog regression accepts the default on transformed-cube and hollow-bunny
inputs, checks the retained half-space and restores the source through Undo.
Other existing cut tests explicitly choose X to preserve their intended coverage.

## Captured authority

The installed original `meshmixer.exe` has SHA-256
`73a5b989e2b5dfae4577f85a15c2d95668249f4759179bf4717d82fdef69e03b`.
It ran under Wine in the separate `build-alpha/reference-prefix` prefix on Xvfb
`:2`, software GL, at 1280×900. The previous original session on `:1` was left
untouched. `tools/reference_x11.py` captures/input-controls an explicitly named
X display; it has no implicit display default. [Fill preview screenshots](evidence/original-plane-cut)
are retained with the evidence. The saved original `baseline.mix` remains local
in `build-alpha/reference-plane-gui`.

The source is an analytic cube with bounds −1 to +1 on all axes, eight vertices,
twelve triangles, and volume eight. The preserved original OBJ input export is
in `tests/fixtures/plane-cut-original`. Each cut starts from the restored source,
uses Cut (Discard Half), and leaves the default plane/gizmo unchanged. The chosen
Fill Type is observed in the GUI before Accept, followed by GUI OBJ export.
No Fill was captured November 21; the other three modes November 26. These are
exports of our analytic geometry, not redistributed Autodesk executables.

The original process spawned a separate vendor error reporter. It remained open
offscreen, no report was sent, and the modeling window remained responsive during
these captures. This is limited reference observation, not a clean stability pass.

## Independent exported-geometry checks

[The receipt](evidence/original-plane-cut-2026-11-26.json) records hashes and
measurements of all captures and native default-plane exports. Trimesh 4.5.3 reads
without repairs; STL corner duplication is indexed by exact coordinate equality.
All results have bounds (−1,−1,0) to (1,1,1), within 0.000001 world units.
No Fill stays open with area twelve; each filled result is closed with area
sixteen and volume four. Winding is consistent. Bidirectional deterministic
interior face samples agree in distance and face orientation. The largest sampled
distance is approximately 0.000000087, in Fixed Fill. This is a sampled comparison,
not a continuous Hausdorff bound.

| Output | Original triangles | Native triangles |
| --- | ---: | ---: |
| No Fill | 14 | 14 |
| Minimal Fill | 20 | 12 |
| Remeshed Fill | 20 | 12 |
| Fixed Fill | 310 | 12 |

The geometry agrees on this simple fixture; triangulation and the distinct fill
semantics have not been reproduced. Native filled output uses Manifold. Normal
attributes, colors, face groups, hard edges, non-cube inputs, selected-region
cutting and original gizmo interaction require further comparison.

Original Ctrl+Z restores source geometry **and reopens the active Plane Cut tool**.
The original post-Undo export is byte-identical to its source export. Native Undo
now reopens the cut with its prior settings; [the history follow-up](PLANE_CUT_HISTORY.md)
records active Redo, cancellation, revisions and remaining history differences.

Both normal and alpha builds compiled after the correction. The full alpha suite
passed 101/101 tests, including the expanded default-dialog workflows.

Reproduce the native exports and consumer comparison:

```sh
cmake --build build-alpha -j 4
ctest --test-dir build-alpha --output-on-failure -R '^native-plane-cut' -j 2
uv run --with trimesh==4.5.3 --with numpy==2.1.3 --with scipy==1.14.1 --with rtree==1.3.0 python tools/verify_plane_cut_reference.py build-alpha --receipt docs/evidence/original-plane-cut-2026-11-26.json
```

This observation corrects one default and provides reusable original GUI geometry
fixtures. The full nine-session original/rebuilt project and all six independent
examinations in `ACCEPTANCE_ANCHORS.md` remain unfinished.
