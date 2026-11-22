#!/usr/bin/env python3
"""Inspect actual Plane Cut exports with Trimesh, without geometry repairs."""
import argparse
import hashlib
import json
from pathlib import Path

import numpy as np
import trimesh


def load(path, closed=True):
    raw = trimesh.load(path, process=False, force="mesh")
    points, inverse = np.unique(raw.vertices, axis=0, return_inverse=True)
    mesh = trimesh.Trimesh(points, inverse[raw.faces], process=False)
    assert np.isfinite(points).all() and np.all(mesh.area_faces > 0)
    assert mesh.is_winding_consistent
    if closed:
        assert mesh.is_watertight and mesh.volume > 0
    return mesh, {"path": str(path), "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
                  "faces": len(mesh.faces), "vertices": len(points), "watertight": bool(mesh.is_watertight),
                  "consistent_winding": bool(mesh.is_winding_consistent), "volume": float(mesh.volume) if mesh.is_watertight else None,
                  "area": float(mesh.area), "bounds": mesh.bounds.tolist()}


def samples(mesh):
    points = np.vstack((mesh.vertices, mesh.triangles_center))
    return points[np.linspace(0, len(points) - 1, min(1024, len(points)), dtype=int)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("--receipt", type=Path, required=True)
    args = parser.parse_args()
    box = args.build / "plane-cut-exports"
    source, source_info = load(box / "source.stl")
    positive, positive_info = load(box / "positive.stl")
    negative, negative_info = load(box / "negative.stl")
    no_fill, no_fill_info = load(box / "no-fill.stl", closed=False)
    oblique, oblique_info = load(box / "oblique.stl")
    assert abs(positive.volume - 4) < 1e-5 and abs(negative.volume - 4) < 1e-5
    assert not no_fill.is_watertight and abs(no_fill.area - 12) < 1e-5
    assert abs(oblique.volume - 4) < 1e-5 and (oblique.vertices.sum(axis=1) >= -1e-5).all()
    result = {"consumer": "trimesh " + trimesh.__version__,
              "scope": "Exported half-space geometry, cap/cavity probes, sampled Boolean reunion distances and fresh-process byte equality; not original Plane Cut parity or arbitrary-model certification.",
              "analytic": {"source": source_info, "positive": positive_info, "negative": negative_info,
                           "no_fill": no_fill_info, "oblique": oblique_info}, "workflows": []}
    for name in ("plane-cut-workflow", "plane-cut-hollow-bunny-workflow"):
        directory = args.build / name
        if not directory.exists():
            continue
        workflow = json.loads((directory / "workflow.json").read_text())
        plane = workflow["plane_x"]
        meshes, artifacts = {}, {}
        for label in ("source", "positive", "negative", "rejoined"):
            meshes[label], artifacts[label] = load(directory / (label + ".stl"))
        source, positive, negative, rejoined = [meshes[label] for label in ("source", "positive", "negative", "rejoined")]
        extent = float(np.ptp(source.vertices, axis=0).max())
        assert positive.bounds[0, 0] >= plane - extent * 1e-5
        assert negative.bounds[1, 0] <= plane + extent * 1e-5
        split_error = abs(positive.volume + negative.volume - source.volume)
        reunion_error = abs(rejoined.volume - source.volume)
        assert split_error < source.volume * 1e-5 and reunion_error < source.volume * 1e-5
        _, forward, _ = trimesh.proximity.closest_point(rejoined, samples(source))
        _, reverse, _ = trimesh.proximity.closest_point(source, samples(rejoined))
        assert max(forward.max(), reverse.max()) < extent * 2e-5
        cap_areas = []
        for mesh in (positive, negative):
            caps = np.all(np.abs(mesh.triangles[:, :, 0] - plane) < extent * 1e-6, axis=1)
            cap_areas.append(float(mesh.area_faces[caps].sum()))
        assert min(cap_areas) > 0
        assert abs(cap_areas[0] - cap_areas[1]) < max(cap_areas) * 1e-4
        for side in ("positive", "negative"):
            assert (directory / (side + ".stl")).read_bytes() == (directory / ("fresh-" + side + ".stl")).read_bytes()
        detail = {"directory": str(directory), "artifacts": artifacts, "plane_x": plane,
                  "volume_sum_error": float(split_error), "reunion_volume_error": float(reunion_error),
                  "sampled_reunion_max_distance": float(max(forward.max(), reverse.max())),
                  "cap_areas": cap_areas, "fresh_process_bytes_identical": True}
        if name == "plane-cut-hollow-bunny-workflow":
            prior = args.build / "hollow-bunny-workflow"
            assert (directory / "source.stl").read_bytes() == (prior / "hollow.stl").read_bytes()
            envelope, _ = load(prior / "source.stl")
            ys = np.linspace(source.bounds[0, 1], source.bounds[1, 1], 26)[1:-1]
            zs = np.linspace(source.bounds[0, 2], source.bounds[1, 2], 26)[1:-1]
            probes = np.array([[plane, y, z] for y in ys for z in zs])
            solid = envelope.contains(probes)
            material = source.contains(probes)
            _, distance, _ = trimesh.proximity.closest_point(source, probes)
            cavity = probes[solid & ~material & (distance > extent * .001)]
            wall = probes[material & (distance > extent * .001)]
            assert len(cavity) and len(wall)
            delta = np.array([extent * .0001, 0, 0])
            assert not positive.contains(cavity + delta).any()
            assert not negative.contains(cavity - delta).any()
            assert positive.contains(wall + delta).all() and negative.contains(wall - delta).all()
            detail.update({"hollow_input_bytes_identical": True, "cavity_probes": len(cavity),
                           "material_probes": len(wall), "cavity_remains_clear_on_both_sides": True})
        result["workflows"].append(detail)
    args.receipt.write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
