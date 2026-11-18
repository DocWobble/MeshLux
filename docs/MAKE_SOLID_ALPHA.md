> Historical proxy documentation: the current Make Solid backend has been
> replaced with recovered original field/extraction stages. See
> [current recovery status](MAKE_SOLID_RECOVERY.md#production-integration--2026-11-18)
> for verified scope, numerical departures and remaining failures.

# Experimental solidification proxy

**This implementation does not recreate Meshmixer's actual Make Solid mathematics.**
Its winding field and Manifold extraction are an experimental substitution. See
[direct mathematical recovery](MAKE_SOLID_RECOVERY.md) for the corrected work.

MeshLux's full goal remains native reconstruction of Meshmixer's functionality.
This implementation supports an initial Accurate-mode workflow; it does not
establish full Make Solid parity or satisfy the complete acceptance anchors.

## Reference contract and limits

The installed executable's embedded tool help identifies Make Solid as producing
a watertight mesh, with Solid Accuracy and Mesh Density controls, signed Offset
Distance in Accurate mode, Update for preview and Accept for commit. Its parameter
strings additionally identify Blocky/Fast/Sharp Edge Preserve modes, minimum
thickness, color transfer, boundary closing and repair options. Those additional
modes/options are not implemented here and are not presented as functioning controls.
The embedded evidence remains local in `analysis/strings-ascii.txt`, around lines
30390 and 36117. It has not established numeric parameter equivalence by itself.

The UI exposes Solid Accuracy and Mesh Density as independent resolution counts
(8–128), plus world-space signed offset. These alpha ranges/scales are engineering
choices; installed-version parameter scaling and original UI interaction parity
still require direct comparison.

## Geometry

The native kernel evaluates generalized winding numbers for oriented triangle
soups. Leaf contributions use triangle solid angles; distant BVH nodes use a
first-order oriented-area approximation. Samples near the winding threshold are
resolved with exact solid angles. This is an initial hierarchical winding
implementation, not a claim to reproduce all expansions or error guarantees of
Fast Winding Numbers. The algorithm reference sheet links the published winding
and implicit-modeling methods.

Winding classification signs nearest-surface distances on a cached accuracy grid.
Mesh Density independently controls body-centered-cubic isosurface extraction
through the pinned native Manifold library. Offset shifts the distance level;
positive expands and negative insets. The original document mesh is immutable.
Openings are closed by the inferred winding field; intentional openings can also
be closed. Inconsistent face orientations, thin features below the sampling
resolution and large holes remain limitations requiring inspection.

Double-to-float conversion is handled at the document's coordinate precision.
The output is exactly welded before validation so the kernel checks the topology
an STL consumer will reconstruct, rather than relying on distinct vertex IDs at
identical positions. Up to three deterministic extraction-grid phases evaluate
the same cached field to avoid critical sampling coincidences. Invalid outputs
are rejected without committing. Cancellation is checked during field sampling,
extraction evaluation and conversion. Field/extraction sample and triangle budgets
are enforced; they do not bound every internal allocation in the extraction library.

## Workflow and verification

Edit → Make Solid supports Update, parameter invalidation, preview navigation,
Accept, Cancel and geometry undo/redo. Results retain object identity and world
position; selected faces are cleared because the surface is replaced. Projects
save and reopen editable geometry, and exported STL/OBJ contain the new surface.
The Edit rail now opens the editing menu so the operation is discoverable.

Native cases cover a missing cube side, closed-cube dimensions, positive/negative
offsets, output density, overlapping shells, disconnected components, cancellation,
budgets and passing the result to CSG. GUI exercises cover transformed source
geometry, a hidden unrelated object, cancellation, stale-preview invalidation,
commit, undo/redo, persistence and returning to an earlier damaged project to make
an alternative result. A separate process reopens and byte-compares the export.

The bundled scanned bunny also exposed a real serialization failure: a nominally
closed in-memory surface contained coincident vertices that became nonmanifold
when reimported. Exact-position validation and extraction retries address this
case. The source asset remains local, outside Git and binary distributions.
Independent Trimesh and ADMesh receipts are generated under the build directory;
these checks are not comparisons with the original Make Solid implementation.

CLI:

```sh
./build/meshmixer-core make-solid input.obj solid.stl 64 64 0
# ACCURACY, DENSITY, optional signed OFFSET; STL and OBJ supported.
```
