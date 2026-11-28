#!/usr/bin/env python3
"""Verify original/native file-coordinate conversions without geometry repairs."""
import argparse
import json
from pathlib import Path

import numpy as np
import trimesh

from verify_plane_cut_output import load, samples


def obj_arrays(path):
    vertices=[];normals=[]
    for line in path.read_text().splitlines():
        fields=line.split()
        if fields and fields[0] in ('v','vn'):
            (vertices if fields[0]=='v' else normals).append([float(x) for x in fields[1:4]])
    return np.array(vertices),np.array(normals)


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('build',type=Path);p.add_argument('--receipt',type=Path,required=True);args=p.parse_args()
    fixtures=Path(__file__).resolve().parents[1]/'tests/fixtures';directory=args.build/'coordinate-workflow'
    result={'consumer':'trimesh '+trimesh.__version__,'scope':'Recorded original and native signed-axis conversion, selected OBJ/STL geometry/normals, default internal-Y cut, multi-object export and project recovery. Not every format/attribute or complete application acceptance.','comparisons':{}}
    cases=[('export-on.obj',fixtures/'coordinates-original/original-export-flip-on.obj'),('default-cut.obj',fixtures/'coordinates-original/original-default-cut-flip-on.obj'),('raw-imported-world.obj',fixtures/'coordinates-original/original-import-flip-on-world.obj')]
    for name,reference in cases:
        native,ni=load(directory/name);original,oi=load(reference);assert np.allclose(native.bounds,original.bounds,atol=2e-6,rtol=0)
        assert abs(native.volume-original.volume)<original.volume*2e-6
        distances=[]
        for a,b in ((native,original),(original,native)):
            _,d,_=trimesh.proximity.closest_point(b,samples(a));assert d.max()<2e-6;distances.append(float(d.max()))
        detail={'native':ni,'original':oi,'bidirectional_sample_max_distance':distances}
        if name!='default-cut.obj':
            v,n=obj_arrays(directory/name);rv,rn=obj_arrays(reference);assert len(n)==len(v) and len(rn)==len(rv)
            index=np.linalg.norm(v[:,None]-rv[None,:],axis=2).argmin(axis=1);error=float(np.linalg.norm(n-rn[index],axis=1).max());assert error<1e-6;detail['provided_normal_max_error']=error
        result['comparisons'][name]=detail
    off,off_info=load(directory/'export-off.obj');roundtrip,roundtrip_info=load(directory/'roundtrip.obj')
    assert np.allclose(off.bounds,roundtrip.bounds,atol=1e-6,rtol=0) and abs(off.volume-roundtrip.volume)<1e-5
    for name in ('roundtrip.stl','export-on.stl','export-on-ascii.stl'):
        mesh,info=load(directory/name);expected=off if name.startswith('roundtrip') else load(directory/'export-on.obj')[0];assert np.allclose(mesh.bounds,expected.bounds,atol=1e-6,rtol=0) and abs(mesh.volume-expected.volume)<1e-5
    inside,inside_info=load(directory/'imported-world.stl');assert np.allclose(inside.bounds,[[-2,-4,-6],[2,4,0]],atol=2e-6,rtol=0)
    expected_multiple=np.concatenate([off.triangles,off.triangles+[10,-30,20]])
    multiple_checks={}
    for name in ('multiple.stl','multiple.obj'):
        multiple,info=load(directory/name);assert np.allclose(multiple.bounds,[[-2,-30,-4],[12,6,24]],atol=2e-6,rtol=0)
        assert multiple.triangles.shape==expected_multiple.shape
        error=float(np.linalg.norm(multiple.triangles-expected_multiple,axis=2).max())
        limit=4*np.finfo(np.float32).eps*max(1,float(np.abs(expected_multiple).max()));assert error<limit
        multiple_checks[name]={'artifact':info,'corresponding_triangle_max_error':error,'float32_coordinate_error_limit':float(limit),'volume_sum_error':float(abs(multiple.volume-2*off.volume))}
    aligned,aligned_info=load(directory/'converted-base-align.obj');assert np.allclose(aligned.bounds,[[0,-3,-2],[8,3,2]],atol=2e-6,rtol=0) and abs(aligned.volume-192)<1e-4
    for name,expected in [('fresh-export.obj','export-on.obj'),('legacy-export.obj','export-off.obj'),('undo-export.obj','export-on.obj')]:assert (directory/name).read_bytes()==(directory/expected).read_bytes()
    assert (directory/'archived-v1.stl').read_bytes()==(fixtures/'legacy-native/align-v1.stl').read_bytes()
    project=json.loads((directory/'converted.meshlux').read_text());assert project['version']==2 and project['flipZY'] is True
    result.update(roundtrip=roundtrip_info,imported_world=inside_info,multiple_exports=multiple_checks,source=off_info,
                  converted_base_align=aligned_info,
                  fresh_process_bytes_identical=True,legacy_xyz_bytes_identical=True,undo_bytes_identical=True,
                  archived_version1_stl_bytes_identical=True,
                  export_rotation=[[1,0,0],[0,0,-1],[0,1,0]],import_rotation=[[1,0,0],[0,0,1],[0,-1,0]])
    asset=args.build/'coordinate-hollow-bunny-workflow'
    if asset.exists():
        original,source_info=load(args.build/'hollow-bunny-workflow/hollow.stl');back,back_info=load(asset/'roundtrip.stl');world,world_info=load(asset/'imported-world.stl');aligned,ai=load(asset/'aligned.stl')
        assert original.triangles.shape==back.triangles.shape and np.array_equal(original.triangles,back.triangles)
        expected_world=original.triangles@np.array([[1,0,0],[0,0,1],[0,-1,0]]).T
        assert np.array_equal(expected_world,world.triangles)
        translation=np.array([*original.bounds.mean(axis=0)[:2],original.bounds[0,2]])
        error=float(np.linalg.norm(original.triangles-translation-aligned.triangles,axis=2).max())
        limit=4*np.finfo(np.float32).eps*max(1,float(np.abs(original.vertices).max()));assert error<limit
        assert (asset/'fresh-export.obj').read_bytes()==(asset/'export-on.obj').read_bytes()
        result['real_asset']={'source':source_info,'roundtrip':back_info,'imported_world':world_info,'aligned':ai,'roundtrip_facet_positions_exact':True,'world_rotation_facet_positions_exact':True,'aligned_corresponding_triangle_max_error':error,'float32_coordinate_error_limit':float(limit),'fresh_process_bytes_identical':True}
    args.receipt.write_text(json.dumps(result,indent=2)+'\n');print('Original/native coordinate geometry and normal rotation, default cut, OBJ/STL roundtrip, multiple objects, legacy/project reopening and Undo exports verified.')


if __name__=='__main__':main()
