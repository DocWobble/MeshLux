#!/usr/bin/env python3
"""Inspect actual sculpt workflow exports with Trimesh; never repair geometry."""
import argparse
import hashlib
import json
from pathlib import Path

import numpy as np
import trimesh


def inspect(path):
    mesh = trimesh.load(path, process=False, force="mesh")
    # STL duplicates facet corners: merge only bit-identical coordinates.
    vertices, inverse = np.unique(mesh.vertices, axis=0, return_inverse=True)
    mesh = trimesh.Trimesh(vertices, inverse[mesh.faces], process=False)
    assert np.isfinite(mesh.vertices).all()
    assert np.all(mesh.area_faces > 0)
    return mesh, {
        "path": str(path),
        "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
        "vertices": len(mesh.vertices),
        "faces": len(mesh.faces),
        "components": len(trimesh.graph.connected_components(
            mesh.face_adjacency, nodes=np.arange(len(mesh.faces)), engine="scipy")),
        "watertight": bool(mesh.is_watertight),
        "consistent_winding": bool(mesh.is_winding_consistent),
        "euler_number": int(mesh.euler_number),
        "volume": float(mesh.volume),
        "bounds": mesh.bounds.tolist(),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directories", nargs="+", type=Path)
    parser.add_argument("--receipt", required=True, type=Path)
    args = parser.parse_args()
    reports = []
    for directory in args.directories:
        meshes, artifacts = {}, {}
        for name in ("source", "sculpt", "repaired", "continued-cut"):
            meshes[name], artifacts[name] = inspect(directory / (name + ".stl"))
        source, sculpt = meshes["source"], meshes["sculpt"]
        assert len(source.faces) == len(sculpt.faces)
        assert source.euler_number == sculpt.euler_number
        assert source.is_watertight == sculpt.is_watertight
        assert sculpt.is_winding_consistent
        assert artifacts["source"]["components"] == artifacts["sculpt"]["components"]
        differences = np.linalg.norm(source.triangles - sculpt.triangles, axis=2)
        assert differences.max() > 0
        # A local brush must leave some source triangles entirely untouched.
        assert np.any(np.all(differences == 0, axis=1))
        for name in ("repaired", "continued-cut"):
            assert meshes[name].is_watertight and meshes[name].is_winding_consistent
            assert meshes[name].volume > 0
            assert artifacts[name]["components"] == 1
        repaired, cut = meshes["repaired"], meshes["continued-cut"]
        assert cut.volume < repaired.volume
        assert cut.bounds[1, 0] <= repaired.bounds[:, 0].mean() + 1e-3
        expected = (directory / "sculpt.stl").read_bytes()
        assert (directory / "reopened.stl").read_bytes() == expected
        assert (directory / "fresh-process.stl").read_bytes() == expected
        reports.append({
            "directory": str(directory), "artifacts": artifacts,
            "maximum_corner_displacement": float(differences.max()),
            "changed_faces": int(np.any(differences > 0, axis=1).sum()),
            "fresh_process_bytes_identical": True,
        })
    result = {"consumer": "trimesh " + trimesh.__version__,
              "scope": "Native sculpt, repair, exported Boolean continuation and reopening; no original brush parity or global self-intersection certification.",
              "workflows": reports}
    args.receipt.write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
