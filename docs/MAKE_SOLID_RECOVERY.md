# Recovering Make Solid's actual mathematics

The objective is reconstruction of the original mathematics and application
behavior. A working approximation from another algorithm does not meet that
objective. The alpha's winding-based field and Manifold extraction are an
experimental proxy, not a recovered implementation of Meshmixer Make Solid.
Likewise the closed-mesh Manifold Boolean backend is a temporary fallback, not
recovery of Meshmixer's adaptive Boolean mathematics.

## Direct executable evidence

Input PE SHA-256:
`73a5b989e2b5dfae4577f85a15c2d95668249f4759179bf4717d82fdef69e03b`.
`tools/locate_solid.py` maps RIP-relative diagnostic/parameter references to PE
unwind function ranges. `tools/recover-solid.sh` exports only those explicitly
selected functions from the existing read-only Ghidra project. Proprietary
pseudocode remains local under `analysis/make-solid/`, outside Git/distributions.
Seventeen functions were successfully exported in this pass.

| Address | Evidence | Current interpretation |
| --- | --- | --- |
| `0x1406b6fb0` | GenerateVoxelSolid diagnostic reference and grid-sizing call | Bounding-box preparation, optional expansion, target-resolution validation, grid layout with five padding cells |
| `0x140741d00` | Original pseudocode and direct original-code comparisons | Float cell size, padded origin and integer grid dimensions; recovered below |
| `0x140581a70` | Original pseudocode | Longest nonnegative bounding-box side |
| `0x140581020` | Original pseudocode | Axis extent, maximum minus minimum |
| `0x140742450` | RaycastSolidRasterize / find-surface-voxels / compute-thin-band diagnostics | Calls initial rasterizer, examines six axis-neighbor sign products, collects surface voxels, then processes a thin band |
| `0x140743140` | Original pseudocode | Loops over grid columns, invokes a virtual ray-intersection query, processes intersections into paired intervals and writes grid samples; hit cleanup and rounding semantics still need recovery |
| `0x140742a70` | RasterizeVolume_TriangleBoxes diagnostic | Alternate rasterization/distance path; mode dispatch and complete mathematics not yet established |
| `0x140743950` | Original pseudocode | Initializes scalar grid storage |
| `0x1408756d0` | Constructor references solidResolution/solidCellSize/meshResolution/meshCellSize | Parameter registration; mapping to computation still needs tracing |

These are address-indexed observations and interpretations, not completed recovery
of the full pipeline. Decompiled signatures and guessed names are not authoritative
by themselves. The original executable remains the comparison oracle.

## First reconstructed mathematical component

For finite ordered bounds, positive resolution R, nonnegative padding P and
representable dimensions, original function `0x140741d00` computes in float:

```
e = maximum - minimum
h = max(e.x, e.y, e.z) / float(R)
origin = minimum - h * float(P)             # subtraction omitted when P = 0
N[i] = 2*P + 1 + trunc_to_integer(e[i] / h)
```

`native/mesh/solid_grid.cpp` reproduces this operation order. In particular, it
uses truncation after float division, not the ceil-based layout used by the
experimental proxy. The GenerateVoxelSolid caller supplies P = 5 in the recovered
call path.

`solid-grid-original-differential` directly invokes the preserved machine-code
function through the existing test-only PE adapter. It compared cell-size bits,
origin-coordinate bits and integer dimensions for 10,000 deterministic valid
cases, including flat axes, resolutions 1–1024 and padding 0–8. All matched
bit-for-bit. The PE entrypoint, TLS callbacks and Windows GUI are not executed.
This establishes the tested grid-layout component only. It is not yet wired into
a recovered production Make Solid pipeline.

## Next mathematics to recover and compare

Trace original ray directions, sample positions, intersection deduplication and
inside intervals; then narrow-band distances, propagation/filtering, Accurate-mode
field construction, surface extraction and edge/repair processing. Compare grid
values and intermediate meshes with original-code execution before integration.
Recover tool state semantics separately, including retaining/hiding the source on
Accept. Public implementations may assist only where their mathematical stages
can be tied to the original evidence; they do not replace that evidence.

The reported alpha failure remains unresolved. No completed Make Solid recovery,
mathematical equivalence or successful fix is claimed by this work.
