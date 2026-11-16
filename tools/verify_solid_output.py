#!/usr/bin/env python3
"""Inspect serialized solids independently with Trimesh; no Boolean engine."""
import argparse
import json
from pathlib import Path

import numpy as np
import trimesh


def load(path):
    mesh = trimesh.load(path, force="mesh", process=False)
    vertices, inverse = np.unique(mesh.vertices, axis=0, return_inverse=True)
    return trimesh.Trimesh(vertices=vertices, faces=inverse[mesh.faces], process=False)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("receipt", type=Path)
    parser.add_argument("meshes", type=Path, nargs="+")
    args = parser.parse_args()
    records = []
    for path in args.meshes:
        mesh = load(path)
        if not mesh.is_watertight or not mesh.is_winding_consistent or mesh.volume <= 0:
            raise RuntimeError(f"{path} is not an independently usable oriented solid")
        records.append(dict(path=str(path), vertices=len(mesh.vertices), faces=len(mesh.faces),
                            watertight=bool(mesh.is_watertight),
                            winding_consistent=bool(mesh.is_winding_consistent),
                            components=int(mesh.body_count), euler_number=int(mesh.euler_number),
                            volume=float(mesh.volume), bounds=mesh.bounds.tolist()))
    result = dict(trimesh=trimesh.__version__, meshes=records)
    args.receipt.write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
