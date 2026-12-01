# Executable geometric fields (EGS1)

A shared, executable **current-state** representation for geometry, waves and fluid populations. This complements WGS1 (analytic probe evaluator). EGS1 advances an entire represented field, not just a point query and not an initial-condition replay script.

## Representation

Use the existing planar-depth addresses (q,r,h)=(x-z,y-z,z), with physical Cartesian directions lifted as (dx-dz,dy-dz,dz). A periodic 2^d cube in these coordinates is a skew periodic physical domain. Each field is a recursively partitioned 8-child DAG with interned scalar leaves and identical child tuples. A uniform leaf means that value at every descendant address. Repeated motifs are shared without expansion. This is a dyadic field grammar, not the old triangular subdivision or Fibonacci split grammar; the common interface is the exact spatial address and occupancy semantics.

One arena holds the occupancy root and all evolving state roots. Transport is a recursive pull-shift: the result of shifting two neighboring motifs is cached by their identities, axis, direction (implicit per call), and depth. Pointwise operations recurse over tuples of field roots and evaluate each distinct tuple once per call. Nonlinear local operations are supported; they need not be linear response kernels. The field is not replaced by a coarser grid. Distinct values are retained as distinct leaves.

An HRG occupied volume can supply a motif through fromHybrid(); it currently samples a bounded motif (depth <=7), then repeat() composes it without enumerating copies. This does not automatically discover repeated motifs across arbitrary HRG shapes. Exact coordinate conversion is inherited from HRG; implicit phi scalars are used by HRG, not required by the EGS field arithmetic.

## Dynamics

Two laws share the same shift/map algebra and geometry root:

* Scalar lattice wave: v(t+1)=(12I-L_G)v(t)-36v(t-1), where v(t)=6^t u(t) as in WGS1. BigInt arithmetic. A blocked neighbor removes the corresponding bond. Two current roots are sufficient to resume.
* Isothermal D3Q19 lattice Boltzmann BGK fluid: 19 binary64 populations; local density and velocity moments, equilibrium, collision at omega=1.1 in the benchmark, then streaming along lifted velocity directions. Halfway bounceback at solid boundaries (stationary wall). No external forcing or moving-wall coupling in this version. The 19 population roots are the current fluid state. This is a conventional discrete low-Mach fluid model executed via shared motifs, not a new continuum fluid law.

The physical laws are still explicit and model-specific. The shared representation and evaluator eliminate duplicated spatial work when state patterns match. Arbitrary irregular nonlinear fields can lose sharing and become expensive. The arena retains interned historical nodes; memory use is not equal to the serialized live-state size. Long-run garbage collection and bounded memory are not implemented.

## Use

    import {FieldArena, ExecutableState, fromHybrid, equilibrium} from './executable_field.mjs';
    import {compile} from './hybrid_geometry.mjs';

    // occupiedPoints supplied in Cartesian coordinates, integer samples
    const {volume} = compile(occupiedPoints);
    const a = new FieldArena(3);
    const mask = fromHybrid(a, volume);
    const initial = a.edit(a.Z, [1,1,1], 1n); // choose an occupied lattice address
    let state = new ExecutableState(a, "wave", [mask,initial,a.Z]);
    state = state.advance(5);
    state = ExecutableState.decode(state.encode());
    state = state.edit([3,4,5], false).advance(1);
    console.log(state.at([2,2,2])); // mask, current scaled wave, previous wave

Fluid initialization uses 19 equilibrium population fields masked to occupied cells; see test_executable_field.mjs. Geometry edits are explicit state changes, not a conservative moving-solid fluid coupling law.

EGS1 stream: ASCII header, model byte (0 wave,1 fluid), little-endian uint32 time and binary64 omega, then EGF1 shared field DAG. EGF1: magic, depth byte, unsigned LEB128 node count, child-before-parent records, root count and ordered root indices. Tags: 0 binary64 leaf, 1 ZigZag BigInt leaf, 2 eight unsigned child IDs, 3 ZigZag safe-integer number leaf. Live state and model metadata are sufficient to continue; no time history or original excitation is stored. Experimental decoder is not hardened for hostile input.

## Reproducible results

    node test_executable_field.mjs

Recorded in executable_field_results.json. Input HRG compiler receives 383 Cartesian occupied sites for a channel motif with an obstacle. The motif is deliberately repeated. A single unique removed cell breaks the symmetry of the whole domain. Initial wave and fluid populations vary across the motif. Full dense reference is an independent explicit per-site update; wave reference uses exactly representable integer values for this short horizon. Fluid reference independently evaluates the same BGK equations in binary64.

| Model / domain | Steps | Compressed advance | Dense reference advance | Serialized current state |
|---|---:|---:|---:|---:|
| wave 64^3 | 5 | 53 ms | 1386 ms | 7901 B |
| fluid 64^3 | 3 | 308 ms | 9440 ms | 116694 B |
| wave 1024^3 | 5 | 62 ms | not run | 8256 B |
| fluid 1024^3 | 3 | 365 ms | not run | 119359 B |

Every site and state component on 64^3 was checked after serialization and decoding, with zero observed discrepancy. Fluid mass relative discrepancy before/after advancement was zero at the measured precision. Decode/resume agrees with direct continuation at 100 selected addresses. Billion-site cases advance the entire shared DAG, including the unique defect; causal-region and far-motif checks cover 40,740 wave and 402,320 fluid scalar values, respectively. No billion-site dense reference was instantiated.

These are single-run same-JS-runtime timings, excluding input compilation, serialization, and verification. Dense stencil is a straightforward explicit implementation, not an optimized C++/SIMD/GPU baseline; its memory column is the raw mask and field arrays, not actual peak allocation. The 1024^3 raw fluid footprint would be 164,282,499,072 bytes (153 GiB). Current serialized state is 119,359 bytes; this comparison is not a measured RAM ratio. Only three fluid steps and five wave steps were tested. The runtime advantage comes from deliberate repeated structure and exact state sharing, not a guarantee for arbitrary geometry or turbulent flow. Full snapshot export must still pay output-size cost.

This is the first common current-state evolution implementation for both wave and nonlinear fluid laws in these experiments. It does not establish universal numerical-solver superiority, unique novelty, fluid-structure interaction, or arbitrary-scale physics. It does establish exact motif-sharing evolution of the supported discrete models with a nonperiodic localized geometric exception.
