"""Controlled binary Darcy displacement and ternary wetting diagnostics.
These are separate experiments, not proof of instability in the normal clock.
"""
import json, time
from pathlib import Path
import numpy as np
from scipy.sparse import diags
from scipy.sparse.linalg import spsolve
from reference import chemical,force,rhs_of,apply,cycle,project,transport,DT,M

def front_amplitude(a):
    n=a.shape[0]; xs=np.arange(n); locations=[]
    for row in a:
        inds=np.flatnonzero((row[:-1]>=.5)&(row[1:]<.5))
        if not len(inds): return float('nan'),float('nan')
        i=inds[0];locations.append(i+(row[i]-.5)/max(1e-8,row[i]-row[i+1]))
    loc=np.asarray(locations);return float(np.std(loc)),float(np.mean(loc))

def displacement(contrast,n=64,steps=160):
    y,x=np.mgrid[:n,:n]; front=18+1.6*np.cos(2*np.pi*3*(y+.5)/n)
    a=(1/(1+np.exp(np.clip((x-front)/.74,-80,80)))).astype(np.float32)
    first=front_amplitude(a); track=[]; total0=float(a.sum(dtype=np.float64)); net=0.; worst=0.; cflmax=0.
    for k in range(steps):
        c=np.stack((a,1-a,np.zeros_like(a)),axis=-1); mu=chemical(c,np.zeros_like(a),0.)
        mob=1/(1+(contrast-1)*(1-a.astype(np.float64))); ax=2*mob[:,:-1]*mob[:,1:]/(mob[:,:-1]+mob[:,1:]); ay=2*mob[:-1,:]*mob[1:,:]/(mob[:-1,:]+mob[1:,:]);
        capx=-(.5*(c[:,:-1]+c[:,1:])*(mu[:,1:]-mu[:,:-1])).sum(2)*ax
        capy=-(.5*(c[:-1]+c[1:])*(mu[1:]-mu[:-1])).sum(2)*ay
        # Open x ends: impose total pressure drop chosen for roughly equal initial flow.
        al=2*mob[:,0]; ar=2*mob[:,-1]; dp=2.2*(18+contrast*(n-18)); diag=np.zeros_like(a,dtype=np.float64); diag[:,:-1]+=ax;diag[:,1:]+=ax;diag[:-1]+=ay;diag[1:]+=ay;diag[:,0]+=al;diag[:,-1]+=ar
        e=np.zeros_like(a,dtype=np.float64);e[:,:-1]=-ax; s=np.zeros_like(a,dtype=np.float64);s[:-1]=-ay
        mat=diags([s.ravel()[:-n],e.ravel()[:-1],diag.ravel(),e.ravel()[:-1],s.ravel()[:-n]],[-n,-1,0,1,n],format='csr',dtype=np.float64)
        div=np.zeros_like(a,dtype=np.float64);div[:,:-1]+=capx;div[:,1:]-=capx;div[:-1]+=capy;div[1:]-=capy
        rhs=-div;rhs[:,0]+=al*dp;p=spsolve(mat,rhs.ravel()).reshape(n,n)
        vx=np.empty((n,n+1));vy=np.zeros((n+1,n));vx[:,0]=al*(dp-p[:,0]);vx[:,-1]=ar*p[:,-1];vx[:,1:-1]=ax*(p[:,:-1]-p[:,1:])+capx;vy[1:-1]=ay*(p[:-1]-p[1:])+capy
        outgoing=np.maximum(vx[:,1:],0)+np.maximum(-vx[:,:-1],0)+np.maximum(vy[1:],0)+np.maximum(-vy[:-1],0)
        cf=float(outgoing.max()*DT);cflmax=max(cflmax,cf)
        if cf>.7: vx*=.7/cf;vy*=.7/cf
        fx=np.empty_like(vx);fy=np.zeros_like(vy);fx[:,0]=vx[:,0];fx[:,-1]=vx[:,-1]*a[:,-1]
        fx[:,1:-1]=vx[:,1:-1]*np.where(vx[:,1:-1]>=0,a[:,:-1],a[:,1:]);fy[1:-1]=vy[1:-1]*np.where(vy[1:-1]>=0,a[:-1],a[1:]);
        base=a-DT*(fx[:,1:]-fx[:,:-1]+fy[1:]-fy[:-1]);net+=DT*float((fx[:,0]-fx[:,-1]).sum())
        # Conservative binary CH face correction, limited by both phases.
        m=mu[:,:,0]-mu[:,:,1]; dx=-DT*M*.5*(m[:,1:]-m[:,:-1]);dy=-DT*M*.5*(m[1:]-m[:-1]);
        out=np.zeros_like(base);inc=np.zeros_like(base);out[:,:-1]+=np.maximum(dx,0);out[:,1:]+=np.maximum(-dx,0);out[:-1]+=np.maximum(dy,0);out[1:]+=np.maximum(-dy,0);inc[:,:-1]+=np.maximum(-dx,0);inc[:,1:]+=np.maximum(dx,0);inc[:-1]+=np.maximum(-dy,0);inc[1:]+=np.maximum(dy,0)
        ro=np.minimum(1,np.maximum(base,0)/(out+1e-12));ri=np.minimum(1,np.maximum(1-base,0)/(inc+1e-12));dx*=np.where(dx>=0,np.minimum(ro[:,:-1],ri[:,1:]),np.minimum(ri[:,:-1],ro[:,1:]));dy*=np.where(dy>=0,np.minimum(ro[:-1],ri[1:]),np.minimum(ri[:-1],ro[1:]));base[:,:-1]-=dx;base[:,1:]+=dx;base[:-1]-=dy;base[1:]+=dy
        worst=max(worst,float(max(0.,-base.min(),base.max()-1)));a=np.clip(base,0,1).astype(np.float32)
        if k in (39,79,119,159): track.append({'s':(k+1)*DT,'front_std':front_amplitude(a)[0],'front_x':front_amplitude(a)[1]})
    return {'contrast':contrast,'initial_std':first[0],'initial_x':first[1],'samples':track,'mass_error_open_boundary':float(a.sum(dtype=np.float64)-total0-net),'max_range_violation':worst,'max_cfl_before_limiter':cflmax}

