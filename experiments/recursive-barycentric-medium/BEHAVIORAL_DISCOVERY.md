# Behavior-first geometry: exact quotients and discovered all-time operators

## The governing change

The geometry does not merely determine the coordinates of the wave ports. It can determine that some internal ports are **behaviorally indistinguishable to their environment**. Such ports can be represented by one collective degree of freedom without changing the exterior response.

The compiler makes this decision from the **actual six-port scattering graph**, with no handcrafted "cube", "loop", "resonator", or "organ" recognition rule. It discovers input-compatible equitable classes of elementary wave states and compiles their collective dynamics using exact rational arithmetic.

### A geometric equivalence relation

For a region, let `x[t+1] = A x[t] + B u[t]`, `y[t] = C x[t] + D u[t]`. A geometrically inferred partition of internal incoming ports gives a zero-one embedding `P` with one `1` in each row. The compiler only accepts a partition when it certifies **exactly**:

```
A P = P Abar
B   = P Bbar
Cbar = C P
Dbar = D
```

Therefore, starting from zero internal state (or any synchronized state in `im(P)`), the full and reduced networks produce identical external responses for **every possible boundary input and every future timestep**. This is an algebraic identity, not a finite-horizon fit.

The compiler starts with the port's boundary-input coupling `B`, then repeatedly splits candidate classes until every member has identical total coupling into every class. All coefficients are `fractions.Fraction`. A failed certificate rejects the quotient.

This reduction is **not a guarantee of a globally smallest possible realization**: general linear combinations of states can compress further than equal-value classes. In fact, the exact minimal number of independently observable, reachable states is the rank of the input/output Hankel operator (McMillan degree). That generalization is a further search target. Equitable partitions and minimal realization are established mathematics; this implementation brings those operations to the RBLC geometric wave medium.

### Energy conservation at the higher scale

If a class contains `m` microscopically identical amplitudes `a`, the correct physical wave energy is `m*a²`, not `a²`. The quotient stores the class amplitude; it may alternatively use `sqrt(m)*a` to obtain an orthonormal macroscopic state.

The resulting finite junction scattering operator in the energy-normalized coordinates remains orthogonal when the original wave network is orthogonal. Its conservation behavior is inherited from the underlying geometry, not programmed as an independent macroscopic law.

### Empirical and exact results

A cubical lattice resonator with four equal branches and one boundary connection gives:

- **512 internal directed wave-port states**, inferred from six-direction occupancy and adjacency.
- **128 exact collective states**, with **384 states eliminated**.
- Exact `Fraction` coefficient identities `AP=PĀ` and `B=P B̄`, plus matching outputs.
- A 4,096-step one-port impulse experiment agreed with full sparse evolution to **8.9e-16** maximum error.
- In one measured local Python run, sparse full evolution took **1,228 ms** versus **331 ms** for sparse collective evolution (**3.71×** faster); compilation took **134 ms**. This does not establish a generic speedup for irregular networks.

See `behavioral_quotient_benchmark.json` for machine-readable measurements and `benchmark_behavioral_quotient.py` for reproduction.

## The next, more consequential operation: discover the operator itself

`geometric_transfer_discovery.py` derives an **all-time exact rational boundary transfer** from the same compiled geometry, without being told the shape class.

The procedure:

1. Build the exact equitable quotient from the geometric scattering network.
2. Generate its scalar impulse coefficients using exact rational arithmetic.
3. Find a minimal linear recurrence of the strictly proper response via rational Berlekamp–Massey.
4. Construct the rational generating function `H(z)=P(z)/Q(z)` from the recurrence.
5. **Certify the recurrence for all future timesteps**: if the quotient has `N` internal states, verify the recurrence over `N` successive post-startup outputs. Cayley–Hamilton then guarantees every subsequent residual vanishes, because those residuals are iterates of an `N`-dimensional linear system.

For a four-branch resonator with branch length 64, the program discovered:

```
H(z) = (z^128 - 3/5) / (1 - (3/5) z^128)
```

**It was not given this expression, the delay, or the location of the resonator.** The function describes reflections and all future internal echoes. Its numerator and denominator each contain just two nonzero coefficients; the original system has 512 elementary wave-port states.

The same program also passed an **asymmetric three-dimensional branch geometry** with four unequal path lengths. Its discovered rational operator is more complex, yet its all-time recurrence certificate remains exact. The model and independent input/output evolution agree at tested complex frequencies.

This demonstration unifies three previously separate operations: geometric state aggregation, memory of propagation delays, and exact discovery of collective dynamics. The point is not the closed-form star response itself, which follows from standard scattering theory. The point is that the compiler **finds the response without being programmed to recognize that shape**.

## Important computational limits

- A compact rational expression does **not** mean arbitrary input streams can be processed with no history. A delay of 128 samples may still require 128 samples of memory for real-time filtering.
- The scalar discovery implementation currently supports **one accessible external port**. Multiport systems require matrix-valued realization/recurrence and exact rational matrix composition.
- Unlike the geometric occupancy codec, a behavioral quotient is intentionally *not injective* on arbitrary internal states. Inaccessible antisymmetric modes are discarded. Exact reconstruction of those hidden states still requires finer geometry or additional state.
- Dynamical changes to the geometry invalidate affected coefficients. Local updates and reuse of unaffected quotients need to be implemented.
- The wave physics remains the discrete orthogonal network model, not an independently validated continuum wave or Navier–Stokes solver.
- Symmetry and input/output observability explain the savings. Most irregular networks do not admit an equally small equitable quotient.

## Run

```sh
python3 geometric_behavioral_quotient.py
python3 geometric_transfer_discovery.py
python3 benchmark_behavioral_quotient.py
python3 -m unittest test_geometric_behavioral_quotient test_geometric_transfer_discovery -v
```

## The mathematical target

The strongest result to pursue is a **geometric compiler of distinguishability**: a universal process that decides which microstates can affect a region's externally relevant behavior, assembles the smallest required effective operator, and composes those operators across the recursive geometric hierarchy. The equitable quotient and rational discovery are the first two actual implementations of that principle, not proof of universal superiority.
