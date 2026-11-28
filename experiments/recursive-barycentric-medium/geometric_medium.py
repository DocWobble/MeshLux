"""Recursive Barycentric Lattice Codec (RBLC), v1.

A lossless *cubical volume* encoding. The geometric substrate is a hexagonal
array of six-sector triangles. Each sector recursively subdivides into four
triangles; its occupied geometric subregions encode consecutive addresses
along the cube-projection fiber. Surfaces, 3D adjacency, component topology
and lossless scattering dynamics are derived, never stored as edge tables.

This is a working geometric codec and computation substrate; not a claim of
universal optimal compression or an exact arbitrary floating-point mesh codec.
"""
from __future__ import annotations

from dataclasses import dataclass
from collections import deque
from typing import Iterable, Iterator
import math
import zlib

# An isometric projection maps 3D cube (x,y,z) to (q,r,h)=(x-z,y-z,z).
# The 3D adjacency graph is completely recoverable from these six operations:
NEIGHBORS = ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (-1, -1, 1), (1, 1, -1))
DIR_NAMES = ('+X','-X','+Y','-Y','+Z','-Z')
OPPOSITE = (1,0,3,2,5,4)
MAGIC = b'RBLC'
VERSION = 2
ZERO = '0'
ONE = '1'


def project(x: int, y: int, z: int) -> tuple[int, int, int]:
    return x-z,y-z,z


def lift(q: int, r: int, h: int) -> tuple[int, int, int]:
    return q+h,r+h,h


def adjacent(c: tuple[int,int,int], direction: int) -> tuple[int,int,int]:
    a,b,d = NEIGHBORS[direction]
    return c[0]+a,c[1]+b,c[2]+d


# Node is either '0' (unoccupied triangle), '1' (occupied triangle), or a
# tuple of exactly 4 child triangles in the deterministic 4-way refinement.
Node = str | tuple


def put(node: Node, depth: int, index: int, value: bool) -> Node:
    """Modify one leaf; collapse any four identically occupied children."""
    if index < 0 or index >= 4**depth:
        raise ValueError('Depth index outside triangular region')
    target = ONE if value else ZERO
    if depth == 0:
        return target
    if isinstance(node,str):
        if node == target:
            return node
        children = (node,)*4
    else:
        children = node
    group = 4**(depth-1)
    i,rem = divmod(index,group)
    updated = list(children)
    updated[i] = put(updated[i],depth-1,rem,value)
    if all(ch == updated[0] and isinstance(ch,str) for ch in updated):
        return updated[0]
    return tuple(updated)


def xor_nodes(a:Node,b:Node,depth:int)->Node:
    """Boolean symmetric difference directly on the geometric hierarchy."""
    if a==b:return ZERO
    if isinstance(a,str) and isinstance(b,str):return ONE
    if depth==0:raise ValueError('Inconsistent leaf')
    ac=(a,)*4 if isinstance(a,str) else a
    bc=(b,)*4 if isinstance(b,str) else b
    c=tuple(xor_nodes(ac[i],bc[i],depth-1) for i in range(4))
    return c[0] if all(x==c[0] and isinstance(x,str) for x in c) else c


def majority_nodes(a:Node,b:Node,c:Node,depth:int)->Node:
    """Predict occupancy from three preceding geometric neighbors (no extra bits)."""
    if a==b or a==c:return a
    if b==c:return b
    if depth==0:
        return ONE if (a==ONE)+(b==ONE)+(c==ONE)>=2 else ZERO
    if all(isinstance(x,str) for x in (a,b,c)):
        return ONE if (a==ONE)+(b==ONE)+(c==ONE)>=2 else ZERO
    groups=[(n,)*4 if isinstance(n,str) else n for n in (a,b,c)]
    new=tuple(majority_nodes(groups[0][i],groups[1][i],groups[2][i],depth-1) for i in range(4))
    return new[0] if all(x==new[0] and isinstance(x,str) for x in new) else new


