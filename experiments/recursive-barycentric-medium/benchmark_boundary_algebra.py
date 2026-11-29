"""Reproducible measurements for multi-scale geometric transfer compilation.

Timing is a local single-run diagnostic, not a state-of-the-art benchmark.
"""
import json
import time
import cmath
import sympy as sp
import numpy as np
from geometric_medium import GeometricMedium, project
from geometric_boundary_algebra import compile_response, direct_response
from geometric_recurrence import coefficient_modulo


def ms(fn):
    t=time.perf_counter()
    result=fn()
    return result,(time.perf_counter()-t)*1000


def main():
    out={}
    # Irregular dense 3D volume: cross-check at one frequency against the
    # independent full-port state-space calculation.
    solid={(x,y,z) for x in range(4) for y in range(3) for z in range(3)}-{(1,1,1),(3,0,2)}
    geo=GeometricMedium.from_voxels(solid)
    region={project(*p) for p in solid if p[0] in (1,2)}
    z=0.93*cmath.exp(-2j*cmath.pi*.173)
    (g,a),t_comp=ms(lambda:compile_response(geo,region,z))
    (ports,b),t_full=ms(lambda:direct_response(geo,region,z))
    indices=[ports.index(p) for p in a.ports]
    error=float(np.max(abs(a.matrix-b[np.ix_(indices,indices)])))
    assert error<1e-11
    out['heterogeneous_3d']={'voxels_in_region':len(region),'junctions':len(g.nodes),
       'boundary_ports':len(a.ports),'composed_ms':round(t_comp,3),
       'full_state_space_ms':round(t_full,3),'max_complex_response_error':error}
    # Long mixed geometry: two branches joined by a cyclic resonator.
    L=10_000
    ring={(0,0,0),(1,0,0),(1,1,0),(0,1,0)}
    solid=ring|{(x,0,0) for x in range(-L,0)}|{(x,1,0) for x in range(2,L+2)}
    geo=GeometricMedium.from_voxels(solid)
    region={project(*p) for p in solid if -L<p[0]<L+1}
    zsym=sp.symbols('z')
    (g,a),t_compile=ms(lambda:compile_response(geo,region,zsym,symbolic=True))
    assert sp.cancel(a.matrix[0,1]+8*zsym**(2*L)/(zsym**4-9))==0
    coeff,t_coeff=ms(lambda:coefficient_modulo(a.matrix[0,1],zsym,10**12))
    out['long_feedback_geometry']={'voxels_in_region':len(region),
       'nontrivial_junctions':len(g.nodes),
       'collapsed_degree_two_sites':g.eliminated_degree_two,
       'boundary_ports':len(a.ports),
       'symbolic_transfer_compile_ms':round(t_compile,3),
       'trillionth_coefficient_mod_prime':coeff,
       'trillionth_coefficient_query_ms':round(t_coeff,3)}
    # Two coupled, geometrically distinct rings and a third-axis lead.
    ring6={(0,0,0),(1,0,0),(2,0,0),(2,1,0),(1,1,0),(0,1,0)}
    ring4={(0,0,0),(-1,0,0),(-1,-1,0),(0,-1,0)}
    lead={(0,0,z0) for z0 in range(-3,4)}
    solid=ring6|ring4|lead
    geo=GeometricMedium.from_voxels(solid)
    region={project(*p) for p in solid if abs(p[2])<3}
    (g,a),t_compile=ms(lambda:compile_response(geo,region,zsym,symbolic=True))
    coeff,t_coeff=ms(lambda:coefficient_modulo(a.matrix[0,1],zsym,10**12))
    p,q=sp.fraction(sp.cancel(a.matrix[0,1]))
    out['coupled_resonators']={'voxels_in_region':len(region),'junctions':len(g.nodes),
      'boundary_ports':len(a.ports),'transfer_denominator_degree':int(sp.degree(q,zsym)),
      'symbolic_transfer_compile_ms':round(t_compile,3),
      'trillionth_coefficient_mod_prime':coeff,
      'trillionth_coefficient_query_ms':round(t_coeff,3)}
    with open('boundary_algebra_benchmark.json','w',encoding='utf-8') as f:
        json.dump(out,f,indent=2)
        f.write('\n')
    print(json.dumps(out,indent=2))

if __name__=='__main__':main()
