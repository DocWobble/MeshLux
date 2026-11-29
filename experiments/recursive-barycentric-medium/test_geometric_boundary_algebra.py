"""Independent frequency-domain and all-time impulse tests for exact spatial composition."""
import cmath
import random
import unittest
import numpy as np

from geometric_medium import GeometricMedium,project
from geometric_boundary_algebra import compile_response,direct_response
from response_operator import GeometricResponse

class TestComposedScattering(unittest.TestCase):
    def compare(self,medium,region,frequencies=(.07,.173,.31),attenuations=(.81,.96)):
        region=set(region)
        for frequency in frequencies:
            for alpha in attenuations:
                z=alpha*cmath.exp(-2j*cmath.pi*frequency)
                graph,answer=compile_response(medium,region,z)
                if not answer.ports:continue
                port_ref,exact=direct_response(medium,region,z)
                order=[port_ref.index(p) for p in answer.ports]
                error=float(np.max(abs(answer.matrix-exact[np.ix_(order,order)])))
                self.assertLess(error,2e-10,(len(region),len(graph.nodes),frequency,error))

    def test_two_heterogeneous_cubes(self):
        solid={(x,y,z) for x in range(4) for y in range(3) for z in range(3)}-{(1,1,1),(3,0,2)}
        medium=GeometricMedium.from_voxels(solid)
        region={project(*p) for p in solid if p[0] in (1,2)}
        self.compare(medium,region)

    def test_random_irregular_volumes(self):
        rng=random.Random(20261129)
        for _ in range(16):
            solid={(x,y,z) for x in range(4) for y in range(4) for z in range(3)
                   if rng.random()<.55}
            if len(solid)<4:continue
            region={project(*p) for p in solid if p[0] in (1,2)}
            if not region or region=={project(*p) for p in solid}:continue
            self.compare(GeometricMedium.from_voxels(solid),region,
                        frequencies=(.071,.231),attenuations=(.88,))

    def test_degree_two_chains_and_branching(self):
        solid={(x,0,0) for x in range(-18,20)}|{(2,y,0) for y in range(1,9)}
        medium=GeometricMedium.from_voxels(solid)
        region={project(*p) for p in solid if -18<p[0]<19 and p[1]<8}
        graph,response=compile_response(medium,region,.92)
        self.assertGreater(graph.eliminated_degree_two,25)
        self.assertLess(len(graph.nodes),8)
        self.assertEqual(len(response.ports),3)
        self.compare(medium,region,frequencies=(.031,.13))

    def test_loop_rational_transfer_all_future_times(self):
        import sympy as sp
        z=sp.symbols('z')
        ring={(0,0,0),(1,0,0),(1,1,0),(0,1,0)}
        solid=ring|{(x,0,0) for x in range(-4,0)}|{(x,1,0) for x in range(2,6)}
        medium=GeometricMedium.from_voxels(solid)
        region={project(*p) for p in solid if -4<p[0]<5}
        graph,result=compile_response(medium,region,z,symbolic=True)
        self.assertEqual(len(result.ports),2)
        self.assertGreaterEqual(graph.eliminated_degree_two,5)
        self.assertEqual(sp.cancel(result.matrix[0,1]-8*z**8/(9-z**4)),0)
        # The rational expression encodes infinitely many distinct echoes.
        # Compare 78 impulse coefficients against an independent microscopic
        # state-space model, not merely at one selected frequency.
        oracle=GeometricResponse.compile(medium,region)
        impulse=oracle.impulse_response(78)
        order=[oracle.external.index(p) for p in result.ports]
        for j in range(2):
            for k in range(2):
                expression=result.matrix[j,k]
                coefficients=sp.series(expression,z,0,78).removeO().expand()
                expected=np.array([float(coefficients.coeff(z,t)) for t in range(78)])
                actual=impulse[:,order[j],order[k]]
                self.assertLess(float(np.max(abs(expected-actual))),3e-13)
        # Exact all-time recurrence for 0 -> 1 transmission:
        # H01(z)=(8/9)z^8/(1-z^4/9).
        # No need to compute intermediate timesteps to query t = 8 + 4*n.
        # The closed form generates the coefficient of z^(8+4*n) for any n.
        self.assertEqual(sp.cancel(result.matrix[0,1]*(9-z**4)-8*z**8),0)

    def test_coupled_irregular_resonators(self):
        import sympy as sp
        from geometric_recurrence import coefficient_modulo
        z=sp.symbols('z')
        # Two geometrically different, coupled loops and a vertical 3D lead.
        ring_a={(0,0,0),(1,0,0),(2,0,0),(2,1,0),(1,1,0),(0,1,0)}
        ring_b={(0,0,0),(-1,0,0),(-1,-1,0),(0,-1,0)}
        lead={(0,0,z0) for z0 in range(-3,4)}
        solid=ring_a|ring_b|lead
        medium=GeometricMedium.from_voxels(solid)
        region={project(*p) for p in solid if abs(p[2])<3}
        graph,out=compile_response(medium,region,z,True)
        self.assertEqual(len(out.ports),2)
        self.assertEqual(len(graph.nodes),5)
        # A finite rational transfer captures unbounded reflected/recombined
        # wave histories; 14th-degree denominator is not a single delay.
        p,q=sp.fraction(sp.cancel(out.matrix[0,1]))
        self.assertEqual(sp.degree(q,z),14)
        oracle=GeometricResponse.compile(medium,region)
        impulse=oracle.impulse_response(64)
        ii=[oracle.external.index(p0) for p0 in out.ports]
        coefficients=sp.series(out.matrix[0,1],z,0,64).removeO().expand()
        exact=np.array([float(coefficients.coeff(z,t)) for t in range(64)])
        self.assertLess(float(np.max(abs(exact-impulse[:,ii[0],ii[1]]))),5e-13)
        # Random-access ONE TRILLION discrete timesteps into the same
        # heterogeneous coupled geometry, with exact modular arithmetic.
        n=10**12
        result=coefficient_modulo(out.matrix[0,1],z,n)
        self.assertEqual(result,421895943)
        self.compare(medium,region,frequencies=(.041,.17,.28))

    def test_one_junction_feedback_loop(self):
        import sympy as sp
        z=sp.symbols('z')
        solid={(0,0,0),(1,0,0),(1,1,0),(0,1,0),(-1,0,0),(-2,0,0)}
        medium=GeometricMedium.from_voxels(solid)
        region={project(*p) for p in solid if p[0]>-2}
        graph,resp=compile_response(medium,region,z,symbolic=True)
        self.assertEqual(len(resp.ports),1)
        oracle=GeometricResponse.compile(medium,region)
        h=oracle.impulse_response(40)[:,0,0]
        expression=sp.series(resp.matrix[0,0],z,0,40).removeO().expand()
        np.testing.assert_allclose(
            [float(expression.coeff(z,i)) for i in range(40)],h,atol=1e-13)

if __name__=='__main__':unittest.main()
