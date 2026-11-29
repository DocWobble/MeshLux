# Implicit φ geometry (RGP1)

A relational geometry layer above [Golden Planar Lattice](../golden-planar-lattice/). Geometry is stored as exact algebraic constructions, not as a subdivision of an already sampled raster.

## Scalar language

The interpreter defines a generator t by t²=t+1, t>1. No numerical value of φ is stored or used by the evaluator. Signed powers of t are reduced exactly; t⁻¹=t−1. A second algebraic generator s is the positive square root of t+t⁻²=2, for the rotated-square and recursive four-circle construction. This is the exact field Q(φ,√2). Canonical scalars are (a+b*t+(c+d*t)*s)/e with integer coefficients, e>0, reduced by their common divisor. Scalar arithmetic, comparisons, floor and ceiling use BigInt and exact algebraic sign tests. General radicals, π-dependent coordinates, arbitrary-angle rotations and arbitrary reals are not implemented. Finite expressions in powers of φ alone lie in Q(√5), so √2 requires the indicated radical extension.

## Geometry

- Boxes, spheres and circular cylinders with exact algebraic dimensions.
- Shared expression DAG for union, intersection, subtraction and XOR.
- Transforms store signed exponents of φ and λ=(√2−1)/2, an integer multiple of 45°, exact translation, and the choice of planar or uniform scaling.
- Recursive four-circle construction and its derived complement.
- Implicit planar depth intervals under (q,r,h)=(x−z,y−z,z); exact integer sample membership by polynomial inequalities. Sampling resolution is an evaluator parameter and is not stored in the shape.
- Exact counts and exposed unit-square surface counts for orthogonal box-only Boolean arrangements; work scales with distinct boundary events, not sample count. This is not a general constant-time surface-count algorithm for curved or rotated geometry.
- GPL bridge via generated depth intervals; irregular discrete residuals can remain in GPL, but a single hybrid file combining symbolic and residual geometry is not implemented.

The binary RGP1 stream stores the same expression DAG with compact rational/algebraic coefficients. No sampled vertices or explicit occupancy array is stored. Lossless for these represented analytic solids and their specified sampling conventions; automatic recovery of an arbitrary imported mesh's generating expressions is not implemented. A sphere sampled on a lattice uses closed radial boundaries; boxes and cylinder axial bounds are half-open. Exports via GPL are exact cubical surfaces at the selected sample resolution, not exact analytic surface meshes.

## Reproduce

Node.js 18+; no third-party packages.

```sh
node test_implicit_phi_geometry.mjs
node test_binary.mjs
```

Measured results from the JS test environment are in validation_results.json and binary_results.json. The scalar sign/floor oracle comparisons avoid floating-point boundaries. Geometry comparisons use explicit samples (integer sphere tests) and independent circle transforms away from floating-point ambiguities, plus exact tangency checks. The box-bore counts have analytic integer oracles.

```js
import {Arena,phi,poly,pack,unpack} from './implicit_phi_geometry.mjs';
const a = new Arena();
const radius = phi(5);
const sphere = a.volume(a.ball([0,0,0], radius));
const stream = pack(sphere);
const restored = unpack(stream);
console.log(restored.fiber(0,0,100)); // exact half-open integer depth bands
const f = a.fourCircles(4);
const voids = a.volume(f.voids);
console.log(pack(voids).length);
```

At resolution 128, the 8-unit cube with a 4-unit square through-bore represents 805,306,368 occupied samples, matching the earlier GPL benchmark. The relational stream is 23 bytes, whereas the earlier explicit GPL result used 525,158 bytes and the simple octree DAG used 57 bytes. This comparison concerns a known analytic CSG construction; it is not a benchmark of automatic reconstruction from the same imported voxel set. Box counts need only nine arrangement cells even at resolution 10^9. No export of the astronomical explicit mesh was attempted.

## RGP1 binary format

Magic ASCII RGP1, unsigned LEB128 node count, child-before-parent node records, unsigned root ID (zero-based). Signed values are ZigZag LEB128. Scalar: one byte 0..127 for integers -64..63 (ZigZag); otherwise header 128 | coefficient-presence bits (a,b,c,d) | 16 if a denominator follows. Signed nonzero coefficients follow in basis order, then positive unsigned denominator when present. Tags: 0 box (6 scalars); 1 sphere (center 3, radius); 2 cylinder (center 2, radius, z min/max); 3 union, 4 intersection, 5 difference, 6 xor (two prior IDs each); 7 transform (prior ID, signed φ exponent, signed λ exponent, byte flags low 3 rotation bits and bit 3 planar scaling, 3 translation scalars). The interpreter supplies the algebraic relations. All counts and indices are bounded by the experimental evaluator's documented safe-integer and node limits; this decoder is not production-hardened.

## Scope

This implements symbolic geometry generation from implicit golden-ratio algebra. It deliberately does not claim that φ alone encodes every real number exactly, nor that known procedural solids establish universal mesh compression or a novel general CSG algorithm. It is not yet wired into native MeshLux. The next production comparison requires automatic extraction of relational constructions from imported geometry, preserving residuals losslessly, and a complete native mesh-operation benchmark.
