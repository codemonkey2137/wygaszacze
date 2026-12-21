import time,json,argparse
from pathlib import Path
import numpy as np
from scipy.ndimage import gaussian_filter,map_coordinates
from PIL import Image,ImageDraw,ImageFont
from numba import njit
N=256; W=64; H=96; dt=.0105; amb=293.
def coords(u,v,n=8):
 slot=np.clip(np.floor(u*n),0,n-1);phase=slot*2.399963;x=u*n-slot-.5;y=v-.5-.060*np.sin(phase+.3);tilt=.17*np.sin(phase+.9)
 return slot,phase,x+tilt*y*2.45,y-tilt*x*.408

def outline(u,v,n=8):
 slot,phase,x,y=coords(u,v,n);sep=(slot==2)|(slot==5);w=np.where(sep,.265,.405+.025*np.sin(phase+2));h=np.where(sep,.17,.335+.042*np.cos(phase+1))
 l=w+x-(.038*np.sin(y*17+phase)+.023*np.sin(y*53+phase*2)+.010*np.sin(y*173+1));r=w-x-(.035*np.sin(y*23-phase)+.018*np.sin(y*71+phase)+.008*np.sin(y*193));top=h+y-(.06*x+.045*np.sin(x*11+phase)+.012*np.sin(x*39-phase)+.005*np.sin(x*119+phase));bot=h-y-(-.10*x+.035*np.sin(x*16-phase)+.011*np.sin(x*49+phase)+.004*np.sin(x*151));corner=w+h-.065-np.abs(x)-np.abs(y)
 return np.minimum.reduce([l,r,top,bot,corner,.49-np.abs(u*n-slot-.5)])

def geometry(n=8):
 y,x=np.mgrid[0:N,0:N].astype(np.float32)/(N-1);return (outline(x,y,n)>0).astype(np.float32)
@njit(cache=True)
def paper(p,q,ink,fib,gas,t):
 out=p.copy();aux=q.copy();energy=np.zeros(7)
 for y in range(N):
  for x in range(N):
   if q.shape[0]>3 and q[3,y,x]<.5:continue
   T,f,c,w=p[:,y,x];l=max(x-1,0);r=min(x+1,N-1);u=max(y-1,0);d=min(y+1,N-1)
   a=fib[y,x];dx=2.2+2.7*a;dy=2.2+2.7*(1-a)
   if q.shape[0]>3:
    cond=dx*((p[0,y,l]-T)*q[3,y,l]+(p[0,y,r]-T)*q[3,y,r])+dy*((p[0,u,x]-T)*q[3,u,x]+(p[0,d,x]-T)*q[3,d,x])
   else:cond=dx*(p[0,y,l]+p[0,y,r]-2*T)+dy*(p[0,u,x]+p[0,d,x]-2*T)
   gx=int((.045+.91*x/(N-1))*(W-1));gy=int((.37+.29*y/(N-1))*(H-1))
   pre=.35*max(0.,p[0,min(N-1,y+4),x]-T)+.10*max(0.,p[0,max(0,y-4),x]-T)+.08*max(0.,gas[0,gy,gx]-T)
   if q.shape[0]>3:
    slot=min(7,int(x*8/N));phase=slot*2.399963;sep=slot==2 or slot==5
    ix=(slot+.32)*N/8;iy=(.5+.060*np.sin(phase+.3)+(.17 if sep else .335)*.84)*N;local=t-slot*2.8
    ignite=1800*(1-local/3) if 0<=local<3 and (x-ix)**2+((y-iy)/2)**2<64 else 0.
   else:ignite=1800*(1-t/3) if t<3 and (x-18)**2+(y-246)**2<144 else 0.
   ext=ignite+pre*(1+.1*ink[y,x]);loss=.16*(T-amb)+1.2e-10*(T**4-amb**4)
   k=min(45.,1.5e9*np.exp(-110000/(8.314*T)));burn=f*(1-np.exp(-k*dt))*max(0.,1-w/.025)
   ox=c*(1-np.exp(-dt*30*np.exp(-4100/T)));heat=13000*ox+1200*burn
   raw=dt*(cond+ext-loss)+heat;dw=min(w,max(0.,T+raw-373)/2300);temp=min(1600.,max(amb,T+raw-2300*dw))
   out[0,y,x]=temp;out[1,y,x]=f-burn;out[2,y,x]=c+.31*burn-ox;out[3,y,x]=w-dw
   aux[0,y,x]=q[0,y,x]+.2*ox;aux[1,y,x]=q[1,y,x]+.69*burn+.8*ox;aux[2,y,x]=(.69*burn+.8*ox)/dt
   energy[0]+=heat;energy[1]+=ext*dt;energy[2]+=loss*dt;energy[3]+=dw*2300;energy[4]+=cond*dt;energy[5]+=temp-T;energy[6]+=T+raw-2300*dw-temp
 return out,aux,energy
