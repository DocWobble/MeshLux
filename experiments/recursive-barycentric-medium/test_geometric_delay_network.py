"""Independent exact comparisons against original voxel-by-voxel wave engine."""
import unittest
import math
import random
from geometric_medium import GeometricMedium,GeometricWave,project,sample_solid
from geometric_delay_network import DelayNetwork, align_periodic_loops, loop_alignment

class TestGeometricDelay(unittest.TestCase):
    def test_line_exact_long_delay(self):
        L=200
        geo=GeometricMedium.from_box(0,L,0,1,0,1)
        network=DelayNetwork(geo)
        self.assertEqual(network.summary()['junctions'],2)
        self.assertEqual(network.summary()['delay_edges'],1)
        self.assertEqual(network.edges[0].length,L-1)
        source=min(network.junctions)
        other=max(network.junctions)
        network.inject(source)
        network.run_until(1000000)
        ds=next(iter(network.neighbors[source]));do=next(iter(network.neighbors[other]))
        self.assertAlmostEqual(network.incoming(L-1,other,do),1.,places=12)
        self.assertAlmostEqual(network.incoming(2*(L-1),source,ds),1.,places=12)
        self.assertAlmostEqual(network.incoming(1000000,other,do),0.,places=12)
        self.assertLess(network.junction_scatter_events,5200)

    def test_random_geometry_junction_observations(self):
        rng=random.Random(31)
        shapes=[]
        shapes.append({(x,0,0) for x in range(16)} | {(8,y,0) for y in range(1,6)})
        shapes.append({(x,0,0) for x in range(12)}|{(6,y,0) for y in range(1,5)}|{(6,-y,0) for y in range(1,4)})
        shapes.append({(x,y,0) for x in range(5) for y in range(5) if x in (0,4) or y in (0,4)})
        shapes.append({(x,y,0) for x in range(5) for y in range(5)})
        shapes.append({(x,0,0) for x in range(12)}|{(6,y,0) for y in range(1,4)}|{(6,0,z) for z in range(1,3)})
        for trial in range(20):
            candidates={(x,y,z) for x in range(4) for y in range(3) for z in range(3)}
            vox={p for p in candidates if rng.random()<.36}
            if vox:shapes.append(vox)
        for shape in shapes:
            geo=GeometricMedium.from_voxels(shape)
            net=DelayNetwork(geo)
            if not net.neighbors:continue
            source=next((v for v in sorted(net.neighbors) if net.neighbors[v]),None)
            if source is None: continue
            net.inject(source)
            full=GeometricWave(geo)
            full.inject(*source)
            T=45
            net.run_until(T)
            for t in range(T+1):
                for v in net.junctions:
                    for d in net.neighbors[v]:
                        a=net.incoming(t,v,d)
                        # Full state is independently advanced to this time below.
                if t==T:break
            for t in range(T+1):
                for v in net.junctions:
                    for d in net.neighbors[v]:
                        self.assertAlmostEqual(full.signal.read(*v,d),net.incoming(t,v,d),places=10,msg=f'shape={len(shape)} t={t} {v} {d}')
                for v in net.cycle_index:
                    for d in net.neighbors[v]:
                        self.assertAlmostEqual(full.signal.read(*v,d),net.incoming(t,v,d),places=10,msg=f'cycle t={t} {v} {d}')
                if t<T: full.step()

    def test_superposition_and_collision_timing(self):
        # Counter-propagating pulses reach the junction simultaneously.
        vox={(x,0,0) for x in range(13)} | {(6,y,0) for y in range(1,6)}
        g=GeometricMedium.from_voxels(vox)
        sources=[project(0,0,0),project(12,0,0),project(6,5,0)]
        net=DelayNetwork(g);full=GeometricWave(g)
        for source,amp in zip(sources,[1.,-1.,.5]):
            net.inject(source,amp); full.inject(*source,amp)
        net.run_until(45)
        for t in range(46):
            for v in net.junctions:
                for d in net.neighbors[v]:
                    self.assertAlmostEqual(net.incoming(t,v,d),full.signal.read(*v,d),places=11)
            if t<45:full.step()

    def test_integer_phase_lattice_syzygy(self):
        # Two separate rectangular loops with periods 8 and 12.
        ring8={(x,y,0) for x in range(3) for y in range(3) if x in (0,2) or y in (0,2)}
        ring12={(x+10,y,0) for x in range(4) for y in range(4) if x in (0,3) or y in (0,3)}
        geo=GeometricMedium.from_voxels(ring8|ring12)
        net=DelayNetwork(geo)
        self.assertEqual(sorted(len(c.ordered_sites) for c in net.cycles),[8,12])
        self.assertEqual(loop_alignment(net),(0,24))
        self.assertEqual(align_periodic_loops([8,12],[2,6]),(18,24))
        self.assertIsNone(align_periodic_loops([8,12],[1,2]))
        self.assertEqual(loop_alignment(net,not_before=100),(120,24))

    def test_long_gap_event_skip(self):
        geo=GeometricMedium.from_box(0,20000,0,1,0,1)
        net=DelayNetwork(geo)
        net.inject(min(net.junctions))
        net.run_until(19998)
        self.assertEqual(net.junction_scatter_events,1)
        net.run_until(19999)
        self.assertEqual(net.junction_scatter_events,2)
        self.assertEqual(net.summary()['internal_passthrough_cells'],19998)

if __name__=='__main__':unittest.main()
