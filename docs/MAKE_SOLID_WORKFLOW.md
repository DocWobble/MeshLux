# Make Solid workflow status

The objective is a functional, usable native reconstruction of the original
Make Solid pipeline. Routine-level comparisons support the work; acceptance
requires operating the application and inspecting its saved outputs.

## Working native workflow

`meshmixer-linux --solid-workflow INPUT DIRECTORY` operates the actual dialog:
import two objects, hide the unrelated object, preview/cancel Fast, revise and
accept Sharp, preserve source/unrelated objects, undo/redo, save/reopen/export,
then revisit the intermediate and create an Accurate offset variant. It writes
projects, STLs, a workspace image and an observed-success receipt.
The initial Fast preview relies on automatic computation when the tool opens.
A separate process can reopen/export the saved result using
`--check-solid-asset-project PROJECT OUTPUT`.

The installed bunny completed this workflow. Independent inspection of Sharp
and reopened exports found 5,847 vertices, 11,690 faces, one watertight
consistently wound component, volume 27589.81641891111. The Accurate offset
variant had 2,816 vertices, 5,628 faces, one watertight consistently wound
component, volume 28523.899112600066. These are native workflow results, not
a matched-settings comparison with the original. The fixture imports and
repairs the installed bunny's existing openings.

## Reference-driven failure: curved tear

A copy of the installed bunny with 100 nearby faces removed fails in native
Make Solid before extraction: `Boundary exceeds the planarity tolerance`.
The public generated `tests/fixtures/curved-opening.obj` also preserves a
simple nonplanar-rim reproduction without distributing the proprietary asset.

The actual original application was launched with the same damaged-bunny file.
Its crash-report popup was kept open and defocused, as directed. The main
application remained responsive. Through the GUI: Edit → Make Solid opens in
Fast mode with accuracy/density 128/128 and generates a preview immediately;
it closes this tear. Accept preserves/hides the input and creates a selected
solid object. OBJ export was written and independently inspected:
40,465 vertices, 80,926 faces, one watertight consistently wound component,
volume 27562.942061874495. Native CLI with the same input and Fast 128/128
fails with the planarity error.
[Hashed input/output evidence and measurements](evidence/original-curved-tear-2026-11-20.json).

A projected-boundary repair was briefly tried in native code. The owner
correctly rejected an improvised substitute for following the original. That
experiment was removed before commit. Its successful outputs are not acceptance
evidence for this reconstruction. The current implementation retains the
original failure until the reference behavior is reconstructed.

## Current implementation change

The native dialog now follows the observed original startup behavior: Fast,
128/128, automatic first preview. This does not imply that every original
parameter range, control or later auto-update behavior has been established.

## Next required outcome

Reproduce the original boundary preparation for this exact curved tear, then
repeat the same full workflow and independently inspect the native export at
matching settings. Investigate algorithms only as needed to resolve that
observed mismatch. Preserve cancellation, source integrity and project/export
state throughout. Edge-cull handoff and broader damaged-input cases remain open.
