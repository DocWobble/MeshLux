#!/usr/bin/env python3
"""Independent convex half-space volume check; never calls a Boolean engine."""
import argparse
import itertools
import json
from pathlib import Path

import numpy as np
from scipy.spatial import ConvexHull
import trimesh


def load(path):
    mesh = trimesh.load(path, force="mesh", process=False)
    vertices, inverse = np.unique(mesh.vertices, axis=0, return_inverse=True)
    return trimesh.Trimesh(vertices=vertices, faces=inverse[mesh.faces], process=False)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("directory", type=Path)
    parser.add_argument("receipt", type=Path)
    args = parser.parse_args()
    a = load(args.directory / "cube-source.stl")
    b = load(args.directory / "rotated-source.stl")
    planes = np.vstack((ConvexHull(a.vertices).equations, ConvexHull(b.vertices).equations))
    vertices = []
    for indices in itertools.combinations(range(len(planes)), 3):
        rows = planes[list(indices)]
        if abs(np.linalg.det(rows[:, :3])) < 1e-10:
            continue
        point = np.linalg.solve(rows[:, :3], -rows[:, 3])
        if np.max(planes[:, :3] @ point + planes[:, 3]) < 1e-8:
            vertices.append(point)
    intersection = ConvexHull(np.asarray(vertices)).volume
    expected = (a.volume + b.volume - intersection, intersection, a.volume - intersection)
    records = []
    for operation, target in enumerate(expected):
        mesh = load(args.directory / f"rotated-{operation}.stl")
        if not mesh.is_watertight or not mesh.is_winding_consistent or mesh.body_count != 1:
            raise RuntimeError("Export is not a closed, consistently oriented single solid")
        error = abs(mesh.volume - target)
        if error > target * 1e-6:
            raise RuntimeError(f"Export volume {mesh.volume} differs from half-space volume {target}")
        records.append(dict(operation=("union", "intersection", "difference")[operation],
                            expected_volume=float(target), exported_volume=float(mesh.volume),
                            absolute_error=float(error), faces=len(mesh.faces),
                            watertight=bool(mesh.is_watertight),
                            winding_consistent=bool(mesh.is_winding_consistent)))
    receipt = dict(method="Convex plane-triplet intersections and scipy ConvexHull; no Boolean library",
                   trimesh=trimesh.__version__, operations=records)
    args.receipt.write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps(receipt, indent=2))


if __name__ == "__main__":
    main()
