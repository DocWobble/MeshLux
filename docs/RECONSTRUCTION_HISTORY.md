# Meshmixer Linux reconstruction

Target: a native Linux reconstruction of the installed classic Meshmixer.
Status: native Qt workspace, object management, navigable mesh viewport and binary STL import/export work. Geometry reconstruction is partial; the full Meshmixer application is not rebuilt yet.

## Preserved input

`evidence/installed/` is a separate copy of the Wine installation. The original
Wine installation has not been modified. This tree includes proprietary binaries
and assets; it has not been published.

Run `python3 tools/inventory.py` to regenerate the per-file SHA-256 manifest,
PE imports, ASCII strings, MSVC RTTI type names, source-path strings and summary.
Results are in `analysis/`. The manifest hashes the copied input; independent
comparison to the original is recorded below.

## Observed structure

- Main executable: PE32+ x86-64; SHA-256
  `73a5b989e2b5dfae4577f85a15c2d95668249f4759179bf4717d82fdef69e03b`.
- 357 installed files, 250991973 bytes; 3612 MSVC RTTI type strings.
- Imports include Qt5 Widgets/OpenGL/XML/Network, Win32, MFC, lib3MF and ACML.
- Embedded source paths reference `libmeshtools/Operators/MeshBoolean.cpp`.
  These are names and diagnostic strings, not recovered source code.
- External resources include OBJ models, PRT parts, PNG images, printer XML,
  translation catalogs and PDF help.
- Qt5 5.15.13 and Qt6 6.4.2 development metadata are available locally.
- Project-local Ghidra 12.2 and Temurin JDK 25.0.5+8 are now installed and hash-verified; versions and upstream digests are pinned in `toolchain.lock.json`.

## Next implementation gates

1. Set up a pinned native decompiler and extract function addresses, RTTI/vtables,
   call graphs, Qt metadata and resource registrations from the preserved image.
2. Map startup, document ownership, mesh storage and one import/export operation.
   Preserve address-to-pseudocode provenance; do not label pseudocode original source.
3. Build the first native executable around that traced operation, replacing Win32,
   MFC and vendor service boundaries as needed. Verify it against the Wine program
   using identical input meshes and saved-output comparisons.
4. Extend operation by operation with behavior evidence. Keep recovered code,
   replacement code and incomplete features explicit.

A Qt shell alone does not establish reconstruction of Meshmixer's geometry engine.
The native milestones below establish additional tested geometry and binary STL behavior.

## Recovery tools now available

- `python3 tools/bootstrap.py`: verify/download the pinned local analysis tools.
- `python3 tools/target_io.py`: regenerate the RTTI map and bounded mesh I/O targets.
- `tools/analyze.sh`: full Ghidra import/analysis in `analysis/projects/`.
- `tools/analyze-targeted.sh`: separate targeted import without full auto-analysis,
  producing preliminary pseudocode in `analysis/targeted/decompiled/`.
  These import commands create projects and should not be rerun over live projects.
- `tools/ghidra/ExportReconstruction.java`: function index, mesh I/O string references,
  selected call edges and per-function pseudocode with original image addresses.
  The exporter compiled successfully against the pinned Ghidra Java APIs.

The MSVC RTTI parser identified 3091 candidate complete-object locators and virtual
function tables. The `VFTriangleMesh` table at `0x1413350d0` contains 91 contiguous
code pointers. RTTI identifies its `IMesh` / `IPointSet` base chain. This mapping
still needs comparison against full Ghidra results; contiguous pointers alone do
not prove semantic method names or complete class layouts.

Thirteen RIP-relative LEA candidates refer to MeshIO diagnostic/source strings in
six unwind-bounded functions. `0x1405a30c0` references all six `Read_STL` state-error
messages. Candidate extraction is recorded in `analysis/io-rip-candidates.json`.

## Reference comparison infrastructure

The official upstream mm-api checkout is pinned at
`73c7d69d60952d45938abced877b62ece2d43834` in `reference/mm-api/`.
Its upstream files are unmodified. Linux compatibility functions and the CMake
build are separate in `native/oracle/`. This is reference test infrastructure,
not the reconstructed geometry engine.

