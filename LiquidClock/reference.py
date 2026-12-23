"""CPU reference for LiquidClock. Python 3, NumPy, SciPy, Numba, Pillow."""
import argparse, json, math, time, os
from pathlib import Path
import numpy as np
from scipy.ndimage import gaussian_filter, distance_transform_edt, zoom
from numba import njit
from PIL import Image, ImageDraw, ImageFont
N=192; DT=.05; K=np.array([1.25,.50,1.00],np.float32); W=np.array([1.125,.4875,.9],np.float32)
M=.30; CROSS=.725; ALPHA=1.30; KMAX=float(np.linalg.eigvalsh(np.array([[K[0],0,-CROSS],[0,K[1],0],[-CROSS,0,K[2]]])).max()); PAIRS=[(0,1,float(K[0]+K[1]),float(W[0]+W[1])),(0,2,float(K[0]+K[2])+2*CROSS,float(W[0]+W[2])+ALPHA),(1,2,float(K[1]+K[2]),float(W[1]+W[2]))]; SIGMAS=[math.sqrt(2*k*w)/6 for _,_,k,w in PAIRS]; SIGMA=max(SIGMAS); RHO=.90; MAX_SPEED=11.; SEED=6137
@njit(cache=True)
def chemical(c,V,lam):
    n=c.shape[0]; out=np.empty_like(c)
    for y in range(n):
        for x in range(n):
            for i in range(3):
                v=c[y,x,i]; lap=c[max(y-1,0),x,i]+c[min(y+1,n-1),x,i]+c[y,max(x-1,0),i]+c[y,min(x+1,n-1),i]-4*v
                extra=0.
                if i!=1:
                    j=2-i; q=c[y,x,j]; otherlap=c[max(y-1,0),x,j]+c[min(y+1,n-1),x,j]+c[y,max(x-1,0),j]+c[y,min(x+1,n-1),j]-4*q
                    extra=2*ALPHA*v*q*q+CROSS*otherlap
                out[y,x,i]=W[i]*2*v*(1-v)*(1-2*v)-K[i]*lap+extra+(lam*V[y,x] if i==2 else 0.)
    return out
@njit(cache=True)
def force(c,mu,old,clock,external=True):
    n=c.shape[0]; vel=np.zeros((n,n,2),np.float32); a=np.zeros_like(vel)
    gx=.9*math.sin(clock*.39); gy=.95*math.cos(clock*.31)
    for y in range(n):
        for x in range(n):
            for d in range(2):
                xx=x+(d==0); yy=y+(d==1)
                if xx>=n or yy>=n: continue
                q=(c[y,x]+c[yy,xx])*.5
                mobility=1/(1+9*q[1]); a[y,x,d]=mobility
                cap=0.
                for i in range(3): cap-=q[i]*(mu[yy,xx,i]-mu[y,x,i])
                xxn=(x+.5)/n; yyn=(y+.5)/n
                tx=xxn-.5-.22*math.sin(clock*.27); ty=yyn-.5-.18*math.cos(clock*.31)
                heat=math.exp(-12*(tx*tx+ty*ty)); marang=-3*heat*(tx if d==0 else ty)*(q[0]+q[2])
                buoy=(q[0]-.25*q[1]+.65*q[2]-.45)*(gx if d==0 else gy)
                stirring=2.2*heat*(-ty if d==0 else tx)
                v=(old[y,x,d]+DT*(1.9*cap+(marang+buoy+stirring if external else 0.)))/(1+DT*(.25+1/mobility))
                vel[y,x,d]=max(-MAX_SPEED,min(MAX_SPEED,v))
    return vel,a
@njit(cache=True)
def rhs_of(v):
    n=v.shape[0]; r=np.empty((n,n),np.float32)
    for y in range(n):
        for x in range(n): r[y,x]=v[y,x,0]+v[y,x,1]-(v[y,x-1,0] if x else 0)-(v[y-1,x,1] if y else 0)
    return r
