# Plane Cut history and tool reopening

After accepting a native Plane Cut, Undo restores its source object and reopens
Plane Cut with the accepted plane origin, normal, fill choice and retained side.
A preview is recomputed from that restored source. Change the controls and Accept
to replace the abandoned cut, or Cancel to keep the source and discard that branch.
Redo (Ctrl+Y or Ctrl+Shift+Z) from the reopened tool restores the previously accepted
result, including object identities for Keep Both. It closes the tool and retains
any later undone scene edits for subsequent Redo.

Cut settings belong to the corresponding in-memory history entry. Undoing another
operation above a cut does not reopen the cut prematurely. Settings travel through
Redo so Undo can reopen the same operation again. Other tools retain their existing
scene-history behavior. The metadata is not serialized into project files;
persistent undo history and the original's general tool-history navigation remain
unfinished.

## Original observations

The original GUI observation used the same isolated executable, display and cube
as [the fill/default comparison](PLANE_CUT_REFERENCE.md), with its separate error
reporter still open offscreen. No crash report was submitted.

1. Undo after an accepted Fixed Fill cut reopened Plane Cut with Fixed Fill
   selected. The panel and gizmo returned, and the source count was eight vertices,
   twelve triangles. [Captured controls](evidence/original-plane-cut/undo-fixed.png).
2. A subsequent accepted cube cut was undone. Ctrl+Y **while the tool remained
   open** closed the tool and restored a half-cube. Its exported OBJ is retained as
   `tests/fixtures/plane-cut-original/original-active-redo.obj`. The captured result
   had twelve vertices, twenty triangles and volume four.
3. Undo that cut, Cancel the reopened tool, then Ctrl+Y left the full source cube.
   The subsequent `original-cancel-redo.obj` export is byte-identical to the initial
   original source export. A repeated Ctrl+Y in the earlier observation also left
   the full cube.
4. The [original Actions menu](evidence/original-plane-cut/actions-after-cancel.png)
   distinguishes Undo/Back and Redo/Forward from Undo/Redo (Skip Tools). The latter
   use Alt+Shift+Left/Right. The native implementation does not yet reproduce all
   those tool-entry/exit history steps or expose Skip Tools commands.

## Verification

`native-plane-cut-history` drives the actual native actions/dialogs on a translated,
scaled cube. It checks restored control values, exact source mesh/transform,
unrelated hidden geometry, ordinary history above a cut, active-tool Redo,
repeated history traversal, cancellation, revised origin/side/No Fill and replacement
of the abandoned branch. The existing transformed-cube and hollow-bunny workflows
also exercise tool reopening and source restoration before Redo, followed by
fresh-process project export and Boolean reunion.

[Native reopened controls](evidence/native-plane-cut-history.png) show the revised
negative-side, No Fill cut at X=2.5.

The history regression additionally checks keyboard delivery to the reopened
window. Enabling the main-window Redo action alone did not deliver Ctrl+Y while
that dialog held focus; dialog-owned shortcuts provide the working route.

[Independent consumer measurements](evidence/plane-cut-history-2026-11-26.json)
inspect the actual exports without repairs. Native before/after-Redo STL bytes
match. The restored source has volume 64 and bounds (1,2,3) to (5,6,7). The revised
negative No Fill cut ends at X=2.5, remains open and has surface area 40.
The original active-Redo half agrees geometrically with the earlier captured
half, but its bytes differ across those separate invocations; no original
byte-determinism claim is made.

```sh
ctest --test-dir build-alpha --output-on-failure -R '^native-plane-cut'
uv run --with trimesh==4.5.3 --with numpy==2.1.3 --with scipy==1.14.1 --with rtree==1.3.0 python tools/verify_plane_cut_history.py build-alpha --receipt docs/evidence/plane-cut-history-2026-11-26.json
```

Both builds compiled and the full alpha suite passed 102/102 tests after the
history and shortcut corrections.

This closes the observed missing reopening behavior for Plane Cut and the recorded
active-Redo/Cancel paths. Distinct original fill algorithms, complete history
semantics across all tools, saved history, legacy projects and the complete
acceptance anchors remain unfinished.
