"""Exact space/time phase compiler for uniform 3D periodic RBLC wave geometry.

The same six-port Grover scattering S = 2/6*11^T - I applies everywhere.
For translationally invariant geometry, spatial geometry diagonalizes the
propagation operator. Each spatial Fourier mode evolves through just a 6x6
unitary matrix; we exponentiate it to any integer t in O(log t) matrix
multiplications, rather than stepping the whole volume t times.

This is a known class of spectral reduction, implemented here as a second
specialized compiler of the RBLC's exactly defined discrete wave physics.
It is exact for uniform periodic geometry; not for irregular boundaries.
"""
from __future__ import annotations
import math
from dataclasses import dataclass
import numpy as np

AXES=((1,0,0),(-1,0,0),(0,1,0),(0,-1,0),(0,0,1),(0,0,-1))
OPP=(1,0,3,2,5,4)
S=2*np.ones((6,6),dtype=complex)/6 - np.eye(6,dtype=complex)

@dataclass(frozen=True)
class SpatialMode:
    wave_numbers:tuple[int,int,int]
    amplitude:tuple[complex,complex,complex,complex,complex,complex]

class PeriodicSpatialPhase:
    """A uniform finite 3D lattice's mode configuration and exact phase evolution."""
    def __init__(self, dims:tuple[int,int,int], modes:list[SpatialMode]):
        if len(dims)!=3 or any(n<2 for n in dims):raise ValueError('Periodic dimensions must be >=2')
        self.dims=tuple(int(n) for n in dims)
        self.modes=list(modes)
        self.matrices=[]
        for mode in self.modes:
            if len(mode.amplitude)!=6:raise ValueError('Six directional amplitudes needed')
            k=tuple(2*math.pi*n/L for n,L in zip(mode.wave_numbers,self.dims))
            p=np.zeros((6,6),dtype=complex)
            for d,step in enumerate(AXES):
                shift=sum(k[i]*step[i] for i in range(3))
                p[OPP[d],d]=np.exp(-1j*shift)
            U=p@S
            # Since S and p are unitary, all phase dynamics have |lambda|=1.
            self.matrices.append(U)

    @classmethod
    def from_geometric_medium(cls,medium,bounds:tuple[int,int,int,int,int,int],
                              modes:list[SpatialMode]):
        """Compile a *verified complete cuboid* from the RBLC hierarchy.

        The periodic wrapping is a chosen boundary condition, not information
        stored in the RBLC occupancy file. Verification uses compressed
        depth intervals and never expands the volume into individual voxels.
        """
        x0,x1,y0,y1,z0,z1=bounds
        if not (x1>x0 and y1>y0 and z1>z0):
            raise ValueError('Invalid cuboid bounds')
        n=(x1-x0)*(y1-y0)*(z1-z0)
        if medium.voxel_count()!=n:
            raise ValueError('Medium is not exactly the declared complete cuboid')
        for q in range(x0-z1+1,x1-z0):
            for r in range(y0-z1+1,y1-z0):
                lo=max(z0,x0-q,y0-r)
                hi=min(z1,x1-q,y1-r)
                expected=[] if lo>=hi else [(lo,hi)]
                if medium.fiber_intervals(q,r)!=expected:
                    raise ValueError('Nonuniform occupancy: bulk modal compiler invalid')
        return cls((x1-x0,y1-y0,z1-z0),modes)

    def modes_at(self,t:int)->list[np.ndarray]:
        if t<0:raise ValueError('Forward evolution only')
        if t>=10**7:
            # Ordinary double-precision powers accumulate phase drift at
            # astronomical t.  Use high-precision arithmetic instead.
            return [self._precise_mode(mode,t) for mode in self.modes]
        return [np.linalg.matrix_power(U,t)@np.asarray(mode.amplitude,dtype=complex)
                for U,mode in zip(self.matrices,self.modes)]

    def _precise_mode(self,mode:SpatialMode,t:int)->np.ndarray:
        """High precision evolution for very large timesteps, retaining phase."""
        try:
            import mpmath as mp
        except ImportError as exc:
            raise ImportError('mpmath is required for long-time phase accuracy') from exc
        dps=max(50,int(math.log10(max(1,t)))+35)
        with mp.workdps(dps):
            k=[mp.mpf(2)*mp.pi*int(n)/int(L)
               for n,L in zip(mode.wave_numbers,self.dims)]
            scat=mp.matrix([[mp.mpf(1)/3-(1 if a==b else 0)
                             for b in range(6)] for a in range(6)])
            prop=mp.matrix(6,6)
            for d,step in enumerate(AXES):
                phase=sum(k[i]*step[i] for i in range(3))
                prop[OPP[d],d]=mp.exp(-mp.j*phase)
            U=prop*scat
            result=mp.eye(6)
            n=t
            while n:
                if n&1:result=result*U
                U=U*U
                n//=2
            init=mp.matrix([mp.mpc(str(z.real),str(z.imag))
                            for z in map(complex,mode.amplitude)])
            value=result*init
            return np.array([complex(value[i]) for i in range(6)])

    def at(self,coord:tuple[int,int,int],t:int)->np.ndarray:
        if any(not 0<=q<L for q,L in zip(coord,self.dims)):
            raise ValueError('Position outside periodic cell')
        amplitudes=self.modes_at(t)
        result=np.zeros(6,dtype=complex)
        for mode,amplitude in zip(self.modes,amplitudes):
            theta=sum(2*math.pi*mode.wave_numbers[i]*coord[i]/self.dims[i]
                      for i in range(3))
            result+=np.exp(1j*theta)*amplitude
        return result

    def full_field(self,t:int)->np.ndarray:
        results=np.empty((*self.dims,6),dtype=complex)
        for i in range(self.dims[0]):
            for j in range(self.dims[1]):
                for k in range(self.dims[2]):
                    results[i,j,k,:]=self.at((i,j,k),t)
        return results


def full_step(field:np.ndarray)->np.ndarray:
    """Independent literal six-direction scattering and periodic propagation."""
    out=np.zeros_like(field,dtype=complex)
    for q in np.ndindex(field.shape[:3]):
        incoming=field[q]
        scattered=S@incoming
        for d,v in enumerate(AXES):
            nb=tuple((q[i]+v[i])%field.shape[i] for i in range(3))
            out[nb+(OPP[d],)]+=scattered[d]
    return out


def demo():
    import time
    modes=[SpatialMode((1,1,0),(1.+0j,0,0,0,0,0)),
           SpatialMode((0,1,1),(0,.4j,0,0,0,0)),
           SpatialMode((1,0,1),(0,0,.15,0,0,0))]
    solver=PeriodicSpatialPhase((24,24,24),modes)
    a=solver.at((7,11,13),10**12)
    print('Three 3D spatial modes, 24³ sites, time=10¹²:',a)
    print('unitarity error',max(np.linalg.norm(U.conj().T@U-np.eye(6)) for U in solver.matrices))
if __name__=='__main__':demo()
