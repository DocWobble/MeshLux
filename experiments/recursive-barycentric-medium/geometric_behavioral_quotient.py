"""Exact geometry-derived behavioral quotient of the RBLC scattering medium.

Given a fixed cubical region, construct the same six-port discrete wave dynamics
as response_operator.GeometricResponse but with exact Fraction coefficients.

The compiler finds the coarsest *input-compatible equitable partition* of
internal incoming wave ports: all states in one class have the same external
input coefficients, and their total couplings into each class agree. Thus the
synchronous subspace is invariant, and the external behavior for zero initial
internal state is identical at every timestep, not just over a test horizon.

This is a lossless *behavioral* reduction for specified boundary interactions,
NOT lossless recovery of every internal state: antisymmetric/internal modes can
be invisible to the boundary. Changing the external ports or initial state can
change the correct quotient. A quotient might have no savings on irregular
networks. Graph equitable partitions are established mathematics; this module
provides an exact geometry-native compiler for this specific wave network.
"""
from __future__ import annotations
from collections import defaultdict
from dataclasses import dataclass
from fractions import Fraction
from typing import Iterable

from geometric_medium import GeometricMedium, adjacent, OPPOSITE

Port = tuple[int, int, int, int]
Site = tuple[int, int, int]
Q = Fraction


def _accum(dst: dict[int,Q], j: int, val: Q) -> None:
    if not val:
        return
    out = dst.get(j,Q(0)) + val
    if out:
        dst[j] = out
    else:
        dst.pop(j,None)


@dataclass
class RationalBoundaryModel:
    """Sparse exact state-space of the original six-port wave dynamics."""
    internal: tuple[Port,...]
    external: tuple[Port,...]
    A: tuple[dict[int,Q], ...]  # internal incoming(t+1) <- internal incoming(t)
    B: tuple[dict[int,Q], ...]  # internal incoming(t+1) <- external incoming(t)
    C: tuple[dict[int,Q], ...]  # outgoing(t) <- internal incoming(t)
    D: tuple[dict[int,Q], ...]  # outgoing(t) <- external incoming(t)

    @classmethod
    def compile(cls, medium: GeometricMedium, region: Iterable[Site]) -> 'RationalBoundaryModel':
        sites=set(region)
        if not sites or not all(medium.contains(*site) for site in sites):
            raise ValueError('Region must contain occupied cubical sites')
        ports={site:tuple(d for d in range(6) if medium.contains(*adjacent(site,d))) for site in sorted(sites)}
        ins=tuple((*site,d) for site,ds in ports.items() for d in ds if adjacent(site,d) in sites)
        ext=tuple((*site,d) for site,ds in ports.items() for d in ds if adjacent(site,d) not in sites)
        if not ext:
            raise ValueError('The region needs at least one connected external port')
        imap={p:i for i,p in enumerate(ins)}
        emap={p:i for i,p in enumerate(ext)}
        A=[{} for _ in ins]; B=[{} for _ in ins]
        C=[{} for _ in ext]; D=[{} for _ in ext]
        for site,ds in ports.items():
            degree=len(ds)
            if not degree:
                continue
            for src in ds:
                source=(*site,src)
                src_internal=source in imap
                src_i=imap[source] if src_internal else emap[source]
                for dest in ds:
                    coef=Q(2,degree)-(1 if src==dest else 0)
                    if not coef:continue
                    nei=adjacent(site,dest)
                    if nei in sites:
                        target=imap[(*nei,OPPOSITE[dest])]
                        _accum((A if src_internal else B)[target],src_i,coef)
                    else:
                        target=emap[(*site,dest)]
                        _accum((C if src_internal else D)[target],src_i,coef)
        return cls(ins,ext,tuple(A),tuple(B),tuple(C),tuple(D))


