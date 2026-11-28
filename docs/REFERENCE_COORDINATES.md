# Mesh file coordinates and scene axes

File → **Flip Z Y on mesh import/export** now applies the original's observed
coordinate conversion. When enabled, import maps file `(x,y,z)` to scene
`(x,z,-y)`; export maps scene `(x,y,z)` to file `(x,-z,y)`. Positions and normals
rotate together. These are orientation-preserving quarter-turns, not reflections.
Native code uses exact signed permutations instead of accumulating cosine residues.

Imported mesh data is converted into scene coordinates, with an identity object
transform. This is necessary for local editing and Align's default Y-up source
frame to refer to the scene's mesh axes. Export converts selected objects only
after their scene transforms are applied. OBJ, binary STL, ASCII STL and multi-object
exports use the same boundary conversion. Procedurally inserted objects are scene
geometry; they receive the export conversion too.

Changing the checkbox never rotates, replaces or reselects an existing object.
It affects later imports and exports. It is a file preference, so ordinary geometry
Undo does not toggle it. The interactive application remembers the user's choice;
its default remains **off** for existing native XYZ workflows. Select the option
to reproduce a reference session that used it. The observed original checkbox
state is not evidence of an untouched original factory default.

## Projects and compatibility

New `.meshlux` projects use version 2 and store a required Boolean `flipZY` setting.
Opening a project restores that setting independently of the user's startup
preference. It does not overwrite the startup preference. Version-1 projects retain
their original direct-XYZ interpretation, even if the current user preference is on.
An actual prior version-1 Align project and its original STL export are frozen in
`tests/fixtures/legacy-native`; the compatibility test requires identical export
bytes. Invalid version-2 coordinate metadata is rejected before changing the scene.
Older native builds reject version-2 projects instead of silently exporting them
under a different convention. Legacy Autodesk `.mix` support is still unfinished.

The application stores the startup choice in explicit Qt INI user settings.
Automated tests use a temporary INI path and separate child processes to check
persistence. An initial test used Qt's implicit NativeFormat constructor, bypassed
the temporary INI path and wrote this new setting to the normal profile. A repeat
run exposed the leak. The observed initial false value was restored, and explicit
INI constructors now make the test path effective. Regression runs verify isolation.

## Original executable observations

The isolated Wine/Xvfb original session described in [Align](ALIGN_WORKFLOW.md)
remained responsive, with its separate vendor error reporter open offscreen.
No report was submitted. The executable hash is
`73a5b989e2b5dfae4577f85a15c2d95668249f4759179bf4717d82fdef69e03b`.

The original [enabled](evidence/align-original/flip-on-import-dialog.png) and
[disabled](evidence/align-original/flip-off-import-dialog.png) import checkbox
states were captured. Choosing Append and then cancelling the file chooser still
changed the subsequent export convention. With existing internal geometry unchanged,
turning conversion on maps the recorded offset-box export's positions and normals
by `(x,-z,y)`. A second observation imported a non-centred box with conversion on,
then disabled conversion before export: its exported internal geometry demonstrates
the inverse import mapping `(x,z,-y)` directly. The OBJ artifacts are retained in
`tests/fixtures/coordinates-original`.

The original's default Plane Cut retains **positive internal Y**. On the box with
internal bounds (−2,0,−4) to (2,6,4), enabling export conversion gives file bounds
(−2,−4,0) to (2,4,6); accepting the untouched default cut gives file Z from 3 to 6.
Native core/dialog defaults now use positive world Y, and the complete native
file-boundary/default-cut test reproduces that original export.

The earlier raw native Z default matched a reference **exported-coordinate** result
but conflated that basis with internal GUI axes. That intermediate default has been
superseded. Earlier Z-plane fixture comparisons now choose Z explicitly; they remain
valid geometry observations, not claims about the current internal default.
The first Align cube captures likewise had conversion enabled. Their older direct-XYZ
replays explicitly choose Source Up Z; current converted imports can use canonical
source Y-up. The later no-conversion box uses source Y-up directly.

## Independent verification and limits

[Consumer receipt](evidence/coordinates-2026-11-28.json) records original/native
geometry, normal rotation, default-cut bounds/volume, OBJ/STL round trips,
multi-object export, project reopening, version-1 compatibility and Undo results.
The real-asset workflow imports the upstream Hollow bunny with conversion enabled,
exports its internal and round-trip geometry, aligns it using the default scene-Y
base frame, saves a project and reopens it in another process. The consumer checks
actual triangle positions in both bases and the aligned result. In the translated
two-object example, float rounding changes the volume sum by about 0.000019 cubic
units while every corresponding facet corner is within 0.000001 world units; the
receipt records both values and validates full facet correspondence. Both builds
compiled and all 111 tests passed after integration.

```sh
ctest --test-dir build-alpha --output-on-failure -R '^native-coordinate' -j 2
uv run --with trimesh==4.5.3 --with numpy==2.1.3 --with scipy==1.14.1 --with rtree==1.3.0 python tools/verify_coordinate_output.py build-alpha --receipt docs/evidence/coordinates-2026-11-28.json
```

These observations establish the recorded boundary conversion and selected tool
continuations. They do not establish every original import normal-reconstruction
rule, every format/attribute, all view/gizmo conventions or the complete original/
rebuilt project. Original Ground Plane retained-frame behavior and other acceptance
gaps remain open.
