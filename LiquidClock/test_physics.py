"""Numerical acceptance tests, independent of the GIF encoder."""
import argparse, json, time, math
from pathlib import Path
import numpy as np
from reference import (DT,K,W,M,MAX_SPEED,chemical,force,rhs_of,apply,cycle,project,transport,init,mask,correlation,clock_exchange)

def advance(c,v,p,V,lam,t,external=True):
    mu=chemical(c,V,0.); v,a=force(c,mu,v,t,external); r=rhs_of(v)
    for _ in range(8):
        cycle(p,r,a); residual=float(np.max(np.abs(r-apply(p,a))))
        if residual<1e-4: break
    v=project(v,p,a)
    outgoing=np.maximum(v[:,:,0],0)+np.maximum(v[:,:,1],0)
    outgoing[:,1:]+=np.maximum(-v[:,:-1,0],0); outgoing[1:,:]+=np.maximum(-v[:-1,:,1],0)
    speed=max(float(np.max(np.abs(v[:,:,0])+np.abs(v[:,:,1]))),float(outgoing.max())); cfl=speed*DT
    if cfl>.70: v*=.70/cfl; cfl=.70
    c=transport(c,mu,v)
    if lam>0: c=clock_exchange(c,V,lam)
    return c,v,p,residual,cfl

def main(path):
    start=time.perf_counter(); n=192;c=init(n); v=np.zeros((n,n,2),np.float32);p=np.zeros((n,n),np.float32);mass0=c.sum(axis=(0,1),dtype=np.float64); drift=resmax=cflmax=errmax=0.; minc=1.;maxc=0.;invalid=0;integral=0.; old=''; trace=[]
    for k in range(1200):
        t=k*DT; label=f'10:{int(t//10):02d}'
        if label!=old: m,V=mask(n,label);old=label
        corr=correlation(c,m); integral=np.clip(integral+DT*(.7-corr),-2,5);lam=float(np.clip(55+180*(.7-corr)+20*integral,15,230))
        c,v,p,r,cf=advance(c,v,p,V,lam,t); resmax=max(resmax,r);cflmax=max(cflmax,cf); minc=min(minc,float(c.min()));maxc=max(maxc,float(c.max()));errmax=max(errmax,float(np.max(np.abs(c.sum(axis=2)-1))));invalid+=int(not np.isfinite(c).all());d=float(np.max(np.abs(c.sum(axis=(0,1),dtype=np.float64)-mass0)/mass0)*100);drift=max(drift,d)
        if (k+1)%200==0:
            trace.append({'s':round(t+DT,2),'drift_percent':d,'corr':correlation(c,m)});print(trace[-1],flush=True)
    # Unforced binary drop: relaxed diffuse interface in a closed domain. This is a parasitic-flow diagnostic, not a proof of equilibrium.
    n=64;Y,X=np.mgrid[0:n,0:n];R=np.sqrt((X-(n-1)/2)**2+(Y-(n-1)/2)**2);w=math.sqrt(float(K[0]+K[1])/(2*float(W[0]+W[1])));a=(1/(1+np.exp((R-18)/w))).astype(np.float32);c=np.stack([a,1-a,np.zeros_like(a)],axis=-1);v=np.zeros((n,n,2),np.float32);p=np.zeros((n,n),np.float32);V=np.zeros((n,n),np.float32);drop=[]
    for k in range(400):
        c,v,p,r,cf=advance(c,v,p,V,0,k*DT,False)
        if k in (0,99,199,399): drop.append({'s':(k+1)*DT,'max_face_speed':float(np.max(np.linalg.norm(v,axis=2))),'residual':r})
    result={'grid':192,'steps':1200,'simulated_seconds':60,'max_drift_percent':drift,'end_drift_percent':d,'max_residual':resmax,'max_cfl':cflmax,'min_c':minc,'max_c':maxc,'max_sum_error':errmax,'invalid_steps':invalid,'trace':trace,'drop_test_grid':64,'drop_samples':drop,'drop_characteristic_speed':MAX_SPEED,'drop_final_percent_of_characteristic':100*drop[-1]['max_face_speed']/MAX_SPEED,'elapsed_s':time.perf_counter()-start}
    Path(path).write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2),flush=True)
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--out',default='physics-test.json');a=p.parse_args();main(a.out)
