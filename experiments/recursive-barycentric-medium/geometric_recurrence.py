"""Random-access wave impulse coefficient for a compiled geometric transfer.

A finite linear geometric scattering region has a rational boundary response
H(z)=P(z)/Q(z). Instead of stepping through t=0,1,...,T, use Bostan-Mori
parity elimination to determine the impulse coefficient at time T in O(log T)
polynomial operations, independent of the number of elapsed time steps.

For fully exact *large* times the coefficient numerator/denominator may have
O(T) bits: outputting such a huge rational cannot be sublinear. Modular exact
arithmetic avoids that output-size barrier and verifies the recurrence;
ordinary-precision approximate observables require a separate numerically
stable evaluation, especially near resonances.

This is established formal-power-series arithmetic applied to the RBLC
geometry-derived transfer operator, not a claim to have invented Bostan-Mori.
"""
from __future__ import annotations
from math import lcm

def _multiply(a:list[int],b:list[int],mod:int)->list[int]:
    out=[0]*(len(a)+len(b)-1)
    for i,u in enumerate(a):
        if not u:continue
        for j,v in enumerate(b):
            if v:out[i+j]=(out[i+j]+u*v)%mod
    return out


def coefficient_modulo(expr, symbol, n:int, prime:int=1_000_000_007)->int:
    """Exact n-th Taylor coefficient modulo a prime for rational Q(z) transfer.

    Returned residue represents a rational coefficient a/b as
    a * inverse(b) modulo prime, if all relevant denominators are invertible.
    A prime modulus is required; the caller is responsible for using a prime.
    """
    import sympy as sp
    if n<0:raise ValueError('Time must be nonnegative')
    if prime<3:raise ValueError('Modulus must be a prime >=3')
    expr=sp.cancel(expr)
    num,den=sp.fraction(expr)
    n_poly=sp.Poly(num,symbol,domain=sp.QQ)
    d_poly=sp.Poly(den,symbol,domain=sp.QQ)
    if d_poly.eval(0)==0:raise ValueError('Transfer is not analytic at z=0')
    rational=list(n_poly.all_coeffs())+list(d_poly.all_coeffs())
    scale=lcm(*(int(c.q) for c in rational))
    p=[int(c*scale)%prime for c in reversed(n_poly.all_coeffs())]
    q=[int(c*scale)%prime for c in reversed(d_poly.all_coeffs())]
    if q[0]==0:raise ValueError('Transfer denominator not invertible modulo prime')
    while n:
        q_negative=[x if i%2==0 else (-x)%prime for i,x in enumerate(q)]
        product_p=_multiply(p,q_negative,prime)
        product_q=_multiply(q,q_negative,prime)
        p=product_p[n&1::2]
        q=product_q[::2]
        n>>=1
    return p[0]*pow(q[0],-1,prime)%prime

if __name__=='__main__':
    import sympy as sp,time
    z=sp.symbols('z')
    expr=8*z**8/(9-z**4)
    n=10**12
    t=time.perf_counter()
    value=coefficient_modulo(expr,z,n)
    print({'n':n,'residue':value,'modulus':1_000_000_007,
           'elapsed_ms':round((time.perf_counter()-t)*1e3,3)})
