"""Independent acceptance tests for the geometry-native volumetric codec."""
import itertools, math, random, unittest
from geometric_medium import (GeometricMedium,GeometricWave,project,lift,adjacent,OPPOSITE,
                              sample_solid,put,at,walk_triangles,ONE,ZERO)


def independent_faces(solid):
    steps=((1,0,0),(-1,0,0),(0,1,0),(0,-1,0),(0,0,1),(0,0,-1))
    return {(x,y,z,d) for x,y,z in solid for d,(a,b,c) in enumerate(steps)
            if (x+a,y+b,z+c) not in solid}


def face_vertices(face):
    x,y,z,d=face
    if d in (0,1):
        a=x+(d==0)
        return ((a,y,z),(a,y+1,z),(a,y+1,z+1),(a,y,z+1))
    if d in (2,3):
        b=y+(d==2)
        return ((x,b,z),(x+1,b,z),(x+1,b,z+1),(x,b,z+1))
    c=z+(d==4)
    return ((x,y,c),(x+1,y,c),(x+1,y+1,c),(x,y+1,c))


def euler_faces(faces):
    vertices=set();edges=set()
    for f in faces:
        v=face_vertices(f);vertices.update(v)
        for i in range(4):edges.add(tuple(sorted((v[i],v[(i+1)%4]))))
    return len(vertices)-len(edges)+len(faces)


class TestGeometry(unittest.TestCase):
    def roundtrip(self,solid):
        g=GeometricMedium.from_voxels(solid)
        for predictive in (True,False):
            blob=g.to_bytes(predictive)
            d=GeometricMedium.from_bytes(blob)
            self.assertEqual(solid,d.voxels())
            self.assertEqual(independent_faces(solid),d.face_set())
            self.assertEqual(blob,d.to_bytes(predictive))
            self.assertEqual(solid,GeometricMedium.unpack(d.packed()).voxels())
        for x,y,z in solid:
            self.assertTrue(g.contains_xyz(x,y,z))
        return g

    def test_integer_projection_is_reversible(self):
        for x,y,z in itertools.product(range(-4,5),repeat=3):
            self.assertEqual(lift(*project(x,y,z)),(x,y,z))

    def test_3d_neighbors_are_recovered_only_from_hex_and_depth(self):
        step=((1,0,0),(-1,0,0),(0,1,0),(0,-1,0),(0,0,1),(0,0,-1))
        for x,y,z in itertools.product(range(-2,3),repeat=3):
            c=project(x,y,z)
            for d,(dx,dy,dz) in enumerate(step):
                self.assertEqual(lift(*adjacent(c,d)),(x+dx,y+dy,z+dz))
                self.assertEqual(adjacent(adjacent(c,d),OPPOSITE[d]),c)

    def test_all_256_two_cubed_solids(self):
        v=list(itertools.product(range(2),repeat=3))
        for mask in range(256):
            self.roundtrip({v[i] for i in range(8) if mask>>i&1})

    def test_300_random_solids(self):
        rng=random.Random(11283)
        cells=list(itertools.product(range(4),repeat=3))
        for _ in range(300):
            p=rng.uniform(.05,.95)
            self.roundtrip({v for v in cells if rng.random()<p})

    def test_shapes_and_topology(self):
        for name in ('cube','sphere','torus','shell','overlap','linked'):
            with self.subTest(name=name):
                self.roundtrip(sample_solid(name))
        self.assertEqual(euler_faces(self.roundtrip(sample_solid('sphere')).face_set()),2)
        self.assertEqual(euler_faces(self.roundtrip(sample_solid('torus')).face_set()),0)
        self.assertEqual(euler_faces(self.roundtrip(sample_solid('shell')).face_set()),4)
        self.assertEqual(len(self.roundtrip(sample_solid('overlap')).components()),2)

    def test_two_cubes_same_planar_projection(self):
        g=self.roundtrip(sample_solid('overlap'))
        self.assertEqual(2,len(g.components()))
        # All 3D positions have 2D overlaps, so a 2D bitmap would conflate them.
        proj={(q,r) for q,r,h in g.projected_voxels()}
        self.assertLess(len(proj),len(g.voxels()))

    def test_adaptive_refinement_collapse(self):
        n=ZERO
        for i in range(16): n=put(n,2,i,True)
        self.assertEqual(n,ONE)
        for i in range(16):
            self.assertTrue(at(n,2,i))
        n=put(n,2,2,False)
        self.assertFalse(at(n,2,2))
        self.assertEqual(sum(1 for i in range(16) if at(n,2,i)),15)
        n=put(n,2,2,True)
        self.assertEqual(n,ONE)
        self.assertEqual(list(walk_triangles(n,2)),[((),True)])

    def test_compiled_box_avoids_volume_materialization(self):
        for size in (1,4,12,40):
            g=GeometricMedium.from_box(0,size,0,size,0,size)
            self.assertEqual(g.voxel_count(),size**3)
            self.assertEqual(g.face_count(),6*size*size)
            self.assertLessEqual(len(g.columns),3*size*size)
        self.assertEqual(GeometricMedium.from_box(0,7,0,7,0,7).voxels(),sample_solid('shell')|{(x,y,z) for x in range(2,5) for y in range(2,5) for z in range(2,5)})

    def test_boundary_extraction_without_voxel_expansion(self):
        for name in ('cube','sphere','torus','shell','overlap','linked'):
            g=GeometricMedium.from_voxels(sample_solid(name))
            self.assertEqual(g.face_count(),len(independent_faces(sample_solid(name))))
            faces={(q+h,r+h,h,d) for q,r,d,lo,hi in g.face_strips() for h in range(lo,hi)}
            self.assertEqual(faces,independent_faces(sample_solid(name)))

    def test_edit_locality(self):
        src=sample_solid('cube')
        g=GeometricMedium.from_voxels(src,margin=1)
        center=(2,2,2)
        before=g.face_set()
        change=g.edit_xyz(*center,occupied=False)
        self.assertEqual(len(before^g.face_set()),6)
        self.assertEqual(change['changed'],6)
        self.assertEqual(len(change['changed_columns']),1)
        self.assertEqual(g.voxels(),src-{center})
        g.edit_xyz(*center,occupied=True)
        self.assertEqual(g.voxels(),src)
        self.assertEqual(before,g.face_set())

    def test_codec_rejects_corruption(self):
        stream=GeometricMedium.from_voxels(sample_solid('sphere')).to_bytes()
        for b in (b'',b'garbage',stream[:6],stream[:-1],stream+b'garbage'):
            with self.assertRaises(ValueError):GeometricMedium.from_bytes(b)

    def test_empty_volume(self):
        self.roundtrip(set())


