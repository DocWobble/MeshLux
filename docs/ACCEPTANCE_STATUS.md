# Acceptance evidence and open work

The owner-supplied Functional Usage Procedure and Six Hostile Examiners are
preserved verbatim in ACCEPTANCE_ANCHORS.md. They govern practical replacement
acceptance. Material failures found during independent use remain relevant even
when existing tests pass. The complete workflow and the combined examination
are pending. Native surface-editing tests now exercise weld, face selection,
smoothing, erasure, undo/redo, project persistence and export. These are bounded
development exercises using a tetrahedron and a grid. Original interaction parity
and independently chosen realistic-project coverage remain pending.

## Observed development evidence

The native Qt workspace has been compiled, rendered on the desktop and inspected.
An automated UI exercise imports/exports a tetrahedron, drags the camera, toggles
wireframe and visibility, deletes/restores an object and inserts a sphere. The
export matches the standalone native converter byte-for-byte. Eight original-code
differential tests cover selected storage, construction, topology and STL paths.
The native build and UI workflow run in GitHub CI.
These observations establish the scope of those exercises. Transform preview accept/cancel, object undo/redo, project persistence, independent
process reopen, and export of transformed coordinates are also exercised. Reference sessions
against the original application's complete project workflow have yet to be recorded.

## Functional usage coverage

| Owner session | Current observed implementation | Work still requiring implementation or reference evidence |
| --- | --- | --- |
| 1. Workspace | Qt viewport, orbit/pan/zoom/frame, binary STL import, object picking/list, visibility, rename, native sphere, object transforms | Reference interaction parity, standard viewpoints and complete spatial assembly |
| 2. Diagnose | Per-object counts, boundary and nonmanifold edge counts | Region-associated Inspector results, component diagnosis, thin-region and dimensional analysis |
| 3. Local editing | Face painting/subtraction, edge-connected selection, grow/shrink/invert, region smoothing preview/cancel, face erasure and geometry undo/redo | Original selection/tool parity, brush selection, sculpting, further local operations and realistic project coverage |
| 4. Restructure | Multiple objects, object deletion/insertion, translation/rotation/uniform scale with preview and cancel | Align/duplicate/separate/join, CSG, cuts, offsets, extrusions, bridging, integrated remeshing |
| 5. Sculpt | View navigation during object management | Brushes, proportional changes, transition refinement and mode/selection integrity |
| 6. Fabricate | Native exported tetrahedron independently inspected with ADMesh | Integrated repair, dimensions/thickness, hollowing, escape holes, supports and printing environment |
| 7. State | Object/geometry undo/redo, Transform and Smooth cancellation, atomic MeshLux save/reopen preserving object/view state | Persistent history, legacy project compatibility and substantial accumulated-state recovery |
| 8. Export | Binary STL through recovered code, limited fixture roundtrips | Finished edited-assembly interchange, other applicable formats, independent dimensions/topology/fabrication checks |
| 9. Revisit | Intermediate save/reopen and alternate transform version exercised | Substantial multi-tool redesign and independently validated finished outputs |

## Combined examination

All six independent examinations are pending. A common distributable release
candidate is still required. Current gaps include practical tool completeness,
geometry-operation robustness, clean-environment installation/removal, production
fabrication workflows, sustained reliability/performance and distribution provenance.

The Qt viewport currently uses orthographic projection and depth-sorted triangles.
Intersecting geometry can be displayed incorrectly. Scene transforms now export baked coordinates. Reference transform/selection/smoothing parity and further
geometry editing remain unfinished. No production performance equivalence has been
measured.

The private repository release contains original Autodesk reference binaries and
research artifacts. Its uploaded assets are checksum-pinned. Distribution rights
for original proprietary material and reconstructed implementation components
have yet to be established for a public application release. Third-party dependency
attribution, license review and a native distributable inventory remain pending.
The published algorithm references establish technical descriptions. Code and asset
licenses need their own provenance records when components are incorporated.

## Recording real workflow evidence

For each uninterrupted original/rebuilt project run, preserve the input asset
identities and hashes, application builds, actual parameter choices, accepted and
cancelled operations, saved intermediate projects, exported geometry, interaction
recordings and independent consumer results. Report numerical differences with
properties relevant to the performed operation. Record discovered failures and
follow them across subsequent operations and reopen cycles.

Examiner-selected cases and findings belong alongside this evidence. Acceptance
continues to depend on the owner's complete workflow and all six independent
judgments, including findings outside this development table.
