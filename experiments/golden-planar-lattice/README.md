# Golden Planar Lattice (GPL)

An experimental geometry engine for MeshLux. This integrates the planar depth-fiber geometry of [RBLC](../recursive-barycentric-medium/) with the recursive motif reuse explored in the Fibonacci elastic-lattice experiments.

The same finite integer cubical volume can be reconstructed exactly. Repeated geometry is stored once, and Boolean operations reuse results on repeated pairs of motifs. Surface area can be counted without constructing either the volume interior or the surface mesh.

## Run (Node.js 18+; no external packages)

```sh
node test_golden_planar_lattice.mjs
node test_rblc_import.mjs
node benchmark.mjs
node benchmark_fibonacci_2d.mjs
```

`benchmark.mjs` also calculates zlib-compressed sizes using Node's standard library. The recorded JSON benchmark was executed in a JavaScript environment without zlib; its new-format and 3D DAG sizes are raw serialized sizes. The old RBLC/zlib numbers are the earlier committed results for the same six reference shapes.

## Mesh operations

```sh
node cli.mjs import-rblc model.rblc model.gpl
node cli.mjs boolean difference model.gpl cutter.gpl result.gpl
node cli.mjs inspect result.gpl --surface
node cli.mjs mesh result.gpl result.obj
node cli.mjs edit result.gpl edited.gpl 3 4 5 0
node cli.mjs translate edited.gpl moved.gpl 10 0 0
```

Union, intersection, difference and XOR are supported. Operands can have differing projected domains; the CLI reframes them into a common domain. For import of explicit data, use `from-voxels` with JSON `{"domain":[q0,r0,width,height],"voxels":[[x,y,z],...]}` or `from-fibers` with `{"domain":[q0,r0,width,height],"fibers":[[q,r,[[lo,hi],...]],...]}`. Intervals are half-open integers; a fiber's bands must be sorted, disjoint and nonadjacent. The RBLC import supports versions 1 and 2 and the optional RBLZ wrapper, retaining the original browser decoder's raster/depth limits.

The OBJ exporter constructs the exact exposed unit-square surface only, without enumerating interior voxels. It is not a smooth surface extractor or a topology-repair tool. The default output budget is one million faces. An explicit mesh necessarily has output-size cost; extremely large examples should be queried in compressed form instead.

## Construction

Project a cube at (x,y,z) to (q,r,h) = (x-z,y-z,z). Recover (x,y,z) = (q+h,r+h,h). At a planar position, occupied depth is a union of disjoint intervals.

A region of the planar lattice can extrapolate the same depth-band structure across its whole extent. Its endpoints are affine integer planes in local planar coordinates, so even sloping boundaries and translated layers can be represented exactly. When that description is insufficient, a rectangle subdivides using Fibonacci lengths along its two planar axes. Exact Fibonacci-length regions split into the two preceding Fibonacci lengths; their asymptotic length ratio is phi. Arbitrary integer sizes use the same deterministic split rule without changing their geometric resolution.

Equal motifs (including ones differing only by a common depth translation) are interned in a directed acyclic graph. An affine motif is promoted only after equality at every child corner proves that it is exact. The planar coordinates use the original RBLC lattice basis; these subdivisions are rectangles in that coordinate system, not the earlier six-sector triangular bit layout.

Boolean operations use symbolic endpoint ordering, subdividing only when the order changes within a region. Each distinct operand motif pair and relative depth offset is evaluated once per operation. Local edits replace one ancestral path; shared motifs remain intact.

For surface count, the exact identity is
```
F(A) = 6 |A| - 2 sum_{d in {+X,+Y,+Z}} |A intersect (A+d)|
```
The overlap interpreter recursively intersects displaced motif pairs and sums their affine depth-band overlaps. It caches the result by relative planar/depth displacement, and does not build shifted rasters. Volumes and face counts use BigInt.

See [FORMAT.md](FORMAT.md) for the binary grammar.

## Verified results

The core test passed 556 exhaustive/randomized occupancy configurations, 1,440 Boolean comparisons against explicit sets, 60 independent analytic box pairs, nine 1D and eight 2D Fibonacci levels checked against explicit words, exact surface counts and face sets, persistent edits, translations, serialization, and a closed through-hole OBJ mesh. All six existing RBLC browser examples converted exactly.

### Real scaling result — not an extrapolated performance estimate

The two-axis Fibonacci lattice uses four distinct depth-band motifs selected by independently substituted words along q and r. The subtraction uses a second hierarchy of four cutting motifs. No voxel lists are materialized. An independent word-adjacency oracle checks both volume and surface count, and 100 selected decoded fibers are compared independently at every depth.

| Inflation depth | Input voxels | Input bytes | Output bytes | Boolean time | Surface count time |
|---:|---:|---:|---:|---:|---:|
| 12 | 927,801 | 1,025 | 1,055 | 6 ms | 38 ms |
| 18 | 298,749,169 | 2,384 | 2,414 | 4 ms | 148 ms |
| 24 | 96,196,304,745 | 4,630 | 4,660 | 10 ms | 487 ms |
| 30 | 30,974,911,378,849 | 7,598 | 7,628 | 14 ms | 1,375 ms |
| 35 | 3,809,662,254,403,061 | 10,677 | 10,707 | 19 ms | 3,187 ms |

At depth 35, the cut contains 2,865,377,420,835,988 voxels and 8,681,278,740,904,338 exposed unit squares. The Boolean calculation evaluates 685 unique nontrivial motif pairs. A one-voxel edit adds 36 arena nodes. These are measured computations on a specifically structured input, not a promise for arbitrary scans.

The smaller Fibonacci-depth-10 case is independently encoded from an explicit set of 11,674 voxels, rather than given its generative hierarchy. GPL uses 297 bytes against 1,532 bytes for a simple serialized 3D sparse voxel DAG and 3,602 bytes for a packed bitmap (all raw bytes, domain included).

### Where the codec is not yet competitive

On the six ordinary RBLC reference solids the new raw stream is generally larger than the old RBLC stream, a simple sparse voxel DAG, or a compact bitmap. The ordinary-shape benchmark must not be confused with the recursive lattice demonstration. In particular, Fibonacci hierarchy is not an efficient universal shape model. A billion-voxel analytic cuboid with a square through-hole can be cut without expanding its interior (805,306,368 retained voxels), but its planar stream is much larger than a cuboid-specific representation and its surface count takes seconds.

The current results demonstrate exact structural reuse and compressed-domain mesh operations, not universal entropy superiority or priority over the literature on voxel DAGs and symbolic geometry. The geometry is lossless at the chosen integer resolution, not lossless relative to an arbitrary floating-point mesh before voxelization. The static geometry engine does not yet run the earlier elastic-response compiler on arbitrary GPL volumes. The Node CLI is an experimental bridge, not an integration into native MeshLux Make Solid, and was not independently exercised as a separate Node process in the benchmark environment. The Node I/O wrapper is supplied for reproduction; the core and the six-source conversion were executed directly.

The next production gate is comparing complete Make Solid/Boolean/hollowing workloads, including voxelization and surface extraction, against the native implementation and an optimized volumetric backend, not merely comparing ideal generated structures.
