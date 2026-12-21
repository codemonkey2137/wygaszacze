import argparse, json, time, math
from pathlib import Path
import numpy as np
from numba import njit
from scipy.ndimage import distance_transform_edt, map_coordinates, gaussian_filter, zoom
from scipy.fft import rfft2,irfft2
from scipy.sparse import coo_matrix
from scipy.sparse.linalg import splu
from PIL import Image,ImageDraw,ImageFont
W,H=192,288
DT=.025; M=1.1; K=.32; B=.30; SIGMA=.18; A=.11; LAT=.38; TM=.5; ODD=.20
@njit(cache=True)
def lap(z,m,j,i):
    s=0.; v=z[j,i]
    if m[j,i-1]: s+=z[j,i-1]-v
    if m[j,i+1]: s+=z[j,i+1]-v
    if m[j-1,i]: s+=z[j-1,i]-v
    if m[j+1,i]: s+=z[j+1,i]-v
    return s
@njit(cache=True)
def temp(h,w):
    if h<=.35: return h
    if h>=.65+LAT*w: return h-LAT*w
    return (h+LAT*w*.35/.3)/(1+LAT*w/.3)
@njit(cache=True)
def df(v): return 2*B*v*(1-v)*(1-2*v)
@njit(cache=True)
def chemical(x,y,h,m,p,a):
    mx=np.zeros_like(x); my=mx.copy(); t=mx.copy()
    for j in range(1,H-1):
        for i in range(1,W-1):
            if not m[j,i]: continue
            X=x[j,i]; Y=y[j,i]; E=1-X-Y; lx=lap(x,m,j,i); ly=lap(y,m,j,i)
            mx[j,i]=df(X)-df(E)-K*(2*lx+ly)+a*Y+p[j,i]
            my[j,i]=df(Y)-df(E)-K*(2*ly+lx)-a*X+p[j,i]
            t[j,i]=temp(h[j,i],X+Y)
    return mx,my,t
@njit(cache=True)
def flux(X,Y,x,y,mx,my,u):
    fx=DT*(u*((X if u>=0 else x)-1/3)-M*mx); fy=DT*(u*((Y if u>=0 else y)-1/3)-M*my); fe=-fx-fy; s=1.
    if fx>0:s=min(s,.249*X/fx)
    if fx<0:s=min(s,-.249*x/fx)
    if fy>0:s=min(s,.249*Y/fy)
    if fy<0:s=min(s,-.249*y/fy)
    if fe>0:s=min(s,.249*max(0.,1-X-Y)/fe)
    if fe<0:s=min(s,-.249*max(0.,1-x-y)/fe)
    return fx*s,fy*s
@njit(cache=True)
def transport(x,y,h,u,v,m,mx,my,t):
    xx=x.copy(); yy=y.copy(); hh=h.copy(); heat=0.
    for j in range(1,H-1):
        for i in range(1,W-1):
            if not m[j,i]:continue
            for k in range(2):
                jj=j+(k==1); ii=i+(k==0)
                if not m[jj,ii]:continue
                vel=u[j,i] if k==0 else v[j,i]
                f,g=flux(x[j,i],y[j,i],x[jj,ii],y[jj,ii],mx[jj,ii]-mx[j,i],my[jj,ii]-my[j,i],vel)
                q=DT*(vel*(h[j,i] if vel>=0 else h[jj,ii])-.35*(t[jj,ii]-t[j,i]))
                xx[j,i]-=f; xx[jj,ii]+=f; yy[j,i]-=g; yy[jj,ii]+=g; hh[j,i]-=q; hh[jj,ii]+=q
            src=DT*(.34*max(0.,(j/H-.73)/.27)*(1.12-t[j,i])-.24*max(0.,(.27-j/H)/.27)*(t[j,i]-.12)); hh[j,i]+=src; heat+=src
    return xx,yy,hh,heat