@njit(cache=True)
def apply(p,a):
    n=p.shape[0]; r=np.empty_like(p)
    for y in range(n):
        for x in range(n):
            l=a[y,x-1,0] if x else 0; t=a[y-1,x,1] if y else 0; e=a[y,x,0]; b=a[y,x,1]
            r[y,x]=l*(p[y,max(x-1,0)]-p[y,x])+e*(p[y,min(x+1,n-1)]-p[y,x])+t*(p[max(y-1,0),x]-p[y,x])+b*(p[min(y+1,n-1),x]-p[y,x])
    return r
@njit(cache=True)
def smooth(p,r,a,it):
    n=p.shape[0]
    for z in range(it):
        for parity in range(2):
            for y in range(n):
                for x in range((parity-y)&1,n,2):
                    l=a[y,x-1,0] if x else 0; t=a[y-1,x,1] if y else 0; e=a[y,x,0]; b=a[y,x,1]
                    den=l+t+e+b
                    if den>0: p[y,x]=(l*p[y,max(x-1,0)]+e*p[y,min(x+1,n-1)]+t*p[max(y-1,0),x]+b*p[min(y+1,n-1),x]-r[y,x])/den
@njit(cache=True)
def restrict(r,a):
    n=r.shape[0]//2; out=np.zeros((n,n),np.float32); ac=np.zeros((n,n,2),np.float32)
    for y in range(n):
        for x in range(n):
            yy=2*y; xx=2*x
            out[y,x]=r[yy,xx]+r[yy+1,xx]+r[yy,xx+1]+r[yy+1,xx+1]
            ac[y,x,0]=.5*(a[yy,xx+1,0]+a[yy+1,xx+1,0]); ac[y,x,1]=.5*(a[yy+1,xx,1]+a[yy+1,xx+1,1])
    return out,ac
@njit(cache=True)
def prolong(p,q):
    n=p.shape[0]; m=q.shape[0]
    for y in range(n):
        for x in range(n):
            xx=x*.5-.25; yy=y*.5-.25; ix=math.floor(xx); iy=math.floor(yy); fx=xx-ix; fy=yy-iy
            p[y,x]+=(1-fy)*((1-fx)*q[max(0,iy),max(0,ix)]+fx*q[max(0,iy),min(m-1,ix+1)])+fy*((1-fx)*q[min(m-1,iy+1),max(0,ix)]+fx*q[min(m-1,iy+1),min(m-1,ix+1)])
def cycle(p,r,a,level=0):
    if level==4: smooth(p,r,a,24); return
    smooth(p,r,a,3); rr,aa=restrict(r-apply(p,a),a); q=np.zeros_like(rr); cycle(q,rr,aa,level+1); prolong(p,q); smooth(p,r,a,3)
@njit(cache=True)
def project(v,p,a):
    n=p.shape[0]
    for y in range(n):
        for x in range(n):
            if x+1<n: v[y,x,0]-=a[y,x,0]*(p[y,x+1]-p[y,x])
            if y+1<n: v[y,x,1]-=a[y,x,1]*(p[y+1,x]-p[y,x])
    return v
@njit(cache=True)
def mm(a,b):
    return (min(abs(a),abs(b))*(1 if a>0 else -1)) if a*b>0 else 0.
