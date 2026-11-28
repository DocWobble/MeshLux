"""Exact lift of a cubical boundary from projected lozenges + surface edge gluing.
No per-face or per-vertex depths stored: only one 3D anchor per edge-connected sheet.
This is a correctness prototype, NOT an entropy-coded lozenge file format.
"""
from collections import defaultdict, deque
from itertools import product
import random

V=(0,1,2)

def proj(v): return (v[0]-v[2],v[1]-v[2])

def face_key(vertices): return frozenset(vertices)

def faces_of_voxels(voxels):
    """Return list of each exposed unit square's 4 vertices and its normal."""
    voxelset=set(voxels)
    faces=[]
    for i,j,k in sorted(voxelset):
        for ax in range(3):
            for side in (-1,1):
                v=[i,j,k]; v[ax]+=1 if side>0 else 0
                other=[a for a in range(3) if a!=ax]
                other_voxel=[i,j,k];other_voxel[ax]+=side
                if tuple(other_voxel) in voxelset: continue
                corners=[]
                for aa,bb in ((0,0),(1,0),(1,1),(0,1)):
                    c=v.copy();c[other[0]]+=aa;c[other[1]]+=bb
                    corners.append(tuple(c))
                faces.append((ax,side,tuple(corners)))
    return faces

def edges_for_face(vertices):
    return [frozenset((vertices[i],vertices[(i+1)%4])) for i in range(4)]

def encode(faces):
    """Face type, normal, projected corner geometry, and an edge stitching involution.
    Adjacent faces on the same physical edge are paired; >2 incidences are marked nonmanifold.
    """
    face_records=[]; edge_map=defaultdict(list)
    for face_id,(ax,side,corners) in enumerate(faces):
        qs=tuple(proj(c) for c in corners)
        face_records.append((ax,side,qs))
        for eidx,e in enumerate(edges_for_face(corners)):
            edge_map[e].append((face_id,eidx))
    gluing=[]
    nonmanifold=[]
    for key,hs in edge_map.items():
        if len(hs)==2: gluing.append(tuple(hs))
        elif len(hs)>2: nonmanifold.append((key,hs))
    return face_records,gluing,nonmanifold

def lift_face(record, point, h):
    """Lift all four vertices using known projection h of a single vertex."""
    ax,side,qs=record
    q0,r0=point
    anchor=(q0+h,r0+h,h)
    C=anchor[ax]
    ret=[]
    for q,r in qs:
        if ax==0: # x fixed
            HH=C-q
        elif ax==1: # y fixed
            HH=C-r
        else:
            HH=C
        ret.append((q+HH,r+HH,HH))
    return tuple(ret)

def common_planar_edge(record,eidx):
    p=record[2]
    return frozenset((p[eidx],p[(eidx+1)%4]))

def reconstruct(face_records,gluing, original_faces=None):
    adj=defaultdict(list)
    for ((a,ae),(b,be)) in gluing:
        assert common_planar_edge(face_records[a],ae)==common_planar_edge(face_records[b],be)
        adj[a].append((ae,b,be));adj[b].append((be,a,ae))
    lifted={};anchors=0;components=[]
    for root,rec in enumerate(face_records):
        if root in lifted:continue
        anchors+=1
        # anchor can be chosen using a single integer h and projected q,r;
        # here reference original (for test only) to recover exact global placement.
        root_h=original_faces[root][2][0][2] if original_faces else 0
        lifted[root]=lift_face(rec,rec[2][0],root_h)
        queue=deque([root]);comp=[]
        while queue:
            a=queue.popleft();comp.append(a)
            for ae,b,be in adj[a]:
                ae3=edges_for_face(lifted[a])[ae]
                edge2=common_planar_edge(face_records[a],ae)
                ref_qr=next(iter(edge2))
                actual_vertex=next(v for v in ae3 if proj(v)==ref_qr)
                new=lift_face(face_records[b],ref_qr,actual_vertex[2])
                assert edges_for_face(new)[be]==ae3,(a,b,ae,be)
                if b in lifted:
                    assert new==lifted[b],(a,b,new,lifted[b])
                else:
                    lifted[b]=new;queue.append(b)
        components.append(comp)
    return lifted,components,anchors

def test(voxels):
    orig=faces_of_voxels(voxels)
    recs,gluing,nonmf=encode(orig)
    lifted,components,anchors=reconstruct(recs,gluing,orig)
    assert len(lifted)==len(orig)
    assert all(lifted[i]==orig[i][2] for i in range(len(orig)))
    return len(orig),len(gluing),len(nonmf),len(components),anchors

if __name__=='__main__':
    for bits in range(256):
        v={(x,y,z) for bit,(x,y,z) in enumerate(product(range(2),repeat=3)) if (bits>>bit)&1}
        test(v)
    print('Exhaustive 2x2x2:',256,'solids passed exact lifted-face reconstruction')
    rand=random.Random(19)
    for _ in range(300):
        vox={(x,y,z) for x,y,z in product(range(4),repeat=3) if rand.random()<.43}
        test(vox)
    print('Random 4x4x4:',300,'solids passed exact lifted-face reconstruction')
    samples={
        'cube4': {(x,y,z) for x,y,z in product(range(4),repeat=3)},
        'hollow_box': {(x,y,z) for x,y,z in product(range(6),repeat=3) if x in (0,5) or y in (0,5) or z in (0,5)},
        'torus_like': {(x,y,z) for x,y,z in product(range(12),range(12),range(6)) if 15< (x-5.5)**2 + (y-5.5)**2 < 39 and 1<=z<=3},
        'two_components': {(x,y,z) for x,y,z in product(range(2),range(2),range(2))}.union({(x+7,y+7,z+7) for x,y,z in product(range(2),range(2),range(2))}),
        'sphere': {(x,y,z) for x,y,z in product(range(18),repeat=3) if (x-8.5)**2 + (y-8.5)**2+(z-8.5)**2 <= 7.9**2}
    }
    for name,vox in samples.items():
        f,g,nonmf,components,anchors=test(vox)
        print(f'{name:15s} voxels={len(vox):5d} faces={f:5d} gluing_edges={g:5d} nonmanifold_edges={nonmf:3d} edge_components={components:2d} depth_anchors={anchors:2d}')
    for name, vox in samples.items():
        faces=faces_of_voxels(vox)
        recs,glue,nonmf=encode(faces)
        groups=defaultdict(list)
        stacks=defaultdict(list)
        for fi,rec in enumerate(recs):
            normal,side,quad=rec
            stacks[(normal,frozenset(quad))].append(fi)
            for ei in range(4):
                groups[common_planar_edge(rec,ei)].append((fi,ei))
        g_simple=sum(len(v)==2 for v in groups.values());g_ambig=sum(len(v)>2 for v in groups.values())
        g_max=max(map(len,groups.values()), default=0)
        overlaid=sum(len(s)>1 for s in stacks.values())
        max_faces=max(map(len,stacks.values()), default=0)
        print(f'overlap {name:15s}: projected_edges={len(groups):5d} unique_glue={g_simple:5d} ambiguous_edges={g_ambig:5d} max_halfedges_per_proj_edge={g_max:2d} stacked_lozenge_positions={overlaid:4d} maximum_stack={max_faces:2d}')