#!/usr/bin/env python3
"""Independently inspect original/native region extrusion and continued exports."""
import argparse
import json
import hashlib
from pathlib import Path

import numpy as np
import trimesh

from verify_plane_cut_output import load


def key(triangle):
    points=tuple(tuple(float(x) for x in p) for p in triangle)
    return min(points,points[1:]+points[:1],points[2:]+points[:2])


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('build',type=Path);p.add_argument('--receipt',type=Path,required=True);args=p.parse_args()
    fixtures=Path(__file__).resolve().parents[1]/'tests/fixtures/extrude-original';out=args.build/'extrude-exports'
    source,source_info=load(fixtures/'dense-cube.obj');original,original_info=load(fixtures/'original-hard-patch02.obj');native,native_info=load(out/'reference.stl')
    source_keys={key(t):i for i,t in enumerate(source.triangles)}
    original_same={source_keys[key(t)] for t in original.triangles if key(t) in source_keys}
    selected=sorted(set(range(len(source.faces)))-original_same)
    assert selected==json.loads((fixtures/'selected-faces.json').read_text()) and len(selected)==37
    area=float(source.area_faces[selected].sum());assert abs(original.volume-(source.volume+area*.2))<1e-7
    distances=[]
    for a,b in ((native,original),(original,native)):
        changed=np.array([t for t in a.triangles if key(t) not in source_keys])
        probes=np.vstack([changed.reshape(-1,3),changed.mean(axis=1)])
        _,d,_=trimesh.proximity.closest_point(b,probes);assert d.max()<1e-6;distances.append(float(d.max()))
    assert len(native.faces)==len(original.faces)==12402 and abs(native.volume-original.volume)<1e-7
    assert sum(key(t) in source_keys for t in native.triangles)==len(source.faces)-len(selected)
    top,top_info=load(out/'cube-top.stl');assert abs(top.volume-10)<1e-8 and top.bounds[1,2]==1.5
    annulus,annulus_info=load(out/'annular-cap.stl');assert abs(annulus.volume-18)<1e-8
    assert not annulus.contains([[0,0,1.25]])[0] and annulus.contains([[1.5,0,1.25]])[0]
    patch,patch_info=load(out/'open-patch-solid.stl');assert abs(patch.volume-.25)<1e-8
    shell,shell_info=load(out/'whole-shell.stl');assert not shell.contains([[0,0,0]])[0] and shell.contains([[1.05,0,0]])[0]
    recess,recess_info=load(out/'recess.stl');assert abs(recess.volume-(8-area*.1))<1e-7
    center=source.triangles[selected[0]].mean(axis=0);assert not recess.contains([center+[.05,0,0]])[0] and recess.contains([center+[.15,0,0]])[0]
    pathological=trimesh.load(fixtures/'original-all-x1.obj',process=False,force='mesh');components=pathological.split(only_watertight=False);assert len(components)==2 and abs(pathological.volume)<1e-10
    result={'consumer':'trimesh '+trimesh.__version__,
            'scope':'Recorded hard planar original patch; native cap/wall topology, annulus/recess/material probes, transformed cube and repaired-bunny continuations. Not original soft hardening, density remeshing, full curved parity or global self-intersection certification.',
            'reference':{'source':source_info,'original':original_info,'native':native_info,'selected_faces':len(selected),'selected_area':area,'offset':.2,'original_harden_ui':100,'original_density_ui':0,'native_wall_segments':3,'changed_region_bidirectional_max_distance':distances},
            'analytic':{'cube_top':top_info,'annular_cap':annulus_info,'open_patch_solid':patch_info,'whole_normal_shell':shell_info,'interior_recess':recess_info},
            'original_whole_axis_case':{'sha256':hashlib.sha256((fixtures/'original-all-x1.obj').read_bytes()).hexdigest(),'faces':len(pathological.faces),'signed_volume':float(pathological.volume),'component_signed_volumes':[float(c.volume) for c in components]},'workflows':{}}
    for name in ('extrude-workflow','extrude-bunny-workflow'):
        directory=args.build/name
        if not directory.exists():continue
        before,bi=load(directory/'source.stl');after,ai=load(directory/'extruded.stl');continued,ci=load(directory/'continued.stl');variant,vi=load(directory/'variant.stl');positive,pi=load(directory/'cut-positive.stl');negative,ni=load(directory/'cut-negative.stl')
        receipt=json.loads((directory/'workflow.json').read_text());keys={key(t):i for i,t in enumerate(before.triangles)};same={keys[key(t)] for t in after.triangles if key(t) in keys};removed=sorted(set(range(len(before.faces)))-same)
        assert len(removed)==receipt['cap_faces'];cap_area=float(before.area_faces[removed].sum());assert abs(cap_area-receipt['cap_area'])<max(1e-5,cap_area*1e-6)
        volume_error=abs(after.volume-before.volume-cap_area*receipt['distance']);assert volume_error<max(1e-5,after.volume*2e-6)
        assert abs(continued.volume-after.volume-cap_area*.25)<max(1e-5,continued.volume*2e-6)
        assert abs(variant.volume-before.volume-cap_area*.75)<max(1e-5,variant.volume*2e-6)
        variant_same={keys[key(t)] for t in variant.triangles if key(t) in keys};assert sorted(set(range(len(before.faces)))-variant_same)==removed
        split_error=abs(positive.volume+negative.volume-after.volume);assert split_error<max(1e-5,after.volume*1e-5)
        assert (directory/'extruded.stl').read_bytes()==(directory/'fresh.stl').read_bytes()
        result['workflows'][name]={'source':bi,'extruded':ai,'continued_after_reopen':ci,'earlier_project_variant':vi,'cut_positive':pi,'cut_negative':ni,'unchanged_source_faces':len(same),'selected_source_faces':len(removed),'earlier_variant_same_selected_region':True,'independent_cap_area':cap_area,'volume_gain_error':float(volume_error),'subsequent_cut_volume_sum_error':float(split_error),'fresh_process_bytes_identical':True}
    args.receipt.write_text(json.dumps(result,indent=2)+'\n');print('Original/native hard patch, annular opening, recess material, unchanged source faces, world-unit gain, reopen/earlier variants and downstream cuts verified.')


if __name__=='__main__':main()