@njit(cache=True)
def transport(c,mu,v):
    n=c.shape[0]; base=c.copy(); flux=np.zeros((n,n,2,3),np.float32); need=np.zeros_like(c)
    for y in range(n):
        for x in range(n):
            for d in range(2):
                xx=x+(d==0); yy=y+(d==1)
                if xx>=n or yy>=n: continue
                u=v[y,x,d]; up=c[y,x] if u>=0 else c[yy,xx]; q=(c[y,x]+c[yy,xx])*.5
                corr=np.empty(3,np.float32); total=0.; weights=0.
                for i in range(3):
                    f=DT*u*up[i]; base[y,x,i]-=f; base[yy,xx,i]+=f
                    ux=x if u>=0 else xx; uy=y if u>=0 else yy
                    lo=c[max(0,uy-(d==1)),max(0,ux-(d==0)),i]; hi=c[min(n-1,uy+(d==1)),min(n-1,ux+(d==0)),i]
                    slope=mm(up[i]-lo,hi-up[i]); high=DT*.5*abs(u)*(1-DT*abs(u))*slope
                    mob=M*(.07+3.72*q[i]*(1-q[i])); corr[i]=high-DT*mob*(mu[yy,xx,i]-mu[y,x,i]); total+=corr[i]; weights+=q[i]
                for i in range(3):
                    f=corr[i]-q[i]*total/max(weights,1e-8); flux[y,x,d,i]=f
                    if f>0: need[y,x,i]+=f
                    else: need[yy,xx,i]-=f
    ratios=np.minimum(1.,np.maximum(0.,base)/(need+1e-12))
    out=base.copy()
    for y in range(n):
        for x in range(n):
            for d in range(2):
                xx=x+(d==0); yy=y+(d==1)
                if xx>=n or yy>=n: continue
                lim=1.
                for i in range(3):
                    f=flux[y,x,d,i]; lim=min(lim,ratios[y,x,i] if f>0 else ratios[yy,xx,i] if f<0 else 1.)
                for i in range(3):
                    f=lim*flux[y,x,d,i]; out[y,x,i]-=f; out[yy,xx,i]+=f
    # Correct only incompressibility roundoff in the dependent phase. A,C remain conservative.
    for y in range(n):
        for x in range(n):
            aa=max(0.,out[y,x,0]); cc=max(0.,out[y,x,2]); s=max(1.,aa+cc)
            out[y,x,0]=aa/s; out[y,x,2]=min(cc/s,1.-out[y,x,0]); out[y,x,1]=max(0.,1.-out[y,x,0]-out[y,x,2])
    return out

