# Lozenge Lift Laboratory

An isolated geometry experiment for MeshLux: project the square boundary faces of cubical solids into a triangular / lozenge grid, then reconstruct their 3D coordinates from projected faces, explicit edge-gluing connectivity, and a single depth anchor per connected surface component.

## Run

- Open **[lozenge_lift_lab.html](./lozenge_lift_lab.html)** in a modern browser. It is a self-contained, dependency-free HTML demonstration with embedded example data.
- Run `python3 lozenge_lift_proof.py` for exhaustive 2×2×2 configurations, randomized small-volume checks, and sample solids.

## Interactive demonstration

Switch between the two cubes with exactly overlapping projections, voxel sphere, torus-like solid, hollow box, and solid cube. Drag the 3D views to rotate. Toggle the planar views between lozenge orientations, overlap, connected components and depth. Play the lifted reconstruction step-by-step.

## What this proves

The triangular projection `(q,r)=(x-z,y-z)` plus face orientation and *correctly supplied* edge-gluing connectivity determines the coordinates of a connected cubical surface up to one diagonal translation. Depth is recovered by propagation from one anchor per connected surface.

## What it does **not** yet prove

- This is **not** a compressed Boolean lozenge codec. The HTML embeds the example face records and explicit connections.
- A compact recursive triangle-routing grammar to replace explicit edge connections is still future work.
- It does not encode arbitrary floating-point meshes losslessly, nor demonstrate compression-rate improvements.
- Nothing in this directory is integrated into the native C++/Qt MeshLux build.

The prototypes are deliberately isolated until the geometric representation and codec can be tested independently.
