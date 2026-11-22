#!/usr/bin/env python3
"""Inspect hollow/escape-hole exports without repairing their geometry."""
import argparse
import hashlib
import json
from pathlib import Path

import numpy as np
import trimesh


def load(path):
    raw = trimesh.load(path, process=False, force="mesh")
    vertices, inverse = np.unique(raw.vertices, axis=0, return_inverse=True)
    mesh = trimesh.Trimesh(vertices, inverse[raw.faces], process=False)
    assert np.isfinite(mesh.vertices).all() and np.all(mesh.area_faces > 0)
    assert mesh.is_watertight and mesh.is_winding_consistent and mesh.volume > 0
    groups = trimesh.graph.connected_components(
        mesh.face_adjacency, nodes=np.arange(len(mesh.faces)), engine="scipy")
    return mesh, groups, {
        "path": str(path), "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
        "vertices": len(vertices), "faces": len(mesh.faces),
        "surface_components": len(groups), "watertight": bool(mesh.is_watertight),
        "consistent_winding": bool(mesh.is_winding_consistent),
        "volume": float(mesh.volume), "bounds": mesh.bounds.tolist(),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("--receipt", type=Path, required=True)
    args = parser.parse_args()
    box = args.build / "hollow-exports"
    source, _, source_info = load(box / "source.stl")
    sealed, groups, sealed_info = load(box / "sealed.stl")
    drained, drain_groups, drained_info = load(box / "drained.stl")
    assert len(groups) == 2 and len(drain_groups) == 1
    assert np.allclose(source.bounds, sealed.bounds, rtol=0, atol=1e-5)
    assert drained.volume < sealed.volume < source.volume
    assert not sealed.contains([[10, 10, 10]])[0]
    assert sealed.contains([[1, 10, 10]])[0]
    assert not drained.contains([[10, 10, 19]])[0]
    assert drained.contains([[13, 10, 19]])[0]
    # Extract components without using split/submesh, which may fill holes.
    components = []
    for group in groups:
        faces = sealed.faces[group]
        used, inverse = np.unique(faces, return_inverse=True)
        components.append(trimesh.Trimesh(sealed.vertices[used], inverse.reshape((-1, 3)), process=False))
    inner = min(components, key=lambda mesh: abs(mesh.volume))
    samples = np.vstack((inner.vertices, inner.triangles_center))
    _, distances, _ = trimesh.proximity.closest_point(source, samples)
    assert distances.min() > 1.7 and distances.max() < 2.5
    # A ray through the drain has no top-wall intersections, only bottom wall.
    hits, _, _ = drained.ray.intersects_location([[10, 10, 25]], [[0, 0, -1]])
    assert len(hits) == 2 and np.all(hits[:, 2] < 3)
    result = {
        "consumer": "trimesh " + trimesh.__version__,
        "scope": "Observed native hollow/escape geometry, box point/ray classification and sampled wall distance; not universal minimum-thickness or printability certification.",
        "box": {"source": source_info, "sealed": sealed_info, "drained": drained_info,
                "nominal_wall": 2, "sampled_inner_distance_min": float(distances.min()),
                "sampled_inner_distance_max": float(distances.max()),
                "unobstructed_drain_ray": True},
        "workflows": [],
    }
    for name in ("hollow-workflow", "hollow-bunny-workflow"):
        directory = args.build / name
        if not directory.exists():
            continue
        original, _, original_info = load(directory / "source.stl")
        hollow, components, hollow_info = load(directory / "hollow.stl")
        assert len(components) == 1
        assert hollow.volume < original.volume
        assert np.allclose(original.bounds, hollow.bounds, rtol=0, atol=1e-4)
        assert (directory / "hollow.stl").read_bytes() == (directory / "fresh-process.stl").read_bytes()
        result["workflows"].append({"directory": str(directory), "source": original_info,
                                    "hollow": hollow_info, "fresh_process_bytes_identical": True})
    args.receipt.write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