@dataclass
class BehavioralQuotient:
    """Exact invariant embedding: x_full=P*x_small for zero initial state.

    A P = P Abar, B=P Bbar, Cbar=C P, Dbar=D.
    All four equalities use exact rational arithmetic.
    """
    original: RationalBoundaryModel
    classes: tuple[tuple[int,...],...]
    color: tuple[int,...]
    A: tuple[dict[int,Q],...]
    B: tuple[dict[int,Q],...]
    C: tuple[dict[int,Q],...]
    D: tuple[dict[int,Q],...]
    rounds: int

    @property
    def full_states(self)->int:return len(self.original.internal)
    @property
    def quotient_states(self)->int:return len(self.classes)
    @property
    def eliminated(self)->int:return self.full_states-self.quotient_states

    def verify_exact(self)->bool:
        m=self.original
        # A P = P Abar and B=P Bbar
        for i,row in enumerate(m.A):
            k=self.color[i]
            totals:dict[int,Q]={}
            for j,v in row.items():
                _accum(totals,self.color[j],v)
            if totals!=self.A[k] or m.B[i]!=self.B[k]:return False
        # Cbar=C P and Dbar=D
        for e,row in enumerate(m.C):
            summed:dict[int,Q]={}
            for i,v in row.items():_accum(summed,self.color[i],v)
            if summed!=self.C[e] or m.D[e]!=self.D[e]:return False
        return True

    def matrices(self):
        """Return NumPy A,B,C,D, leaving rational certificates accessible."""
        import numpy as np
        p=len(self.classes);e=len(self.original.external)
        def dense(rows,ncols):
            mat=np.zeros((len(rows),ncols),dtype=float)
            for i,row in enumerate(rows):
                for j,v in row.items():mat[i,j]=float(v)
            return mat
        return dense(self.A,p),dense(self.B,e),dense(self.C,p),dense(self.D,e)

    def energy_normalized_matrices(self):
        """Orthonormal synchronous coordinates, with physical energy preserved.

        A class of m identical internal amplitudes contributes m*a**2 to
        energy. Rescale each class amplitude by sqrt(m) so the reduced
        transfer is isometric in ordinary Euclidean coordinates.
        """
        import numpy as np
        A,B,C,D=self.matrices()
        sizes=np.sqrt(np.asarray([len(c) for c in self.classes], dtype=float))
        return (sizes[:,None]*A/sizes[None,:],sizes[:,None]*B,
                C/sizes[None,:],D)

    def evolve(self, inputs):
        """Exact-for-the-model quotient evolution from zero interior state.

        Values evaluated numerically; reduction coefficients remain rational.
        """
        import numpy as np
        values=np.asarray(inputs,dtype=float)
        if values.ndim!=2 or values.shape[1]!=len(self.original.external):
            raise ValueError('Expected [time, boundary ports] input array')
        A,B,C,D=self.matrices()
        x=np.zeros(self.quotient_states,dtype=float)
        y=np.zeros_like(values)
        for t,u in enumerate(values):
            y[t]=C@x+D@u
            x=A@x+B@u
        return y

    def transfer(self, z: complex):
        """Full infinite-horizon transfer at any non-pole complex z."""
        import numpy as np
        A,B,C,D=self.matrices()
        return D+z*C@np.linalg.solve(np.eye(len(A))-z*A,B)

    def summary(self)->dict:
        return {'wave_states':self.full_states,'behavioral_states':self.quotient_states,
                'eliminated':self.eliminated,'reduction_factor':
                (self.full_states/self.quotient_states if self.quotient_states else float('inf')),
                'refinement_rounds':self.rounds,'exact_certificate':self.verify_exact(),
                'boundary_ports':len(self.original.external)}


def compile_quotient(medium: GeometricMedium, region: Iterable[Site])->BehavioralQuotient:
    model=RationalBoundaryModel.compile(medium,region)
    n=len(model.internal)
    if not n:
        return BehavioralQuotient(model,(),(),(),(),model.C,model.D,0)
    # Inputs form the initial partition. Identical input coupling guarantees
    # that x starts in the subspace of states constant on each color class.
    by_input={}
    colors=[]
    for row in model.B:
        sig=tuple(sorted(row.items()))
        colors.append(by_input.setdefault(sig,len(by_input)))
    rounds=0
    while True:
        classes=max(colors)+1
        keys={};new=[]
        for i,row in enumerate(model.A):
            reduced={}
            for j,val in row.items():_accum(reduced,colors[j],val)
            signature=(colors[i],tuple(sorted(reduced.items())))
            new.append(keys.setdefault(signature,len(keys)))
        rounds+=1
        if new==colors:break
        colors=new
        if rounds>n+1:
            raise AssertionError('Equitable partition must stabilize')
    cl=[[] for _ in range(max(colors)+1)]
    for i,k in enumerate(colors):cl[k].append(i)
    aa=[];bb=[]
    for indices in cl:
        i=indices[0]
        summed={}
        for j,v in model.A[i].items():_accum(summed,colors[j],v)
        aa.append(summed);bb.append(dict(model.B[i]))
    cc=[]
    for row in model.C:
        summed={}
        for i,v in row.items():_accum(summed,colors[i],v)
        cc.append(summed)
    result=BehavioralQuotient(model,tuple(tuple(i) for i in cl),tuple(colors),
            tuple(aa),tuple(bb),tuple(cc),model.D,rounds)
    if not result.verify_exact():
        raise AssertionError('The compiled quotient failed its exact algebra certificate')
    return result


def symmetric_resonator(length:int=8,arms:int=4):
    """Cubic-lattice resonator with identical branches and one access port.

    The access voxel is not in the compiled region. The exact boundary
    observables cannot distinguish permutations of identical branches.
    """
    if length<1 or not 2<=arms<=4:
        raise ValueError('length>=1 and 2 <= arms <=4 required')
    dirs=[(1,0,0),(-1,0,0),(0,1,0),(0,-1,0)][:arms]
    hub=(0,0,0)
    region={hub}
    for dx,dy,dz in dirs:
        region.update((dx*j,dy*j,dz*j) for j in range(1,length+1))
    access=(0,0,1)
    geometry=GeometricMedium.from_voxels(region|{access})
    return geometry,region,access


def demo():
    import numpy as np
    geo,region,_=symmetric_resonator(length=10)
    q=compile_quotient(geo,region)
    rng=np.random.default_rng(19)
    inp=rng.normal(size=(100,len(q.original.external)))
    from response_operator import GeometricResponse
    full=GeometricResponse.compile(geo,region)
    err=np.max(np.abs(full.run_internal(inp)-q.evolve(inp)))
    print(q.summary(), 'max_external_error=',err)
    assert err<1e-10


if __name__=='__main__':demo()