def wetting(n=64,steps=400):
    y,x=np.mgrid[:n,:n]; # A core in C, B reservoir outside. The initial core boundary has essentially no oil.
    r=np.hypot(x-(n-1)/2,y-(n-1)/2); a=(1/(1+np.exp(np.clip((r-12)/.74,-80,80)))).astype(np.float32);b=(1/(1+np.exp(np.clip((21-r)/.74,-80,80)))).astype(np.float32);c=np.stack([a,b,1-a-b],-1);c=np.maximum(c,0);c/=c.sum(-1,keepdims=True)
    v=np.zeros((n,n,2),np.float32);p=np.zeros((n,n),np.float32);V=np.zeros((n,n),np.float32); mass=c.sum((0,1),dtype=np.float64);samples=[]
    def sample(k):
        edge=(r>10.5)&(r<13.5); return {'s':k*DT,'oil_at_core_boundary':float(c[:,:,1][edge].mean()),'core_center_A':float(c[n//2,n//2,0]),'annulus_C':float(c[:,:,2][(r>15)&(r<18)].mean()),'mass_drift_percent':float((abs(c.sum((0,1),dtype=np.float64)-mass)/mass).max()*100)}
    samples.append(sample(0))
    for k in range(steps):
        mu=chemical(c,V,0); v,coef=force(c,mu,v,k*DT,False);r0=rhs_of(v)
        for _ in range(8):
            cycle(p,r0,coef)
            if np.abs(r0-apply(p,coef)).max()<1e-4:break
        v=project(v,p,coef);c=transport(c,mu,v)
        if (k+1)%100==0:samples.append(sample(k+1))
    return {'samples':samples,'note':'Core-shell geometry is deliberately initialized; only oil-film development is tested, not spontaneous creation of a nested droplet.'}
if __name__=='__main__':
    t=time.perf_counter();a=displacement(10);b=displacement(1);w=wetting();result={'darcy_viscous_displacement':a,'equal_viscosity_control':b,'wetting_test':w,'elapsed_s':time.perf_counter()-t};Path('morphology-test.json').write_text(json.dumps(result,indent=2,allow_nan=False));print(json.dumps(result,indent=2))
