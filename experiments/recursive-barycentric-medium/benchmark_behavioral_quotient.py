"""Measured apples-to-apples sparse stepping, exact geometric quotient vs full ports."""
import json
import time
from pathlib import Path
import numpy as np
from geometric_behavioral_quotient import compile_quotient, symmetric_resonator


def compile_sparse(rows):
    return tuple(tuple((j,float(v)) for j,v in row.items()) for row in rows)


def evolve_sparse(A,B,C,D,u):
    aa=compile_sparse(A);bb=compile_sparse(B)
    cc=compile_sparse(C);dd=compile_sparse(D)
    x=[0.0]*len(aa);y=[]
    for inp in u:
        out=[sum(v*x[j] for j,v in crow)+sum(v*inp[j] for j,v in drow)
             for crow,drow in zip(cc,dd)]
        state=[sum(v*x[j] for j,v in arow)+sum(v*inp[j] for j,v in brow)
               for arow,brow in zip(aa,bb)]
        x=state;y.append(out)
    return np.array(y)


def main():
    geom,region,_=symmetric_resonator(length=64,arms=4)
    t=time.perf_counter()
    quotient=compile_quotient(geom,region)
    compile_ms=(time.perf_counter()-t)*1e3
    rng=np.random.default_rng(620)
    inputs=rng.normal(size=(4096,len(quotient.original.external)))
    model=quotient.original
    t=time.perf_counter()
    reference=evolve_sparse(model.A,model.B,model.C,model.D,inputs)
    full_ms=(time.perf_counter()-t)*1e3
    t=time.perf_counter()
    reduced=evolve_sparse(quotient.A,quotient.B,quotient.C,quotient.D,inputs)
    quotient_ms=(time.perf_counter()-t)*1e3
    result={
        'model':'RBLC discrete six-port orthogonal scattering; symmetric four-arm 3D resonator',
        'steps':len(inputs),'branch_length':64,'boundary_ports':len(model.external),
        'full_states':quotient.full_states,'exact_quotient_states':quotient.quotient_states,
        'eliminated_states':quotient.eliminated,
        'exact_rational_certificate':quotient.verify_exact(),
        'max_time_domain_absolute_error':float(np.max(np.abs(reference-reduced))),
        'compile_ms':round(compile_ms,3),
        'full_sparse_simulation_ms':round(full_ms,3),
        'quotient_sparse_simulation_ms':round(quotient_ms,3),
        'sparse_simulation_speedup':round(full_ms/quotient_ms,2),
        'reference_nonzero_entries':sum(len(row) for row in model.A)+sum(len(row) for row in model.B),
        'quotient_nonzero_entries':sum(len(row) for row in quotient.A)+sum(len(row) for row in quotient.B),
        'caveat':'Single local Python run; symmetries and access ports determine exact reduction. No claim of generic 3D speedup or minimal realization.'
    }
    out=Path(__file__).with_name('behavioral_quotient_benchmark.json')
    out.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))

if __name__=='__main__':main()