@njit(cache=True)
def sample(z,m,x,y,default):
    i=int(math.floor(x)); j=int(math.floor(y)); s=0.; n=0.
    for dy in range(2):
        for dx in range(2):
            a=j+dy;b=i+dx
            if 0<=a<z.shape[0] and 0<=b<z.shape[1] and m[a,b]:
                w=(1-abs(x-b))*(1-abs(y-a)); s+=w*z[a,b]; n+=w
    return s/n if n>1e-8 else default
@njit(cache=True)
def elastic(C,u,v,x,y,m):
    D=C.copy()
    for j in range(1,H-1):
        for i in range(1,W-1):
            if not m[j,i]:continue
            X=i-DT*u[j,i]; Y=j-DT*v[j,i]; a=sample(C[0],m,X,Y,1.); b=sample(C[1],m,X,Y,0.); d=sample(C[2],m,X,Y,1.)
            q=1+.5*DT*(u[j,i+1]-u[j,i-1]); r=.5*DT*(u[j+1,i]-u[j-1,i]); s=.5*DT*(v[j,i+1]-v[j,i-1]); t=1+.5*DT*(v[j+1,i]-v[j-1,i]); f=10/max(.5,12-a-d); k=DT*(.25+2*(1-x[j,i]-y[j,i])); den=1+k*f
            aa=(q*q*a+2*q*r*b+r*r*d+k)/den; bb=(q*s*a+(q*t+r*s)*b+r*t*d)/den; dd=(s*s*a+2*s*t*b+t*t*d+k)/den; scale=min(1.,11.5/max(1e-8,aa+dd)); D[0,j,i]=aa*scale; D[1,j,i]=bb*scale; D[2,j,i]=dd*scale
    return D
@njit(cache=True)
def velocity(x,y,T,u,v,m,both,mx,my,phi,C,odd):
    U=np.zeros_like(u); V=U.copy(); work=0.
    for j in range(1,H-1):
        for i in range(1,W-1):
            if not m[j,i]:continue
            w=x[j,i]+y[j,i]; eta=.24*(1+2*w*math.exp(max(-2.,min(2.,(TM-T[j,i])*3)))); ox=0.; oy=0.
            if both[j,i]:
                ox=odd*lap(v,both,j,i); oy=-odd*lap(u,both,j,i); work+=u[j,i]*ox+v[j,i]*oy
            dx=i-DT*u[j,i]; dy=j-DT*v[j,i]
            for k in range(2):
                jj=j+(k==1); ii=i+(k==0)
                if not m[jj,ii]:continue
                f=-.42*(.5*(x[j,i]+x[jj,ii])*(mx[jj,ii]-mx[j,i])+.5*(y[j,i]+y[jj,ii])*(my[jj,ii]-my[j,i]))-.5*(w+x[jj,ii]+y[jj,ii])*(phi[jj,ii]-phi[j,i])
                if k==0:
                    f+=.055*w*(C[0,j,i+1]-C[0,j,i]+.5*(C[1,j+1,i]-C[1,j-1,i])); U[j,i]=max(-5.,min(5.,sample(u,m,dx,dy,0.)+DT*(eta*lap(u,m,j,i)+f+ox-.10*u[j,i])))
                else:
                    f-=3.2*w*(T[j,i]-TM); f+=.055*w*(C[2,j+1,i]-C[2,j,i]+.5*(C[1,j,i+1]-C[1,j,i-1])); V[j,i]=max(-5.,min(5.,sample(v,m,dx,dy,0.)+DT*(eta*lap(v,m,j,i)+f+oy-.10*v[j,i])))
    return U,V,work
@njit(cache=True)
def smooth(p,b,m,n,h):
    H,W=p.shape
    for k in range(n):
        for color in range(2):
            for j in range(H):
                for i in range((color-j)%2,W,2):
                    if not m[j,i]:continue
                    s=0.;q=0
                    if i>0 and m[j,i-1]:s+=p[j,i-1];q+=1
                    if i+1<W and m[j,i+1]:s+=p[j,i+1];q+=1
                    if j>0 and m[j-1,i]:s+=p[j-1,i];q+=1
                    if j+1<H and m[j+1,i]:s+=p[j+1,i];q+=1
                    if q:p[j,i]=(s-b[j,i]*h*h)/q