def node_xor_set(a:tuple[Node,...],b:tuple[Node,...],depth:int)->tuple[Node,...]:
    return tuple(xor_nodes(x,y,depth) for x,y in zip(a,b))


def predict_set(north:tuple[Node,...],west:tuple[Node,...],northwest:tuple[Node,...],depth:int)->tuple[Node,...]:
    return tuple(majority_nodes(north[i],west[i],northwest[i],depth) for i in range(6))


def fill_range(node:Node,depth:int,left:int,right:int,value:bool)->Node:
    """Set an entire depth interval using geometry, without visiting voxels."""
    length=4**depth
    if left>=right or right<=0 or left>=length:return node
    target=ONE if value else ZERO
    if left<=0 and right>=length:return target
    if depth==0:return target
    if node==target:return node
    children=(node,)*4 if isinstance(node,str) else node
    k=4**(depth-1)
    result=tuple(fill_range(children[i],depth-1,left-i*k,right-i*k,value) for i in range(4))
    return result[0] if all(n==result[0] and isinstance(n,str) for n in result) else result


def occupied_intervals(node:Node,depth:int,first:int=0)->list[tuple[int,int]]:
    """Return sorted maximal occupied depth intervals of this planar triangle."""
    if node==ZERO:return []
    if node==ONE:return [(first,first+4**depth)]
    k=4**(depth-1)
    result=[]
    for i,child in enumerate(node):
        for left,right in occupied_intervals(child,depth-1,first+i*k):
            if result and result[-1][1]==left:
                result[-1]=(result[-1][0],right)
            else: result.append((left,right))
    return result


def subtract_intervals(a:list[tuple[int,int]],b:list[tuple[int,int]])->list[tuple[int,int]]:
    """Exact interval A minus B for sorted, disjoint, half-open integer intervals."""
    result=[];j=0
    for lo,hi in a:
        pos=lo
        while j<len(b) and b[j][1]<=pos:j+=1
        k=j
        while k<len(b) and b[k][0]<hi:
            if b[k][0]>pos:result.append((pos,min(hi,b[k][0])))
            pos=max(pos,b[k][1])
            if pos>=hi:break
            k+=1
        if pos<hi:result.append((pos,hi))
    return result


def at(node: Node, depth: int, index: int) -> bool:
    if index < 0 or index >= 4**depth:
        return False
    while isinstance(node,tuple):
        depth -= 1
        k = 4**depth
        i,index = divmod(index,k)
        node = node[i]
    return node == ONE


def filled_indices(node: Node, depth: int, first: int = 0) -> Iterator[int]:
    if node == ZERO:
        return
    if node == ONE:
        yield from range(first,first+4**depth)
    else:
        length = 4**(depth-1)
        for i,ch in enumerate(node):
            yield from filled_indices(ch,depth-1,first+i*length)


def walk_triangles(node: Node, depth: int, path: tuple[int,...]=()) -> Iterator[tuple[tuple[int,...], bool]]:
    """Return selected planar triangular regions; no hidden per-vertex data."""
    if isinstance(node,str):
        yield path, node==ONE
    else:
        if depth == 0 or len(node) != 4:
            raise ValueError('Malformed geometric subdivision')
        for i,ch in enumerate(node):
            yield from walk_triangles(ch,depth-1,path+(i,))


class BitWriter:
    def __init__(self):
        self.buf=bytearray()
        self.bitcount=0
    def write(self,value: int):
        if self.bitcount % 8 == 0:
            self.buf.append(0)
        if value:
            self.buf[-1]|=1 << (7-self.bitcount%8)
        self.bitcount+=1
    def done(self) -> bytes:
        return bytes(self.buf)


