# Meshmixer efficiency: measured design gap

Research checkpoint: **2026-11-20**. This investigates the installed original,
primary publications and MeshLux's working Sharp Make Solid implementation.
The baseline below precedes the local-flip optimization recorded in the final
section. Complete performance parity has not been reached. [Machine-readable measurements](evidence/sharp-efficiency-2026-11-20.json).

## Finding

The dominant demonstrated gap is **global mesh reconstruction for local edits**.
The baseline recovered split/collapse/flip arithmetic agrees with the original,
but those baseline mutation helpers rebuild a compact mesh and reconstruct ordered
incidence after each edit. The follow-up implements local flips; splits and
collapses still use rebuilds. The original mutates indexed records and their incident lists.
It retains holes and reuses deleted IDs rather than remapping the whole mesh.

This is an implementation difference, not evidence that Make Solid needs a
different geometric algorithm. The next change should preserve the recovered
math, scheduling and constraints while replacing the mutation/storage path.

## Measurements on the actual program

Input: the installed `bunnyr.obj`, SHA-256
`2b6027287893ed1c00428c5a372608f022c057f97d45b30b3f13066a078b959d`.
CPU: Ryzen 9 7950X3D. GCC 13.3.0, Release. Both runs use Sharp, offset zero.

| Measurement | Accuracy 32 / density 16 | Accuracy 64 / density 32 |
| --- | ---: | ---: |
| Observed Release CLI wall time | 2.211 s | 47.492 s |
| Profile build wall time | 2.493 s | 54.304 s |
| Output vertices / triangles | 734 / 1,464 | 3,768 / 7,532 |
| Full ordered-adjacency snapshots | 854 | 3,945 |
| Full ordered-adjacency restores | 854 | 3,945 |
| Triangle appends, entire process | 941,594 | 23,087,486 |
| Edge reconnections, entire process | 2,824,782 | 69,262,458 |
| Applied split / collapse / flip helper calls | 399 / 178 / 214 | 1,609 / 673 / 1,600 |

The profiled and Release STL files are byte-identical for both cases. Independent
trimesh inspection reports one watertight, consistently wound component and Euler
number 2 for each. Volumes are 27011.187922744575 and 27577.878699537116.

The larger profile assigns 25.96% of sampled self time to
`EdgeAdjacencyOrder::restore`, 7.94% to constructing that global snapshot and
14.06% to `Mesh::connect_edge`. Those three functions alone account for about
48% of sampled self time. Map lookups, allocation, adjacency remapping and the
rebuilding mutation bodies account for further work. By contrast, the reported
nearest-tree traversal self time is 0.27%; projection math is not the first
demonstrated target.

These are gprof samples, not exact wall-time attribution. Inlining, allocator and
library work can be unreported or attributed to callers. Call counts describe the
whole process, including import and finalization. These are single observations,
not statistically controlled benchmarks. The increase from 1,464 to 7,532 output
triangles does not by itself prove an asymptotic bound; the source and call counts
independently demonstrate repeated global work.

### Original versus native on the same extracted input

The comparison executable now times both post-extraction paths, including their
private working-copy preparation. With **518 vertices and 1,028 triangles** as
input, the isolated original `0x1409cf990` takes **0.0471632 s** and native
`solid_sharp_finish` takes **1.67051 s**. Raw oriented triangle coordinates match.
This is approximately a 35-fold gap for that scoped call.

The original runs inside the hash-checked PE routine harness with platform
adapters. This is not a timed Wine UI session or an end-to-end original Make Solid
benchmark. The native measurement excludes construction of its source query
provider; the original already has that provider too. Geometry validation follows
the timed calls. Original duplicate-triangle warnings remain visible.

## What the installed binary establishes

Authority: executable SHA-256
`73a5b989e2b5dfae4577f85a15c2d95668249f4759179bf4717d82fdef69e03b`.
Local decompilation/disassembly remains excluded from the repository. The
address-indexed reconstruction is in [recovery notes](MAKE_SOLID_RECOVERY.md).

| Mechanism | Observed original evidence | Why it matters |
| --- | --- | --- |
| Indexed block pools | Vertex allocation `0x1405d89c0`, triangle allocation `0x1405d8870`; high-water extent is distinct from live count | Growth and deletion need not relocate or renumber all live geometry. |
| Free-slot reuse | Pool free-head at +0x40; deleted records encode the next free ID | A split can consume an existing slot directly. |
| Persistent incidence | Vertex adjacency has seven inline triangle IDs and seven inline edge IDs, plus overflow links | Local neighbors are already available to the operator. |
| Local flip | `0x1405c88a0` detaches/reconnects the two incident faces and affected edges/vertices | An edge flip does not rebuild every triangle in the object. |
| Local split/collapse | `0x1405d1550`, `0x1405c3260`; existing records, incident-face traversal and pool operations | Work follows the changed neighborhood, subject to topology checks and observers. |
| Pass scheduling | `0x1406d5350` snapshots proposals and forms vertex-disjoint batches; `0x1406d5ba0` orders split candidates | Mutation does not require rediscovering the whole problem after each edit. |
| Persistent source queries | The Sharp wrapper builds its target then repeatedly queries the source scene's spatial tree | Reprojection avoids a brute-force scan of the source triangles. |

