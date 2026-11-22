# Running the native alpha checkpoint

This is an incomplete Meshmixer reconstruction. The current alpha work includes
native scene editing, local surface edits, planar repair, remeshing, closed-mesh
Booleans and an initial Make Solid operation. Full original functionality,
legacy `.mix` compatibility and the owner acceptance anchors remain unfinished.

## Install and launch

The initial binary target is x86-64 Linux on Ubuntu 24.04 and Pop!_OS 24.04.
The workstation runs Pop!_OS 24.04; GitHub build checks use Ubuntu 24.04. This is
not a claim that a clean-machine installation matrix has passed.

The archive contains native binaries, documentation and third-party notices.
It requires the system Qt 5 Widgets runtime and its desktop platform plugin:
`libqt5widgets5t64` and `qtwayland5` on Ubuntu 24.04 (X11 can use Qt's xcb plugin).
It does not require Wine, Windows components, Python or network access at runtime.

After unpacking the archive:

```sh
./bin/meshmixer-linux
./bin/meshmixer-linux /path/to/model.stl
```

From source, build normally and install without root:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
ctest --test-dir build --output-on-failure
cmake --install build --prefix "$HOME/.local"
```

This installs `meshmixer-linux`, `meshmixer-core`, the desktop entry, project MIME
metadata, and documentation/notices. Ensure `$HOME/.local/bin` is on PATH. To
remove this installation, remove those two executables,
`share/applications/meshlux.desktop`, `share/mime/packages/meshlux-mime.xml`,
`share/doc/MeshLux/` and `share/licenses/MeshLux/` under the same prefix.
Do not remove your `.meshlux` documents or exported meshes.

## Useful project workflow

1. Import STL/OBJ. Import further meshes into the scene and use object-browser
   selection, visibility and Transform to position them. Shift/Ctrl selects
   multiple objects; Combine assembles selected meshes without a Boolean.
2. Use Analysis → Inspector to locate boundaries and defects. Selection mode
   supports local face edits and Select → Remesh. Unwelded STL needs exact welding
   for topology-based local editing; Booleans reconnect exact seams privately.
3. Select two objects and choose Boolean Union, Intersection or Difference from
   Edit. The first selected browser row is operand A; Difference computes A−B.
   Preview, inspect by navigating, then accept or cancel. Closed meshes preserve
   their surfaces; the open-mesh adaptive path remains experimental.
   For a plane section, use Edit → Plane Cut. Set world origin/normal, choose the
   retained side(s), and select filled caps or No Fill. Keep Both yields separately
   editable halves. See [Plane Cut controls and limits](PLANE_CUT_WORKFLOW.md).
4. Select one object and choose Edit → Make Solid. Start at 64/64. Update creates
   a preview, Solid Accuracy controls the sampled field, Mesh Density controls
   output tessellation. Fast uses an occupancy field; Accurate enables Offset
   Distance to expand/contract in world units. Blocky emits voxel faces and uses
   Solid Accuracy; Mesh Density is disabled. Diagonal voxel contacts may be
   rejected as nonmanifold until repair is implemented.
   Accept creates a new object and hides/preserves its source; Cancel restores
   the source. Sharp Edge Preserve uses recovered remeshing and source projection;
   start at 32/16 for a quicker initial preview. The 64/32 bunny
   currently takes about 27 seconds on the development workstation; cancellation remains available. Advanced
   options and broad parity remain unfinished. Inspect the result before further work.
5. Use Sculpt (B) for native Inflate, Smooth or Drag. Drag on the selected object;
   Shift smooths and Ctrl inverts Inflate. Undo Stroke operates inside the preview;
   Accept commits the session and Cancel restores the source. See the
   [sculpt workflow and current limits](SCULPT_WORKFLOW.md).
6. Use Edit → Hollow on a repaired closed object. Set nominal world wall thickness
   and resolutions; place escape holes by clicking the surface and Update Preview.
   Accept preserves/hides the source. See [Hollow controls and limits](HOLLOW_WORKFLOW.md).
7. Use Analysis → Wall Thickness for sampled inward-chord diagnostics. Choose a
   threshold and spacing, analyze, then select/frame findings or save their JSON
   rays. Keep Selection retains an undoable selection for further editing.
   [Method and limits](THICKNESS_ANALYSIS.md) explain why this is not a global
   minimum-thickness certificate.
8. Undo/redo edits, save a `.meshlux` intermediate, reopen it and continue editing.
   History currently resets on reopen. Export selected geometry to STL/OBJ and
   inspect the exported artifact in an independent application before fabrication.
9. Reopen an earlier intermediate to change a design decision. Save under a new
   name to retain both designs.

The renderer and tool coverage remain limited. Additional sculpt/Hollow controls, supports,
continuous wall-thickness certification and many other original functions are unfinished.
[Make Solid details](MAKE_SOLID_RECOVERY.md), [CSG details](CSG_ALPHA.md) and the
[acceptance status](ACCEPTANCE_STATUS.md) distinguish implementation from parity.

The source desktop build includes local Sharp flips and splits. One 64/32 bunny
run took 7.625 seconds versus the earlier 47.492 seconds, with byte-identical
STL output. This is a single measurement, not a performance parity claim.
Existing versioned alpha archives are not updated by rebuilding from source.

The subsequent local-collapse build completes the same 64/32 bunny in one
observed 1.477-second run, preserving the baseline STL byte for byte.

In Accurate mode, Min Thickness now runs the recovered sampling, inward
measurement and sphere-field stages. Zero disables it. For example:

```sh
./build/meshmixer-core make-solid tests/fixtures/thin-plate.obj /tmp/thick.stl 64 64 0 accurate 0.4
```

The result changes actual exported geometry. This initial integration still
needs broad scan validation and complete original-tool comparison.

Thickness sampling now uses the recovered original bucket search. Its default
sample ceiling is one million; reaching it reports an error without a partial
commit. The earlier bunny Min Thickness 1 budget failure now completes.