@njit(cache=True)
def clock_exchange(c,V,lam,substeps=6):
    n=c.shape[0]
    for sub in range(substeps):
        for stage in range(4):
            d=(stage//2 + sub)%2; parity=(stage%2 + sub)%2
            for y in range(n):
                for x in range(n):
                    if (x if d==0 else y)%2!=parity: continue
                    xx=x+(d==0); yy=y+(d==1)
                    if xx>=n or yy>=n: continue
                    dv=V[yy,xx]-V[y,x]
                    cl=c[y,x,2]; cr=c[yy,xx,2]
                    bias=math.tanh(lam*dv*.12)
                    rate=1-math.exp(-M*lam*DT/substeps*1.6)
                    flux=rate*((1-bias)*cl*(1-cr)-(1+bias)*cr*(1-cl))*.5
                    if flux>=0: sy,sx,ty,tx=y,x,yy,xx
                    else: sy,sx,ty,tx=yy,xx,y,x
                    avail=c[ty,tx,0]+c[ty,tx,1]; f=min(abs(flux),c[sy,sx,2],avail)
                    if f<=0 or avail<=1e-12: continue
                    fa=f*c[ty,tx,0]/avail; fb=f-fa
                    c[sy,sx,2]-=f; c[ty,tx,2]+=f
                    c[sy,sx,0]+=fa; c[ty,tx,0]-=fa
                    c[sy,sx,1]+=fb; c[ty,tx,1]-=fb
    for y in range(n):
        for x in range(n):
            a=max(0.,c[y,x,0]); z=max(0.,c[y,x,2]); t=max(1.,a+z)
            c[y,x,0]=a/t; c[y,x,2]=min(z/t,1.-c[y,x,0]); c[y,x,1]=max(0.,1.-c[y,x,0]-c[y,x,2])
    return c

def _hash(x,y,salt):
    with np.errstate(over='ignore'):
        z=np.asarray(x,dtype=np.uint32)*np.uint32(1597334677)^np.asarray(y,dtype=np.uint32)*np.uint32(3812015801)^np.uint32((salt*2798796415)&0xffffffff)
        z^=z>>np.uint32(16);z*=np.uint32(2246822519);z^=z>>np.uint32(13);z*=np.uint32(3266489917);z^=z>>np.uint32(16)
    return (z&np.uint32(0xffffff)).astype(np.float32)/16777216.
def init(n):
    # Prepared multiscale emulsion; inclusions are initial conditions, not animation.
    yy,xx=np.mgrid[:n,:n].astype(np.float32);x=(xx+.5)*192/n;y=(yy+.5)*192/n
    c=np.zeros((n,n,3),np.float32);c[:,:,1]=1
    for level,spacing in enumerate((29.,16.,9.5)):
        bx=np.floor(x/spacing).astype(np.int32);by=np.floor(y/spacing).astype(np.int32)
        best=np.full((n,n),1e3,np.float32);rad=np.ones_like(best);hue=np.zeros_like(best);core=np.zeros_like(best)
        for oy in (-1,0,1):
            for ox in (-1,0,1):
                gx=bx+ox;gy=by+oy;salt=SEED+level*77
                cx=(gx+.18+.64*_hash(gx,gy,salt))*spacing;cy=(gy+.18+.64*_hash(gx,gy,salt+1))*spacing
                rr=spacing*(.27+.20*_hash(gx,gy,salt+2));d=np.hypot(x-cx,y-cy)-rr
                valid=_hash(gx,gy,salt+3)>(.12 if level==0 else .30 if level==1 else .48)
                better=valid&(d<best);best=np.where(better,d,best);rad=np.where(better,rr,rad);hue=np.where(better,_hash(gx,gy,salt+4),hue);core=np.where(better,_hash(gx,gy,salt+5),core)
        cover=1/(1+np.exp(np.clip(best/.71,-40,40)))
        if level>0: cover*=np.where(c[:,:,1]>.5,1.,.72 if level==1 else .86)
        a=(hue>.20).astype(np.float32);target=np.stack((a,np.zeros_like(a),1-a),axis=-1)
        if level==0:
            inner=1/(1+np.exp(np.clip((best+rad*.58)/.71,-40,40)));inner*=core>.44
            target=target*(1-inner[:,:,None]);target[:,:,1]+=inner
        if level==2:
            oil=(core>.50)&(c[:,:,1]<.5);target[oil]=[0,1,0]
        c=c*(1-cover[:,:,None])+target*cover[:,:,None]
    q=np.stack([_hash(xx.astype(np.int32),yy.astype(np.int32),SEED+910+k) for k in range(3)],-1);q/=np.maximum(q.sum(-1,keepdims=True),1e-8)
    return (.985*c+.015*q).astype(np.float32)
def init_spinodal(n):
    rng=np.random.default_rng(SEED); z=[]
    for k in range(3):
        r=np.zeros((n,n),np.float32)
        for scale,weight in [(1.2,.18),(3.0,.95),(6.,.65),(15.,.26)]:
            s=gaussian_filter(rng.normal(size=(n,n)).astype(np.float32),scale); r+=weight*s/(s.std()+1e-9)
        z.append(r)
    e=np.exp(np.stack(z,axis=-1)*1.35+np.array([.12,.60,-1.80],np.float32)); return (e/e.sum(axis=-1,keepdims=True)).astype(np.float32)
def mask(n,label):
    im=Image.new('L',(n,n)); d=ImageDraw.Draw(im)
    fontpath='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
    if not os.path.exists(fontpath): fontpath='arialbd.ttf'
    size=round(n*.40 if len(label)<=5 else n*.27)
    while True:
        f=ImageFont.truetype(fontpath,size); bb=d.textbbox((0,0),label,font=f,stroke_width=0)
        if bb[2]-bb[0]<=n*.88: break
        size-=1
    d.text(((n-bb[2]+bb[0])/2-bb[0],(n-bb[3]+bb[1])/2-bb[1]),label,font=f,fill=255)
    m=np.asarray(im)>100; sd=distance_transform_edt(~m)-distance_transform_edt(m)
    return m,(np.maximum(sd,0)*.10+.35*np.tanh(sd/1.5)).astype(np.float32)
def correlation(c,m):
    z=c[:,:,2]; return float((z[m].mean()-z[~m].mean())*np.sqrt(m.mean()*(1-m.mean()))/max(z.std(),1e-8))

def render(c,t,sz=480):
    n=c.shape[0]; Y,X=np.mgrid[0:sz,0:sz].astype(np.float32); x=(X+.5)/sz; y=(Y+.5)/sz
    z=zoom(c,(sz/n,sz/n,1),order=1,prefilter=False)[:sz,:sz]
    h0=c@np.array([.78,.12,1.08],np.float32)-.38*(1-np.sum(c*c,axis=2))
    pad=np.pad(h0,2,mode='edge'); smooth=np.zeros_like(h0)
    for dy in (-2,0,2):
        for dx in (-2,0,2): smooth+=pad[2+dy:2+dy+n,2+dx:2+dx+n]*(2 if dx==0 else 1)*(2 if dy==0 else 1)/16
    thick=.76*h0+.24*smooth
    # Sobel in simulation-grid units, then interpolate the surface for the optical image.
    from scipy.ndimage import sobel, laplace
    h=zoom(thick,sz/n,order=1,prefilter=False)[:sz,:sz]; hx=zoom(sobel(thick,axis=1,mode='nearest')/8,sz/n,order=1,prefilter=False)[:sz,:sz]; hy=zoom(sobel(thick,axis=0,mode='nearest')/8,sz/n,order=1,prefilter=False)[:sz,:sz]
    curvature=zoom(laplace(thick,mode='nearest'),sz/n,order=1,prefilter=False)[:sz,:sz]
    slope=6*np.clip(n/256,.5,2); nx=-hx*slope; ny=-hy*slope; nz=1/np.sqrt(1+nx*nx+ny*ny); nx*=nz; ny*=nz
    interface=np.zeros((n,n),np.float32)
    for k in range(3):
        interface+=(sobel(c[:,:,k],axis=1,mode='nearest')/8)**2+(sobel(c[:,:,k],axis=0,mode='nearest')/8)**2
    edge=np.clip(zoom(np.sqrt(interface),sz/n,order=1,prefilter=False)[:sz,:sz]*2.6,0,1); index=1.33+.14*z[:,:,1]; eta=1/index; f0=((index-1)/(index+1))**2; fres=.025+.975*(1-nz)**5
    snell=np.sqrt(np.maximum(0,1-eta*eta*(1-nz*nz)))-eta*nz; rx=x-nx*snell*.028; ry=y-ny*snell*.028
    jxx=np.gradient(rx,axis=1)*sz; jyy=np.gradient(ry,axis=0)*sz; jxy=np.gradient(rx,axis=0)*sz; jyx=np.gradient(ry,axis=1)*sz; focus=np.clip(1/np.maximum(.35,np.abs(jxx*jyy-jxy*jyx)),.65,2.1)
    cell=max(4,sz/85); xx=rx*sz/cell*2*np.pi; yy=ry*sz/cell*2*np.pi
    light=(.62+.52*np.exp(-5.5*((rx-.48)**2+(ry-.43)**2)))*(1-.018*(1-np.cos(xx)*np.cos(yy)))
    absorp=np.array([[.08,1.25,4.2],[.035,.055,.10],[3.7,1.05,.10]],np.float32)
    tint=z@np.array([[.82,.24,.055],[.055,.075,.105],[.045,.48,1.35]],np.float32)
    transmission=np.exp(-(z@absorp)*np.maximum(.18,.32+.65*h[:,:,None]))
    col=tint*(.62+.52*transmission)*light[:,:,None]*np.array([1.02,1.,.98])* (.48+.52*focus[:,:,None])*np.clip(1-.48*curvature,.75,1.35)[:,:,None]*(1-.34*edge[:,:,None])
    soft=np.maximum(0,(nx*(-.38)+ny*(-.50)+nz*.78)/np.sqrt(.38**2+.50**2+.78**2))**14
    sharp=np.maximum(0,(nx*.45+ny*(-.28)+nz*.85)/np.sqrt(.45**2+.28**2+.85**2))**90
    col+=edge[:,:,None]*(.24*soft[:,:,None]*np.array([.75,.86,1.])+.48*sharp[:,:,None]*np.array([1.,.91,.73])+.16*fres[:,:,None]+.14*tint)
    vig=np.exp(-1.85*((x-.5)**2+(y-.5)**2)); border=np.minimum(np.minimum(x,1-x),np.minimum(y,1-y)); glass=np.clip((border-.004)/.041,0,1); glass=glass*glass*(3-2*glass)
    col=col*vig[:,:,None]*glass[:,:,None]+(.017*np.exp(-((border-.009)/.004)**2))[:,:,None]*np.array([.68,.82,1.])
    col*=1+.025*np.sin(t*.020944)
    bright=np.maximum(col-.48,0); glow=np.zeros_like(col)
    for weight,blur in zip((.25,.25,.20,.18,.12),(1.2,2.4,4.8,9.6,19.2)):
        # Low-resolution Gaussian approximates the corresponding GPU pyramid level.
        step=max(1,int(blur/1.2)); low=bright[::step,::step]; low=gaussian_filter(low,(1.2,1.2,0)); g=zoom(low,(sz/low.shape[0],sz/low.shape[1],1),order=1,prefilter=False)[:sz,:sz]; glow+=weight*g
    col+=.31*glow; col=(col*(2.51*col+.03))/(col*(2.43*col+.59)+.14); col=np.power(np.clip(col,0,1),1/2.2)
    noise=(np.mod(np.sin(X*12.9898+Y*78.233)*43758.5453,1)-.5)*.003
    return Image.fromarray(np.uint8(np.clip(col+noise[:,:,None],0,1)*255),'RGB')
def run(out,frames=240,n=N,spinodal=False):
    start=time.perf_counter(); c=init_spinodal(n) if spinodal else init(n); v=np.zeros((n,n,2),np.float32); p=np.zeros((n,n),np.float32); mass0=c.sum(axis=(0,1),dtype=np.float64); pics=[]; stats=[]; maxcfl=0.; maxres=0.; minv=1.; maxv=0.; sumerr=0.; maxdrift=0.; maxdrift_after=0.; start_frames=0.; integral=0.; lam=50.; oldlabel=''; steps=0; invalid=0; maxcorr=-1.; trace=[]; cycles_total=0; mass_at_times=[]
    for k in range(120+frames):
        t=(k-120)*DT
        label='09:58' if t<2.5 else '09:59' if t<5.0 else '10:00' if t<7.5 else f'10:00:{int(t-7.5):02d}.{int(round((t-7.5)*100))%100:02d}'
        if label!=oldlabel: m,V=mask(n,label); oldlabel=label
        corr=correlation(c,m); integral=np.clip(integral+DT*(.7-corr),-2,5); lam=float(np.clip(55+180*(.7-corr)+20*integral,15,230))
        mu=chemical(c,V,0.); v,a=force(c,mu,v,k*DT); r=rhs_of(v)
        for j in range(8):
            cycle(p,r,a)
            res=float(np.max(np.abs(r-apply(p,a))))
            if res<1e-4: break
        cycles_total+=j+1
        v=project(v,p,a); outgoing=np.maximum(v[:,:,0],0)+np.maximum(v[:,:,1],0); outgoing[:,1:]+=np.maximum(-v[:,:-1,0],0); outgoing[1:,:]+=np.maximum(-v[:-1,:,1],0); speed=max(float(np.max(np.abs(v[:,:,0])+np.abs(v[:,:,1]))),float(outgoing.max())); cfl=speed*DT
        # scalar velocity rescaling preserves solenoidal condition and enforces the CFL bound
        if cfl>.70: v*=.70/cfl; cfl=.70
        c=clock_exchange(transport(c,mu,v),V,lam); steps+=1
        mass=c.sum(axis=(0,1),dtype=np.float64); drift=float(np.max(np.abs(mass-mass0)/mass0)*100); maxdrift=max(maxdrift,drift)
        minv=min(minv,float(c.min())); maxv=max(maxv,float(c.max())); sumerr=max(sumerr,float(np.max(np.abs(c.sum(axis=2)-1)))); maxres=max(maxres,res); maxcfl=max(maxcfl,cfl); invalid+=int(not np.isfinite(c).all())
        if k==119: start_frames=time.perf_counter(); mshow=mass.copy(); print('pre-roll',time.perf_counter()-start,flush=True)
        if k>=120:
            curcorr=correlation(c,m); maxcorr=max(maxcorr,curcorr); trace.append([round(t,3),label,curcorr]);
            maxdrift_after=max(maxdrift_after,float(np.max(np.abs(mass-mshow)/mshow)*100)); pics.append(render(c,t))
            if (k-120)%20==0 or k==119+frames:
                stats.append(dict(t=round(t,3),label=label,corr=correlation(c,m),residual=res,cfl=cfl,mass_drift_pct=drift,lambda_pi=lam)); print(stats[-1],flush=True)
    elapsed=time.perf_counter()-start; render_elapsed=time.perf_counter()-start_frames
    import shutil, subprocess
    if shutil.which('ffmpeg'):
        mp4=str(Path(out).with_suffix('.mp4'))
        proc=subprocess.Popen(['ffmpeg','-y','-loglevel','error','-f','rawvideo','-pix_fmt','rgb24','-s','480x480','-r','20','-i','-','-an','-c:v','libx264','-preset','fast','-crf','19','-pix_fmt','yuv420p','-movflags','+faststart',mp4],stdin=subprocess.PIPE)
        for im in pics: proc.stdin.write(im.tobytes())
        proc.stdin.close()
        if proc.wait()!=0: print('MP4 encoding failed',flush=True)
    # shared global palette keeps colors consistent; choose 96 colors for file budget
    sample=Image.new('RGB',(480,480*len(pics[::30])))
    for i,im in enumerate(pics[::30]): sample.paste(im,(0,i*480))
    pal=sample.quantize(colors=96,method=Image.Quantize.MEDIANCUT)
    indexed=[im.quantize(palette=pal,dither=Image.Dither.NONE) for im in pics]
    indexed[0].save(out,save_all=True,append_images=indexed[1:],duration=50,loop=0,optimize=True,disposal=1)
    metrics=dict(algorithm='LC 1.5 CH + MUSCL/FCT + MG + conservative split clock exchange',grid=n,dt=DT,steps=steps,pre_roll_steps=120,frames=frames,clock_exchange_substeps=6,simulated_seconds=steps*DT,compute_render_seconds=elapsed,reference_fps=frames/render_elapsed,max_cfl=maxcfl,CH_limit=1/(32*M*KMAX),sigma_AB_AC_BC=SIGMAS,spreading_A_B_C=[SIGMAS[2]-SIGMAS[0]-SIGMAS[1],SIGMAS[1]-SIGMAS[0]-SIGMAS[2],SIGMAS[0]-SIGMAS[1]-SIGMAS[2]],binary_interface_width=[2*math.log(9)*math.sqrt(k/(2*w)) for _,_,k,w in PAIRS],Brackbill_limit=math.sqrt(RHO/(2*math.pi*SIGMA)),max_mass_drift_pct=maxdrift,visible_mass_drift_pct=maxdrift_after,visible_drift_extrapolated_pct_per_min=maxdrift_after*60/(frames*DT),max_residual=maxres,max_correlation=maxcorr,pressure_cycles_total=cycles_total,correlation_trace=trace,min_c=minv,max_c=maxv,max_sum_error=sumerr,invalid_steps=invalid,stats=stats,gif_bytes=os.path.getsize(out)); Path(out).with_suffix('.json').write_text(json.dumps(metrics,indent=2)); print(json.dumps(metrics,indent=2),flush=True)
if __name__=='__main__':
    ap=argparse.ArgumentParser(); ap.add_argument('--out',default='preview.gif'); ap.add_argument('--frames',type=int,default=240); ap.add_argument('--grid',type=int,choices=(192,256),default=N); ap.add_argument('--spinodal',action='store_true'); a=ap.parse_args();
    if a.frames<1: ap.error("--frames must be positive")
    run(a.out,a.frames,a.grid,a.spinodal)