@njit(cache=True)
def sample(a,x,y):
 h,w=a.shape;x=max(0.,min(w-1.001,x));y=max(0.,min(h-1.001,y));i=int(x);j=int(y);s=x-i;t=y-j
 return (a[j,i]*(1-s)+a[j,i+1]*s)*(1-t)+(a[j+1,i]*(1-s)+a[j+1,i+1]*s)*t
@njit(cache=True)
def adv(a,u,v,step):
 b=np.empty_like(a)
 for y in range(H):
  for x in range(W):b[y,x]=sample(a,x-u[y,x]*step,y-v[y,x]*step)
 return b
@njit(cache=True)
def mac(a,u,v):
 b=adv(a,u,v,dt);r=adv(b,u,v,-dt)
 for y in range(H):
  for x in range(W):
   i=int(max(0.,min(W-1.001,x-u[y,x]*dt)));j=int(max(0.,min(H-1.001,y-v[y,x]*dt)));lo=min(a[j,i],a[j,i+1],a[j+1,i],a[j+1,i+1]);hi=max(a[j,i],a[j,i+1],a[j+1,i],a[j+1,i+1]);b[y,x]=max(lo,min(hi,b[y,x]+.5*(a[y,x]-r[y,x])))
 return b
@njit(cache=True)
def fluid(g,v,src,t):
 a=np.empty_like(g);u0,v0=v
 for k in range(4):a[k]=mac(g[k],u0,v0)
 u=mac(u0,u0,v0);w=mac(v0,u0,v0);curl=np.zeros_like(u)
 for y in range(1,H-1):
  for x in range(1,W-1):curl[y,x]=.5*(w[y,x+1]-w[y,x-1]-u[y+1,x]+u[y-1,x])
 for y in range(1,H-1):
  for x in range(1,W-1):
   T,s,f,e=a[:,y,x];f+=src[y,x]*dt*5;T+=src[y,x]*dt*900;rx=f*(1-np.exp(-dt*12*max(0.,min(1.,(T-305)/120))));f-=rx;T=min(1600.,amb+(T-amb)*np.exp(-dt*.55)+rx*1400);s=s*np.exp(-dt*.08)+rx*.55;a[0,y,x]=T;a[1,y,x]=s;a[2,y,x]=f;a[3,y,x]=rx/dt
   nx=abs(curl[y,x+1])-abs(curl[y,x-1]);ny=abs(curl[y+1,x])-abs(curl[y-1,x]);n=np.sqrt(nx*nx+ny*ny)+1e-6
   u[y,x]+=dt*(.6*np.sin(.61*t+y*.052)+.3*np.sin(.27*t)+.55*ny/n*curl[y,x]);w[y,x]+=dt*(-.035*(T-amb)+.65*s-.55*nx/n*curl[y,x])
 u[:,0]=0;u[:,-1]=0;w[-1,:]=0;w[0,:]=np.minimum(w[0,:],0.)
 div=np.zeros_like(u);p=np.zeros_like(u)
 for y in range(1,H-1):
  for x in range(1,W-1):div[y,x]=.5*(u[y,x+1]-u[y,x-1]+w[y+1,x]-w[y-1,x])
 for _ in range(32):
  for parity in range(2):
   for y in range(1,H-1):
    for x in range(1+(y+parity+1)%2,W-1,2):p[y,x]=.25*(p[y,x-1]+p[y,x+1]+p[y-1,x]+p[y+1,x]-div[y,x])
  p[:,0]=p[:,1];p[:,-1]=p[:,-2];p[-1,:]=p[-2,:]
 res=0.
 for y in range(1,H-1):
  for x in range(1,W-1):
   u[y,x]-=.5*(p[y,x+1]-p[y,x-1]);w[y,x]-=.5*(p[y+1,x]-p[y-1,x]);res=max(res,abs(p[y,x-1]+p[y,x+1]+p[y-1,x]+p[y+1,x]-4*p[y,x]-div[y,x]))
 speed=np.max(np.abs(u)+np.abs(w));scale=min(1.,.72/(dt*max(speed,1e-6)));u*=scale;w*=scale;u[:,0]=0;u[:,-1]=0;w[-1,:]=0
 a[:,0,:]=a[:,1,:];a[:,-1,:]=a[:,-2,:];a[:,:,0]=a[:,:,1];a[:,:,-1]=a[:,:,-2]
 return a,np.stack((u,w)),res,speed*scale*dt
