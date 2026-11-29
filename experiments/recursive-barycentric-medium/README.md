# Recursive Barycentric Medium (RBLC)

**An executable, exact, geometry-native 3D volume representation with multiscale wave states.**

This project is the next step beyond [`../lozenge-lift-lab`](../lozenge-lift-lab/): the earlier demonstration needed explicit connections between projected surface faces. RBLC stores **no face table, no mesh-edge gluing and no per-vertex XYZ coordinates**. It encodes occupied cubical volumes in recursively subdivided triangular regions of a hexagonal 2D lattice. The decoder derives the full 3D adjacency graph and boundary by a fixed geometric rule. A wave solver places its six directional amplitudes in two *further subdivisions of the same triangle*.

The binary codec, independent JavaScript decoder, interactive offline viewer, exact compressed-domain boundary extraction, local edits, and phase-preserving wave response compilation are implemented, not mocked.

## Run

No dependencies for the codec and core wave solver (Python 3.10+):

```bash
python3 geometric_medium.py
python3 -m unittest test_geometric_medium -v
python3 benchmark.py
python3 build_viewer.py
```

Open **[index.html](./index.html)** in a browser. It is standalone, with six embedded `.rblc` example bitstreams. Choose a shape, inspect the planar triangles, rotate the decoded 3D volume, edit a voxel in-place, import/export `.rblc` files, or launch a conserved six-port wave. The browser reimplements binary decoding and 3D face derivation; it receives no embedded mesh geometry.

Optional NumPy for exact time-dependent boundary-response compilation:

```bash
python3 -m pip install numpy
python3 response_operator.py
```

## How this works

A cubic voxel `(x,y,z)` maps **bijectively** to a projected hexagon address and a depth address:

```
q = x - z           x = q + h
r = y - z           y = r + h
h = z               z = h
```

This is the isometric body-diagonal projection of the cubic lattice. Each `(q,r)` is a hexagon assembled from six root triangles; each root triangle has a self-similar *four-child* subdivision. The six root triangles cover six consecutive depth blocks, and the child path is a base-four depth address. An unrefined filled parent implicitly represents all deeper occupied descendants. Empty regions occupy no explicit children. **Each elementary triangle has only Boolean occupancy.**

A voxel's six 3D neighbors are determined, without a topology table, by the projection:

| physical axis | `(Δq,Δr,Δh)` |
|---|---|
| +X | `(1,0,0)` |
| −X | `(−1,0,0)` |
| +Y | `(0,1,0)` |
| −Y | `(0,−1,0)` |
| +Z | `(−1,−1,+1)` |
| −Z | `(+1,+1,−1)` |

The stored occupancy graph is the 3D object. Boundary faces, cavities, component count, and topology follow by looking up these six neighbors. Multiple disconnected voxels can have **identical planar positions** and distinct recursive depth addresses. The `overlap` sample verifies this case.

### Geometry as its own predictor

The v2 file format predicts each hexagon's occupied subtriangles from the **Boolean majority of the three already decoded neighboring hexagons** on the same planar lattice. Only the XOR of the actual and predicted geometric patterns is encoded. The predictor is deterministic, so no prediction tables or dependency data are stored. A second, optional zlib layer is available, but the self-contained `.rblc` examples use the raw geometric bitstream.

### Surface calculation directly on the compressed medium

The `fiber_intervals()` method reads maximal occupied depth ranges from the triangle tree without expanding the voxels. `face_strips()` subtracts shifted neighboring fiber intervals and emits exact exposed square-face intervals. For the +Z boundary, for example, the neighbor's depth interval is shifted by one unit. All six directions are handled this way. This computes **surface area without ever constructing the interior voxel list**.

`from_box()` compiles an entire solid cuboid from its projected fiber intervals. On the verification environment, a `100×100×100` cuboid encoded **one million voxels** from 29,701 occupied hexagonal addresses in approximately 0.4 seconds; volume counting and exposed-surface counting together took approximately another 0.4 seconds. The exposed surface is 60,000 unit faces. These are local single-run measurements, not general performance guarantees.

