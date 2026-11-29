# Geometry-compiled wave dynamics (exact, measurable special cases)

The previous RBLC experiment stored a 3D object in recursively subdivided 2D triangles, then advanced every occupied site of a six-port network each timestep. That was fundamentally still a per-voxel numerical simulator.

This module introduces **a change in what is computed**. It compiles exact consequences of the connectivity and symmetries of the geometric structure. A region whose dynamics are determined by a simpler structural descriptor no longer needs repeated elementary updates to answer appropriately scoped questions about its waves.

## 1. Collapse non-scattering geometry to delayed edges

The original six-port wave law is `S_d = (2/d) 11ᵀ − I` for degree `d` and is orthogonal. When a site has precisely two occupied neighbors:

```
S_2 = [0 1]
      [1 0]
```

There is no actual scattering: a wave arriving along one connection exits by the other. A path of `L` such connections has precisely the external effect of an **integer delay `L`**, even if it contains millions of geometrical cells. The compiler identifies maximal degree-two paths and contracts them into directed-delay edges between scattering junctions.

- `geometric_delay_network.py`: compiles a generic connected or disconnected RBLC volume into junctions, delay edges, and pure cyclic components. It preserves the original six-port rule at exceptional junctions.
- Event-driven propagation processes **arrival events** rather than every site at every timestep. Simultaneous arrivals are summed before scattering, preserving interference.
- Nontrivial self-connecting loops between junctions retain their independent ports and exact lengths. Components consisting entirely of degree-two sites are represented by cyclic phase coordinates.
- `align_periodic_loops()` uses generalized Chinese-remainder arithmetic to find exact simultaneous phase recurrences of periodic loops, including differing phase offsets. It recognizes when no simultaneous alignment exists. This is a *collective recurrence*, not evidence that disconnected loops physically exchange energy.

A separate, frequency-domain interpreter, `geometric_phase_response.py`, uses the same compiled graph. For harmonic incident signals with frequency `f`, an edge of length `L` contributes phase-and-attenuation factor `(α exp(-2πif))^L`. The complete response is the solution to `a = P(f) S a + source`. The linear system's size is the number of **junction ports**, not the number of passthrough voxels. The `0 < α < 1` option ensures a unique finite steady response; the lossless closed network can have resonant poles.

Selected future times for a sum of carrier frequencies can be evaluated directly as phasors, without explicitly simulating the interval between those times. This operation evaluates the *steady harmonic response*, not the transient state following an isolated pulse.

## 2. Compile the coherent 3D bulk into spatial phase modes

When the RBLC geometry describes a complete uniform rectangular 3D volume **with periodic boundaries**, every site follows exactly the same six-port rule. The geometry's translational symmetry permits decomposition into 3D spatial Fourier modes. Each mode `k=(kx,ky,kz)` evolves by a **6×6 unitary matrix**:

```
U(k) = P(k) S_6
```

where `P(k)` represents the six geometric propagation directions and `S_6` is the same original six-port local scattering law.

- `geometric_bulk_modes.py` verifies a complete cuboid directly from RBLC compressed depth intervals (without expanding its interior voxels) and constructs the corresponding periodic modal interpreter.
- A small collection of spatially coherent modes can be evolved to time `t` using `O(log t)` 6×6 matrix multiplications per mode; querying one spatial position requires no volumetric sweep.
- For extremely large `t`, `mpmath` high-precision powers avoid the accumulated unitary-phase drift encountered with repeated squaring in ordinary float64. The physical result is precise to the chosen numerical precision, not literally an exact algebraic closed form.
- `test_geometric_bulk_modes.py` checks the modal evolution against a separately implemented full 3D periodic timestep update, cell for cell, while checking total energy conservation. Periodic boundaries are a **specified physical boundary condition**, not information inferred from arbitrary RBLC geometry.

The performance advantage only applies when the state has *few relevant spatial modes*. An arbitrary 3D initial field can require as many modes as spatial samples, and irregular geometry breaks global translation symmetry. These cases require an additional general composition scheme.

## Reproducible measurements

Run from this folder:

```
python3 -m unittest test_geometric_medium test_geometric_delay_network test_geometric_phase_response test_geometric_bulk_modes -v
OPENBLAS_NUM_THREADS=1 python3 benchmark_phase_compiler.py
python3 geometric_delay_network.py
python3 geometric_phase_response.py
python3 geometric_bulk_modes.py
```

`geometric_bulk_modes.py` and the frequency-domain interpreter require NumPy; long-time high-precision modal evolution additionally requires mpmath. The original RBLC geometry and event-driven delay engine remain standard-library Python.

In a local single-run benchmark for a 512-site straight waveguide and 2,048 timesteps:

- Full-cell Python wave engine: **9,729.856 ms**
- Geometry → exact delay network: **2.002 ms**
- Exact event evaluation after compilation: **0.045 ms**
- Junctions: **2**; delay edges: **1**; absorbed degree-two sites: **510**
- First far-terminal arrival: exactly **1.0** in both original and compiled solvers.

The post-compilation evaluation advantage is large because the path contains no interior scattering and only a handful of events. The time spent building the source geometry is excluded for both solvers. Repeat measurements may vary; this is *not* a whole-program or all-geometry speedup claim.

For a **100×100×100** fully occupied RBLC cuboid and two coherent spatial modes, one local evaluation at timestep **10¹²** required **no intermediate timesteps**. Long-time mode evaluation uses high-precision arithmetic to retain phase. In that scenario, a million-cell spatial state is unnecessary for computing the response of a selected mode at one location.

The independent tests verify complex scattering at multiple frequencies against a full-port oracle, energy conservation, random topology, split paths, collisions, isolated cycles and exact integer phase alignment. They do not claim the six-port wave model is a continuum fluid or an unrestricted acoustic simulator.

## Why this changes the architectural direction

The geometric structure itself supplies *the executable simplification*: a chain is a delay; a ring is a cyclic phase; a homogeneous 3D bulk is a set of spatial modes; a scattering junction is an actual local interaction. No separate coarse physical law was invented for these cases. Their simplified behavior is derived exactly from the fine-scale rule.

**The next algebraic generalization** is to make boundary response operators for dense, irregular subregions compose recursively with those delay and phase-mode structures. This requires preserving their boundary memory, resonant modes, and scattering phase. The existing `response_operator.py` is a finite-horizon proof of such a response; the present modules give it two exact scalable special cases.

## Relation to prior art

Degree-two contraction, event-driven wave propagation, spatial Fourier diagonalization, transfer matrices, and integer phase congruences have substantial mathematical precedent. Recursive waveguide scattering and the Redheffer star product are established approaches. The present result is an **executed integration with RBLC** and an exact measured computational reduction for certain structure classes; it is not a verified claim that these mathematical methods were invented here or that RBLC already beats state-of-the-art general wave solvers.

Relevant background:
- [Recursive finite element waveguide computation](https://arxiv.org/abs/0812.3581)
- [Wave propagation on networks: a system-theoretic approach](https://www.sciencedirect.com/science/article/abs/pii/S1474667016450329)
- [Waveguide composition via Redheffer star products](https://pmc.ncbi.nlm.nih.gov/articles/PMC10423277/)
