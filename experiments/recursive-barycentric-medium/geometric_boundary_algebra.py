"""Infinite-horizon, composable boundary scattering of RBLC geometric regions.

The elementary physics is unchanged: S_d = 2/d * 11^T - I at every
occupied voxel with degree d. Every real neighbor edge has a unit delay.

Compilation:
  1. Identify maximal non-scattering degree-two paths inside the region.
  2. Replace each such path by an integer edge delay, exactly.
  3. Partition heterogeneous remaining junctions into spatial subregions.
  4. Compose child boundary responses by eliminating their shared ports.

Each compiled result is a boundary-to-boundary transfer S(z) containing ALL
multiple reflections, phases and internal resonances as a function of delay
z, not a finite-time kernel. SymPy gives exact rational expressions for
small structures; NumPy evaluates the same algebra at arbitrary complex z
for larger ones. Original voxel topology need not be built into a mesh.

All response calculations are exact for the stated six-port *linear discrete*
wave rule, up to floating-point rounding in NumPy mode. They are not a general
fluid solver and do not promise sublinear cost for arbitrary dense networks.
"""
from __future__ import annotations
from dataclasses import dataclass
from typing import Iterable

from geometric_medium import GeometricMedium, adjacent

Site = tuple[int,int,int]
Port = tuple[int,int,int,int]


@dataclass
class GeometricPortGraph:
    nodes: tuple[Site,...]
    ports: dict[Site,tuple[Port,...]]
    links: dict[Port,tuple[Port,int]]
    terminals: tuple[Port,...]
    eliminated_degree_two: int
    isolated_cycles: int

    @classmethod
    def compile(cls, medium:GeometricMedium, region:Iterable[Site])->'GeometricPortGraph':
        source=set(region)
        if not source: raise ValueError('Region must contain at least one occupied voxel')
        if not all(medium.contains(*p) for p in source):
            raise ValueError('Region includes a voxel outside the source geometry')
        neighbor={p:{d:v for d in range(6) if medium.contains(*(v:=adjacent(p,d)))} for p in source}
        active={p for p in source if neighbor[p]}
        retained={p for p in active if len(neighbor[p])!=2 or any(v not in source for v in neighbor[p].values())}
        ports={p:tuple((*p,d) for d in sorted(neighbor[p])) for p in sorted(retained)}
        terminals=[]
        links={}
        marked=set()
        absorbed=set()
        for site in sorted(retained):
            for d,next_site in sorted(neighbor[site].items()):
                first=(*site,d)
                if next_site not in source:
                    terminals.append(first)
                    continue
                edge=frozenset((site,next_site))
                if edge in marked:continue
                marked.add(edge)
                length=1
                prev,cur=site,next_site
                while cur not in retained:
                    absorbed.add(cur)
                    others=[v for v in neighbor[cur].values() if v!=prev]
                    if len(others)!=1 or others[0] not in source:
                        raise AssertionError('Non-junction path terminated unexpectedly')
                    nxt=others[0]
                    marked.add(frozenset((cur,nxt)))
                    prev,cur=cur,nxt
                    length+=1
                final_d=next(d2 for d2,v in neighbor[cur].items() if v==prev)
                final=(*cur,final_d)
                if first in links or final in links:
                    raise AssertionError('Overlapping compiled paths')
                links[first]=(final,length)
                links[final]=(first,length)
        # A detached closed degree-two component has no connection to any
        # retained exterior port; it cannot change the region's I/O response.
        unvisited=active-retained-absorbed
        cycles=0
        while unvisited:
            seed=unvisited.pop()
            todo=[seed]
            while todo:
                p=todo.pop()
                for v in neighbor[p].values():
                    if v in unvisited:
                        unvisited.remove(v);todo.append(v)
            cycles+=1
        return cls(tuple(sorted(retained)),ports,links,tuple(sorted(terminals)),len(absorbed),cycles)


@dataclass
class BoundaryResponse:
    ports: tuple[Port,...]
    matrix: object
    nodes: frozenset[Site]
    # matrix maps incoming external amplitudes to outgoing external amplitudes
    # at the SAME time, as a rational function of the delay variable z.


def _zeros(n,m,symbolic):
    if symbolic:
        import sympy as sp
        return sp.zeros(n,m)
    import numpy as np
    return np.zeros((n,m),dtype=complex)


def _eye(n,symbolic):
    if symbolic:
        import sympy as sp
        return sp.eye(n)
    import numpy as np
    return np.eye(n,dtype=complex)


def _select(matrix,rows,cols,symbolic):
    if symbolic:
        return matrix.extract(rows,cols)
    import numpy as np
    return matrix[np.ix_(rows,cols)]


def _scatter(ports,symbolic):
    n=len(ports)
    if symbolic:
        import sympy as sp
        return (sp.Rational(2,n)*sp.ones(n,n))-sp.eye(n)
    import numpy as np
    return np.full((n,n),2/n,dtype=complex)-np.eye(n)


def _blockdiag(a,b,symbolic):
    if symbolic:
        import sympy as sp
        return sp.diag(a,b)
    import numpy as np
    n,m=a.shape[0],b.shape[0]
    ret=np.zeros((n+m,n+m),dtype=complex)
    ret[:n,:n]=a;ret[n:,n:]=b
    return ret


