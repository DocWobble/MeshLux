"""Frequency/phase interpreter for the exact geometric delay quotient.

Steady harmonic forcing of a lossless six-port wave network is represented
without timestepping: a = P(z) S a + f, with P routing the outgoing waves
through integer edge delays. Linear algebra scales with the number of
junction ports, not the number of pass-through voxels.

Unit-circle resonances can make the lossless forced response singular; a
per-step attenuation (0<alpha<1) gives a stable response interpretation.
"""
from __future__ import annotations
import cmath
import math
from collections import defaultdict
from typing import Mapping
import numpy as np
from geometric_delay_network import DelayNetwork, Site

Port=tuple[Site,int]


def reduced_phasors(net:DelayNetwork,frequency:float,
                    forcing:Mapping[Port,complex],attenuation:float=.98)->dict[Port,complex]:
    """Exact stationary phasors at junctions for per-step attenuated propagation.

    frequency is cycles per integer timestep. A unit input at an incoming
    junction port is a source of e^(2*pi*i*f*t) at each time t.
    """
    if not 0<attenuation<1:raise ValueError('Use attenuation strictly between zero and one')
    if net.cycles: raise NotImplementedError('Unforced isolated cycles have independent spectra')
    ports=[(v,d) for v in sorted(net.junctions) for d in sorted(net.neighbors[v])]
    order={p:i for i,p in enumerate(ports)}
    n=len(ports)
    if not n:return {}
    S=np.zeros((n,n),dtype=complex)
    P=np.zeros((n,n),dtype=complex)
    for v in net.junctions:
        ds=list(sorted(net.neighbors[v]))
        m=len(ds)
        for dout in ds:
            for din in ds:
                S[order[v,dout],order[v,din]]=2/m-(1 if dout==din else 0)
    z=cmath.exp(-2j*math.pi*frequency)*attenuation
    for edge in net.edges:
        a=(edge.left,edge.left_port)
        b=(edge.right,edge.right_port)
        factor=z**edge.length
        P[order[b],order[a]]+=factor
        P[order[a],order[b]]+=factor
    f=np.zeros(n,dtype=complex)
    for p,x in forcing.items():
        if p not in order:raise ValueError('Frequency forcing must address a junction input port')
        f[order[p]]+=x
    result=np.linalg.solve(np.eye(n,dtype=complex)-P@S,f)
    return {p:complex(result[i]) for i,p in enumerate(ports)}


def full_phasors(net:DelayNetwork,frequency:float,
                 forcing:Mapping[Port,complex],attenuation:float=.98)->dict[Port,complex]:
    """Independent uncompressed all-voxel numerical oracle (small networks only)."""
    if not 0<attenuation<1:raise ValueError('Invalid attenuation')
    ports=[(v,d) for v in sorted(net.neighbors) for d in sorted(net.neighbors[v])]
    order={p:i for i,p in enumerate(ports)}
    n=len(ports)
    if not n:return {}
    S=np.zeros((n,n),dtype=complex)
    P=np.zeros((n,n),dtype=complex)
    for v,neighbors in net.neighbors.items():
        if not neighbors:continue
        ds=list(sorted(neighbors));m=len(ds)
        for do in ds:
            for di in ds:
                S[order[v,do],order[v,di]]=2/m-(1 if do==di else 0)
            w=neighbors[do]
            return_dir=next(d for d,t in net.neighbors[w].items() if t==v)
            P[order[w,return_dir],order[v,do]]=attenuation*cmath.exp(-2j*math.pi*frequency)
    f=np.zeros(n,dtype=complex)
    for p,x in forcing.items():
        if p not in order:raise ValueError('Invalid forcing port')
        f[order[p]]+=x
    x=np.linalg.solve(np.eye(n,dtype=complex)-P@S,f)
    return {p:complex(x[i]) for i,p in enumerate(ports)}


def multi_mode_response(net:DelayNetwork,modes:list[tuple[float,complex]],
                        source:Port,receiver:Port,times:list[float],
                        attenuation:float=.98)->list[complex]:
    """Compute selected times for an arbitrary sum of coherent carrier modes.

    The network's steady response is solved once per carrier frequency. Any
    requested instant is then evaluated from oscillator phases, without
    advancing the network at the intermediate timesteps.
    """
    phasors=[]
    for frequency,amplitude in modes:
        response=reduced_phasors(net,frequency,{source:amplitude},attenuation)
        phasors.append((frequency,response[receiver]))
    return [sum(a*cmath.exp(2j*math.pi*f*t) for f,a in phasors) for t in times]


def exact_relative_phase_recurrence(k:list[int],f0:float)->float:
    """Envelope recurrence for oscillator frequencies k_i*f0.

    All relative phases return exactly (up to floating evaluation). This
    finds collective syzygy without sampling the carrier waveform.
    """
    if not k or f0<=0:raise ValueError('Nonempty integer modes and positive base frequency needed')
    differences=[abs(int(x)-int(k[0])) for x in k[1:]]
    g=math.gcd(*differences) if differences else 0
    return math.inf if g==0 else 1/(g*f0)


def demo():
    from geometric_medium import GeometricMedium
    geo=GeometricMedium.from_box(0,10000,0,1,0,1)
    net=DelayNetwork(geo)
    terminals=sorted(net.junctions)
    p1=(terminals[0],next(iter(net.neighbors[terminals[0]])))
    p2=(terminals[-1],next(iter(net.neighbors[terminals[-1]])))
    phases=multi_mode_response(net,[(.14,1),(.24,.7),(.31,.2)],p1,p2,[0,1,10,1000000])
    print(net.summary())
    print('Phasors at times 0,1,10,1e6:',phases)
    print('Four-mode relative-phase recurrence:',exact_relative_phase_recurrence([11,29,47,67],.2))
if __name__=='__main__':demo()