@njit(cache=True)
def residual(p,b,m,h):
    H,W=p.shape;r=np.zeros_like(p)
    for j in range(H):
        for i in range(W):
            if not m[j,i]:continue
            s=0.;v=p[j,i]
            if i>0 and m[j,i-1]:s+=p[j,i-1]-v
            if i+1<W and m[j,i+1]:s+=p[j,i+1]-v
            if j>0 and m[j-1,i]:s+=p[j-1,i]-v
            if j+1<H and m[j+1,i]:s+=p[j+1,i]-v
            r[j,i]=b[j,i]-s/(h*h)
    return r
@njit(cache=True)
def prolong(p,c,m,mc):
    for j in range(p.shape[0]):
        for i in range(p.shape[1]):
            if m[j,i]:p[j,i]+=sample(c,mc,(i-.5)/2,(j-.5)/2,c[j//2,i//2])
def levels(m):
    out=[m]
    while min(m.shape)>6:
        h,w=m.shape; m=np.pad(m,((0,h%2),(0,w%2))).reshape((h+1)//2,2,(w+1)//2,2).any(axis=(1,3));out.append(m)
    return out
def vcycle(p,b,ms,l=0):
    m=ms[l]; h=2**l
    if l==len(ms)-1:smooth(p,b,m,25,h);return
    smooth(p,b,m,3,h);r=residual(p,b,m,h); H,W=m.shape; shape=((H+1)//2,2,(W+1)//2,2); rr=np.pad(r,((0,H%2),(0,W%2))).reshape(shape).sum(axis=(1,3));count=np.pad(m,((0,H%2),(0,W%2))).reshape(shape).sum(axis=(1,3));bc=(rr/np.maximum(count,1)).astype(np.float32); mc=ms[l+1];bc[mc]-=bc[mc].mean();c=np.zeros_like(bc);vcycle(c,bc,ms,l+1);prolong(p,c,m,mc);smooth(p,b,m,3,h)
class Projection:
    def __init__(self,m):
        self.m=m; ids=np.full(m.shape,-1);ids[m]=np.arange(m.sum());rr=[];cc=[];vv=[]
        for j,i in zip(*np.where(m)):
            k=ids[j,i];n=0
            for a,b in ((j-1,i),(j+1,i),(j,i-1),(j,i+1)):
                if m[a,b]:rr.append(k);cc.append(ids[a,b]);vv.append(1.);n+=1
            rr.append(k);cc.append(k);vv.append(-n)
        N=int(m.sum());mat=coo_matrix((vv,(rr,cc)),shape=(N,N)).tocsc();self.lu=splu(mat[1:,1:].tocsc());self.p=np.zeros(m.shape,np.float64)
    def solve(self,u,v):
        m=self.m;b=(u.astype(np.float64)-np.roll(u,1,1)+v-np.roll(v,1,0));b[~m]=0;b[m]-=b[m].mean();q=np.zeros(m.sum());q[1:]=self.lu.solve(b[m][1:]);self.p[m]=q;p=self.p
        r=float(np.max(np.abs(residual(p,b,m,1))));u=((u-(np.roll(p,-1,1)-p))*(m&np.roll(m,-1,1))).astype(np.float32);v=((v-(np.roll(p,-1,0)-p))*(m&np.roll(m,-1,0))).astype(np.float32);return u,v,r
class Gravity:
    def __init__(self):
        self.pos=np.array([[69.,107.],[123.,177.],[98.,222.]]);self.mass=np.array([1.,.85,.58]);self.vel=np.array([[1.2,-.55],[-1.,.62],[.5,-.4]]);self.yy,self.xx=np.mgrid[:H,:W]; self.eig=2*np.cos(2*np.pi*np.fft.fftfreq(H)[:,None])+2*np.cos(2*np.pi*np.fft.rfftfreq(W)[None,:])-4;self.eig[0,0]=1
    def acc(self):
        d=self.pos[None,:,:]-self.pos[:,None,:];return np.sum(2200*d*self.mass[None,:,None]/(np.sum(d*d,axis=2)+81)[:,:,None]**1.5,axis=1)
    def step(self):
        self.vel+=.5*DT*self.acc();self.pos+=DT*self.vel;self.vel+=.5*DT*self.acc()
        for i in range(3):
            for k,hi in [(0,W-25),(1,H-25)]:
                if not 25<=self.pos[i,k]<=hi:self.pos[i,k]=np.clip(self.pos[i,k],25,hi);self.vel[i,k]*=-1
        rho=np.zeros((H,W))
        for (x,y),m in zip(self.pos,self.mass):rho+=m*np.exp(-((self.xx-x)**2+(self.yy-y)**2)/162)/(162*np.pi)
        q=rfft2(rho-rho.mean());q[0,0]=0;return irfft2(55*q/self.eig,s=(H,W)).astype(np.float32)
def clockmask(text):
    im=Image.new('L',(W,H));d=ImageDraw.Draw(im);f=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf',59)
    for k,line in enumerate(text.split(':')):
        a,b,c,e=d.textbbox((0,0),line,font=f);d.text(((W-c+a)/2-a,52+k*69-(b+e)/2),line,font=f,fill=255)
    mask=np.array(im)>110;return mask,(distance_transform_edt(~mask)-distance_transform_edt(mask)).astype(np.float32)
def aces(v):v=np.maximum(v,0);return np.clip(v*(2.51*v+.03)/(v*(2.43*v+.59)+.14),0,1)
class Render:
    def __init__(self,m):
        self.yy,self.xx=np.mgrid[:640,:480].astype(np.float32);self.sx=(self.xx-240)/1.82+W/2;self.sy=(self.yy-294)/1.82+H/2;self.inside=self.sample(m.astype(np.float32))>.45;self.rim=np.exp(-distance_transform_edt(self.inside)/4)*self.inside; rng=np.random.default_rng(411);self.bg=np.zeros((640,480,3),np.float32)
        for res,amp in [(5,.09),(13,.05),(28,.025),(60,.012)]:
            n=zoom(rng.random((res,res),dtype=np.float32),(640/res,480/res),order=3)[:640,:480];self.bg+=n[:,:,None]*amp*np.array([.25,.36,.85],np.float32)
        stars=np.zeros((640,480),np.float32)
        for _ in range(400):stars[rng.integers(0,640),rng.integers(0,480)]=rng.uniform(.15,2.4)
        self.bg+=(stars+gaussian_filter(stars,1.1)*2)[:,:,None]*np.array([.78,.87,1.],np.float32);self.bg+=np.array([.008,.009,.023],np.float32);self.edge=np.clip(1-((self.xx-240)/240)**2*.24-((self.yy-320)/320)**2*.20,.3,1);self.grain=(rng.random((640,480),dtype=np.float32)-.5)*.009
        self.metal=np.zeros_like(self.bg);self.metmask=np.zeros((640,480),bool)
        for cy,hh in [(561,35),(42,11)]:
            y=(self.yy-cy)/hh;x=(self.xx-240)/((122 if cy>100 else 97)*(1-.18*np.clip(y,-1,1)));m=(abs(y)<1)&(abs(x)<1);val=.027+.24*np.exp(-((x+.55)/.22)**2)+.12*np.exp(-((x-.62)/.12)**2)+.055*np.maximum(0,1-y*y);self.metal[m]=val[m,None]*np.array([.65,.85,1.18]);self.metal[m&(abs(y+.68)<.055)]+=[.15,.36,.50];self.metmask|=m
    def sample(self,a):return map_coordinates(a,[self.sy,self.sx],order=1,mode='constant',cval=0,prefilter=False)
    def frame(self,x,y,T,phi):
        X=self.sample(x);Y=self.sample(y);t=self.sample(T);wax=np.clip(X+Y,0,1);thick=np.sqrt(wax);ny,nx=np.gradient(gaussian_filter(thick,1));py,px=np.gradient(phi);coord=[self.yy+np.clip(self.sample(py)*100+ny*22,-24,24),self.xx+np.clip(self.sample(px)*100+nx*22,-24,24)];bg=np.stack([map_coordinates(self.bg[:,:,k],coord,order=1,mode='nearest',prefilter=False) for k in range(3)],axis=-1)
        light=np.exp(-2.7*(X[:,:,None]*np.array([.50,1.9,.27],np.float32)+Y[:,:,None]*np.array([.21,1.25,2.5],np.float32)));em=(X[:,:,None]*np.array([.24,.50,1.75],np.float32)+Y[:,:,None]*np.array([1.8,.26,.56],np.float32))*((.30+np.clip((t-.1)/.9,0,1)*1.1)*thick)[:,:,None];fres=np.clip(np.sqrt(nx*nx+ny*ny)*3,0,1);ir=np.stack([.5+.5*np.cos(thick*21+z) for z in [0,2.1,4.2]],axis=-1);lamp=bg*light+em+(fres*(.22+.78*wax))[:,:,None]*(.15+ir*.45)+self.rim[:,:,None]*np.array([.15,.42,.67],np.float32)
        lamp+=np.exp(-((self.xx-240)/110)**2-((self.yy-526)/45)**2)[:,:,None]*np.array([.45,.12,.28],np.float32)
        for side in (-1,1):lamp+=np.exp(-((self.xx-(240+side*111))/2.1)**2)[:,:,None]*np.array([.13,.23,.29],np.float32)
        rgb=np.where(self.inside[:,:,None],lamp,self.bg);rgb[self.metmask]=self.metal[self.metmask];bright=np.maximum(rgb-.48,0);bloom=np.zeros_like(rgb)
        for sig,weight in [(1,.18),(2,.13),(4,.1),(8,.075),(16,.045)]:
            step=max(1,sig//2); low=bright[::step,::step];bl=gaussian_filter(low,(sig/step,sig/step,0));bloom+=zoom(bl,(640/bl.shape[0],480/bl.shape[1],1),order=1,prefilter=False)[:640,:480]*weight
        rgb=np.clip(aces((rgb+bloom)*self.edge[:,:,None])**(1/2.2)+self.grain[:,:,None],0,1);return Image.fromarray((rgb*255).astype(np.uint8))
def run(out,frames):
    start=time.perf_counter();yy,xx=np.mgrid[:H,:W];m=(abs(xx-W/2)<67-12*((yy-H*.5)/(H*.5))**2)&(yy>13)&(yy<H-15);both=m&np.roll(m,-1,1)&np.roll(m,-1,0);clock,sdf=clockmask('21:37:00');d=1/(1+np.exp(np.clip(sdf*.85,-30,30)));b=np.zeros_like(d);c=b.copy()
    for cx,cy,r in [(50,83,13),(142,129,15),(60,198,12),(128,244,20),(92,265,14)]:b=np.maximum(b,np.exp(-((xx-cx)**2+(yy-cy)**2)/(2*r*r)))
    for cx,cy,r in [(134,75,12),(52,143,10),(143,206,11),(76,253,17)]:c=np.maximum(c,np.exp(-((xx-cx)**2+(yy-cy)**2)/(2*r*r)))
    x=(.055+.50*d+.29*b)*m;y=(.045+.25*d+.30*c)*m;scale=np.minimum(1,.96/np.maximum(x+y,1e-8));x=(x*scale).astype(np.float32);y=(y*scale).astype(np.float32);T=(.18+.75*yy/H)*m;h=(T+LAT*(x+y)*np.clip((T-.35)/.3,0,1)).astype(np.float32);u=np.zeros_like(x);v=u.copy();p=u.copy();C=np.stack([np.ones_like(x),u.copy(),np.ones_like(x)]);ms=levels(m);projection=Projection(m);grav=Gravity();render=Render(m)
    def masses():return np.array([x[m].sum(dtype=np.float64),y[m].sum(dtype=np.float64),(1-x[m]-y[m]).sum(dtype=np.float64)])
    mass0=masses();e0=float(h[m].sum(dtype=np.float64));heat=0.;cfl=0.;resmax=0.;workmax=0.;kin=0.;drift=np.zeros(3);minimum=1.;corr=[];ims=[];integ=0.;old=-1;calc=0.;rend=0.;finite=True
    for k in range(frames):
        sec=int(k*.05)
        if sec!=old:clock,sdf=clockmask(f'21:37:{sec:02d}');old=sec
        st=time.perf_counter()
        for _ in range(2):
            cr=float(np.corrcoef((x+y)[m],clock[m])[0,1]);err=.7-cr;integ=np.clip(integ+DT*err,-2,2);gain=np.clip(2.8+3*err+.6*integ,1,6);V=(gain*np.tanh(sdf/4)).astype(np.float32);phi=grav.step();mx,my,T=chemical(x,y,h,m,V,A);x,y,h,de=transport(x,y,h,u,v,m,mx,my,T);heat+=de;C=elastic(C,u,v,x,y,m);u,v,work=velocity(x,y,T,u,v,m,both,mx,my,phi,C,ODD);u,v,res=projection.solve(u,v);resmax=max(resmax,res);workmax=max(workmax,abs(work));cfl=max(cfl,float(DT*np.max(abs(u)+abs(v))));kin=max(kin,float(.5*np.sum(u*u+v*v,dtype=np.float64)));drift=np.maximum(drift,abs(masses()-mass0)/mass0*100);minimum=min(minimum,float(x[m].min()),float(y[m].min()),float((1-x[m]-y[m]).min()));finite=finite and all(np.isfinite(q).all() for q in (x,y,h,u,v,C,phi,p))
        calc+=time.perf_counter()-st;st=time.perf_counter();im=render.frame(x,y,T,phi);rend+=time.perf_counter()-st
        if k==0:im.save(out/'preview.png')
        ims.append(im.quantize(colors=64,method=Image.Quantize.FASTOCTREE,dither=Image.Dither.NONE));corr.append(cr)
        if k%25==0:print('frame',k,'correlation',round(cr,3),'CFL',round(cfl,4),'res',round(resmax,5),flush=True)
    ims[0].save(out/'cosmic_lava.gif',save_all=True,append_images=ims[1:],duration=50,loop=0,optimize=True,disposal=1);ef=float(h[m].sum(dtype=np.float64));report=dict(grid=[W,H],frames=frames,seconds=frames*.05,dt=DT,substeps=2,compute_seconds=calc,render_seconds=rend,wall_seconds=time.perf_counter()-start,finite=finite,cfl_max=cfl,ch_limit=1/(32*M*K),brackbill_limit=math.sqrt(1/(2*math.pi*SIGMA)),mass_initial=mass0.tolist(),mass_final=masses().tolist(),max_drift_percent=drift.tolist(),max_drift_percent_per_min=(drift*60/(frames*.05)).tolist(),min_phase=minimum,thermal_initial=e0,thermal_final=ef,thermal_source=heat,thermal_balance_error=ef-e0-heat,kinetic_max=kin,odd_power_max=workmax,pressure_residual_max=resmax,a=A,hopf_threshold=None,correlation_min=min(corr),correlation_max=max(corr),correlation_by_second=[float(max(corr[i:i+20])) for i in range(0,len(corr),20)],gif_bytes=(out/'cosmic_lava.gif').stat().st_size);(out/'measurements.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2),flush=True)
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--out',type=Path,default=Path(__file__).parent);p.add_argument('--frames',type=int,default=300);a=p.parse_args();a.out.mkdir(parents=True,exist_ok=True);run(a.out,a.frames)