def _close_links(ports, S, links, z, symbolic):
    """Eliminate all ports connected within the assembled region.

    b = S a; a_I = T(z) b_I.  Therefore
    S_out = S_EE + S_EI T (I - S_II T)^(-1) S_IE.
    T has exactly one nonzero per linked port; its entry is z**path_length.
    """
    ix={p:i for i,p in enumerate(ports)}
    internal=[]
    for p in ports:
        partner=links.get(p)
        if partner and partner[0] in ix:internal.append(ix[p])
    if not internal:return tuple(ports),S
    I=internal
    E=[i for i in range(len(ports)) if i not in set(I)]
    T=_zeros(len(I),len(I),symbolic)
    internal_index={ports[v]:i for i,v in enumerate(I)}
    for p,i in internal_index.items():
        other,length=links[p]
        T[i,internal_index[other]]=z**length
    sii=_select(S,I,I,symbolic)
    sie=_select(S,I,E,symbolic)
    sei=_select(S,E,I,symbolic)
    see=_select(S,E,E,symbolic)
    if not E:
        # A closed subregion has no accessible external response. Internal
        # resonant modes remain present in the fine geometry but cannot
        # influence any boundary channel of this disjoint component.
        return (), _zeros(0,0,symbolic)
    lhs=_eye(len(I),symbolic)-(sii*T if symbolic else sii@T)
    if symbolic:
        # Rational functions are exact; solve avoids explicitly forming inverse.
        result=see+sei*T*lhs.inv()*sie
        result=result.applyfunc(lambda x:x.cancel())
    else:
        import numpy as np
        result=see+sei@T@np.linalg.solve(lhs,sie)
    return tuple(ports[i] for i in E),result


def _compile(graph:GeometricPortGraph, nodes:tuple[Site,...], z, symbolic)->BoundaryResponse:
    if len(nodes)==1:
        site=nodes[0]
        p=graph.ports[site]
        S=_scatter(p,symbolic)
        remaining,out=_close_links(p,S,graph.links,z,symbolic)
        return BoundaryResponse(remaining,out,frozenset(nodes))
    widths=[max(p[i] for p in nodes)-min(p[i] for p in nodes) for i in range(3)]
    dimension=max(range(3),key=lambda k:widths[k])
    ordered=tuple(sorted(nodes,key=lambda p:(p[dimension],p)))
    middle=len(ordered)//2
    left=_compile(graph,ordered[:middle],z,symbolic)
    right=_compile(graph,ordered[middle:],z,symbolic)
    ports=left.ports+right.ports
    S=_blockdiag(left.matrix,right.matrix,symbolic)
    remaining,out=_close_links(ports,S,graph.links,z,symbolic)
    return BoundaryResponse(remaining,out,left.nodes|right.nodes)


def compile_response(medium:GeometricMedium,region:Iterable[Site],z,
                     symbolic:bool=False)->tuple[GeometricPortGraph,BoundaryResponse]:
    """Compile a geometric region at one complex delay value or as exact Q(z).

    z = alpha*exp(-i omega); alpha<1 is recommended for stable numerical
    evaluation near eigenfrequencies of a lossless finite network.
    For symbolic=True pass a SymPy symbol z; exact rational polynomials result.
    """
    graph=GeometricPortGraph.compile(medium,region)
    if not graph.nodes:
        return graph,BoundaryResponse((),_zeros(0,0,symbolic),frozenset())
    result=_compile(graph,graph.nodes,z,symbolic)
    if set(result.ports)!=set(graph.terminals):
        raise AssertionError('Composed response has incorrect boundary ports')
    return graph,result


def direct_response(medium:GeometricMedium,region:Iterable[Site],z):
    """Independent full-port state-space response: oracle, not a shortcut."""
    from response_operator import GeometricResponse
    import numpy as np
    op=GeometricResponse.compile(medium,region)
    H=op.D + z * op.C @ np.linalg.solve(
        np.eye(len(op.internal),dtype=complex)-z*op.A,op.B)
    return op.external,H


def demo():
    import cmath
    import numpy as np
    # a block with heterogeneous 3D boundary and internal degrees
    solid={(x,y,z) for x in range(4) for y in range(3) for z in range(3)}
    solid-= {(1,1,1),(3,0,2)}
    medium=GeometricMedium.from_voxels(solid)
    region={p for p in medium.projected_voxels() if 0 <= p[0]+p[2] <= 2}
    freq=0.173
    z=0.93*cmath.exp(-2j*cmath.pi*freq)
    graph,res=compile_response(medium,region,z)
    dp,dh=direct_response(medium,region,z)
    ids=[dp.index(p) for p in res.ports]
    err=np.max(abs(res.matrix-dh[np.ix_(ids,ids)]))
    print(dict(region_sites=len(region),retained=len(graph.nodes),
              collapsed=graph.eliminated_degree_two,
              boundary_ports=len(res.ports),max_error=err))
    assert err<1e-10

if __name__=='__main__':demo()
