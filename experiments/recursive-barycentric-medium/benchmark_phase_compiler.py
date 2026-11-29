"""Reproducible benchmark for exact geometric wave-path compilation."""
import json,time
from geometric_medium import GeometricMedium, GeometricWave, project
from geometric_delay_network import DelayNetwork
from geometric_phase_response import reduced_phasors,multi_mode_response

def bench(length=512,steps=2048):
    g=GeometricMedium.from_box(0,length,0,1,0,1)
    tic=time.perf_counter();n=DelayNetwork(g); compile_ms=(time.perf_counter()-tic)*1000
    s=min(n.junctions);t=max(n.junctions)
    ds=next(iter(n.neighbors[s]));dt=next(iter(n.neighbors[t]))
    n.inject(s)
    tic=time.perf_counter();n.run_until(steps);event_ms=(time.perf_counter()-tic)*1000
    full=GeometricWave(g);full.inject(*s)
    tic=time.perf_counter()
    full_arrival=None
    for tstep in range(steps+1):
        if tstep==length-1:full_arrival=full.signal.read(*t,dt)
        if tstep<steps:full.step()
    sweep_ms=(time.perf_counter()-tic)*1000
    event_arrival=n.incoming(length-1,t,dt)
    assert abs(event_arrival-full_arrival)<1e-12
    tic=time.perf_counter()
    ans=multi_mode_response(n,[(.011,1),(.027,.4),(.053,.2)],(s,ds),(t,dt),[10,10**3,10**12]);phase_ms=(time.perf_counter()-tic)*1000
    info={"sites":length,"steps":steps,"junctions":len(n.junctions),"delay_edges":len(n.edges),"exact_internal_passthrough_cells":len(n.interior_paths),"compile_ms":round(compile_ms,3),"event_eval_ms":round(event_ms,3),"full_eval_ms":round(sweep_ms,3),"event_speedup_post_compilation":round(sweep_ms/max(event_ms,1e-12),1),"frequency_eval_three_modes_three_times_ms":round(phase_ms,3),"future_query_max_t":10**12,"max_response_abs":round(max(map(abs,ans)),8),"direct_far_end_arrival":round(full_arrival,12),"compiled_far_end_arrival":round(event_arrival,12),"note":"Exact for the six-port discrete network, not continuum physics. Each benchmark is one local run. Input geometric medium construction excluded from times."}
    print(json.dumps(info,indent=2));return info
if __name__=='__main__':bench()