### Multiscale physical interpretation

At the depth leaf representing an occupied voxel, the physical interpreter subdivides **two additional times** (16 geometrically addressable subtriangles). Six are used for incoming wave amplitudes along the six physical axes. Each wave atom holds a **single number** at a geometric address; the remaining ten are unassigned. The wave's direction is encoded by the atom's child path, not a separate stored index array.

At a degree-`d` junction, the local scattering rule is:

```
b_i = (2/d) sum_j a_j - a_i
```

Its matrix is orthogonal. Directed wave values then propagate to the opposite port of the adjacent occupied voxel. Total squared wave amplitude is conserved to numerical precision on an unchanged lattice. The wave implementation does **not** claim to simulate every aspect of 3D continuum acoustics; it is a lossless scattering network over the genuine decoded 3D connections.

The optional `response_operator.py` compiles a region into its exact finite-horizon time-domain boundary transfer kernel:

```
y[t] = D b[t] + C u[t]
u[t+1] = A u[t] + B b[t]
H[0] = D
H[k] = C A^(k-1) B  (k > 0)
```

This preserves internal reflections, propagation delay, interference and resonance over the requested horizon, while allowing a coarser interpreter to use only the boundary response. A 32-voxel subregion with 128 internal directed ports and 16 external ports reproduced a 24-step boundary-output sequence with maximum absolute amplitude error below `9e-16` versus an explicit microstate simulation. Precomputing/storing the kernel has a cost; no overall speedup is implied without a workload benchmark.

## Validation

`python3 -m unittest test_geometric_medium -v` runs **16 tests** covering:

- All 256 configurations of a `2×2×2` volume; plus 300 deterministic randomized `4×4×4` volumes.
- Sphere, torus, shell with an enclosed cavity, overlapping-in-projection cubes, two orthogonal toroidal components, and a block.
- Exact source-voxel and source-face recovery, with an independent face-enumeration oracle, both raw and predictive codec forms.
- Euler characteristic of sphere (`2`), torus (`0`), and hollow shell (`4`).
- Local edits to a single geometric depth cell and exact local boundary consequences.
- Direct compressed-domain face extraction and a full box that was **never voxel-expanded**.
- Conservation of squared wave amplitude over 100 time steps and physical amplitudes stored in deeper subtriangles.
- Exact input/output agreement between the internal wave network and its finite-horizon boundary operator.
- Corruption/truncation rejection.

`test_browser_roundtrip.py` (optional Playwright + Chromium, not part of the core dependencies) confirms that all six JavaScript-decoded examples serialize to Python-compatible bytes, verifies a browser-side geometric edit independently in Python, and checks wave energy.

## Actual compression measurements

These are **real** results from `benchmark.py` in this environment; *smaller is better*. The test compares exactly the same discrete voxel volume. Baseline bitmaps and octrees include domain metadata, and all three representations are zlib-compressed at level 9. It is **not** a benchmark against modern professional mesh codecs.

| solid | voxels | RBLC+zlib | bitmap+zlib | octree+zlib |
|---|---:|---:|---:|---:|
| block | 125 | 115 B | 18 B | 58 B |
| sphere | 2,109 | 550 B | 266 B | 360 B |
| torus | 868 | 244 B | 136 B | 263 B |
| hollow shell | 316 | 213 B | 33 B | 96 B |
| overlapping cubes | 54 | 68 B | 31 B | 45 B |
| complex toroidal pair | 477 | 412 B | 201 B | 282 B |

**The current geometric bitstream does not beat the compressed voxel bitmap on these shapes.** That result is part of the evidence, not a reason to hide the test. The differentiating implemented capabilities are the shared static/dynamic geometry and compressed-domain boundary operations, not proven entropy superiority. See `benchmark_results.json` for full results and timing.