@njit(cache=True)
def sources(q):
 s=np.zeros((H,W),np.float32);n=np.zeros_like(s)
 for y in range(N):
  for x in range(N):
   i=int((.045+.91*x/(N-1))*(W-1)+.5);j=int((.37+.29*y/(N-1))*(H-1)+.5);s[j,i]+=q[2,y,x];n[j,i]+=1
 return s/np.maximum(n,1.)
@njit(cache=True)
def plate(h,v,p):
 o=h.copy();z=v.copy()
 for y in range(1,63):
  for x in range(1,63):
   c=p[2,y*4,x*4];f=p[1,y*4,x*4];lap=h[y,x-1]+h[y,x+1]+h[y-1,x]+h[y+1,x]-4*h[y,x];z[y,x]+=dt*(14*lap+8*(.8*c*(1-f)-h[y,x])-2.7*v[y,x]);o[y,x]+=dt*z[y,x]
 o[0,:]=o[1,:];o[-1,:]=o[-2,:];o[:,0]=o[:,1];o[:,-1]=o[:,-2];return o,z

def ink(text):
 y,x=np.mgrid[0:N,0:N].astype(np.float32)/(N-1);slot,phase,xx,yy=coords(x,y,len(text));result=np.zeros_like(x);font=ImageFont.truetype('DejaVuSansMono.ttf',150)
 for i,ch in enumerate(text):
  glyph=Image.new('L',(128,192));ImageDraw.Draw(glyph).text((64,96),ch,font=font,fill=255,anchor='mm');local=map_coordinates(np.asarray(glyph,np.float32)/255,[(yy/.57+.5)*191,(xx/.77+.5)*127],order=1,mode='constant',cval=0)
  if ch==':':local=np.clip((.042-np.sqrt((xx*.55)**2+(np.abs(yy)-.072)**2))*300,0,1)
  result=np.where(slot==i,local,result)
 return result
S=480;Y,X=np.mgrid[0:S,0:S].astype(np.float32)/(S-1);U=(X-.045)/.91;V=(Y-.37)/.29;gc=[Y*(H-1),X*(W-1)]
slot,phase,lx,ly=coords(U,V);RNG=np.random.default_rng(921);crease=ly-.19*lx-.085*np.sin(phase);crease2=lx+.26*ly+.12*np.cos(phase);relief=.014*np.sin(lx*7+ly*5+phase)+.011*np.sin(ly*18+phase*2)+.018*np.exp(-np.abs(crease)*22)-.009*np.exp(-np.abs(crease-.025)*35)+.009*np.exp(-np.abs(crease2)*30);fine=RNG.normal(0,1,(S,S)).astype(np.float32);fibre=gaussian_filter(fine,(.40,2.1));mottle=gaussian_filter(fine,5)*14
def bb(T):
 T=np.maximum(T,450.);base=np.expm1(20554/T);return np.stack([np.ones_like(T),(700/540)**5*base/np.expm1(26644/T),(700/440)**5*base/np.expm1(32700/T)],-1).clip(0,1)
