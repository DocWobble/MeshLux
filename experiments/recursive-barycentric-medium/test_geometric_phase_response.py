import unittest
import random
from geometric_medium import GeometricMedium
from geometric_delay_network import DelayNetwork
from geometric_phase_response import reduced_phasors,full_phasors,exact_relative_phase_recurrence,multi_mode_response

class TestPhaseResponse(unittest.TestCase):
    def test_harmonic_exact_against_uncompressed_oracle(self):
        rng=random.Random(2026)
        shapes=[]
        shapes.append({(x,0,0) for x in range(17)}|{(8,y,0) for y in range(1,6)})
        shapes.append({(x,0,0) for x in range(11)}|{(4,y,0) for y in range(1,4)}|{(7,y,0) for y in range(1,4)})
        shapes.append({(x,y,0) for x in range(6) for y in range(4) if x in (0,5) or y in (0,3)})
        for _ in range(8):
            shapes.append({(x,y,z) for x in range(3) for y in range(3) for z in range(2) if rng.random()<.42})
        for voxels in shapes:
            if not voxels:continue
            net=DelayNetwork(GeometricMedium.from_voxels(voxels))
            if net.cycles: continue
            junction_ports=[(v,d) for v in net.junctions for d in net.neighbors[v]]
            if not junction_ports:continue
            for freq in (.035,.19,.31):
                for loss in (.91,.997):
                    f={rng.choice(junction_ports):rng.uniform(-1,1)}
                    a=reduced_phasors(net,freq,f,loss)
                    b=full_phasors(net,freq,f,loss)
                    for p in a:
                        self.assertAlmostEqual(a[p].real,b[p].real,places=8)
                        self.assertAlmostEqual(a[p].imag,b[p].imag,places=8)

    def test_event_engine_spectral_mode_sum(self):
        geo=GeometricMedium.from_box(0,100,0,1,0,1)
        net=DelayNetwork(geo)
        endpoints=sorted(net.junctions)
        p1=(endpoints[0],next(iter(net.neighbors[endpoints[0]])))
        p2=(endpoints[1],next(iter(net.neighbors[endpoints[1]])))
        # Even with 1e8 timesteps in the future, only 2x2 reduced system.
        y=multi_mode_response(net,[(.1,1.),(.07,.4),(.22,.3)],p1,p2,[0,101,1e8])
        self.assertEqual(len(y),3)
        self.assertTrue(all(abs(x)<10 for x in y))
        self.assertEqual(len(net.junctions),2)

    def test_syzygy_exact(self):
        self.assertAlmostEqual(exact_relative_phase_recurrence([11,29,47,67],.2),2.5)

if __name__=='__main__':unittest.main()
