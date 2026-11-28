#!/usr/bin/env python3
"""Independent FCL collision pairs and Trimesh export checks; never repairs meshes."""
import argparse
import hashlib
import json
from pathlib import Path
from fractions import Fraction

import fcl
import numpy as np
import trimesh


def load(path):
    mesh = trimesh.load(path, process=False, force="mesh")
    vertices, inverse = np.unique(mesh.vertices, axis=0, return_inverse=True)
    return trimesh.Trimesh(vertices=vertices, faces=inverse[mesh.faces], process=False)


def collision_pairs(mesh):
    triangles = np.asarray(mesh.triangles)
    objects = []
    for t in triangles:
        model = fcl.BVHModel()
        model.beginModel(3, 1)
        model.addSubModel(t, np.array([[0, 1, 2]], dtype=np.int32))
        model.endModel()
        objects.append(fcl.CollisionObject(model))
    pairs = set()
    for i, a in enumerate(triangles):
        for j in range(i + 1, len(triangles)):
            b = triangles[j]
            # This receipt covers contacts between non-adjacent faces. Core
            # regressions separately exercise overlap beyond shared simplices.
            if any(np.array_equal(x, y) for x in a for y in b):
                continue
            result = fcl.CollisionResult()
            if fcl.collide(objects[i], objects[j], fcl.CollisionRequest(), result):
                pairs.add((i, j))
    return pairs


def exact_shared_vertex_contact(triangles):
    """Rational plane cuts of binary input coordinates, with no epsilon."""
    def sub(a, b):
        return [x - y for x, y in zip(a, b)]
    def dot(a, b):
        return sum(x * y for x, y in zip(a, b))
    def cross(a, b):
        return [a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]]
    def normal(t):
        return cross(sub(t[1], t[0]), sub(t[2], t[0]))
    def cut(t, other):
        n = normal(other)
        distances = [dot(n, sub(p, other[0])) for p in t]
        points = [p for p, d in zip(t, distances) if d == 0]
        for i in range(3):
            j = (i + 1) % 3
            if distances[i] * distances[j] < 0:
                f = distances[i] / (distances[i] - distances[j])
                points.append([t[i][k] + f * (t[j][k] - t[i][k]) for k in range(3)])
        return points
    a, b = [[[Fraction(x) for x in p] for p in t] for t in triangles]
    shared = [p for p in a if p in b]
    assert len(shared) == 1
    direction = cross(normal(a), normal(b))
    assert any(direction), "Regression requires non-coplanar planes"
    x, y = cut(a, b), cut(b, a)
    assert x and y
    ix, iy = [dot(p, direction) for p in x], [dot(p, direction) for p in y]
    low, high = max(min(ix), min(iy)), min(max(ix), max(iy))
    assert low == high == dot(shared[0], direction), "Contact extends beyond the shared vertex"
    return {"exact_overlap_extent": "0", "ordinary_shared_vertex_only": True}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("build", type=Path)
    parser.add_argument("--receipt", type=Path, required=True)
    args = parser.parse_args()
    directory = args.build / "self-intersections-workflow"
    report = json.loads((directory / "intersections.json").read_text())
    source = load(directory / "source.stl")
    repaired = load(directory / "repaired.stl")
    positive = load(directory / "cut-positive.stl")
    negative = load(directory / "cut-negative.stl")
    expected = collision_pairs(source)
    observed = {(p["first_export_face"], p["second_export_face"]) for p in report["pairs"]}
    assert report["complete"] and not report["fabrication_certified"]
    assert expected and observed == expected, (sorted(expected - observed), sorted(observed - expected))
    assert not collision_pairs(repaired), "Repair left non-adjacent collisions"
    assert source.is_watertight and source.is_winding_consistent
    assert len(source.split()) == 2
    for mesh in [repaired, positive, negative]:
        assert mesh.is_watertight and mesh.is_winding_consistent and mesh.volume > 0
    assert len(repaired.split()) == 1
    # Cubes overlap by .5 * .75 * .625 in local coordinates.
    scale = abs(np.linalg.det(np.array(report["transform"]).reshape(4, 4, order="F")[:3, :3]))
    expected_volume = (2 - .5 * .75 * .625) * scale
    assert np.isclose(repaired.volume, expected_volume, rtol=3e-6)
    assert np.isclose(positive.volume + negative.volume, repaired.volume, rtol=3e-6)
    assert np.allclose(positive.bounds[0, 1], -6.6, atol=1e-5)
    assert np.allclose(negative.bounds[1, 1], -6.6, atol=1e-5)
    assert (directory / "source.stl").read_bytes() == (directory / "fresh.stl").read_bytes()
    receipt = {"fcl": fcl.__version__, "trimesh": trimesh.__version__,
               "scope": "non-adjacent exported triangle pairs, repair union and cut geometry",
               "original_tool_parity_established": False,
               "source_components": 2, "reported_pairs": len(observed),
               "fcl_pairs": sorted(expected), "repaired_components": 1,
               "expected_repaired_volume": expected_volume, "repaired_volume": float(repaired.volume),
               "cut_volume_sum": float(positive.volume + negative.volume),
               "fresh_process_bytes_equal": True,
               "sha256": {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in directory.glob("*.stl")}}
    regression = json.loads((Path(__file__).resolve().parents[1] / "tests/fixtures/self-intersection-shared-vertices.json").read_text())
    receipt["exact_rational_shared_vertex_regressions"] = [
        {"faces": c["faces"], **exact_shared_vertex_contact(c["triangles"])} for c in regression["cases"]]
    for name in ["hollow", "extruded"]:
        probe = json.loads((args.build / f"self-intersections-{name}-bunny/asset-report.json").read_text())
        assert probe["complete"] and probe["reported_pairs"] == 0
        receipt[f"{name}_bunny_native_scan"] = probe
    args.receipt.parent.mkdir(parents=True, exist_ok=True)
    args.receipt.write_text(json.dumps(receipt, indent=2) + "\n")
    print("FCL independently matched every reported non-adjacent pair; repaired union, cut volumes and fresh-process bytes verified.")


if __name__ == "__main__":
    main()