def render(p,q,g,k,h,texture,grain,particles):
 height=map_coordinates(h,[V*63,U*63],order=1,mode='nearest');v=V+height*.09+relief*.24;pc=[v*255,U*255];T,f,c,w=[map_coordinates(z,pc,order=1,mode='nearest') for z in p];ash=map_coordinates(q[0],pc,order=1,mode='nearest');shape=map_coordinates(q[3],pc,order=1,mode="nearest") if q.shape[0]>3 else np.ones_like(U);dist=outline(U,v);mask=((U>=0)&(U<=1)&(v>=0)&(v<=1))*np.clip(.5+dist*56,0,1);f=np.clip(f/np.maximum(shape,.15),0,1);c=np.clip(c/np.maximum(shape,.15),0,1);ash=np.clip(ash/np.maximum(shape,.15),0,1);ink2=map_coordinates(k,pc,order=1,mode='nearest');fiber=map_coordinates(texture,pc,order=1,mode='nearest');tg,soot,gas,rx=[map_coordinates(z,gc,order=1,mode='nearest') for z in g]
 flame=(1-np.exp(-np.maximum(rx,0)*1.5))*np.clip((tg-450)/650,0,1.5);ember=c*np.clip((T-450)/360,0,2)*mask;light=flame+ember;glow=gaussian_filter(light,6);broad=gaussian_filter(light,22)
 rgb=lambda a:np.array(a,np.float32);bg=rgb([.010,.012,.014])*(1+.09*mottle+.04*fine)[:,:,None]+glow[:,:,None]*rgb([.55,.18,.04])+broad[:,:,None]*rgb([.25,.075,.015]);dark=np.clip((T-335)/390,0,1);pap=rgb([.63,.60,.51])*(1-dark[:,:,None])+rgb([.23,.085,.023])*dark[:,:,None];pap*=1-.88*np.clip(c*3,0,1)[:,:,None];pap*=1-ink2[:,:,None]*.96*np.clip(f*2,0,1)[:,:,None];pap*=np.clip(.95+.10*(fiber-.7)+.09*fibre+.045*mottle+.015*fine,.73,1.17)[:,:,None];edge=np.exp(-np.maximum(dist,0)*100)*mask*np.clip(f*2,0,1);pap=pap*(1-.18*edge[:,:,None])+edge[:,:,None]*rgb([.14,.12,.08]);pap+=ash[:,:,None]*rgb([.16,.15,.13]);gy,gx=np.gradient(relief+height*.35);pap*=np.clip((.83+gx*145-gy*170)/np.sqrt(1+(gx*310)**2+(gy*310)**2),.23,1.25)[:,:,None];pap*=np.exp(-soot*.6)[:,:,None];pap+=ember[:,:,None]*bb(T+300)*3.1
 opacity=mask*np.clip((f+c+ash*.09)*2.5,0,1);shadow=gaussian_filter(np.roll(np.roll(opacity,5,axis=0),3,axis=1),3);bg*=1-.76*shadow[:,:,None];scene=bg*(1-opacity[:,:,None])+pap*opacity[:,:,None];tau=np.maximum(soot,0)*2.6;shadow=np.exp(-np.cumsum(tau[::-1],axis=0)[::-1]/S*5);trans=np.exp(-tau);scatter=(1-trans)*shadow*(.22+glow*.42);scene=scene*trans[:,:,None]+scatter[:,:,None]*rgb([.85,.69,.52]);scene+=flame[:,:,None]*bb(tg+650)*1.3
 for sig,weight in [(1,.18),(3,.10),(7,.05),(15,.025),(30,.012)]:scene+=gaussian_filter(light,sig)[:,:,None]*rgb([1,.23,.025])*weight
 for px,py,life,heat in particles:
  x=int(px*S);y=int(py*S)
  if 1<x<S-1 and 1<y<S-1:scene[y-1:y+1,x-1:x+1]+=rgb([1,.28,.04])*heat*1.6
 scene*=np.clip(1-.8*((X-.5)**2+(Y-.52)**2),.5,1)[:,:,None];scene=np.clip(scene*(2.51*scene+.03)/(scene*(2.43*scene+.59)+.14),0,1);return Image.fromarray((np.clip(scene**(1/2.2)+grain[:,:,None]*.007,0,1)*255).astype(np.uint8))

