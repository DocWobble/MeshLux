#!/usr/bin/env python3
"""Compare saved original-GUI cube cuts with native explicit Z-plane exports.

Run with pinned trimesh/numpy/scipy/rtree, as documented in PLANE_CUT_REFERENCE.md.
No repairs, normalization, or triangulation replacement are performed.
"""
import argparse
import hashlib
import json
from pathlib import Path

import numpy as np
import trimesh


def load(path):
    raw = trimesh.load(path, process=False, force='mesh')
    # STL duplicates corners. Exact coordinate indexing only; no tolerance welding.
    vertices, inverse = np.unique(raw.vertices, axis=0, return_inverse=True)
    mesh = trimesh.Trimesh(vertices, inverse[raw.faces], process=False)
    assert np.isfinite(vertices).all() and (mesh.area_faces > 0).all()
    assert mesh.is_winding_consistent
    return mesh, {'sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
                  'vertices': len(vertices), 'triangles': len(mesh.faces),
                  'bounds': mesh.bounds.tolist(), 'area': float(mesh.area),
                  'watertight': bool(mesh.is_watertight),
                  'volume': float(mesh.volume) if mesh.is_watertight else None}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', type=Path)
    parser.add_argument('--receipt', type=Path, required=True)
    args = parser.parse_args()
    fixtures = Path(__file__).resolve().parents[1] / 'tests/fixtures/plane-cut-original'
    source, info = load(fixtures / 'original-import.obj')
    assert np.allclose(source.bounds, [[-1]*3, [1]*3], atol=1e-12)
    assert source.is_watertight and abs(source.volume-8) < 1e-12
    assert (fixtures/'original-import.obj').read_bytes() == (fixtures/'original-undo.obj').read_bytes()
    native_source, native_source_info = load(args.build / 'plane-cut-exports/source.stl')
    assert native_source.is_watertight and abs(native_source.volume-8) < 1e-12
    assert np.array_equal(native_source.bounds, source.bounds)
    result = {'native_source': native_source_info, 'consumer': 'trimesh '+trimesh.__version__, 'source': info,
              'original_undo_source_bytes_identical': True,
              'scope': 'Single analytic cube, default positive-Z plane; geometry and sampled surface orientation only. Not fill algorithm, attribute, interaction or complete workflow parity.',
              'comparisons': {}}
    for mode in ('no-fill', 'minimal-fill', 'remeshed-fill', 'fixed-fill'):
        original, original_info = load(fixtures / ('original-'+mode+'.obj'))
        filled = mode != 'no-fill'
        native, native_info = load(args.build / 'plane-cut-exports' / ('reference-z-filled.stl' if filled else 'reference-z-no-fill.stl'))
        for mesh in (original, native):
            assert np.allclose(mesh.bounds, [[-1,-1,0],[1,1,1]], atol=1e-6, rtol=0)
            assert mesh.is_watertight == filled
            assert abs(mesh.area-(16 if filled else 12)) < 1e-6
            if filled:
                assert abs(mesh.volume-4) < 1e-6
        maxima = []
        normal_minima = []
        for a,b in ((original,native),(native,original)):
            # Deterministic interior barycentric samples avoid ambiguous normals on edges.
            points = np.vstack([np.einsum('j,ijk->ik', weights, a.triangles)
                                for weights in ([1/3]*3, [.6,.2,.2], [.2,.6,.2], [.2,.2,.6])])
            _, distances, faces = trimesh.proximity.closest_point(b, points)
            expected = np.tile(a.face_normals, (4,1))
            normal_dots = np.einsum('ij,ij->i', expected, b.face_normals[faces])
            assert distances.max() < 1e-6
            assert normal_dots.min() > 1-1e-6
            maxima.append(float(distances.max()))
            normal_minima.append(float(normal_dots.min()))
        result['comparisons'][mode] = {'original': original_info, 'native': native_info,
                'bidirectional_sample_max_distance': maxima, 'sample_normal_min_dot': normal_minima}
    args.receipt.write_text(json.dumps(result, indent=2)+'\n')
    print('Original/native explicit Z-plane cube: all four captured fill choices match geometric checks; Undo source bytes identical.')


if __name__ == '__main__':
    main()
