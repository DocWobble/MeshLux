# Executable geometry: WGS1 wave-state interpreter

This adds a physical interpretation directly to the existing HRG2 representation. It does not create a separate volume, finite-element mesh, or per-site simulation state. The stored wave is an exact state-generating expression consisting of the HRG geometry, rectangular initial excitations (including point excitations), and a time horizon.

## Supported physical model

Let G be an axis-aligned generated integer cuboid with a finite set of occupancy flips. Its occupied sites are connected by unit-weight nearest-neighbor axial bonds. L_G is the graph Laplacian; missing bonds give the free graph boundary. The scalar displacement obeys the discrete wave recurrence

    u(t+1) = (2I - L_G/6) u(t) - u(t-1)
    u(-1) = 0

with initial u(0) specified by signed integer amplitude blocks, restricted to occupied sites. This is a scalar lattice wave, not a full vector elasticity, continuum acoustic, or fluid model. The spectral range of L_G is [0,12]; the step coefficient 1/6 is within the stable wave CFL range (the constant mode may grow linearly given the specified initial conditions).

Store scaled values v(t)=6^t u(t), so all computation uses exact integer arithmetic:

    v(t+1) = M_G v(t) - 36 v(t-1), M_G=12I-L_G.

## Direct interpretation

For the generated cuboid, M_0 is the Kronecker sum of three one-dimensional matrices 4I-L_path. The corresponding infinite-line power kernel is binomial(2m,m+displacement). Half-grid reflection produces exact finite-path boundary kernels, including singleton dimensions. Prefix sums evaluate uniform interval excitations without enumerating their sites. Multinomial convolution gives the cuboid's power kernels; the wave kernel follows from

    K_t = sum_{j=0..floor(t/2)} (-36)^j binomial(t-j,j) M_0^(t-2j).

The original body and each added site are embedded in one reference graph; added sites begin isolated. A changed bond e has incidence vector b_e = delta_a - delta_b. The difference between the two interaction operators is

    M_G = M_0 + sum_e sigma_e b_e b_e^T

where sigma=+1 for removal and -1 for addition. Removed sites become isolated ghosts, initialized at zero and excluded from observations. Added sites receive the appropriate initial amplitude. Both are determined from the HRG2 planar residual, not a second geometry file.

The exact response satisfies

    v(t) = K_t v(0) + sum_e sigma_e sum_{s=0..t-1} K_(t-1-s) b_e w_e(s)
    w_e(s) = b_e^T v(s).

Project this equation onto the changed bonds, evaluate their small causal recurrence, and use the same expression for any requested probe. All repeated separable kernels are cached. No full cuboid grid is allocated or traversed by this interpreter. Computational cost depends on horizon, probe count, source count and changed bonds, not directly on cuboid volume. A request to enumerate the full field still has output-size cost. Sparse corrections may become expensive for many changes, and arbitrary symbolic CSG, general initial fields, material heterogeneity, vector waves and nonlinear coupled dynamics are outside this implementation.

## Use

    import {WaveState} from './wave_state.mjs';
    import {compile} from './hybrid_geometry.mjs';

    const {volume} = compile(occupiedPoints);
    const wave = new WaveState(volume, [
      {region:[0,16,0,32,0,32], amplitude:1n}
    ], 36);
    const trace = wave.trace([15,14,15]); // exact scaled integers
    const value = wave.at([15,14,15], 36); // numerator, denominator = 6^36
    const recovered = WaveState.decode(wave.encode());

The sample(q,r,h,t) method uses the existing planar lift directly. An edit returns a new HRG geometry; construct the new WaveState using the same excitations to evaluate the altered body. This implementation does not incrementally reuse caches across edits. It currently accepts one box base and at most 64 changed sites / 96 changed bonds, 64 excitation blocks, and horizon 0..192. It rejects unsupported geometry rather than silently approximating it.

WGS1 binary: ASCII magic, unsigned LEB128 HRG2 payload length, HRG payload, unsigned horizon and source count, then each excitation's six signed ZigZag LEB128 bounds and signed integer amplitude. The wave expression is exact under its specified dynamics; it stores initial conditions and the evaluator instructions, not a separately materialized full trajectory. Cached kernel and correction histories are regenerated on decode.

## Evidence

Run node test_wave_state.mjs. The test constructs an independent explicit nearest-neighbor recurrence and checks full site/time histories on 32 randomized small bodies, including singleton dimensions, attached and removed cells, overlapping sources and boundary reflections. It verifies 32 serialized round trips.

The larger benchmark uses a box with two missing sites and an attached site. Its geometry is automatically inferred from the supplied occupied point set by the existing hybrid compiler, not supplied to the physical interpreter as an analytical construction. Eight traces over 37 time indices agree exactly. A second independently evaluated Float64 stencil agrees to approximately 1.71e-13 absolute error. The test records geometry import time separately from physical evaluation time.

The huge case has 10^18-1 occupied sites, a half-volume excitation of 5*10^17 sites, and a missing voxel near the excitation boundary. Four traces over 25 time indices are checked against an independently instantiated 80*32*32 causal crop, with physical boundaries preserved and artificial boundaries farther away than the propagation horizon. This verifies the sampled values, not an expanded full field.

Results in wave_state_results.json were measured in a JS runtime executing the source and reference. Time comparisons are single-run, selected-probe workload measurements; the explicit stencil calculates the whole reference field, not merely selected probe values. This is an actual advantage of output-sensitive evaluation but not a comparison against optimized analytic or spectral solvers. A full snapshot has different output requirements. The wave interpreter does not claim its algebraic approach or the use of phi to be uniquely responsible for every measured advantage.

## Significance

The discrete occupancy representation and the wave interpreter now share the actual object and exception data. The wave is a queryable exact expression, not an array of values that must be advanced in lockstep throughout the domain. The core integration is executable for the supported scalar wave problem, and its scale separation comes from mathematical structure, not lower spatial resolution. General coupled physical systems are not implemented.