class BitReader:
    def __init__(self,data: bytes,bits: int):
        if bits > len(data)*8 or bits < 0:
            raise ValueError('Truncated triangle pattern')
        self.data,self.bits,self.i=data,bits,0
    def read(self) -> int:
        if self.i>=self.bits:
            raise ValueError('Truncated triangle tree')
        i=self.i
        self.i+=1
        return (self.data[i//8]>>(7-i%8))&1


def encode_node(w: BitWriter,node: Node):
    # 0=empty, 10=full, 11=refined; only occupied/unoccupied primitive states.
    if node==ZERO:
        w.write(0)
    elif node==ONE:
        w.write(1);w.write(0)
    else:
        w.write(1);w.write(1)
        for ch in node: encode_node(w,ch)


def decode_node(r: BitReader,depth: int) -> Node:
    if not r.read():return ZERO
    if not r.read():return ONE
    if depth==0:
        raise ValueError('Subdivided beyond allowed resolution')
    c=tuple(decode_node(r,depth-1) for _ in range(4))
    if all(x==c[0] and isinstance(x,str) for x in c):
        raise ValueError('Noncanonical redundant triangle subdivision')
    return c


def uvar(v: int) -> bytes:
    if v<0:raise ValueError('Negative unsigned varint')
    b=bytearray()
    while v>127:
        b.append((v&127)|128)
        v >>= 7
    b.append(v)
    return bytes(b)


def svar(v:int)->bytes:
    return uvar(v*2 if v>=0 else -2*v-1)


class Reader:
    def __init__(self,data:bytes):
        self.data,self.i=data,0
    def take(self,n:int)->bytes:
        if n<0 or self.i+n>len(self.data):
            raise ValueError('Truncated geometric codec')
        d=self.data[self.i:self.i+n]
        self.i+=n
        return d
    def uv(self)->int:
        value=0
        for i in range(11):
            b=self.take(1)[0]
            value|=(b&127)<<(7*i)
            if not b&128:
                return value
        raise ValueError('Invalid varint')
    def sv(self)->int:
        v=self.uv()
        return v//2 if v%2==0 else -(v//2)-1


@dataclass
class GeometricMedium:
    """Six triangles per (q,r) hexagon; each triangle a 4-ary depth tree.

    columns: (q,r)->tuple[6 nodes], where primitive values are 0/1.
    There is no stored face list, gluing table, mesh adjacency, or XYZ list.
    """
    q0:int
    r0:int
    nq:int
    nr:int
    h0:int
    levels:int
    columns:dict[tuple[int,int],tuple[Node,...]]

    @property
    def sector_length(self)->int: return 4**self.levels
    @property
    def capacity(self)->int: return 6*self.sector_length

    @classmethod
    def from_voxels(cls, voxels: Iterable[tuple[int,int,int]], margin: int=0)->GeometricMedium:
        src=set(voxels)
        if not src: return cls(0,0,1,1,0,0,{})
        projections=[project(*v) for v in src]
        q0=min(c[0] for c in projections)-margin
        r0=min(c[1] for c in projections)-margin
        nq=max(c[0] for c in projections)-q0+1+margin
        nr=max(c[1] for c in projections)-r0+1+margin
        h0=min(c[2] for c in projections)
        span=max(c[2] for c in projections)-h0+1
        levels=0
        while 6*4**levels<span:levels+=1
        result=cls(q0,r0,nq,nr,h0,levels,{})
        for q,r,h in sorted(projections):
            result.set(q,r,h,True)
        return result

    @classmethod
    def from_box(cls,x0:int,x1:int,y0:int,y1:int,z0:int,z1:int)->GeometricMedium:
        """Compile a full cuboid in time proportional to its projected area.

        No 3D voxels or mesh surface are materialized. Each projected hexagon
        contains one exact integer depth interval. All six face directions
        subsequently derive from this same encoded geometry.
        """
        if not (x1>x0 and y1>y0 and z1>z0):raise ValueError('Empty cuboid')
        q0=x0-z1+1;r0=y0-z1+1
        nq=x1-z0-q0;nr=y1-z0-r0
        levels=0
        while 6*4**levels<z1-z0:levels+=1
        result=cls(q0,r0,nq,nr,z0,levels,{})
        for q in range(q0,q0+nq):
            for r in range(r0,r0+nr):
                lo=max(z0,x0-q,y0-r)
                hi=min(z1,x1-q,y1-r)
                if lo>=hi:continue
                nodes=[]
                for sector in range(6):
                    first=z0+sector*result.sector_length
                    nodes.append(fill_range(ZERO,levels,lo-first,hi-first,True))
                result.columns[q,r]=tuple(nodes)
        return result

    def fiber_intervals(self,q:int,r:int)->list[tuple[int,int]]:
        """Occupied depth ranges [h_start,h_end), derived without expansion."""
        nodes=self.columns.get((q,r))
        if nodes is None:return []
        found=[]
        for s,node in enumerate(nodes):
            first=self.h0+s*self.sector_length
            for lo,hi in occupied_intervals(node,self.levels,first):
                if found and found[-1][1]==lo:
                    found[-1]=(found[-1][0],hi)
                else:found.append((lo,hi))
        return found

    def voxel_count(self)->int:
        return sum(hi-lo for q,r in self.columns for lo,hi in self.fiber_intervals(q,r))

    def face_strips(self)->Iterator[tuple[int,int,int,int,int]]:
        """Direct compressed-domain exposed boundary as directional depth strips.

        Yields (q,r,d,h_start,h_end). Each h in that range corresponds to an
        exposed 3D square face oriented d. No voxel enumeration, mesh
        triangulation, or explicit face-edge records are needed.
        """
        intervals={cell:self.fiber_intervals(*cell) for cell in self.columns}
        for (q,r),inside in intervals.items():
            for d,(dq,dr,dh) in enumerate(NEIGHBORS):
                other=intervals.get((q+dq,r+dr),[])
                neighbor_at_h=[(lo-dh,hi-dh) for lo,hi in other]
                for lo,hi in subtract_intervals(inside,neighbor_at_h):
                    yield q,r,d,lo,hi

    def face_count(self)->int:
        return sum(hi-lo for _,_,_,lo,hi in self.face_strips())

    def valid_address(self,q:int,r:int,h:int)->bool:
        return self.q0<=q<self.q0+self.nq and self.r0<=r<self.r0+self.nr and self.h0<=h<self.h0+self.capacity

    def contains(self,q:int,r:int,h:int)->bool:
        if not self.valid_address(q,r,h):return False
        c=self.columns.get((q,r))
        if c is None:return False
        sector,index=divmod(h-self.h0,self.sector_length)
        return at(c[sector],self.levels,index)

    def set(self,q:int,r:int,h:int,occupied:bool=True):
        if not self.valid_address(q,r,h):
            raise ValueError('Coordinate lies outside allocated planar/depth region')
        c=self.columns.get((q,r),(ZERO,)*6)
        sector,index=divmod(h-self.h0,self.sector_length)
        modified=list(c)
        modified[sector]=put(c[sector],self.levels,index,occupied)
        if all(n==ZERO for n in modified):
            self.columns.pop((q,r),None)
        else:
            self.columns[q,r]=tuple(modified)

    def contains_xyz(self,x:int,y:int,z:int)->bool:
        return self.contains(*project(x,y,z))

    def set_xyz(self,x:int,y:int,z:int,occupied:bool=True):
        self.set(*project(x,y,z),occupied)

    def projected_voxels(self)->Iterator[tuple[int,int,int]]:
        d=self.sector_length
        for (q,r),sector_nodes in sorted(self.columns.items()):
            for s,node in enumerate(sector_nodes):
                for i in filled_indices(node,self.levels,s*d):
                    yield q,r,self.h0+i

    def voxels(self)->set[tuple[int,int,int]]:
        return {lift(*c) for c in self.projected_voxels()}

    def face_set(self)->set[tuple[int,int,int,int]]:
        """Expand exposed face strips only when an explicit surface is needed."""
        return {(q+h,r+h,h,d) for q,r,d,lo,hi in self.face_strips() for h in range(lo,hi)}

    def local_faces(self,q:int,r:int,h:int)->set[tuple[int,int,int,int]]:
        """Faces potentially changed by toggling voxel at q,r,h, locally only."""
        faces=set()
        for c in [(q,r,h)]+[adjacent((q,r,h),d) for d in range(6)]:
            if not self.contains(*c):continue
            x,y,z=lift(*c)
            for d in range(6):
                if not self.contains(*adjacent(c,d)):
                    faces.add((x,y,z,d))
        return faces

    def edit_xyz(self,x:int,y:int,z:int,occupied:bool)->dict:
        q,r,h=project(x,y,z)
        before=self.local_faces(q,r,h)
        self.set(q,r,h,occupied)
        after=self.local_faces(q,r,h)
        return {'added': after-before,'removed':before-after,
                'changed':len(after^before), 'changed_columns':{(q,r)}}

    def components(self)->list[set[tuple[int,int,int]]]:
        remaining=set(self.projected_voxels())
        out=[]
        while remaining:
            start=remaining.pop()
            comp={start};queue=deque([start])
            while queue:
                c=queue.popleft()
                for d in range(6):
                    v=adjacent(c,d)
                    if v in remaining:
                        remaining.remove(v);comp.add(v);queue.append(v)
            out.append(comp)
        return out

    def planar_triangles(self)->Iterator[tuple[int,int,int,tuple[int,...],bool]]:
        """Explicit cells (q,r,sector,child_path,Boolean occupancy)."""
        for (q,r),nodes in sorted(self.columns.items()):
            for sector,node in enumerate(nodes):
                for path,state in walk_triangles(node,self.levels):
                    yield q,r,sector,path,state

    def to_bytes(self,predictive:bool=True)->bytes:
        """Serialize triangular occupancy; v2 predicts each hexagon from neighbors.

        Prediction uses the Boolean majority of the three previously decoded
        planar neighboring hexagons at the same depth addresses. Only the XOR
        corrections are recorded as recursively selected triangular subunits.
        There is no per-voxel or per-face connectivity stream.
        """
        if not (self.nq>0 and self.nr>0 and 0<=self.levels<=14):
            raise ValueError('Invalid geometric bounds')
        output=bytearray(MAGIC+bytes([VERSION if predictive else 1]))
        items=[]
        empty=(ZERO,)*6
        for q in range(self.q0,self.q0+self.nq):
            for r in range(self.r0,self.r0+self.nr):
                c=self.columns.get((q,r),empty)
                if len(c)!=6:raise ValueError('Invalid hexagonal cell')
                if predictive:
                    pred=predict_set(self.columns.get((q-1,r),empty),
                                     self.columns.get((q,r-1),empty),
                                     self.columns.get((q-1,r-1),empty),self.levels)
                    c=node_xor_set(c,pred,self.levels)
                if not all(n==ZERO for n in c):
                    index=(q-self.q0)*self.nr+(r-self.r0)
                    w=BitWriter()
                    for n in c:encode_node(w,n)
                    items.append((index,w))
        for v in (self.q0,self.r0,self.nq,self.nr,self.h0,self.levels,len(items)):
            output+=svar(v)
        last=-1
        for index,w in items:
            output+=uvar(index-last-1)
            last=index
            output+=uvar(w.bitcount)
            output+=w.done()
        return bytes(output)

    @classmethod
    def from_bytes(cls,data:bytes)->GeometricMedium:
        rd=Reader(data)
        if rd.take(4)!=MAGIC:
            raise ValueError('Bad codec identifier')
        version=rd.take(1)[0]
        if version not in (1,2):raise ValueError('Unsupported codec version')
        q0,r0,nq,nr,h0,levels,ncols=(rd.sv() for _ in range(7))
        if not (0<nq<=1_000_000 and 0<nr<=1_000_000 and 0<=levels<=14 and 0<=ncols<=nq*nr and nq*nr<=5_000_000):
            raise ValueError('Invalid codec dimensions')
        result=cls(q0,r0,nq,nr,h0,levels,{})
        edits={}
        index=-1
        for _ in range(ncols):
            index+=rd.uv()+1
            if index>=nq*nr:raise ValueError('Column outside planar raster')
            bitcount=rd.uv()
            if bitcount<6 or bitcount>10_000_000:raise ValueError('Bad tree length')
            bs=rd.take((bitcount+7)//8)
            br=BitReader(bs,bitcount)
            nodes=tuple(decode_node(br,levels) for _ in range(6))
            if br.i!=bitcount or all(n==ZERO for n in nodes):
                raise ValueError('Noncanonical column or unused bits')
            if bitcount%8 and (bs[-1] & ((1<<(8-bitcount%8))-1)):
                raise ValueError('Nonzero padding bits')
            q=q0+index//nr;r=r0+index%nr
            edits[q,r]=nodes
        if rd.i!=len(data):raise ValueError('Trailing bytes')
        if version==1:
            result.columns=edits
        else:
            empty=(ZERO,)*6
            for q in range(q0,q0+nq):
                for r in range(r0,r0+nr):
                    pred=predict_set(result.columns.get((q-1,r),empty),
                                     result.columns.get((q,r-1),empty),
                                     result.columns.get((q-1,r-1),empty),levels)
                    c=node_xor_set(pred,edits.get((q,r),empty),levels)
                    if not all(n==ZERO for n in c):
                        result.columns[q,r]=c
        return result

    def packed(self)->bytes:
        """Optional lossless entropy stage; geometric payload remains unchanged."""
        return b'RBLZ'+zlib.compress(self.to_bytes(),9)

    @classmethod
    def unpack(cls,data:bytes)->GeometricMedium:
        if data.startswith(b'RBLZ'):
            return cls.from_bytes(zlib.decompress(data[4:]))
        return cls.from_bytes(data)


class SubtriangleWaveField:
    """Scale-multiplexed dynamic field on the *same* recursive planar lattice.

    Coarse triangles through level L encode voxel occupancy along a depth
    fiber. Each occupied finest triangle is refined two MORE times, producing
    16 scalar-addressable subtriangles. Six positions represent the six
    directed 3D wave ports; the other 10 are currently unused. An atom is
    addressed by (q,r,root-sector,base4-depth-path,port-subpath).

    Every occupied atom carries one number. No independent XYZ-wave lattice,
    face IDs, mesh edge list, or physical direction array is stored per atom.
    """
    def __init__(self,geometry:GeometricMedium):
        self.geometry=geometry
        self.atoms:dict[tuple[int,...],float]={}

    def address(self,q:int,r:int,h:int,d:int)->tuple[int,...]:
        if not 0<=d<6:raise ValueError('Invalid wave port')
        if not self.geometry.contains(q,r,h):
            raise ValueError('No occupied voxel at wave atom location')
        offset=h-self.geometry.h0
        sector,remaining=divmod(offset,self.geometry.sector_length)
        path=[]
        for n in range(self.geometry.levels-1,-1,-1):
            length=4**n
            digit,remaining=divmod(remaining,length)
            path.append(digit)
        return (q,r,sector,*path,d//4,d%4)

    def read(self,q:int,r:int,h:int,d:int)->float:
        return self.atoms.get(self.address(q,r,h,d),0.)

    def write(self,q:int,r:int,h:int,d:int,value:float):
        address=self.address(q,r,h,d)
        if not math.isfinite(value):raise ValueError('Nonfinite wave state')
        if value==0:self.atoms.pop(address,None)
        else:self.atoms[address]=float(value)

    def events(self)->Iterator[tuple[int,int,int,int,float]]:
        """Decode fine-scale triangular addresses into wave physical channels."""
        L=self.geometry.levels
        for address,value in self.atoms.items():
            q,r,sector=address[:3]
            digits=address[3:3+L]
            i=0
            for digit in digits:i=4*i+digit
            h=self.geometry.h0+sector*self.geometry.sector_length+i
            d=4*address[-2]+address[-1]
            assert d<6
            yield q,r,h,d,value

    def energy(self)->float:
        return sum(v*v for v in self.atoms.values())


class GeometricWave:
    """Lossless 6-neighbor scattering on the live *hierarchical triangle states*.

    Each voxel's 3D wave state is encoded as six scalars in 2 additional
    levels of recursively subdivided triangles. Their physical connections
    are derived using the very same three-axis geometric lifting used for
    exact 3D reconstruction. S=2/d*11^T-I is orthogonal; routing permutes
    directed ports, so the squared-amplitude sum remains constant.
    """
    def __init__(self,geometry:GeometricMedium):
        self.geometry=geometry
        self.signal=SubtriangleWaveField(geometry)
        self.t=0

    def inject(self,q:int,r:int,h:int,amplitude:float=1.0):
        if not self.geometry.contains(q,r,h):
            raise ValueError('Source not in the geometry')
        ports=[d for d in range(6) if self.geometry.contains(*adjacent((q,r,h),d))]
        if not ports:raise ValueError('No propagation edge at source')
        for d in ports:
            v=self.signal.read(q,r,h,d)
            self.signal.write(q,r,h,d,v+amplitude/len(ports)**.5)

    def energy(self)->float:
        return self.signal.energy()

    def step(self):
        next_field=SubtriangleWaveField(self.geometry)
        for c in self.geometry.projected_voxels():
            ports=[d for d in range(6) if self.geometry.contains(*adjacent(c,d))]
            count=len(ports)
            if count==0:continue
            avg=2*sum(self.signal.read(*c,d) for d in ports)/count
            for d in ports:
                value=avg-self.signal.read(*c,d)
                if value:
                    nb=adjacent(c,d)
                    next_field.write(*nb,OPPOSITE[d],value)
        self.signal=next_field
        self.t+=1

    def voxel_intensity(self)->dict[tuple[int,int,int],float]:
        intensity={}
        for q,r,h,d,v in self.signal.events():
            intensity[q,r,h]=intensity.get((q,r,h),0.)+v*v
        return intensity


def sample_solid(name:str)->set[tuple[int,int,int]]:
    if name=='cube':
        return {(x,y,z) for x in range(5) for y in range(5) for z in range(5)}
    if name=='sphere':
        return {(x,y,z) for x in range(-8,9) for y in range(-8,9) for z in range(-8,9) if x*x+y*y+z*z<=64}
    if name=='torus':
        return {(x,y,z) for x in range(-9,10) for y in range(-9,10) for z in range(-4,5) if (math.hypot(x,y)-6)**2+z*z<=7.5}
    if name=='shell':
        return {(x,y,z) for x in range(7) for y in range(7) for z in range(7) if not (2<=x<=4 and 2<=y<=4 and 2<=z<=4)}
    if name=='overlap':
        cube={(x,y,z) for x in range(3) for y in range(3) for z in range(3)}
        return cube|{(x+9,y+9,z+9) for x,y,z in cube}
    if name=='linked':
        # Orthogonally oriented linked toroidal components; projected faces overlap.
        a={(x,y,z) for x in range(-9,10) for y in range(-9,10) for z in range(-3,4) if (math.hypot(x,y)-6)**2+z*z<=2.1}
        b={(x,y,z) for x in range(-3,4) for y in range(-9,10) for z in range(-9,10) if (math.hypot(y-5,z)-6)**2+x*x<=2.1}
        return a|b
    raise KeyError(name)


if __name__=='__main__':
    for name in ('cube','sphere','torus','shell','overlap','linked'):
        src=sample_solid(name)
        geo=GeometricMedium.from_voxels(src)
        stream=geo.to_bytes()
        restored=GeometricMedium.from_bytes(stream)
        assert restored.voxels()==src
        print(f'{name:9s} voxels={len(src):5} boundary_faces={len(geo.face_set()):5} fibers={len(geo.columns):4} levels={geo.levels} bytes={len(stream):5} zlib={len(geo.packed()):5} components={len(geo.components())}')
