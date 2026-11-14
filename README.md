# MeshLux

A native Linux mesh-editing workspace, rebuilding the classic Meshmixer workflow
on a C++ geometry core and Qt Widgets UI. This is a work in progress, not a complete
Meshmixer replacement.

## Build and run

Requires a C++17 compiler, CMake, Ninja and Qt 5 Widgets development files.
On Debian/Ubuntu: `sudo apt install build-essential cmake ninja-build qtbase5-dev`.

```sh
cmake -S . -B build -G Ninja
cmake --build build -j 4
./build/meshmixer-linux --demo
ctest --test-dir build --output-on-failure
```

The historical binary name is currently `meshmixer-linux`; the window is named
MeshLux. Normal launch stays open. `--demo` inserts a sphere; a file path imports
binary STL. `--smoke-test INPUT OUTPUT_DIR` deliberately closes after testing;
CTest uses Qt offscreen, so tests do not flash a window on the desktop.

## Working now

- Shaded mesh viewport: orbit, pan, zoom, frame, wireframe and grid.
- Object picking, list selection, visibility, rename, delete and object undo.
- Binary STL import (currently unwelded) and selected-object export.
- Native sphere insertion and mesh statistics.
- Reconstructed storage, mesh insertion, adjacency, STL conversion and the first
  boundary-repair stages, with optional comparisons against original machine code.

Sculpting, face/brush selection, transforms, CSG, shader tools and most editing
functions remain unfinished. Their UI entries are disabled. The software-rendered
viewport uses depth-sorted triangles, not a depth buffer; intersecting surfaces and
large meshes still need renderer work. The new scaffold and sphere generator are
replacement code, not recovered original implementations.

Controls: drag to orbit, middle-drag or Shift-drag to pan, scroll to zoom, F to frame.
Ctrl+O imports; Ctrl+Shift+S exports the selected object; Delete removes it and Ctrl+Z
undoes object changes. Double-click an object name to rename it.

![MeshLux workspace](docs/images/workspace.png)

## Development references

The owner-defined acceptance criteria cover the complete iterative modeling project
and six independent adversarial examinations. Current coverage and unresolved work
are recorded alongside them.

- [Owner acceptance anchors](docs/ACCEPTANCE_ANCHORS.md)
- [Acceptance evidence and open work](docs/ACCEPTANCE_STATUS.md)

- [Algorithm reference sheet](docs/ALGORITHM_REFERENCE.md): published CSG and
  remeshing methods, their relationship to Meshmixer, and implementation priorities.
- [Reconstruction history](docs/RECONSTRUCTION_HISTORY.md): local recovery milestones.
- UI extension points: `native/ui/scene.hpp`, `viewport.hpp`, `window.hpp`.
- Native geometry library: `native/mesh/`.

The default build requires no Autodesk installation or Wine. Installed binaries and large analysis/build artifacts are excluded from Git history.
The private `reference-v3.5` release preserves the original installer, installed-file
snapshot, and analysis snapshot. Checksums are in `reference/original-manifest.json`;
`python3 tools/restore_reference.py` restores the original test input when needed.
Downloaded papers remain local, with source URLs and digests tracked separately.

Original-code differential tests are local-only. With the separately preserved,
hash-verified input at `evidence/installed/meshmixer.exe`, configure with
`-DBUILD_ORIGINAL_CODE_TESTS=ON`; the fixture extractors check its full SHA-256.
These tests call selected original routines on x86-64 Linux, without running PE
startup/TLS callbacks. They do not establish whole-application parity. The optional
upstream API probe additionally needs the official `meshmixer/mm-api` checkout at
`reference/mm-api` pinned to `73c7d69d60952d45938abced877b62ece2d43834`, and
`-DBUILD_REFERENCE_API=ON`. Neither is a native runtime dependency.
