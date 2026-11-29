# Recursive geometry → exact all-time boundary operators

This experiment extends [PHASE_COMPILER.md](PHASE_COMPILER.md) beyond its two special cases (degree-two pathways and homogeneous periodic bulk). **It actually composes the wave responses of heterogeneous, multiply connected 3D subregions**, retaining all internal echoes as rational functions of the delay variable. Its physics is the same six-port **linear, discrete-time** RBLC scattering network; nothing has been replaced by a separately invented coarse rule.

## The equation

At every occupied site of degree `d`, incoming ports `a` scatter to outgoing ports `b` via the lossless matrix

`b = S_d a`,  where `S_d = (2/d)·11ᵀ − I`.

The RBLC lattice determines every six-direction neighbor. An edge of length `L`—possibly a maximal contracted chain of non-scattering degree-two sites—contributes delay `z^L`. For a connected composite region, let `S(z)` be the block-diagonal response of its child regions. Partition child ports into **E** (remaining external boundary ports) and **I** (ports now paired across internal connections). Let `T(z)` swap each joined pair with its exact `z^L` delay. Since

`b = S a`,  `a_I = T(z) b_I`,

we can eliminate the internal ports exactly:

**`S_eff(z) = S_EE + S_EI T(z) [I − S_II T(z)]^(-1) S_IE`**.

This is a rational transfer matrix. It preserves all internal reflections, repeated loops, interference, and memory, *not just a finite-horizon response*. The same rule is applied recursively to merge geometric subregions. It is a network-scattering/Schur-complement construction, related to the established Redheffer star product, applied directly to the RBLC geometry.

`geometric_boundary_algebra.py` compiles arbitrary finite sets of occupied RBLC voxels (relative to the surrounding geometry), identifies maximal degree-two paths, partitions remaining junctions spatially, and composes the exact boundary response. It supports:

- A **NumPy complex evaluation** at any selected `z = α exp(-iω)` for larger regions. For numerical stability, choose `α<1` near resonances. Results are accurate to floating-point precision.
- An **exact SymPy rational transfer function** for appropriately sized regions. Its poles/zeros and all future impulse coefficients are determined without a timestep cutoff.
- Degenerate disconnected closed loops, which have no externally accessible boundary response, are separated from the external operator; their internal states remain in the original geometry.

`test_geometric_boundary_algebra.py` compares the recursive operator against an *independently assembled full-port* state-space solver over heterogeneous 3D volumes, randomized irregular 3D regions, degree-two chains with branches, self-feedback loops, and coupled resonators. For small symbolic networks, up to 78 time-domain impulse samples are also checked against the independent microscopic state-space evolution. No reference topology or edge list is passed to the boundary-response compiler beyond the RBLC occupancy geometry.

## Random-access far-future waves

A finite linear discrete-time scattering network's boundary response is rational: `H(z)=P(z)/Q(z)`. Consequently its impulse sequence obeys a finite linear recurrence determined by `Q`, even though that sequence may exhibit arbitrarily many echoes and coupled resonances.

`geometric_recurrence.py` implements **Bostan–Mori** parity elimination to evaluate a selected impulse coefficient at timestep `n` using `O(log n)` polynomial operations rather than `n` timesteps. For trillion-step exact *verification*, it uses a prime finite field and represents rational coefficients by modular inverses. **A modular residue is not a physically measured waveform amplitude**; computing an astronomically tiny exact rational explicitly can require an astronomical number of output bits. For useful real-valued observables, evaluate the rational transfer at physical frequencies, or use numerical recurrence/pole tools with adequate precision.

This is a general algorithmic consequence of the recursively compiled rational response, **not an invented new recurrence algorithm**.

## Concrete compositional examples

**A 20,002-voxel 3D-connected resonator** (two long leads coupled through a square loop) has just four nontrivial junctions; 19,998 degree-two cells are compiled into exact delays. Its off-diagonal transfer is, in our test's timing convention:

`H_01(z) = 8 z^20000 / (9 − z^4)`.

Every future reflected/transmitted impulse sample is encoded by this one expression. The feedback loop contributes infinitely many delayed echoes; no finite time window is chosen. This is a specific topology with a highly compact response, **not** a universal guarantee for dense irregular media.

**Two coupled unequal loops plus a vertical 3D lead** produce a nontrivial rational response with a degree-14 denominator. This is a heterogeneous connected resonator, not merely an isolated chain or Fourier mode. The symbolic function's first 64 coefficients agree with microscopic wave evolution. The trillionth coefficient is available via exact recurrence arithmetic without stepping through preceding samples.

## Measurements, scope, and next implementation improvement

Run `OPENBLAS_NUM_THREADS=1 python3 benchmark_boundary_algebra.py` and read [boundary_algebra_benchmark.json](boundary_algebra_benchmark.json). Single-run local observations:

- Dense irregular 3D test region, 17 sites: recursive response ~2.2 ms, independent full-port solve ~1.4 ms, max complex response error ~3×10⁻¹⁶. **No speed advantage** in this small dense case.
- Long feedback example, 20,002 cells: exact symbolic response compile ~553 ms (includes traversal of the input sites); after compilation, a trillionth sample modular query ~24 ms.
- Coupled unequal resonators: symbolic response compile ~433 ms; trillionth sample modular query ~8.5 ms.

**The advance demonstrated here is unrestricted-time, algebraically composable phase-preserving behavior for heterogeneous connected regions with potentially very few junctions—not yet a universal fast solver for dense, arbitrary materials or nonlinear fluids.** Its recursive dense boundary matrices can become expensive when many interior interactions cross separators. The next optimization inside this same architecture is sparse and low-rank boundary operators with structural memoization; the mathematical obstacle of retaining arbitrary interior feedback in a finite boundary response is solved for the underlying finite linear network.

### Run

```bash
python3 -m unittest test_geometric_boundary_algebra test_geometric_recurrence -v
OPENBLAS_NUM_THREADS=1 python3 benchmark_boundary_algebra.py
python3 geometric_boundary_algebra.py
python3 geometric_recurrence.py
```

Dependencies: NumPy for numeric composition, SymPy for symbolic rational transfer and exact recurrence. The original RBLC geometry codec remains standard-library-only.
