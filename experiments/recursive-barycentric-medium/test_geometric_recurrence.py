import unittest
import sympy as sp
from geometric_recurrence import coefficient_modulo
from geometric_medium import GeometricMedium,project
from geometric_boundary_algebra import compile_response

class TestRecurrence(unittest.TestCase):
    def test_geometric_feedback_trillionth_sample(self):
        z=sp.symbols('z');prime=1_000_000_007
        ring={(0,0,0),(1,0,0),(1,1,0),(0,1,0)}
        solid=ring|{(x,0,0) for x in range(-4,0)}|{(x,1,0) for x in range(2,6)}
        medium=GeometricMedium.from_voxels(solid)
        region={project(*p) for p in solid if -4<p[0]<5}
        _,compiled=compile_response(medium,region,z,symbolic=True)
        response=compiled.matrix[0,1]
        # Check against real impulse series for small times.
        coeffs=sp.series(response,z,0,55).removeO().expand()
        for n in range(55):
            a=coeffs.coeff(z,n)
            expected=(int(a.p)*pow(int(a.q),-1,prime))%prime
            self.assertEqual(coefficient_modulo(response,z,n,prime),expected)
        # At time one trillion there have been 250 billion reverberations.
        n=10**12;k=(n-8)//4
        expected=(8*pow(pow(9,k+1,prime),-1,prime))%prime
        self.assertEqual(coefficient_modulo(response,z,n,prime),expected)
        self.assertEqual(coefficient_modulo(response,z,n+1,prime),0)

    def test_generic_rational_series(self):
        z=sp.symbols('z');prime=1_000_000_007
        expr=(3+2*z+z**5)/(2-3*z+z**2+z**4)
        series=sp.series(expr,z,0,70).removeO().expand()
        for n in range(70):
            c=series.coeff(z,n)
            expected=int(c.p)*pow(int(c.q),-1,prime)%prime
            self.assertEqual(coefficient_modulo(expr,z,n,prime),expected)

if __name__=='__main__':unittest.main()
