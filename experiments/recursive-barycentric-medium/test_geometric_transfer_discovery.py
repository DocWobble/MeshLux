"""No pre-supplied morphology: discover the transfer of arbitrary one-port geometry."""
import unittest
import numpy as np
from fractions import Fraction

from geometric_medium import GeometricMedium,project
from geometric_behavioral_quotient import symmetric_resonator,compile_quotient
from geometric_transfer_discovery import (
    discover_scalar_transfer,impulse,berlekamp_massey_rationals)


class TransferDiscoveryTests(unittest.TestCase):
    def test_unlabeled_four_arm_resonators_are_inferred_exactly(self):
        for length in (2,3,8,24,64):
            geom,region,_=symmetric_resonator(length)
            ans=discover_scalar_transfer(geom,region)
            self.assertTrue(ans.certified)
            self.assertEqual(ans.geometric_state_count,8*length)
            self.assertEqual(ans.quotient_state_count,2*length)
            self.assertEqual(ans.denominator[0],1)
            self.assertEqual(ans.denominator[-1],Fraction(-3,5))
            self.assertEqual(len(ans.denominator)-1,2*length)
            self.assertEqual(ans.numerator[0],Fraction(-3,5))
            self.assertEqual(ans.numerator[-1],Fraction(1))
            self.assertEqual(sum(bool(c) for c in ans.denominator),2)
            self.assertEqual(sum(bool(c) for c in ans.numerator),2)

    def test_three_arms_different_scattering(self):
        geom,region,_=symmetric_resonator(8,3)
        ans=discover_scalar_transfer(geom,region)
        self.assertEqual(ans.denominator[16],Fraction(-1,2))
        self.assertEqual(ans.numerator[0],Fraction(-1,2))
        self.assertEqual(ans.numerator[16],1)

    def test_asymmetric_3d_resonator(self):
        lengths=(2,3,4,6)
        dirs=((1,0,0),(-1,0,0),(0,1,0),(0,-1,0))
        sites={(0,0,0),(0,0,1)}
        for (dx,dy,dz),length in zip(dirs,lengths):
            sites.update((i*dx,i*dy,i*dz) for i in range(1,length+1))
        geom=GeometricMedium.from_voxels(sites)
        region={project(*p) for p in sites if p!=(0,0,1)}
        ans=discover_scalar_transfer(geom,region)
        self.assertTrue(ans.certified)
        self.assertGreater(ans.quotient_state_count,0)
        self.assertGreater(sum(bool(x) for x in ans.denominator),2)
        self.assertGreater(sum(bool(x) for x in ans.numerator),2)
        q=compile_quotient(geom,region)
        source=impulse(q, 2*q.quotient_states+8)
        # Every coefficient of Q(z)*H(z) beyond the numerator must vanish.
        L=len(ans.denominator)-1
        for t in range(L+1,len(source)):
            r=sum((ans.denominator[j]*source[t-j] for j in range(L+1)),Fraction(0))
            self.assertEqual(r,0)
        # Check an independently evolved complex-frequency response.
        z=complex(0.39,0.17)
        A,B,C,D=q.matrices()
        got=complex(ans.expression().subs({'z':z}).evalf())
        full=complex((D+z*C@np.linalg.solve(np.eye(len(A))-z*A,B))[0,0])
        self.assertAlmostEqual(abs(got-full),0,places=11)

    def test_single_boundary_without_internal_state(self):
        geom=GeometricMedium.from_voxels({(0,0,0),(1,0,0)})
        ans=discover_scalar_transfer(geom,{project(0,0,0)})
        self.assertEqual(ans.quotient_state_count,0)
        self.assertEqual(ans.numerator,(Fraction(1),))
        self.assertEqual(ans.denominator,(Fraction(1),))

    def test_berlekamp_massey_short_known_sequence(self):
        seq=[Fraction(3)**k+2*Fraction(5)**k for k in range(16)]
        self.assertEqual(berlekamp_massey_rationals(seq),(Fraction(1),Fraction(-8),Fraction(15)))


if __name__=='__main__':unittest.main()
