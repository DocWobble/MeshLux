# RBLC binary format v1/v2

A `.rblc` file is a geometric Boolean field, not a mesh. The decoder must not rely on any sidecar adjacency or vertex arrays.

## Header

- ASCII `RBLC` (4 bytes), followed by version byte `1` (raw tree) or `2` (geometry-predictive tree).
- Seven ZigZag-encoded unsigned LEB128 values, in order: `q0, r0, nq, nr, h0, levels, record_count`.
- `q0`, `r0` locate the lower planar address; `nq`, `nr` give the implicit planar raster dimensions.
- Each hexagon has six root triangular sectors and each sector supports `4 ** levels` consecutive depth positions. Range: `[h0, h0 + 6 * (4 ** levels))`.
- The planar raster is visited in `(q, r)` order with `q` outer and `r` inner, so a cell's index is `(q-q0) * nr + (r-r0)`.

## Variable-length occupied/correction cells

Each record encodes:

1. Unsigned LEB128 `gap`: number of omitted planar cells since the last record. Initial previous index is `-1`.
2. Unsigned LEB128 `bitcount`: number of meaningful bits in the geometric tree.
3. Packed bits, MSB-first. The unused low bits of the final byte must be zero.

Six triangles occur in deterministic clockwise sector order, starting from the north-facing triangular wedge. Each triangle tree uses the prefix grammar:

- `0`: empty/unoccupied triangle, all implicitly finer descendants empty.
- `10`: occupied triangle, all implicitly finer descendants occupied.
- `11` followed by four child trees: explicit recursive subdivision.

Child order for triangle corners `A, B, C`, with midpoints `AB, BC, CA`:

```
0: (A, AB, CA)
1: (AB, B, BC)
2: (CA, BC, C)
3: (AB, BC, CA)  // central inverted triangle
```

Mixed `11` nodes are forbidden at the final level and forbidden when all four child nodes are uniform and identical. Fully empty records are omitted. The codec has a unique canonical tree for each occupied depth pattern at the chosen `levels`.

## Geometry-predictive version 2

At each position `(q,r)`, let `N`, `W`, `NW` be already decoded occupancy trees at `(q-1,r)`, `(q,r-1)`, `(q-1,r-1)` (out-of-bounds is empty). Predict the current tree using the Boolean majority at every depth position:

`P = majority(N,W,NW)`

The record encodes `E = actual XOR P` as a recursive triangular pattern. If `E` is empty, no record is stored; the actual tree still equals the predictor. All operations can be performed directly on hierarchical trees using uniform-region short-circuiting without expanding every depth address.

## Exact reconstruction

For each occupied depth address `h`, derive 3D voxel `(q+h,r+h,h)`. Its six adjacency displacements are:

```
( 1, 0, 0)   (-1, 0, 0)
( 0, 1, 0)   ( 0,-1, 0)
(-1,-1,+1)   (+1,+1,-1)
```

A boundary square faces direction `d` exactly if this neighbor is empty. The 3D face set, boundary connectivity, solids, and internal cavities can be recovered with no edge-connection list. Alternative compressed-domain reconstruction takes the interval difference between an occupied fiber and each shifted neighboring fiber.

## Dynamic scale multiplexing

Wave state does **not** modify the static `.rblc` occupancy payload. A dynamic interpreter refines an occupied depth triangle two more times. Of its sixteen `4×4` grandchildren, the six with base-four child-pair addresses `(0,0)` through `(1,1)` represent directional incident wave ports `0..5`. Each such subtriangle stores a single finite scalar amplitude. These wave states are currently in memory, not persisted as part of the `.rblc` file. Persisting the dynamic layer is a compatible future stream extension but **not** supported by version 2.
