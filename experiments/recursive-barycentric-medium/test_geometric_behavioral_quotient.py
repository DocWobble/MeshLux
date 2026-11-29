"""Independent exact and numerical tests for the geometry-derived behavioral quotient."""
import unittest
import random
from fractions import Fraction
import numpy as np

from geometric_medium import GeometricMedium,project
from response_operator import GeometricResponse
from geometric_behavioral_quotient import (
    RationalBoundaryModel,compile_quotient,symmetric_resonator)


class BehavioralQuotientTests(unittest.TestCase):
    def compare_full(self, medium,region,seed=0):
        quotient=compile_quotient(medium,region)
        self.assertTrue(quotient.verify_exact())
        oracle=GeometricResponse.compile(medium,region)
        self.assertEqual(quotient.original.internal,oracle.internal)
        self.assertEqual(quotient.original.external,oracle.external)
        A,B,C,D=quotient.original.A,quotient.original.B,quotient.original.C,quotient.original.D
        for sparse,dense in ((A,oracle.A),(B,oracle.B),(C,oracle.C),(D,oracle.D)):
            for i,row in enumerate(sparse):
                for j in range(dense.shape[1]):
                    self.assertAlmostEqual(float(row.get(j,Fraction(0))),dense[i,j],places=13)
        rng=np.random.default_rng(seed)
        u=rng.normal(size=(120,len(quotient.original.external)))
        y=oracle.run_internal(u)
        yq=quotient.evolve(u)
        self.assertLess(np.max(np.abs(y-yq)),1e-10)
        for z in (0.34+0.12j,0.85-0.13j):
            exp=oracle.D+z*oracle.C@np.linalg.solve(np.eye(len(oracle.internal))-z*oracle.A,oracle.B)
            got=quotient.transfer(z)
            self.assertLess(np.max(np.abs(exp-got)),1e-10)
        return quotient

    def test_four_symmetric_arms_reduce_fourfold(self):
        geo,region,_=symmetric_resonator(length=11,arms=4)
        q=self.compare_full(geo,region)
        self.assertEqual(q.full_states,88)
        self.assertEqual(q.quotient_states,22)
        self.assertEqual(q.eliminated,66)
        self.assertEqual(len(q.original.external),1)

    def test_three_arms_same_exact_quotient(self):
        geo,region,_=symmetric_resonator(length=7,arms=3)
        q=self.compare_full(geo,region,seed=4)
        self.assertEqual(q.full_states,42)
        self.assertEqual(q.quotient_states,14)

    def test_two_arms_same_exact_quotient(self):
        geo,region,_=symmetric_resonator(length=9,arms=2)
        q=self.compare_full(geo,region,seed=8)
        self.assertEqual(q.full_states,36)
        self.assertEqual(q.quotient_states,18)

    def test_orthonormal_energy(self):
        geo,region,_=symmetric_resonator(length=12)
        q=compile_quotient(geo,region)
        A,B,C,D=q.energy_normalized_matrices()
        S=np.block([[A,B],[C,D]])
        np.testing.assert_allclose(S.T@S,np.eye(len(S)),atol=1e-13,rtol=0)
        # Physical energy of a synchronous full microstate is weighted by
        # the cardinality of its color class, never by one per quotient state.
        rng=np.random.default_rng(32)
        v=rng.normal(size=q.quotient_states)
        full=np.array([v[c] for c in q.color])
        reduced=np.sqrt([len(g) for g in q.classes])*v
        self.assertAlmostEqual(full@full,reduced@reduced,places=11)

    def test_irregular_3d_multiport(self):
        sites={(x,y,z) for x in range(4) for y in range(3) for z in range(3)}
        sites.remove((1,1,1))
        geo=GeometricMedium.from_voxels(sites)
        region={p for p in sites if p[0] in (1,2)}
        q=self.compare_full(geo,{project(*p) for p in region},seed=23)
        self.assertGreaterEqual(q.quotient_states,1)
        self.assertLessEqual(q.quotient_states,q.full_states)

    def test_random_graphs_consistent(self):
        rng=random.Random(9401)
        for k in range(30):
            sites={(x,y,z) for x in range(3) for y in range(3) for z in range(3)
                    if rng.random()<0.78}
            if not sites:continue
            interface={(x,y,z) for x,y,z in sites if z==2}
            region=sites-interface
            if not region or not interface:continue
            boundary=sum(1 for x,y,z in region if (x,y,z+1) in interface)
            if not boundary:continue
            q=self.compare_full(GeometricMedium.from_voxels(sites),{project(*p) for p in region},seed=k)
            self.assertTrue(q.verify_exact())

    def test_isolated_no_external_port_rejected(self):
        geo=GeometricMedium.from_voxels({(0,0,0)})
        with self.assertRaises(ValueError):
            compile_quotient(geo,{(0,0,0)})


if __name__=='__main__':unittest.main()
