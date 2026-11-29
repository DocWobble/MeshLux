"""Discover exact all-time boundary transfer from geometric interactions.

No shape labels, resonator templates, predefined harmonic modes, or fitted
finite-horizon kernels. Compose a Fraction-certified geometric behavioral
quotient with exact rational Berlekamp--Massey recurrence discovery.

For *one boundary port*, the resulting P(z)/Q(z) describes the entire
external impulse response at arbitrary future times. The all-time claim is
certified using Cayley--Hamilton: a candidate recurrence of order L is checked
for N consecutive outputs after its startup, where N is the internal state
dimension of the already exact quotient. Once these N residuals vanish, the
same identity holds at every later time.

For multi-input multi-output systems, the generalization requires a matrix
recurrence/realization and is not implemented here. For difficult irregular
geometries, the exact rational polynomials can grow large and this need not
outperform sparse direct evolution. Algorithms are established; the novelty
candidate is their automatic geometry-native orchestration.
"""
from __future__ import annotations
from dataclasses import dataclass
from fractions import Fraction
from typing import Iterable

from geometric_behavioral_quotient import BehavioralQuotient,compile_quotient
from geometric_medium import GeometricMedium

Q=Fraction


def _dot(row:dict[int,Q], x:list[Q])->Q:
    return sum((coef*x[j] for j,coef in row.items()),Q(0))


def impulse(quotient:BehavioralQuotient,samples:int)->list[Q]:
    if len(quotient.original.external)!=1:
        raise ValueError('Scalar transfer discovery requires exactly one boundary port')
    if samples<1:raise ValueError('Positive number of samples required')
    state=[Q(0)]*quotient.quotient_states
    signal=[]
    for t in range(samples):
        u=Q(int(t==0))
        signal.append(_dot(quotient.C[0],state)+quotient.D[0].get(0,Q(0))*u)
        state=[_dot(arow,state)+brow.get(0,Q(0))*u
               for arow,brow in zip(quotient.A,quotient.B)]
    return signal


def berlekamp_massey_rationals(series:Iterable[Q])->tuple[Q,...]:
    """Find shortest linear recurrence of a rational sequence prefix.

    Coefficients (1,c1,...,cL) mean s[t]+sum(ci*s[t-i])=0.
    """
    x=list(series)
    C=[Q(1)];B=[Q(1)];L=0;m=1;b=Q(1)
    for t in range(len(x)):
        discrepancy=x[t]+sum((C[j]*x[t-j] for j in range(1,L+1)),Q(0))
        if not discrepancy:
            m+=1;continue
        previous=C[:]
        scale=discrepancy/b
        if len(C)<len(B)+m:C.extend(Q(0) for _ in range(len(B)+m-len(C)))
        for j,bj in enumerate(B):C[j+m]-=scale*bj
        if 2*L<=t:
            L=t+1-L;B=previous;b=discrepancy;m=1
        else:m+=1
    return tuple(C[:L+1])


@dataclass
class ExactDiscoveredTransfer:
    numerator: tuple[Q,...]    # ascending coefficients
    denominator: tuple[Q,...]  # constant 1
    geometric_state_count: int
    quotient_state_count: int
    certification_steps: int
    certified: bool

    def expression(self,symbol=None):
        import sympy as sp
        z=symbol if symbol is not None else sp.symbols('z')
        def poly(values):return sum((sp.Rational(c.numerator,c.denominator)*z**j for j,c in enumerate(values)),sp.Integer(0))
        return sp.cancel(poly(self.numerator)/poly(self.denominator))

    def summary(self)->dict:
        return {'original_wave_states':self.geometric_state_count,
                'equitable_quotient_states':self.quotient_state_count,
                'transfer_numerator_nonzero':sum(bool(x) for x in self.numerator),
                'transfer_denominator_nonzero':sum(bool(x) for x in self.denominator),
                'denominator_order':len(self.denominator)-1,
                'all_time_certificate':self.certified,
                'checked_recurrence_steps':self.certification_steps}


def discover_scalar_transfer(medium:GeometricMedium,region:Iterable[tuple[int,int,int]])->ExactDiscoveredTransfer:
    quotient=compile_quotient(medium,region)
    n=quotient.quotient_states
    # On a zero-start LTI network, the strictly proper impulse sequence is
    # C*A^k*B (k>=0), which has recurrence order <=n by Cayley-Hamilton.
    values=impulse(quotient,2*n+4)
    if not n:
        denominator=(Q(1),)
    else:
        denominator=berlekamp_massey_rationals(values[1:2*n+2])
    order=len(denominator)-1
    # Q(z)*H(z) has no terms of order >L. Coefficients through L suffice.
    numerator=[]
    for t in range(order+1):
        numerator.append(sum((denominator[j]*values[t-j] for j in range(min(t,order)+1)),Q(0)))
    while len(numerator)>1 and numerator[-1]==0:numerator.pop()
    # Exact all-time certificate: test L+n successive recurrence residuals.
    # Each future residual has form C A^k p(A)B; if its first n values
    # vanish, Cayley-Hamilton forces every later value to vanish as well.
    for t in range(order+1,order+n+1):
        val=sum((denominator[j]*values[t-j] for j in range(order+1)),Q(0))
        if val:
            raise AssertionError(f'Failed exact recurrence certificate at timestep {t}: {val}')
    return ExactDiscoveredTransfer(tuple(numerator),denominator,
            quotient.full_states,n, n,True)


def demo():
    from geometric_behavioral_quotient import symmetric_resonator
    for length in (3,8,24):
        geo,region,_=symmetric_resonator(length)
        transfer=discover_scalar_transfer(geo,region)
        print('length',length,'transfer',transfer.expression())
        print(transfer.summary())


if __name__=='__main__':demo()
