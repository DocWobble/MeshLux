# Hybrid relational geometry (HRG2)

Inverse compilation of **occupied integer-lattice point clouds** into exact implicit geometry plus sparse planar exceptions.

    V = G XOR E

G is a compact RGP1 algebraic CSG expression; E is the symmetric difference between G and the observed occupancy. The source is a set of occupied lattice sites, not an unordered continuous surface scan. Recovering a generator is not proof that the original continuous surface has that generator: multiple continuous shapes can sample to the same set.

## Run

    node test_hybrid_geometry.mjs
    node benchmark_hybrid_geometry.mjs

No external JS dependencies. The compiler uses the adjacent implicit-phi-geometry and golden-planar-lattice experiments. Import compile(points) for {volume, stats}; use volume.encode(), Hybrid.decode(bytes), volume.contains(x,y,z), volume.fiber(q,r), volume.count(), volume.surfaceCount(), volume.operation(other, "union"|"intersection"|"difference"|"xor"), volume.edit(x,y,z,on), and volume.toGPL().

## Discovery

Bounding and radial statistics, connected components, robust support thresholds, volume-derived radius candidates, integer/half-integer dimensions, and candidate powers of phi propose boxes, balls, and cylinders. Negative-space components propose subtractions. Candidate scores are actual encoded byte counts including all exceptions; a residual-only representation is always a candidate. The compiler never silently discards outliers. This is a bounded heuristic search, not an optimal or general inverse-CSG solver.

Use q=x-z, r=y-z, h=z. Each projected fiber contains canonical half-open integer depth intervals. A CSG Boolean combines two base expressions and computes the correction only on fibers containing exceptions in either operand. This is exact because all other fibers equal their respective base expressions. Edits similarly preserve the base and alter exceptions locally (the current JS Map copy is not asymptotically constant time). Orthogonal box-only CSG counts and surface areas use the arrangement plus local corrections. Curved general counts and export still enumerate projected fibers, not the full 3D grid.

## Binary format

HRG2 header, unsigned varint base payload length, optional RGP1 payload, residual mode byte (0 = sorted delta-coded fibers and depth bands, 1 = bounded dense planar bitmap), residual payload. Signed varints use zigzag. The encoder chooses the smaller residual encoding; HRG1 sparse-only inputs can also be decoded. No external dictionary or sidecar required. Integer input coordinates are bounded to +/- 1,000,000. Search and enumeration have explicit work budgets. Not production hardened against malicious binary input.

## Measured results

See validation_results.json and operation_benchmark_results.json. All fixtures were generated as occupied sets; the compiler was not supplied their construction. Tests compare membership, exact count and exposed faces; 48 Boolean cases plus local edits and defect subtraction. The operation benchmark independently checks every lattice site in the common domain. Raw serialized size is compared against a simple hash-consed octree/DAG with domain metadata, not a state-of-the-art entropy-coded implementation. Times are same-runtime median per operation over three batches of 100, excluding construction and verification; timer resolution is milliseconds per batch.

The 64^3 sphere and cylindrical cutter were recovered from 73,525 and 20,288 occupied sites. Their cut is 29 bytes versus 7,983 bytes for the simple DAG; 0.20 ms versus 0.22 ms. With 50 toggled input sites the output is 259 bytes versus 8,600 bytes, retaining 46 exception fibers; 1.16 ms versus 0.25 ms. All 262,144 positions were checked. Inverse compilation is much slower (3.956 s and 7.582 s respectively versus 52 and 60 ms for DAG construction). A sampled sphere consistent with radius phi^5 was recovered as 3+5*phi with zero residual.

Limitations: this proves exact sampled-set reconstruction, not continuous surface recovery. Torus and irregular random fixtures use residual-only fallback; generic rotations, ellipsoids, freeform shapes, motif/transform discovery, and arbitrary surface scans are not yet handled by this inverse compiler. No native MeshLux integration, real-world scan benchmark or general performance superiority is claimed.

## Physical interpretation

[WGS1 executable wave-state interpreter](WAVE_STATE.md) runs directly on HRG2 cuboidal geometry with sparse occupancy exceptions. See the exact response derivation, tests and measured selected-probe benchmarks.

[Executable geometric fields (EGS1)](EXECUTABLE_FIELD.md) evolve a shared current-state DAG for discrete waves and nonlinear D3Q19 fluid populations. Includes full-field validation, resumable state and billion-site motif-sharing benchmarks.
