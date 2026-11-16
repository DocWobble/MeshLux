#!/usr/bin/env python3
"""Check exports against Manifold bindings (same kernel as closed native CSG)."""
import argparse
import json
from pathlib import Path

import numpy as np
import trimesh


def load_mesh(path):
    mesh = trimesh.load(path, force="mesh", process=False)
    vertices, inverse = np.unique(mesh.vertices, axis=0, return_inverse=True)
    return trimesh.Trimesh(vertices=vertices, faces=inverse[mesh.faces], process=False)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("directory", type=Path)
    parser.add_argument("receipt", type=Path)
    parser.add_argument("--maximum-relative-volume-error", type=float, default=0.01)
    args = parser.parse_args()
    a = load_mesh(args.directory / "source-a.stl")
    b = load_mesh(args.directory / "source-b.stl")
    operations = (trimesh.boolean.union, trimesh.boolean.intersection, trimesh.boolean.difference)
    records = []
    for index, operation in enumerate(operations):
        reference = operation([a, b], engine="manifold")
        actual = load_mesh(args.directory / f"{index}.stl")
        assert actual.is_watertight and actual.is_winding_consistent
        assert actual.euler_number == reference.euler_number
        assert actual.body_count == reference.body_count
        relative = abs(actual.volume - reference.volume) / abs(reference.volume)
        assert relative <= args.maximum_relative_volume_error
        samples = np.vstack((actual.vertices, actual.triangles_center))
        _, distances, _ = trimesh.proximity.closest_point(reference, samples)
        reverse_samples = np.vstack((reference.vertices, reference.triangles_center))
        _, reverse, _ = trimesh.proximity.closest_point(actual, reverse_samples)
        records.append({
            "operation": ("union", "intersection", "difference")[index],
            "reference_volume": float(reference.volume),
            "native_volume": float(actual.volume),
            "relative_volume_error": float(relative),
            "native_faces": len(actual.faces),
            "watertight": bool(actual.is_watertight),
            "winding_consistent": bool(actual.is_winding_consistent),
            "euler_number": int(actual.euler_number),
            "components": int(actual.body_count),
            "native_sample_max_distance": float(distances.max()),
            "reference_sample_max_distance": float(reverse.max()),
        })
    encoded = json.dumps({"trimesh_version": trimesh.__version__, "independent_algorithm": False, "operations": records}, indent=2) + "\n"
    args.receipt.write_text(encoded)
    print(encoded, end="")


if __name__ == "__main__":
    main()