```
cmake -S . -B build -G Ninja
cmake --build build -j 4
python3 tools/probe_reference.py
```

The native serializer built and produced a 68-byte ListObjects request matching
an independent little-endian field-layout check. Two live loopback queries timed
out after three seconds each. A Meshmixer Error Report window appeared after
launch; the program's UDP listener remained bound. The owner says the program
stays open with that popup and instructs us to leave it open. Do not close it.
The Wine API queries were unsuccessful. File-level comparisons are now performed through the separate original-code test adapter described below.

The preserved minidump in `evidence/runtime/initial-reference.dmp` records access
violation `0xc0000005` at `meshmixer.exe+0x5ba3bd`. The summary is in
`analysis/reference-crash.json`; `tools/inspect_minidump.py` regenerates it.
That address has been added to decompilation targets. No causal explanation for
this fault has been established.

## Verified native code milestone

`native/mesh/vertex_access.cpp` reconstructs the float and double vertex/normal
accessors at original addresses `0x1405cb900` and `0x1405cb960` (VFTriangleMesh
virtual slots 2 and 1). The header records only the fields recovered for these
methods: 72-byte records, 24-byte block descriptors, block size at object offset
0xf0 and block-table pointer at offset 0xf8. Unknown fields remain explicitly opaque.

`tests/vertex_differential.cpp` runs the original relocation-free leaf routines
with the Microsoft x64 calling convention on Linux and compares their outputs
bit-for-bit with the native C++ functions on identical allocated records. The
fixture extractor verifies the full executable SHA-256 before copying those
routine bytes. The executable ranges were inspected with objdump; these two leaf
routines have no external calls or RIP-relative data dependencies.

Observed result: **18880 comparisons passed**, spanning seven block sizes,
four blocks per size, both output precisions, optional normals and raw floating
point bit patterns including signed zero, subnormals, infinities and NaNs. See
`analysis/vertex-differential.xml`. This proves these accessors on the tested valid
inputs; it does not prove allocation, topology or application-level parity.

The targeted Ghidra export completed all 103 selected functions. Full auto-analysis
reported a timeout and saved a partial project with 118144 indexed function
entries and 58 selected pseudocode exports. These counts are analysis outputs,
not proof that all functions were correctly identified. The completed processes
must not be treated as live jobs. See `analysis/recovery-status.json`.

Next: recover file import/export and additional mesh mutations, then higher geometry operations and the application UI.

## Triangle storage and liveness milestone

The native storage module now also reconstructs triangle vertex-copy/pointer
access, vertex/triangle high-water sizes, and the two inner slot-validity
predicates. Triangle records are 28 bytes, with the signed reference count at
0 and three vertex IDs at 4. A live slot is in range with a reference count
strictly above zero and different from INT32_MAX. The public validity wrappers
also have invalid-ID checks; those wrappers are not claimed rebuilt here.

Current CTest result: three tests passed, comprising 18880 vertex comparisons,
29442 triangle/metadata comparisons and 669058 liveness comparisons against
original machine code (717380 total). Fixtures are extracted only after matching
the pinned executable hash. The extra leaf ranges were inspected with objdump;
they use no external calls or RIP-relative data. `analysis/mesh-differential.xml`
and `analysis/native-provenance.json` record scope and original addresses.

Construction and topology recovery passes reused the existing targeted project
in read-only mode and produced 120 unique pseudocode addresses across all export
directories. No full auto-analysis retry was performed. The construction trace
is recorded in `analysis/mesh-construction-notes.md`.

## Native mesh construction milestone

`native/mesh/record_pool.hpp` reconstructs vertex, triangle and edge pool
allocation, including segmented growth and complement-encoded free-list reuse.
`native/mesh/mesh.cpp` constructs meshes, inserts vertices/triangles, maintains
reference counts and ordered adjacency, and tracks nonmanifold edge faces.
This library is compiled C++ for Linux. Original PE code is used only by tests.