## Scope and next theoretical limit

- The representation is **lossless for finite integer cubical volumes**. Converting an arbitrary sloping, floating-point triangle mesh to voxels would be a **lossy discretization of that original mesh**, even though the resulting cubical volume round-trips exactly.
- The construction is a deterministic **2D embedding of 3D occupancy with a recursive depth code**. It is not a proof that planar diagrams intrinsically contain missing 3D information, or a new way around information theory.
- Higher-order wave behavior follows from the interacting geometry, but the present physics is a reversible linear scattering network, not a validated Navier–Stokes solver or a general nonlinear wave simulator.
- Proving scientific novelty requires comparison to sparse voxel trees, hierarchical 3D occupancy and compressed-domain numerical methods. The existing experiments demonstrate working capabilities, not an established priority or best-in-class performance claim.

**The architectural result already achieved:** one recursively structured planar Boolean geometry contains a 3D cubical object, determines its face connectivity and boundary, permits local volumetric modification, and supplies the address system for wave states and derived higher-order boundary dynamics. No separate mesh-edge connection graph is necessary.

## Geometry-compiled dynamics (follow-on)

The new **[phase compiler](PHASE_COMPILER.md)** moves beyond storing wave state in triangles. It recognizes regions where the geometry *determines an exact simplified dynamical law*. Degree-two paths collapse into pure delays; cyclic components have exact modular phase recurrences; homogeneous periodic 3D regions decompose into six-dimensional spatial phase modes. The compiler can skip unnecessary microscopic timesteps and retain phase-correct responses for these classes. It also records where this does **not** extend to general dense irregular regions.

Run the independent tests with `python3 -m unittest test_geometric_delay_network test_geometric_phase_response test_geometric_bulk_modes -v`; compare full-cell and compiled event costs with `python3 benchmark_phase_compiler.py`. Full numerical results are in `phase_compiler_benchmark.json`.

## All-time composition of heterogeneous wave responses

The new [recursive boundary algebra](BOUNDARY_ALGEBRA.md) removes the finite-horizon restriction of `response_operator.py`. It contracts non-scattering paths, then recursively composes arbitrary finite RBLC subregions into rational boundary transfer matrices, retaining the complete phase and resonance history. An exact formal-series interpreter can query selected impulse coefficients at arbitrarily large timesteps without simulating intervening steps (modular arithmetic for enormous exact outputs). It has independent dense 3D and coupled-loop oracle tests; it does not promise acceleration on arbitrary fully scattering volumes.

```bash
python3 -m unittest test_geometric_boundary_algebra test_geometric_recurrence -v
OPENBLAS_NUM_THREADS=1 python3 benchmark_boundary_algebra.py
```

## Behavior-first mathematical compilation

[Behavioral discovery](BEHAVIORAL_DISCOVERY.md) adds exact, geometry-derived
input/output equivalence classes to the recursive wave medium. The compiler
groups internal incoming wave ports only when rational coefficient identities
prove that their collective state produces **exactly the same response to all
future boundary inputs**, from zero or synchronized internal initial states.
Class-size-weighted amplitudes preserve physical wave energy.

A second pass **discovers the all-time rational boundary transfer** without
hand-assigned structural categories: it finds an exact linear recurrence in
the geometric impulse response and certifies it for all future time using the
state dimension and Cayley–Hamilton. On a 512-port symmetric 3D resonator,
the discovered transfer is `(z^128 - 3/5) / (1 - 3*z^128/5)`; the input/output
behavior requires only 128 collective states. The output function has two
nonzero polynomial terms in each part. An asymmetric 3D resonator is also
covered, with its own automatically inferred transfer.

This is an additional **computational** simplification, not a claim that the
original 3D material state has disappeared. It is exact for the discrete
linear scattering rule and specified boundary channels; complexity savings
are geometry- and observability-dependent. See the attached rational
certificates, numerical oracle comparisons, benchmark and limitations.