def run(out,pre,duration):
 start=time.perf_counter();rng=np.random.default_rng(1284);p=np.zeros((4,N,N),np.float32);p[0]=amb;p[1]=1;p[3]=.035;q=np.zeros((4,N,N),np.float32);q[3]=geometry();p[1]*=q[3];p[3]*=q[3];initial_mass=float(p[1].sum());fib=np.clip((gaussian_filter(rng.random((N,N)).astype(np.float32),1.2)-.5)*3+.5,0,1);g=np.zeros((4,H,W),np.float32);g[0]=amb;v=np.zeros((2,H,W),np.float32);h=np.zeros((64,64),np.float32);hv=h.copy();tex=gaussian_filter(rng.random((N,N)).astype(np.float32),(.35,2.4))*1.6+gaussian_filter(rng.random((N,N)).astype(np.float32),(2,7))*.4;grain=rng.normal(0,1,(S,S)).astype(np.float32);frames=[];cfl=res=0.;energy=np.zeros(7);particles=[];last=-1;stats=[];steps=round((pre+duration)*.42/dt);peak=amb;finite=True
 for step in range(steps):
  t=step*dt;sec=max(0,int(t/.42-pre+1e-7))
  if sec!=last:k=ink(f'21:37:{sec:02}');last=sec
  p,q,e=paper(p,q,k,fib,g,t);energy+=e;src=sources(q);g,v,r,cf=fluid(g,v,src,t);h,hv=plate(h,hv,p);res=max(res,r);cfl=max(cfl,cf);peak=max(peak,float(p[0].max()),float(g[0].max()));finite=finite and np.isfinite(p).all() and np.isfinite(g).all() and np.isfinite(v).all()
  new=[]
  for px,py,life,heat in particles:
   px+=dt*sample(v[0],px*(W-1),py*(H-1))/W;py+=dt*(sample(v[1],px*(W-1),py*(H-1))/H+.015);life-=dt
   if life>0 and 0<px<1 and 0<py<1:new.append((px,py,life,heat*np.exp(-dt*2)))
  particles=new
  if step%5==0:
   ys,xs=np.where(src>.035)
   if len(xs):
    for j in rng.integers(len(xs),size=min(3,len(xs))):particles.append((xs[j]/(W-1),ys[j]/(H-1),float(rng.uniform(.3,1.5)),1.))
  if step%200==0:print(f't={t:.1f} fuel={p[1].mean():.5f} T={p[0].max():.1f} soot={g[1].max():.4f}',flush=True)
  if step>=round(pre*.42/dt) and (step-round(pre*.42/dt))%2==0:
   frames.append(render(p,q,g,k,h,tex,grain,particles));stats.append([round(t,3),float(p[1].mean()),float(g[1].max()),sec])
 montage=Image.new('RGB',(480,480*12))
 for i,fr in enumerate(frames[::max(1,len(frames)//12)][:12]):montage.paste(fr,(0,480*i))
 palette=montage.quantize(colors=128);fs=[f.quantize(palette=palette,dither=Image.Dither.NONE) for f in frames];out=Path(out);fs[0].save(out,save_all=True,append_images=fs[1:],duration=50,loop=0,optimize=True,disposal=1);frames[len(frames)//2].save(out.with_suffix('.png'))
 mass=[float(np.sum(a,dtype=np.float64)/initial_mass) for a in (p[1],p[2],q[0],q[1])];report=dict(frames=len(frames),fps=20,preroll_s=pre,model_speed=.42,dt=dt,steps=steps,runtime_s=time.perf_counter()-start,mass_relative_error=sum(mass)-1,mass_fractions=mass,max_cfl=float(cfl),max_pressure_residual=float(res),finite=bool(finite),temperature_peak_K=peak,energy_K_cell_sum=dict(zip(['reaction','external','loss','latent','conduction','sensible','clamp_removed'],energy.tolist())),energy_residual=float(energy[0]+energy[1]-energy[2]-energy[3]+energy[4]-energy[5]-energy[6]),gif_bytes=out.stat().st_size,frame_stats=stats);out.with_suffix('.json').write_text(json.dumps(report,indent=2));print({k:v for k,v in report.items() if k!='frame_stats'},flush=True)
if __name__=='__main__':
 a=argparse.ArgumentParser();a.add_argument('--out',default='reference.gif');a.add_argument('--pre',type=float,default=10);a.add_argument('--duration',type=float,default=15);a=a.parse_args();run(a.out,a.pre,a.duration)
