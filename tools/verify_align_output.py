#!/usr/bin/env python3
"""Independently inspect original/native Align exports and saved workflow frames."""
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
    fixtures=Path(__file__).resolve().parents[1]/'tests/fixtures/align-original'
    result={'consumer': 'trimesh '+trimesh.__version__,
            'scope': 'Selected original GUI exported geometry in explicitly recorded coordinate frames, native mouse-driven cube/hollow-bunny alignment exports and downstream cuts. Not complete original Align, Ground Plane state/gizmo, shading attributes, persistent history or full-project acceptance.',
            'references': {}, 'workflows': {}}
    for name,reference in [('center-x','original-center-x'),('base-x','original-base-x'),('offset-base-y','offset-base-y'),('offset-ground-frame','offset-ground')]:
        native, native_info=load(args.build/'align-reference'/(name+'.stl'))
        original, original_info=load(fixtures/(reference+'.obj'))
        assert np.allclose(native.bounds, original.bounds, atol=3e-6,rtol=0)
        assert abs(native.volume-original.volume)<max(1e-5,native.volume*1e-6)
        assert abs(native.area-original.area)<max(1e-5,native.area*1e-6)
        distances=[]
        for a,b in ((native,original),(original,native)):
            _,d,_=trimesh.proximity.closest_point(b,samples(a))
            assert d.max()<3e-6
            distances.append(float(d.max()))
        source_path=fixtures/'offset-import.obj' if name.startswith('offset-') else fixtures.parent/'plane-cut-original/original-import.obj'
        _,source_info=load(source_path)
        configuration={'original_flip_zy_import_export':not name.startswith('offset-'),
                       'native_source_up':'Y' if name.startswith('offset-') else 'Z',
                       'native_source':'Center Point' if name=='center-x' else 'Base Point',
                       'native_destination':'Plane' if name=='offset-ground-frame' else 'World Origin / Y-up' if name=='offset-base-y' else 'World Origin / X-up'}
        if name=='offset-ground-frame':configuration.update(plane_origin=[0,0,0],plane_normal=[-1,0,0],roll_degrees=90,original_ground_plane_state_automatically_recovered=False)
        result['references'][name]={'source':source_info,'configuration':configuration,'native':native_info,'original':original_info,'bidirectional_sample_max_distance':distances}
    for name in ('align-workflow','align-hollow-bunny-workflow'):
        directory=args.build/name
        if not directory.exists():continue
        source,source_info=load(directory/'source.stl')
        aligned,aligned_info=load(directory/'aligned.stl')
        positive,positive_info=load(directory/'cut-positive.stl')
        negative,negative_info=load(directory/'cut-negative.stl')
        frames=json.loads((directory/'frames.json').read_text())
        a=np.array(frames['source_transform']).reshape(4,4,order='F')
        b=np.array(frames['aligned_transform']).reshape(4,4,order='F')
        delta=b@np.linalg.inv(a);rotation=delta[:3,:3]
        assert np.max(np.abs(rotation.T@rotation-np.eye(3)))<2e-6 and abs(np.linalg.det(rotation)-1)<2e-6
        sp=np.append(frames['source_point'],1);dp=np.array(frames['destination_point'])
        point_error=float(np.linalg.norm((delta@sp)[:3]-dp));assert point_error<1e-5
        n=rotation@np.array(frames['source_normal']);n/=np.linalg.norm(n)
        normal_error=float(np.linalg.norm(n-np.array(frames['destination_normal'])));assert normal_error<1e-5
        volume_error=abs(aligned.volume-source.volume)
        assert volume_error<max(1e-5,source.volume*2e-6)
        # Compare exported geometry with the rigid transform of the prior exported source.
        expected=source.copy();expected.apply_transform(delta)
        assert expected.triangles.shape==aligned.triangles.shape
        triangle_error=float(np.linalg.norm(expected.triangles-aligned.triangles,axis=2).max())
        # Equal ordered facet counts plus vertex correspondence bound every
        # barycentric point on every triangle, including tiny sliver facets.
        assert triangle_error<1e-6
        surface_distances=[]
        for x,y in ((expected,aligned),(aligned,expected)):
            _,d,_=trimesh.proximity.closest_point(y,samples(x))
            surface_distances.append(float(d.max()))
        split_error=abs(positive.volume+negative.volume-aligned.volume)
        assert split_error<max(1e-5,aligned.volume*1e-5)
        assert (directory/'aligned.stl').read_bytes()==(directory/'fresh.stl').read_bytes()
        result['workflows'][name]={'source':source_info,'aligned':aligned_info,'positive':positive_info,'negative':negative_info,
            'point_alignment_error':point_error,'normal_alignment_error':normal_error,'rigid_transform_volume_error':float(volume_error),
            'corresponding_triangle_surface_error_bound':triangle_error,
            'trimesh_proximity_sample_diagnostic':surface_distances,'subsequent_cut_volume_sum_error':float(split_error),
            'fresh_process_bytes_identical':True}
    args.receipt.write_text(json.dumps(result,indent=2)+'\n')
    print('Original/native Align fixture geometry, actual exported rigid transforms, picked-frame correspondence, fresh-process bytes and subsequent cuts verified.')


if __name__=='__main__':main()
