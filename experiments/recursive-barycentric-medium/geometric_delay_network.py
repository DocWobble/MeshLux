"""Exact geometric delay-quotient of the RBLC six-port scattering wave engine.

Every degree-two lattice site has scattering matrix [[0,1],[1,0]], and so
only delays a wave. Contract maximal degree-two runs into integer-delay edges.
Only vertices of degree 1, 3, 4, 5, 6 scatter. All-degree-two components
are handled separately as pure periodic cycles. Packets advance by event time,
not by sweeping every occupied voxel every simulation tick.

This is an exact, restricted optimization of the existing network physics,
not a continuum Navier-Stokes solver or an all-geometries speedup.
"""
from __future__ import annotations
from collections import defaultdict
from dataclasses import dataclass
import heapq
from math import sqrt, gcd
from typing import Iterable

from geometric_medium import GeometricMedium, adjacent, OPPOSITE

Site = tuple[int, int, int]

@dataclass(frozen=True)
class DelayEdge:
    left: Site
    left_port: int
    right: Site
    right_port: int
    length: int
    path: tuple[Site, ...]

@dataclass(frozen=True)
class PeriodicComponent:
    ordered_sites: tuple[Site, ...]
    # Loop states are queried directly by position modulo circumference.

class DelayNetwork:
    """Exact junction-level evolution of the same orthogonal six-port rule."""
    def __init__(self, geometry:GeometricMedium):
        self.geometry=geometry
        self.neighbors:dict[Site,dict[int,Site]]={}
        sites=set(geometry.projected_voxels())
        for v in sites:
            self.neighbors[v]={d:nb for d in range(6)
                 if (nb:=adjacent(v,d)) in sites}
        self.junctions={v for v,p in self.neighbors.items() if len(p)!=2 and len(p)>0}
        self.edges:list[DelayEdge]=[]
        self.port_edges:dict[tuple[Site,int],tuple[int,bool]]={}
        self.interior_paths:dict[Site,tuple[int,int]]={}
        self.cycles:list[PeriodicComponent]=[]
        self.cycle_index:dict[Site,tuple[int,int]]={}
        marked:set[frozenset[Site]]=set()
        for v in sorted(self.junctions):
            for d,w in sorted(self.neighbors[v].items()):
                key=frozenset((v,w))
                if key in marked:continue
                marked.add(key)
                path=[v,w]
                previous=v
                current=w
                while current not in self.junctions:
                    opts=[x for x in self.neighbors[current].values() if x!=previous]
                    if len(opts)!=1:
                        raise AssertionError('Invalid degree-two path')
                    nxt=opts[0]
                    marked.add(frozenset((current,nxt)))
                    path.append(nxt)
                    previous,current=current,nxt
                port_r=next(d2 for d2,nb in self.neighbors[current].items() if nb==previous)
                edge=DelayEdge(v,d,current,port_r,len(path)-1,tuple(path))
                idx=len(self.edges)
                self.edges.append(edge)
                self.port_edges[v,d]=(idx,True)
                self.port_edges[current,port_r]=(idx,False)
                for j,site in enumerate(path[1:-1],1):
                    if site in self.interior_paths:
                        raise AssertionError('Degree-two cell on two paths')
                    self.interior_paths[site]=(idx,j)
        # Components with no exceptional junction are simple disjoint cycles.
        for site in sorted(sites):
            if site in self.junctions or site in self.interior_paths or site in self.cycle_index:
                continue
            if len(self.neighbors[site])!=2: continue
            ring=[site]
            previous=site
            current=min(self.neighbors[site].values())
            while current!=site:
                if current in self.cycle_index or current in ring:
                    raise AssertionError('Invalid cyclic topology')
                ring.append(current)
                nxt=next(n for n in self.neighbors[current].values() if n!=previous)
                previous,current=current,nxt
            component=PeriodicComponent(tuple(ring))
            idx=len(self.cycles)
            self.cycles.append(component)
            for j,c in enumerate(ring):self.cycle_index[c]=(idx,j)
        if len(self.junctions)+len(self.interior_paths)+len(self.cycle_index)!=sum(1 for v in sites if self.neighbors[v]):
            raise AssertionError('Some nonisolated cells were not compiled')
        self.heap:list[tuple[int,int,Site,int,float]]=[]
        self.count=0
        self.t=-1
        self.arrivals:dict[tuple[int,Site,int],float]=defaultdict(float)
        # stored as (time, cycle index, initial site index, propagation direction, amplitude)
        self.cycle_pulses:list[tuple[int,int,int,int,float]]=[]
        self.junction_scatter_events=0
        self.scheduled_events=0

    def _schedule(self,t:int,v:Site,port:int,value:float):
        if value==0:return
        if t<=self.t:raise ValueError('Cannot schedule into simulated past')
        self.count+=1
        heapq.heappush(self.heap,(t,self.count,v,port,float(value)))
        self.scheduled_events+=1

    def inject(self,site:Site,amplitude:float=1.0,time:int=0):
        """Same uniform incident-port impulse as GeometricWave.inject()."""
        if time<=self.t:raise ValueError('Injection must occur in the future')
        if site not in self.neighbors or not self.neighbors[site]:
            raise ValueError('Source has no connected wave ports')
        degree=len(self.neighbors[site])
        amp=amplitude/sqrt(degree)
        if site in self.junctions:
            for d in self.neighbors[site]:self._schedule(time,site,d,amp)
        elif site in self.interior_paths:
            edge_idx,j=self.interior_paths[site]
            e=self.edges[edge_idx]
            self._schedule(time+j,e.left,e.left_port,amp)
            self._schedule(time+(e.length-j),e.right,e.right_port,amp)
        elif site in self.cycle_index:
            cycle_idx,j=self.cycle_index[site]
            # At t=0 two incident waves travel in opposite loop directions;
            # at time t they have moved t edges.
            self.cycle_pulses.append((time,cycle_idx,j,1,amp))
            self.cycle_pulses.append((time,cycle_idx,j,-1,amp))

    def _process_one_time(self,t:int):
        grouped:dict[Site,dict[int,float]]=defaultdict(lambda:defaultdict(float))
        while self.heap and self.heap[0][0]==t:
            _,_,v,d,val=heapq.heappop(self.heap)
            grouped[v][d]+=val
            self.arrivals[t,v,d]+=val
        for v,inp in grouped.items():
            ports=self.neighbors[v]
            degree=len(ports)
            gain=2*sum(inp.values())/degree
            self.junction_scatter_events+=1
            for out in ports:
                b=gain-inp.get(out,0.)
                if b==0:continue
                idx,left=self.port_edges[v,out]
                e=self.edges[idx]
                target,port=(e.right,e.right_port) if left else (e.left,e.left_port)
                self._schedule(t+e.length,target,port,b)

    def run_until(self,until:int):
        if until<self.t:raise ValueError('Cannot rewind event engine')
        while self.heap and self.heap[0][0]<=until:
            self._process_one_time(self.heap[0][0])
        self.t=until

    def incoming(self,time:int,site:Site,port:int)->float:
        """Read incoming amplitude at a junction (or cycle) at a given time."""
        if site in self.junctions:
            if time>self.t: self.run_until(time)
            return self.arrivals.get((time,site,port),0.)
        if site in self.cycle_index:
            cycle,j=self.cycle_index[site]
            ring=self.cycles[cycle].ordered_sites
            L=len(ring)
            result=0.
            for birth,which,initial,direction,amp in self.cycle_pulses:
                if which!=cycle or time<birth:continue
                if (initial+direction*(time-birth))%L!=j:continue
                prev=ring[(j-direction)%L]
                input_port=next(d for d,w in self.neighbors[site].items() if w==prev)
                if port==input_port:result+=amp
            return result
        raise ValueError('Use junction sites or periodic cycle sites for observation')

    def summary(self)->dict:
        alive=sum(bool(p) for p in self.neighbors.values())
        return dict(occupied_sites=len(self.neighbors),wave_sites=alive,
                    junctions=len(self.junctions),delay_edges=len(self.edges),
                    periodic_loops=len(self.cycles),
                    internal_passthrough_cells=len(self.interior_paths),
                    scatter_events=self.junction_scatter_events,
                    scheduled_events=self.scheduled_events)


