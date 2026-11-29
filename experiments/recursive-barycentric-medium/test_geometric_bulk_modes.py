import unittest
import numpy as np
from geometric_bulk_modes import SpatialMode,PeriodicSpatialPhase,full_step
from geometric_medium import GeometricMedium

class TestBulkModes(unittest.TestCase):
    def test_matches_direct_full_3d_wave(self):
        modes=[SpatialMode((1,0,0),(1,0j,.2,0,0,0)),
               SpatialMode((0,1,0),(0,.3j,0,0,0,0)),
               SpatialMode((1,1,1),(0,0,.2+.1j,0,0,0))]
        solver=PeriodicSpatialPhase((5,4,3),modes)
        full=solver.full_field(0)
        energy=np.sum(np.abs(full)**2)
        for t in range(9):
            predicted=solver.full_field(t)
            self.assertLess(np.max(np.abs(predicted-full)),3e-12)
            self.assertAlmostEqual(float(np.sum(np.abs(full)**2)),float(energy),places=9)
            full=full_step(full)

    def test_compiles_from_verified_rblc_geometry(self):
        g=GeometricMedium.from_box(0,5,0,4,0,3)
        modes=[SpatialMode((1,0,0),(1,0,0,0,0,0))]
        p=PeriodicSpatialPhase.from_geometric_medium(g,(0,5,0,4,0,3),modes)
        self.assertEqual(p.dims,(5,4,3))
        g.set(*__import__('geometric_medium').project(2,1,1),False)
        with self.assertRaises(ValueError):
            PeriodicSpatialPhase.from_geometric_medium(g,(0,5,0,4,0,3),modes)

    def test_arbitrary_future_time_no_timestep_loop(self):
        solver=PeriodicSpatialPhase((100,100,100),
            [SpatialMode((1,2,3),(1,0,0,0,0,0)),SpatialMode((3,1,2),(0,.6j,0,0,0,0))])
        t=1_000_000_000_000
        x=solver.at((12,30,4),t)
        self.assertTrue(np.isfinite(x).all())
        self.assertTrue(np.allclose(x,solver.at((12,30,4),t)))
        single=PeriodicSpatialPhase((100,100,100),
            [SpatialMode((1,2,3),(1,0,0,0,0,0))])
        self.assertAlmostEqual(float(np.sum(np.abs(single.modes_at(t)[0])**2)),1.0,places=12)
        for U in solver.matrices:
            self.assertLess(np.linalg.norm(U.conj().T@U-np.eye(6)),2e-14)

if __name__=='__main__':unittest.main()
