#!/usr/bin/env python3
"""Inspect geometry with Trimesh without applying mesh repairs."""
import argparse
import hashlib
import json
from pathlib import Path

import numpy as np
import trimesh


def load_mesh(path):
    mesh = trimesh.load(path, process=False, force="mesh")
    vertices, inverse = np.unique(mesh.vertices, axis=0, return_inverse=True)
    return trimesh.Trimesh(
        vertices=vertices, faces=inverse[mesh.faces], process=False
    )


def main():
    parser = argparse.ArgumentParser(
        description="Independently inspect remeshed geometry with Trimesh"
    )
    parser.add_argument("source", type=Path)
    parser.add_argument("result", type=Path)
    parser.add_argument("receipt", type=Path)
    args = parser.parse_args()
    source = load_mesh(args.source)
    result = load_mesh(args.result)
    assert not source.is_watertight or result.is_watertight
    assert not source.is_winding_consistent or result.is_winding_consistent
    assert result.euler_number == source.euler_number

    result_samples = np.vstack((result.vertices, result.triangles_center))
    source_samples = np.vstack((source.vertices, source.triangles_center))
    _, distances, _ = trimesh.proximity.closest_point(source, result_samples)
    _, reverse, _ = trimesh.proximity.closest_point(result, source_samples)
    _, vertex_distances, _ = trimesh.proximity.closest_point(source, result.vertices)
    receipt = {
        "source_sha256": hashlib.sha256(args.source.read_bytes()).hexdigest(),
        "result_sha256": hashlib.sha256(args.result.read_bytes()).hexdigest(),
        "consumer": "trimesh " + trimesh.__version__,
        "source_faces": len(source.faces),
        "result_faces": len(result.faces),
        "watertight": bool(result.is_watertight),
        "winding_consistent": bool(result.is_winding_consistent),
        "euler_number": int(result.euler_number),
        "source_volume": float(source.volume),
        "result_volume": float(result.volume),
        "vertex_max_distance": float(vertex_distances.max()),
        "result_samples_max_distance": float(distances.max()),
        "source_samples_max_distance": float(reverse.max()),
        "source_bounds": source.bounds.tolist(),
        "result_bounds": result.bounds.tolist(),
    }
    encoded = json.dumps(receipt, indent=2) + "\n"
    args.receipt.write_text(encoded)
    print(encoded, end="")


if __name__ == "__main__":
    main()
