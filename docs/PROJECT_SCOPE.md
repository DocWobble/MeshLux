# MeshLux: reconstruction scope and stopping checkpoint

## Goal and reference authority

Decompile and rebuild classic Meshmixer, recreating its functionality in a native
Linux application. The installed original executable governs tool behavior,
parameters, selection semantics, previews, state transitions, persistence and
observable geometric results. Public algorithms can supply implementations;
they do not establish equivalence to the original application.

The owner-provided [acceptance anchors](ACCEPTANCE_ANCHORS.md) govern acceptance:
the complete iterative project must remain usable through editing, repair,
fabrication preparation, save/reopen and independently verified export. The same
release must withstand all six examiners. Isolated tool demonstrations, visual
similarity and a passing internal test suite do not establish completion.

## Current stopping checkpoint

The current application falls substantially short of the reconstruction goal.
Main retains the source baseline `f4083ae` plus this scope clarification. It has
partial native editing and persistence capabilities; it has not passed the full
original-application workflow or the combined adversarial examination. Reliable
CSG and Make Solid remain unfinished. Legacy `.mix` compatibility, broad sculpting
and many other original functions remain unsupported.

Unfinished Boolean work is preserved separately on
[`wip/adaptive-booleans-checkpoint`](https://github.com/DocWobble/MeshLux/tree/wip/adaptive-booleans-checkpoint)
at `f108b6b`. Its
[geometry handoff](https://github.com/DocWobble/MeshLux/blob/wip/adaptive-booleans-checkpoint/docs/GEOMETRY_CHECKPOINT.md)
records the failing rotated-box regression and limitations of earlier evidence.
This work is unmerged. Local experimental artifacts remain in
`build-adaptive-booleans-checkpoint/`; moving that directory leaves its old CMake
cache paths stale, so reproduction requires a fresh build directory.

## Priority when work resumes

Establish reliable basic CSG, then prioritize Make Solid as the owner requested.
Reconstruct actual operation behavior and validate independently inspectable
geometry, including preview/accept/cancel, undo, saved projects and exported results.
Continue toward the complete functionality and workflows specified by the anchors;
these priorities do not reduce the scope to two tools. UI work is subordinate to
functional reconstruction unless an interaction prevents the workflow.
