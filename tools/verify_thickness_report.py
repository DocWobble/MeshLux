#!/usr/bin/env python3
"""Recast saved native measurement rays against actual STL using Trimesh."""
import argparse
import hashlib
import json
from pathlib import Path

import numpy as np
import trimesh


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directories", nargs="+", type=Path)
    parser.add_argument("--receipt", type=Path, required=True)
    args = parser.parse_args()
    results = []
    for directory in args.directories:
        source = directory / "source.stl"
        measurement = directory / "measurements.json"
        report = json.loads(measurement.read_text())
        assert report["continuous_minimum_certified"] is False
        mesh = trimesh.load(source, process=False, force="mesh")
        assert mesh.is_winding_consistent
        rows = [face for face in report["faces"] if face["minimum"] is not None]
        chosen = set(np.linspace(0, len(rows) - 1, min(128, len(rows)), dtype=int))
        smallest = min(range(len(rows)), key=lambda i: rows[i]["minimum"])
        chosen.add(smallest)
        selected = [rows[i] for i in sorted(chosen)]
        origins = np.array([face["origin"] for face in selected])
        directions = np.array([face["direction"] for face in selected])
        assert np.allclose(np.linalg.norm(directions, axis=1), 1, rtol=0, atol=1e-10)
        locations, ray_ids, triangle_ids = mesh.ray.intersects_location(origins, directions, multiple_hits=True)
        extent = float(np.ptp(mesh.vertices, axis=0).max())
        errors = []
        for i, face in enumerate(selected):
            mask = (ray_ids == i) & (triangle_ids != face["export_face"])
            distances = (locations[mask] - origins[i]) @ directions[i]
            distances = distances[distances > extent * 1e-10]
            assert len(distances), "Independent ray found no opposing surface"
            distance = float(distances.min())
            error = abs(distance - face["minimum"])
            assert error < max(1e-7, extent * 2e-6), (face["face"], distance, face["minimum"])
            errors.append(error)
            assert abs(np.linalg.norm(np.array(face["opposite"]) - origins[i]) - face["minimum"]) < max(1e-9, extent * 1e-10)
        assert sum(face["thin"] for face in report["faces"]) == report["thin_faces"]
        assert source.read_bytes() == (directory / "fresh-process.stl").read_bytes()
        if directory.name == "thickness-workflow":
            assert abs(report["minimum_measured_chord"] - 1.5) < 1e-9
            assert report["thin_faces"] == 4 and report["unresolved_faces"] == 0
        minimum = rows[smallest]
        first_triangle = mesh.triangles[minimum["export_face"]]
        second_triangle = mesh.triangles[minimum["opposing_export_face"]]
        results.append({
            "directory": str(directory),
            "source_sha256": hashlib.sha256(source.read_bytes()).hexdigest(),
            "report_sha256": hashlib.sha256(measurement.read_bytes()).hexdigest(),
            "native_samples": report["samples"], "thin_faces": report["thin_faces"],
            "unresolved_faces": report["unresolved_faces"], "minimum_measured_chord": report["minimum_measured_chord"],
            "independently_recast_minimum": True, "independent_rays": len(selected),
            "maximum_ray_distance_error": max(errors),
            "minimum_ray": {key: minimum[key] for key in ("face", "export_face", "opposing_export_face", "origin", "direction", "opposite", "minimum")},
            "minimum_ray_shared_corners": len(set(map(tuple, first_triangle)) & set(map(tuple, second_triangle))),
            "minimum_source_face_area": float(mesh.area_faces[minimum["export_face"]]),
            "minimum_opposing_face_area": float(mesh.area_faces[minimum["opposing_export_face"]]),
            "fresh_process_geometry_unchanged": True,
        })
    result = {"consumer": "trimesh " + trimesh.__version__,
              "scope": "Independent recasts of stratified per-face minimum rays, including the smallest recorded chord, on exported geometry; not all sample rays or continuous minimum certification.",
              "workflows": results}
    args.receipt.write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
