#!/usr/bin/env python3
"""Inspect saved original and native Plane Cut history outputs without repairs."""
import argparse
import json
from pathlib import Path

import numpy as np
import trimesh

from verify_plane_cut_output import load, samples


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', type=Path)
    parser.add_argument('--receipt', type=Path, required=True)
    args = parser.parse_args()
    fixtures = Path(__file__).resolve().parents[1]/'tests/fixtures/plane-cut-original'
    original_source, source_info = load(fixtures/'original-import.obj')
    original_redo, redo_info = load(fixtures/'original-active-redo.obj')
    earlier, earlier_info = load(fixtures/'original-remeshed-fill.obj')
    cancel, cancel_info = load(fixtures/'original-cancel-redo.obj')
    assert (fixtures/'original-cancel-redo.obj').read_bytes() == (fixtures/'original-import.obj').read_bytes()
    distances = []
    for a,b in ((original_redo,earlier),(earlier,original_redo)):
        _,d,_ = trimesh.proximity.closest_point(b, samples(a))
        assert d.max() < 1e-6
        distances.append(float(d.max()))
    assert abs(original_redo.volume-4) < 1e-6
    directory = args.build/'plane-cut-history'
    before, before_info = load(directory/'before-redo.stl')
    after, after_info = load(directory/'after-redo.stl')
    source, native_source_info = load(directory/'source-after-cancel.stl')
    revised, revised_info = load(directory/'revised.stl', closed=False)
    assert (directory/'before-redo.stl').read_bytes() == (directory/'after-redo.stl').read_bytes()
    assert np.allclose(source.bounds, [[1,2,3],[5,6,7]], atol=1e-6) and abs(source.volume-64) < 1e-5
    assert np.allclose(before.bounds, [[3.4,2,3],[5,6,7]], atol=1e-6) and abs(before.volume-25.6) < 1e-5
    assert not revised.is_watertight and np.allclose(revised.bounds, [[1,2,3],[2.5,6,7]], atol=1e-6)
    assert abs(revised.area-40) < 1e-5
    result = {'consumer': 'trimesh '+trimesh.__version__,
              'scope': 'Captured original source/active-Redo/Cancel-then-Redo cube exports; native saved history exports on transformed cube. Not all original tool-history steps, persistent history or arbitrary-model parity.',
              'original': {'source': source_info, 'active_redo': redo_info, 'earlier_cut': earlier_info,
                           'cancel_then_redo': cancel_info, 'cancel_then_redo_source_bytes_identical': True,
                           'active_redo_to_earlier_cut_sample_distances': distances,
                           'active_redo_bytes_equal_to_earlier_capture': (fixtures/'original-active-redo.obj').read_bytes()==(fixtures/'original-remeshed-fill.obj').read_bytes()},
              'native': {'before_redo': before_info, 'after_redo': after_info, 'redo_bytes_identical': True,
                         'source_after_cancel': native_source_info, 'revised_negative_no_fill': revised_info}}
    args.receipt.write_text(json.dumps(result, indent=2)+'\n')
    print('Original active Redo restores cut geometry; Cancel-then-Redo export is source-identical. Native Redo bytes, cancelled source and revised open cut verified.')


if __name__ == '__main__':
    main()
