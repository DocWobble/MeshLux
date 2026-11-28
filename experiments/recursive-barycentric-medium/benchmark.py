"""Reproducible identical-volume comparisons, including a real octree baseline.

Comparisons concern exact integer voxel occupancy only. No lossy resampling;
voxel bitmap and octree baselines include their bounding-domain headers.
These are baseline representations, not claims about SOTA mesh compression.
"""
import json,struct,time,zlib
from geometric_medium import GeometricMedium,sample_solid,BitWriter,uvar,svar


def bbox(voxels):
    xyz=list(zip(*voxels)) if voxels else [(0,),(0,),(0,)]
    mins=tuple(min(v) for v in xyz)
    lengths=tuple(max(v)-min(v)+1 for v in xyz)
    return mins,lengths


def voxel_bitmap(voxels):
    mins,(nx,ny,nz)=bbox(voxels)
    mask=bytearray((nx*ny*nz+7)//8)
    for x,y,z in voxels:
        index=((x-mins[0])*ny+(y-mins[1]))*nz+(z-mins[2])
        mask[index//8]|=1<<(7-index%8)
    header=struct.pack('<6i',*mins,nx,ny,nz)
    return header+mask


def octree(voxels):
    mins,lens=bbox(voxels)
    n=1
    while n<max(lens):n*=2
    shifted={(x-mins[0],y-mins[1],z-mins[2]) for x,y,z in voxels}
    writer=BitWriter()
    def traverse(points,size,x0,y0,z0):
        if not points:writer.write(0);return
        writer.write(1)
        if len(points)==size**3:
            writer.write(0);return
        writer.write(1)
        if size==1:raise ValueError('Bad octree split')
        h=size//2
        groups=[set() for _ in range(8)]
        for x,y,z in points:
            idx=(int(x>=x0+h)<<2)|(int(y>=y0+h)<<1)|int(z>=z0+h)
            groups[idx].add((x,y,z))
        for dx in range(2):
            for dy in range(2):
                for dz in range(2):
                    i=(dx<<2)|(dy<<1)|dz
                    traverse(groups[i],h,x0+dx*h,y0+dy*h,z0+dz*h)
    traverse(shifted,n,0,0,0)
    header=struct.pack('<6i',*mins,*lens)+uvar(n)+uvar(writer.bitcount)
    return header+writer.done()


def sparse_xyz(voxels):
    return b''.join(struct.pack('<iii',*v) for v in sorted(voxels))


def run():
    rows=[]
    for name in ('cube','sphere','torus','shell','overlap','linked'):
        source=sample_solid(name);t0=time.perf_counter()
        codec=GeometricMedium.from_voxels(source)
        geom=codec.to_bytes()
        encoded_at=time.perf_counter()
        assert GeometricMedium.from_bytes(geom).voxels()==source
        decoded_at=time.perf_counter()
        other={'voxel_bitmap':voxel_bitmap(source),'octree':octree(source),'sparse_xyz':sparse_xyz(source)}
        row={'shape':name,'voxels':len(source),'faces':codec.face_count(),'hexagons':len(codec.columns), 'subdivision_levels':codec.levels,'rblc_raw_bytes':len(geom),'rblc_zlib_bytes':len(codec.packed()),
             'voxel_bitmap_zlib_bytes':len(zlib.compress(other['voxel_bitmap'],9)),
             'octree_zlib_bytes':len(zlib.compress(other['octree'],9)),
             'sparse_xyz_zlib_bytes':len(zlib.compress(other['sparse_xyz'],9)),
             'encode_ms':round(1000*(encoded_at-t0),3),'decode_ms':round(1000*(decoded_at-encoded_at),3)}
        rows.append(row)
    print(json.dumps(rows,indent=2))
    return rows
if __name__=='__main__':run()