The native differential harness already checks ordered adjacency, attributes,
logical IDs, complete vertex/face free lists and high-water extents. Those checks
can protect a mutable implementation against changing the recovered behavior.
They are development protection; application usability still needs actual editing
and exported-artifact verification.

## Primary public sources and their limits

**Ryan Schmidt, DMesh3: A Dynamic Indexed Triangle Mesh (2018).** The author
describes persistent edge adjacency, block storage, small per-vertex lists,
reference-counted ID reuse, and postponing compaction. This closely corroborates
the design observed in the original. DMesh3 is a public relative, not proof that
Meshmixer uses identical classes, block sizes, ordering or arithmetic.
[Author article](https://www.gradientspace.com/tutorials/dmesh3).

**geometry3Sharp source**, pinned at
`ece336493111ffe372a4bfc7fee5026d4127dade`. Its edge operators mutate the local
neighborhood; Remesher reuses buffers, precomputes invariants and offers buffered
parallel smoothing/projection. Its edge traversal and policies differ from the
installed executable, so replacing the recovered driver with this implementation
would not establish parity. The Boost-licensed code is a reference here, not a
new dependency.
[Edge operators](https://github.com/gradientspace/geometry3Sharp/blob/ece336493111ffe372a4bfc7fee5026d4127dade/mesh/DMesh3_edge_operators.cs),
[Remesher](https://github.com/gradientspace/geometry3Sharp/blob/ece336493111ffe372a4bfc7fee5026d4127dade/mesh/Remesher.cs).

**Schmidt and Brochu, Adaptive Mesh Booleans (2016).** The paper uses a sparse
triangle octree to find intersection regions, refines the relevant surface and
zipper boundary, and preserves input-surface detail by reprojection. Its measured
overhead separates input copies and deletion journals from zipper work; it also
identifies parallel opportunities in join/reprojection. This supports copying at
transaction boundaries and local work inside an operation. It concerns adaptive
Booleans, not a specification of every Make Solid stage.
[Paper, sections 3 and 4.3](https://arxiv.org/html/1605.01760).

**Dunyach et al., Adaptive Remeshing for Real-Time Mesh Deformation (2013).**
Local edge operations and adaptive density are designed for interactive
deformation rather than repeated global reconstruction. This is background for
the shared remeshing machinery; the installed binary remains the behavior oracle.
[Author-hosted paper](https://ls7-gv.cs.tu-dortmund.de/publications/2013-remeshing.pdf).

The author's [SDF tutorial](https://www.gradientspace.com/tutorials/2017/11/21/signed-distance-fields-tutorial)
also explains that field accuracy and extraction resolution are separate costs.
Its example is not evidence that the installed Meshmixer uses that exact field
algorithm. Our recovered occupancy/distance path should remain authoritative.

## Concrete consequence for MeshLux

1. Add real deletion and local reconnect operations to the block-pool mesh, with
   native free lists and stable IDs. The existing sidecar identity simulation is
   not a substitute for actually mutating those records.
2. Port recovered flip, split and collapse mutations onto that storage. Keep the
   private working copy once per tool operation; preserve document undo and cancel.
   Eliminate per-edge global `EdgeAdjacencyOrder` snapshots/restores and ID-map
   reconstruction. Maintain the required incidence order directly.
3. Reuse working sets and scratch buffers. Replace full-mesh edge searches with
   incident-edge lookup and keep full validation at meaningful operation/pass
   boundaries, with local precondition checks on each mutation.
4. Re-measure the same real bunny workflow and inspect exported geometry. Then
   investigate source-tree duplication, allocation layout and parallel smoothing
   or projection if profiles still justify them.

The existing `native/mesh/remesh.cpp` also has local mutable refinement storage,
but uses different double-precision calculations and policies. Switching Sharp
to it wholesale would change the recovered mathematics. The appropriate shared
foundation is `Mesh` itself: first add local flip/reconnect, then split, then
collapse/deletion. Existing operation comparisons protect ordering and attributes;
real exports and cancellation must still be exercised after each migration.

The first two items address a demonstrated cost. No numerical shortcut, fewer
passes, reduced resolution or substituted algorithm is needed to make that
improvement. Broad threading/GPU claims about the installed build remain
unverified; the observed single-thread routine gap already warrants fixing the
mutation layer before pursuing them.

## Reproduce the measurements

```sh
cmake -S . -B build-profile -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTING=OFF -DBUILD_GUI=OFF \
  -DCMAKE_CXX_FLAGS=-pg -DCMAKE_EXE_LINKER_FLAGS=-pg
cmake --build build-profile --target meshmixer-core -j 4
GMON_OUT_PREFIX="$PWD/build-profile/gmon64" build-profile/meshmixer-core make-solid \
  evidence/installed/meshmixer/models/bunnyr.obj build-profile/bunny-sharp64.stl \
  64 32 0 sharp
gprof -b -p build-profile/meshmixer-core build-profile/gmon64.*
build-alpha/solid-operation-differential build-alpha/image-oracle --sharp \
  evidence/installed/meshmixer/models/bunnyr.obj
```

Select the newly created gmon PID file if a prefix already contains older runs.
Original-code comparison requires the locally preserved installation/fixture.
The production native program has no Wine or Windows-runtime dependency.

## Implemented follow-up: local flips

`Mesh::replace_triangles` now detaches/reconnects only the changed incidence in
caller order. It reuses edge-pool slots and adjacency overflow nodes.
`solid_remesh_flip_in_place` applies the recovered rotation to the private working
mesh; the production flip pass no longer builds a new mesh for every flip. The
older immutable helper remains available for correspondence/reference callers.

The original comparison now additionally checks 1,476 direct local applications:
triangle rotation, ordered incidence, edge-slot identities/counts/free-head, stable
vertex/face record addresses and unchanged edge high-water extent. Whole Sharp
phases, real bunny processing and GUI/state workflows still pass (70 checks).

Observed Release bunny times changed from 2.211 to 1.629 seconds at 32/16 and
47.492 to 26.944 seconds at 64/32. These are single observations. The 64/32 STL is
byte-identical to the baseline and independently remains one watertight,
consistently wound component with Euler 2 and volume 27577.878699537116.

The new 32/16 profile has 640 global adjacency restores versus 854, exactly
removing one per each of its 214 flips. Triangle appends fall from 941,594 to
674,710; edge reconnections from 2,824,782 to 2,025,414. The local flips still
reconnect their six affected face edges.
[Follow-up measurements](evidence/sharp-local-flip-2026-11-20.json).

The next local operators are split and collapse. Remaining global reconstruction
still makes high-density processing much slower than the isolated original.
The normal desktop shortcut's `build/meshmixer-linux` target was also rebuilt,
GUI-smoke/fresh-process reopening checked, and launched with the bunny source;
these changes are not confined to the verification build.

## Local split follow-up (2026-11-20)

Sharp now applies recovered edge splits directly to its private working mesh.
Existing vertex and face records stay in place; only affected incidence and new
records change. The original executable comparison covers 2,000 attempts (1,467
accepted, 533 rejected), including ordered adjacency, edge-slot identities,
record attributes and stable existing record addresses. All 70 checks passed.

Single Release bunny observations are 0.704 s at accuracy/density 32/16 and
7.625 s at 64/32, compared with baseline 2.211 s and 47.492 s. Both exported STLs
are byte-identical to their baseline. The 64/32 output remains one watertight,
consistently wound component, Euler 2, volume 27577.878699537116.

The 64/32 profile now records 736 global adjacency restores rather than 3,945:
1,600 flips and 1,609 splits no longer require a whole-mesh restore. Triangle
appends fall from 23,087,486 to 3,725,492. Local collapse is still pending.
These observations do not establish end-to-end performance parity with Meshmixer.

The normal desktop target in `build/` was rebuilt. Its offscreen GUI workflow
receipt reports success, and a separate process reopened/exported the saved
Sharp project successfully. An already running process retains its loaded build;
reopening the application uses the updated binary.
[Measurement record](evidence/sharp-local-split-2026-11-20.json).

## Local collapse follow-up (2026-11-20)

The production Sharp collapse pass now rewires affected faces, removes the two
incident faces and releases the removed vertex locally. Sparse IDs remain stable
through the batch schedule; compaction and constraint remapping happen once at
the phase boundary. Fixed-position metadata is captured before mutation.
The immutable reference helper remains available for comparisons.

All 70 checks passed, including constrained and repeated original-code
comparisons. The expanded direct collapse comparison also matches live edge
slot identities, incidence, pool live count and free-head. Dead-slot reference
encoding differs (original terminal sentinel 0x7fffffff versus native complemented
free-list sentinel); no claim of identical dead-record bytes is made.

One Release 64/32 bunny run took **1.477 seconds**, compared with 7.625 seconds
after local splits and 47.492 seconds at baseline. Its STL is byte-identical to
the baseline: 3,768 vertices, 7,532 triangles, one watertight consistently wound
component, Euler 2, volume 27577.878699537116. These are single timing observations;
complete end-to-end original performance parity remains unproven.

The normal desktop binary was rebuilt. Its offscreen GUI workflow passed and a
fresh process reopened/exported its saved Sharp project. Existing running
processes retain their loaded version. Full Make Solid functionality, advanced
parameters and owner-anchor workflow parity remain unfinished.
