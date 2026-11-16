# Incomplete Boolean reconstruction checkpoint

The project goal is a decompile and rebuild of the installed classic Meshmixer,
recreating its functionality and workflows in a native Linux application. The
original executable is the reference authority. Full reconstruction remains
incomplete, and this branch contains unfinished geometry experiments.

The owner has prioritized functioning geometry over further UI work. Basic CSG
comes first, followed immediately by Make Solid as the highest-priority remaining
function. The complete workflow and six independent examinations in
ACCEPTANCE_ANCHORS.md remain the acceptance standard.

## Source checkpoint

- Branch `wip/adaptive-booleans-checkpoint` starts from main `f4083ae`.
- Experimental source adds surface BVH queries, patch classification, adaptive
  zippering, Boolean commands, UI previews and geometry regression cases.
- The last compiled configuration was Release, with the optional original-code
  tests and reference API probe enabled on this workstation.
- The current Boolean regression is failing. This branch is unmerged.

## Last observed result

The most recent `./build/boolean-test build/boolean-exports` run passed its sphere,
nested, disjoint, identical-input, cancellation and aligned-box checks before
failing the rotated-box case. Aligned-box union/intersection/difference reported
volumes 1.5, 0.5 and 0.5. The failure was reported as:

```
Adaptive Boolean refinement exhausted: Adaptive zipper did not converge;
remaining gap 0.016279 vertices 509/509 matched 1
```

The rotated fixture, operation calls and unchanged volume checks are in
`tests/boolean.cpp`. It uses target edge length 0.25, tolerance 0.001, five
refinement levels and 200 zipper iterations. The current full test suite has
never been observed green. The final failed run is retained at
`/home/director/.local/state/codex-output/run-vxc__x3g`.

Earlier intermediate revisions passed UI exercises and independent sphere/bunny
checks. Those receipts apply to those revisions only. The latest correspondence,
curve-guidance and motion changes require fresh validation after the failure is
resolved.

## Preserved local evidence

The experimental build and generated projects/exports are retained in
`build-adaptive-booleans-checkpoint/`. Its CMake cache still refers to its former
`build/` location. Use a fresh build directory to reproduce the branch.

Additional diagnostic artifacts remain under `analysis/samples/`, including
`zipper.csv`, `boolean-consumer.json`, `bunny-boolean-consumer.json`, cutter meshes
and exported differences. The CSV records a previous failed boundary trace.
The temporary `MESHLUX_BOOLEAN_DEBUG` environment hook writes a boundary trace on
zipper failure. These local artifacts are ignored by Git.

```sh
git switch wip/adaptive-booleans-checkpoint
cmake -S . -B build-wip-repro -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-wip-repro -j4
ctest --test-dir build-wip-repro --output-on-failure
```

## Unresolved geometry work

The first priority is to establish reliable CSG against original behavior and
independent geometric outputs. The rotated-box failure remains open. Source
inspection also found that zipper refinement currently sets smoothing alpha to
zero, so its interior relaxation is inactive. A change to enable smoothing was
considered and has not been implemented or validated.

The implementation accumulated correspondence, feature and corner-gap experiments.
Review them against the published method and observed failures before adding
further mechanisms. Preserve the failing cases and numerical checks while fixing
the underlying operation. Performance equivalence and original parameter/tool
semantics remain unverified. Original-executable API probes have timed out.

Once basic CSG functions reliably, implement and validate Make Solid. Continue
toward complete native Meshmixer functionality, persistence, interoperability and
real project workflows. Successful narrow tests remain bounded evidence within
that full reconstruction objective.