The extended test adapter maps a hash-verified copy of the original PE image at
its preferred address and calls selected original functions with the Microsoft
x64 convention. It never runs the entrypoint or TLS callbacks. In the core profile, original code
pages remain unmodified and read/execute protected. The later STL profiles replace
explicitly inspected stream/debug boundary helpers; geometry routines remain original. A small explicit import
allowlist supplies memory allocation/copy calls; any other import aborts the
test. MFC allocation wrappers were inspected in the installed DLL. This adapter
does not model their debug/OOM behavior or Windows exception handling.

Current verification: **five CTest tests pass**. In addition to the 717380 leaf
comparisons, 14352 pool state comparisons cover all three record types, block
growth and manually established deleted-slot chains. Deletion is not claimed
implemented by those fixtures. Another 5349 snapshots compare native and original
meshes after each insertion: IDs, pool sizes/metadata, stored coordinates/normals,
auxiliary values, flags, reference counts, triangle records, edge records, ordered
incident lists, nonmanifold edge sets and extra incident faces.

Cases include tetrahedra, open fans beyond the seven-ID inline adjacency limit,
many triangles sharing an edge, repeated/reversed triangles, tiny block sizes,
and a 40x40-cell grid (1681 vertices and 3200 triangles) crossing default storage
block boundaries. The checks found and corrected an initially wrong edge-set
interpretation, a test reader's MSVC set-node offset, and the default auxiliary
vector (four ones). First-failure diagnostics remain in
`analysis/topology-first-failure.log`; final evidence is in
`analysis/mesh-differential.xml` and `analysis/native-provenance.json`.

Scope remains limited to the tested valid insertion paths. Invalid-input and
exception parity, observer callbacks, deletion and full editing behavior are
not established. No native GUI has been completed. The following milestone adds binary STL file I/O.

## Binary STL file milestone

`native/mesh/stl.cpp` reconstructs the binary writer at `0x1405ac6a0`, its normal
helper at `0x140581f30`, and the unwelded binary reader/conversion path at
`0x1405a4500` / `0x14059a550`. The native program can now perform a real file
transaction without Wine or original PE code at runtime:

```
./build/meshmixer-core convert-stl INPUT.stl OUTPUT.stl --no-weld
```

This command currently accepts binary STL and requires the explicit unwelded
choice. Complete exact, tolerance and adaptive file import, ASCII STL, other file formats,
scene transforms on export and the GUI remain separate unfinished work.

Observed final verification: **seven CTest tests pass**. The STL tests compare
20000 facet normals bit-for-bit and seven native export files byte-for-byte with
the original writer. Ten binary imports (11 meshes / 3016 triangles) match original
unwelded mesh state, and all re-exports match the original reader/writer pair.
Cases include empty sections, multiple objects, colors and mixed/no-color
attributes, degenerate geometry and storage-block expansion.

The native executable was run separately on a colored input. Its persisted
output SHA-256 equals the original transcode's SHA-256 and differs from the input;
see `analysis/native-cli.json`. The unwelded reader's white-biased color averaging
and default vertex normals are reproduced from observed original behavior.

`tools/verify_stl_sample.py` checks a real native tetrahedron file with installed
ADMesh 0.98.5. It observed four connected facets, zero degenerate facets, zero
normal corrections and positive volume 0.166667, with the input bytes unchanged.
The sample is `analysis/samples/tetrahedron-native.stl`; receipts and consumer
output are in `analysis/stl-consumer.json` and `analysis/admesh-stl.txt`.

The STL oracle profiles capture or provide stream bytes and replace only named,
inspected file-stream/debug helpers, plus explicit platform imports. Critical
sections use native recursive mutexes. Geometry parsing, conversion and export
code are original machine code. These profiles do not validate Windows file
failure handling, diagnostics, timing or progress callbacks. See
`analysis/native-provenance.json` for the exact boundaries. Recovery now includes
143 unique addresses exported as pseudocode; full auto-analysis remains partial.

## Exact conversion and boundary recovery

`native/mesh/stl_conversion.cpp` now reconstructs the exact and unwelded soup
conversion stage at `0x14059a550`. Exact matching uses the recovered spatial cells
and double-precision squared distance, before float storage. Colors follow the
original per-mode accumulation, including the unwelded white contribution.

