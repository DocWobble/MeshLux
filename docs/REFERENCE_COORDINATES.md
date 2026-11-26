# Coordinate conventions in reference captures

The isolated original import dialog had **Flip Z Y on Import/Export enabled**
when the centred cube and earlier Plane Cut captures were made
([enabled checkbox](evidence/align-original/flip-on-import-dialog.png)). During Align
reference work on November 26, the checkbox was observed directly. It was then
disabled for the deliberately non-centred 4×6×8 box
([disabled checkbox](evidence/align-original/flip-off-import-dialog.png)). Its original import/export
bounds are (5,8,9) to (9,14,17). These explicit settings must accompany geometric
comparison claims; equivalent OBJ coordinates do not establish equal internal
world axes when the original applies conversions at both file boundaries.

The earlier Plane Cut result retaining exported positive Z remains an observed
artifact result. The native Z default matches that exported-coordinate exercise.
It does **not** independently establish original GUI internal-axis/default parity.
The first Align cube captures similarly compare exported coordinates. Their native
replays explicitly choose Source Up Z. The later no-conversion box uses Source Up Y
and World Origin / Y-up, producing the observed original base alignment.

The native application currently imports/exports its XYZ coordinates directly.
It does not expose the original Flip Z Y preference. Align's Source Up Axis is a
local tool setting, not an implementation of that global file-boundary conversion.
The original preference, native world/view conventions and controls across all
affected tools still need a coherent end-to-end comparison and implementation.
Until then, tests must name the coordinate basis they compare. Do not generalize
an exported half-space result into a claim that every world-axis control matches.

The failed attempt to open an OBJ using the original project-only Open command
was rejected by the original. The subsequent Import → Replace path loaded the box
with conversion disabled. The original centred-cube `baseline.mix` remains saved
locally; its analytic exported geometry and all committed fixtures remain intact.
