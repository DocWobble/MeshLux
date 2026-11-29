# GPL1 binary format

All lengths and coordinates are integers. Domains are planar half-open rectangles [q0,q0+w) × [r0,r0+h). A cube's third coordinate is depth h=z; q=x-z, r=y-z. The projected lattice basis is the same as RBLC.

## Stream
- Four ASCII bytes GPL1.
- Four signed varints: q0, r0, w, h. Width and height are positive, at most 1e9.
- Unsigned varint: number of nonempty reachable motifs.
- Motifs in child-before-parent order; implicit ID 0 denotes empty and is dimension-independent.
- Root reference.

Unsigned varints use base-128, little-endian continuation groups. Signed integers use ZigZag. A reference consists of an unsigned motif ID, followed by a signed depth offset only for nonzero ID. The reference offset translates the entire depth structure, not its planar location.

Each nonempty motif record begins with one byte tag (0=leaf, 1=branch), unsigned width, and unsigned height.

### Leaf
Unsigned band count. For each half-open band, two affine endpoint triples (aq, ar, c), all signed varints, in lower/upper order. Endpoint at local coordinates (q,r) is aq*q+ar*r+c. The first lower endpoint has c=0; a reference offset restores actual depth. Bands must be positive length, disjoint and nonadjacent at all four integer-grid corners, which suffices for all points because the endpoints are affine. Coefficients of singleton axes are zero. Empty regions use ID 0.

### Branch
Implicit child dimensions and positions: each axis with length >1 splits at the largest Fibonacci number strictly below the length, from the sequence 1,2,3,5,... . Each axis of length 1 is unchanged. The children are Cartesian products of the resulting axis ranges, q outer and r inner. Their references are stored in that order. Their dimensions must agree with the implicit positions. The smallest nonempty child offset is zero. Equivalent subtrees and depth-translated occurrences share motif IDs. The root may be empty.

Arithmetic: geometry coordinates and affine coefficients are JavaScript safe integers (stream ZigZag also has a safe-integer bound); extreme coordinate products outside the safe-integer regime are unsupported. Volume and exposed-square counts use arbitrary-precision BigInt. The decoder checks format signature, dimensions, forward references, normalized offsets, motif geometry and complete input consumption; the experimental decoder has not undergone adversarial production hardening.

The grammar is lossless over the supported integer cubical geometry. It carries no independent face or mesh-adjacency tables. This is a new representation of the same RBLC projected volume, not a byte-compatible extension to RBLC.