Eight CTest tests passed. The new test compares 284 complete conversion states
against original code before cleanup, plus two closed-tetrahedron checkpoints
through the full exact/adaptive reader. Cases include signed zero, distinct
doubles rounding to the same float, underflow, collapsed faces and isolated
vertices. These closed checkpoints do not establish general adaptive import.

The reader constructor at `0x140595f40` sets mode 3 (adaptive) and a tolerance of
float 1e-6 promoted to double. Adaptive import tries exact conversion, may retry
with tolerance based on problem-edge counts, and invokes cleanup. Native boundary
counting and ordered raw walks now match original routines on topology fixtures.
Raw walks can be open on nonmanifold input; they precede the separate splitting
and hole-repair stages. An initial open-walk mismatch was corrected; diagnostics
remain in `analysis/boundary-first-failure.log`.

Cleanup can add geometry: the original exact reader turns a single open triangle
into two faces. General hole filling, stitching, tolerance conversion and
the full adaptive retry policy remain unfinished. The CLI therefore still exposes
only explicit `--no-weld`. Its colored-file output was rechecked after factoring
the shared converter and still matches the original transcode byte-for-byte.

## Boundary splitting and triangular repair

`Mesh::split_boundary_loops` reconstructs repeated-vertex splitting and first-edge
orientation at `0x1407019a0`, `0x140701590`, `0x140701bd0` and `0x140701a20`.
Topology tests compare ordered results with original code at existing checkpoints
and on eight additional multi-walk fixtures across default/tiny block sizes.
These include reversed walks and multiple repeated vertices.

`Mesh::fill_triangular_boundary_loops` implements the first pass of cleanup
`0x140597cf0`: snapshot split walks and insert reversed triangles for three-vertex
walks. Sixteen state comparisons against the original full cleanup passed for
closed tetrahedra, tetrahedra with one missing face, and single triangles in both
windings, with and without colors, after exact/unwelded conversion. These cases
exercise only triangular boundaries. General small/collinear-hole filling,
coincident-loop stitching and adaptive retry remain unfinished; the standalone
CLI remains explicit unwelded import only.

## Native workspace

Build and launch the interactive application:

```
cmake -S . -B build -G Ninja
cmake --build build -j 4
./build/meshmixer-linux
./build/meshmixer-linux --demo
```

A separate **Meshmixer Linux** desktop launcher is installed locally. The original
Wine launcher and running program are unchanged. `--demo` starts with a sphere;
normal launch remains open until the user closes it. `--smoke-test INPUT OUTPUT_DIR`
is a test-only mode that deliberately closes after recording checks and a screenshot.
CTest runs this mode with Qt's offscreen platform, without flashing a desktop window.

The tool rail, menu bar, viewport and object browser form the native scaffold.
Import a binary STL with Ctrl+O or drop it into the window. Click a model or object
row to select it; double-click a row to rename it. Checkboxes control visibility.
Export writes the selected object through the recovered STL writer. Delete and
Ctrl+Z manage objects; geometry editing undo is not yet implemented. Insert sphere
creates a native mesh with 1106 vertices and 2208 triangles.

Drag to orbit, middle-drag or Shift-drag to pan, scroll to zoom and press F to frame
all visible objects. Wireframe and grid toggles work. The first renderer uses Qt
QPainter, orthographic projection, flat shading and sorted triangles; intersecting
surfaces may render incorrectly and large meshes need an accelerated renderer.
This viewport and sphere generator are new scaffold code, not recovered renderer
or primitive implementations. Sculpting, brushes, stamps, editing, shaders and
analysis tools remain disabled until implemented.

UI extension points are `native/ui/scene.hpp`, `viewport.hpp`, `window.hpp` and
`main.cpp`. Actions and object management currently live in Window; future geometry
operations can be connected there, while the recovered mesh engine remains separate.
The UI smoke test exercises import/export, camera drag, frame/wireframe actions,
visibility, delete/undo and sphere insertion. On-screen rendering was also inspected;
its screenshot and receipt are in `analysis/gui-native/`.