def align_periodic_loops(periods:list[int], offsets:list[int]|None=None,
                         not_before:int=0)->tuple[int,int]|None:
    """Exact earliest collective phase alignment of independent periodic loops.

    Solve t = offsets[i] (mod periods[i]) using generalized CRT. Each loop's
    period comes from its actual geometric circumference. Return (t, lcm).
    Disconnected loops need not physically interfere: this is the first
    simultaneous recurrence in their combined geometric phase configuration.
    """
    if not periods or any(n<=0 for n in periods):raise ValueError('Positive loop periods required')
    if offsets is None:offsets=[0]*len(periods)
    if len(offsets)!=len(periods):raise ValueError('Mismatch in phases')
    a=offsets[0]%periods[0];m=periods[0]
    for n,b in zip(periods[1:],offsets[1:]):
        b%=n
        g=gcd(m,n)
        if (b-a)%g:return None
        span=n//g
        k=0 if span==1 else (((b-a)//g)*pow(m//g,-1,span))%span
        a=(a+m*k)%(m*span)
        m*=span
    if a<not_before:
        a+=((not_before-a+m-1)//m)*m
    return a,m


def loop_alignment(net:DelayNetwork,offsets:list[int]|None=None,
                   not_before:int=0)->tuple[int,int]|None:
    return align_periodic_loops([len(c.ordered_sites) for c in net.cycles],
                                offsets,not_before)


def demo():
    from geometric_medium import GeometricMedium
    L=3000
    geo=GeometricMedium.from_box(0,L,0,1,0,1)
    network=DelayNetwork(geo)
    source=min(network.junctions)
    network.inject(source)
    network.run_until(10*L)
    print(network.summary())
    print('Wave amplitude at distant terminal t=L-1:',
          [(j,network.incoming(L-1,j,next(iter(network.neighbors[j]))))
           for j in sorted(network.junctions) if j!=source])
if __name__=='__main__':demo()