class TestWave(unittest.TestCase):
    def test_energy_conservation_3d(self):
        source={(x,y,z) for x in range(4) for y in range(4) for z in range(4)}
        g=GeometricMedium.from_voxels(source)
        wave=GeometricWave(g)
        rng=random.Random(913)
        for c in g.projected_voxels():
            for d in range(6):
                if g.contains(*adjacent(c,d)):
                    wave.signal.write(*c,d,rng.uniform(-1,1))
        base=wave.energy()
        for _ in range(100):wave.step()
        self.assertAlmostEqual(wave.energy()/base,1.0,places=12)

    def test_dynamic_wave_state_lives_in_finer_subtriangles(self):
        g=GeometricMedium.from_voxels(sample_solid('sphere'))
        wave=GeometricWave(g)
        q,r,h=project(0,0,0)
        wave.inject(q,r,h)
        self.assertTrue(wave.signal.atoms)
        self.assertTrue(all(len(a)==3+g.levels+2 for a in wave.signal.atoms))
        self.assertAlmostEqual(sum(v*v for *_,v in wave.signal.events()),1.)
        for q1,r1,h1,d,v in wave.signal.events():
            self.assertAlmostEqual(wave.signal.read(q1,r1,h1,d),v)
        self.assertAlmostEqual(wave.energy(),1.)

    def test_pulse_spreads_in_actual_3d(self):
        g=GeometricMedium.from_voxels(sample_solid('cube'))
        wave=GeometricWave(g)
        wave.inject(*project(2,2,2))
        self.assertAlmostEqual(wave.energy(),1.,places=13)
        wave.step()
        self.assertEqual(len(wave.voxel_intensity()),6)
        for _ in range(8):wave.step()
        self.assertAlmostEqual(wave.energy(),1.,places=12)

    def test_exact_boundary_impulse_response_compilation(self):
        try:
            import numpy as np
            from response_operator import GeometricResponse
        except ImportError:
            self.skipTest('Optional numpy dependency missing')
        source={(x,y,z) for x in range(4) for y in range(4) for z in range(4)}
        g=GeometricMedium.from_voxels(source)
        region={c for c in g.projected_voxels() if lift(*c)[0]<=1}
        op=GeometricResponse.compile(g,region)
        self.assertGreater(len(op.internal),len(op.external))
        rng=np.random.default_rng(23)
        inp=rng.normal(size=(32,len(op.external)))
        micro=op.run_internal(inp)
        coarse=op.run_coarse(inp)
        self.assertLess(np.max(np.abs(micro-coarse)),1e-12)


if __name__=='__main__':unittest.main(verbosity=2)
