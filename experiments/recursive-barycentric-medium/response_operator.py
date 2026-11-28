"""Exact finite-horizon boundary-response compilation for the geometric wave mesh.

For a chosen geometric subregion, eliminate its internal wave ports without
changing external input/output dynamics over the selected time horizon.
A single operator may replace many internal scattering steps. Memory and
phase are carried by the impulse-response kernel, not by another oscillator.

Requires numpy (core geometric_medium.py is standard-library-only).
"""
from __future__ import annotations
from dataclasses import dataclass
from typing import Iterable
import numpy as np
from geometric_medium import GeometricMedium,adjacent,OPPOSITE

Port=tuple[int,int,int,int]
Site=tuple[int,int,int]

@dataclass
class GeometricResponse:
    internal:tuple[Port,...]
    external:tuple[Port,...]
    A:np.ndarray
    B:np.ndarray
    C:np.ndarray
    D:np.ndarray
    # A maps internal arriving wave state at time t to state at t+1;
    # B maps external inputs to internal state at t+1;
    # C,D produce external outgoing waves at time t.

    @classmethod
    def compile(cls,medium:GeometricMedium,region:Iterable[Site])->'GeometricResponse':
        sites=set(region)
        if not sites:raise ValueError('Empty region')
        if not all(medium.contains(*c) for c in sites):
            raise ValueError('Region extends outside occupied geometry')
        internal=[]
        external=[]
        all_ports={}
        for c in sorted(sites):
            ports=[d for d in range(6) if medium.contains(*adjacent(c,d))]
            all_ports[c]=ports
            for d in ports:
                (internal if adjacent(c,d) in sites else external).append((*c,d))
        internal=tuple(internal);external=tuple(external)
        if not external:raise ValueError('Region has no external connections')
        imap={p:i for i,p in enumerate(internal)}
        emap={p:i for i,p in enumerate(external)}
        I,E=len(internal),len(external)
        A=np.zeros((I,I));B=np.zeros((I,E));C=np.zeros((E,I));D=np.zeros((E,E))
        # For each incoming port at a junction, scatter into every outgoing
        # port. Internal outgoing ports are routed to the opposite incoming
        # port of their neighbor. External outgoing ports go to output.
        for c,ports in all_ports.items():
            deg=len(ports)
            for source in ports:
                src=(*c,source)
                src_internal=src in imap
                src_index=imap[src] if src_internal else emap[src]
                for dest in ports:
                    coeff=2/deg-(1 if source==dest else 0)
                    out=(*c,dest)
                    next_c=adjacent(c,dest)
                    dest_internal=next_c in sites
                    if dest_internal:
                        j=imap[(*next_c,OPPOSITE[dest])]
                        (A if src_internal else B)[j,src_index]+=coeff
                    else:
                        j=emap[out]
                        (C if src_internal else D)[j,src_index]+=coeff
        return cls(internal,external,A,B,C,D)

    def impulse_response(self,steps:int)->np.ndarray:
        """H[t] maps external input at time 0 to output at time t.

        For a fixed geometry, this is an exact finite-horizon description of
        all internal interference, reflections, delayed paths, and resonances.
        """
        if steps<1:raise ValueError('At least one timestep required')
        e=len(self.external)
        h=np.zeros((steps,e,e))
        h[0]=self.D
        state=self.B.copy()
        for t in range(1,steps):
            h[t]=self.C@state
            state=self.A@state
        return h

    def run_internal(self,inputs:np.ndarray)->np.ndarray:
        ins=np.asarray(inputs,dtype=float)
        if ins.ndim!=2 or ins.shape[1]!=len(self.external):
            raise ValueError('Expected a time sequence of boundary inputs')
        out=np.zeros_like(ins)
        state=np.zeros(len(self.internal))
        for t,impulse in enumerate(ins):
            out[t]=self.C@state+self.D@impulse
            state=self.A@state+self.B@impulse
        return out

    def run_coarse(self,inputs:np.ndarray)->np.ndarray:
        """Replay the subregion *without advancing individual internal ports*.

        This is exact over len(inputs) samples; time convolution has O(T²E²)
        naive cost and may not beat direct simulation without FFT/sparsity.
        """
        ins=np.asarray(inputs,dtype=float)
        h=self.impulse_response(len(ins))
        out=np.zeros_like(ins)
        for t in range(len(ins)):
            for delay in range(t+1):
                out[t]+=h[delay]@ins[t-delay]
        return out


def demo():
    from geometric_medium import GeometricMedium
    source={(x,y,z) for x in range(4) for y in range(4) for z in range(4)}
    medium=GeometricMedium.from_voxels(source)
    region={c for c in medium.projected_voxels() if (c[0]+c[2])<=1}
    op=GeometricResponse.compile(medium,region)
    rng=np.random.default_rng(7)
    inp=rng.normal(size=(24,len(op.external)))
    a=op.run_internal(inp);b=op.run_coarse(inp)
    err=np.max(np.abs(a-b))
    assert err<1e-11
    print('3D region sites=',len(region),'internal ports=',len(op.internal),'boundary ports=',len(op.external),'timesteps=',len(inp),'max amplitude error=',err)

if __name__=='__main__':demo()
