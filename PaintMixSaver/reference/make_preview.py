import argparse,json,time
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
DT=1/120
K=np.array([[.12,.18,.38,1.3,4.7,5.4],[5.2,3.8,.22,.07,.07,.09],[.35,.28,2.5,4.3,.32,.13],[.035,.035,.035,.035,.035,.035]])
RGB=np.array([[0,0,0,.04,.62,.34],[0,.03,.43,.45,.09,0],[.57,.38,.05,0,0,0]])
POINTS=[(.40,.43,0,0,.70),(.48,.43,0,1,.75),(.57,.39,0,2,.55),(.52,.54,0,3,.55),(.34,.40,1,0,.04),(.64,.48,1,0,.04),(.41,.61,1,0,.04),(.61,.34,1,0,.04),(.36,.54,2,0,.04),(.65,.61,2,0,.04),(.44,.30,2,0,.04),(.72,.38,3,0,.04),(.32,.66,3,0,.04),(.57,.48,2,0,.04)]
class Painter:
 def __init__(self):self.pos=np.array([.40,.43]);self.v=np.zeros(2);self.acc=np.zeros(2);self.i=0;self.elapsed=0.
 def tick(self,dt):
  x,y,kind,pig,hold=POINTS[self.i];r=np.array([x,y])-self.pos;goal=28*r-8*self.v;da=goal-self.acc;self.acc+=da*min(1,36*dt/max(np.linalg.norm(da),1e-9));self.v+=self.acc*dt;self.v*=min(1,.75/max(np.linalg.norm(self.v),1e-9));self.pos+=self.v*dt
  if np.linalg.norm(r)<.055 and np.linalg.norm(self.v)<.3:self.elapsed+=dt
  else:self.elapsed=0.
  inj=kind==0 and np.linalg.norm(r)<.065
  if self.elapsed>=hold:self.i=(self.i+1)%len(POINTS);self.elapsed=0.
  return (*self.pos,*self.v,kind,pig,inj)
def geometry(n):
 y,x=(np.mgrid[0:n,0:n]+.5)/n;return x,y
def step(q,age,xy,tool,clean=False):
 n=q.shape[0];x,y=xy;tx,ty,vx,vy,kind,pig,inj=tool;speed=np.hypot(vx,vy);ux,uy=(vx/speed,vy/speed) if speed>1e-6 else (1.,0.);X=x-tx;Y=y-ty;along=X*ux+Y*uy;across=-X*uy+Y*ux;H=q.sum(2);pad=np.pad(H,1,mode='edge');lap=pad[1:-1,:-2]+pad[1:-1,2:]+pad[:-2,1:-1]+pad[2:,1:-1]-4*H
 contact=np.zeros_like(H)
 if kind==1:contact=np.exp(-((along/.045)**2+(across/.18)**8))
 if kind==2:
  j=np.round((across+.12)/.006);contact=np.exp(-((along/.052)**2+((across+.12-j*.006)/.0025)**2))*((j>=0)&(j<41))
 if kind==3:contact=np.exp(-((along/.022)**2+(across/.24)**8))
 p=.22*H-.012*lap+.8*contact;pad=np.pad(p,1,mode='edge');gx=(pad[1:-1,2:]-pad[1:-1,:-2])*n*.5;gy=(pad[2:,1:-1]-pad[:-2,1:-1])*n*.5;fx=-gx+800*contact*vx;fy=-gy+800*contact*vy;force=np.hypot(fx,fy);tau=np.minimum(1.4,.18+.04*age/np.maximum(H,1e-8));stress=H*force*.024;v=np.minimum(.20/(n*DT),.65*H*(np.maximum(stress-tau,0)/2.8)**(1/.65));u=v*fx/np.maximum(force,1e-8);w=v*fy/np.maximum(force,1e-8)
 f=(u[:,:-1]+u[:,1:])*.5*DT*n;g=(w[:-1]+w[1:])*.5*DT*n;F=f[...,None]*np.where(f[...,None]>=0,q[:,:-1],q[:,1:]);G=g[...,None]*np.where(g[...,None]>=0,q[:-1],q[1:]);fa=f*np.where(f>=0,age[:,:-1],age[:,1:]);ga=g*np.where(g>=0,age[:-1],age[1:]);r=q.copy();a=age.copy();r[:,:-1]-=F;r[:,1:]+=F;r[:-1]-=G;r[1:]+=G;a[:,:-1]-=fa;a[:,1:]+=fa;a[:-1]-=ga;a[1:]+=ga
 added=np.zeros(4);removed=np.zeros(4)
 if inj:
  z=(X*X+Y*Y)/.045**2;z=DT*10*np.exp(-z*1.8)*(z<6);r[:,:,pig]+=z;added[pig]=z.sum()
 if clean:
  z=np.minimum(.9,DT*22*np.exp(-((along/.055)**2+(across/.48)**8)));removed=(r*z[...,None]).sum((0,1));r*=1-z[...,None];a*=1-z
 a+=DT*r.sum(2);return r,a,added,removed,float(max(np.abs(u).max(),np.abs(w).max())*DT*n)
def spectral(q):
 H=q.sum(2);c=q/np.maximum(H[...,None],1e-8);k=c@K;a=1+k;b=np.sqrt(np.maximum(a*a-1,1e-8));r=1/(a+b);z=np.exp(-2*b*H[...,None]*4);R=r*(1-z)/(1-r*r*z+1e-8);T=(1-r*r)*np.sqrt(z)/(1-r*r*z+1e-8);R+=T*T*.85/np.maximum(1-.85*R,1e-5);return np.clip(R@RGB.T,0,1)
def render(q,age,tool,size):
 H=q.sum(2);n=H.shape[0];rgb=spectral(q);gy,gx=np.gradient(H);normal=np.stack((-gx*n*.065,-gy*n*.065,np.ones_like(H)),2);normal/=np.linalg.norm(normal,axis=2,keepdims=True)
 L=np.array([-.53,-.42,.73]);L/=np.linalg.norm(L);half=L+np.array([0,0,1]);half/=np.linalg.norm(half);nd=np.maximum(normal@L,0);nh=np.maximum(normal@half,0);nv=np.maximum(normal[...,2],.01);wet=np.exp(-age/np.maximum(H,1e-7)/40);rough=.32-.14*wet;alpha=rough**2;D=alpha**2/(np.pi*((nh*nh*(alpha**2-1)+1)**2)+1e-7);spec=np.minimum(1.7,D*.045/(4*nv*np.maximum(nd,.05)))*nd
 shadow=np.ones_like(H)
 for j in (1,2,4,8):
  hh=np.roll(np.roll(H,j,axis=0),j,axis=1);shadow=np.minimum(shadow,np.exp(-np.maximum(hh-H-j*.045,0)*1.6))
 yy,xx=np.mgrid[0:n,0:n]/n;grain=.004*np.sin(xx*3113+yy*1939)*np.cos(yy*2711-xx*1733);light=(.34+.85*nd)*(.55+.45*shadow);col=rgb*light[...,None]+spec[...,None]*np.minimum(1,H[...,None]*5)+grain[...,None];col*= (1-.18*((xx-.5)**2+(yy-.5)**2))[...,None];col=np.clip(col,0,1)**(1/2.2)
 im=Image.fromarray(np.uint8(col*255)).resize((size,size),Image.Resampling.LANCZOS);dr=ImageDraw.Draw(im);x,y,vx,vy,kind,pig,inj=tool;X=x*size;Y=y*size
 if kind==0:
  if inj:dr.polygon([(X-8,Y-24),(X+8,Y-24),(X+4,Y-5),(X-4,Y-5)],fill=(152,155,158));dr.line([(X-6,Y-23),(X-3,Y-6)],fill=(229,232,235),width=2)
 else:
  s=np.hypot(vx,vy);u=np.array([vx,vy])/s if s>1e-5 else np.array([1.,0.]);w=np.array([-u[1],u[0]]);p=np.array([X,Y]);width=(.18 if kind==1 else .12 if kind==2 else .24)*size;off=.015*size
  if kind==2:
   for j in range(41):
    r=(j/40*2-1)*width;dr.line([tuple(p+w*r-u*off),tuple(p+w*r-u*size*.10)],fill=(113+j%5*12,81+j%5*8,48+j%3*8),width=2)
  else:
   dr.polygon([tuple(p+w*width-u*off),tuple(p-w*width-u*off),tuple(p-w*width*.68-u*size*.12),tuple(p+w*width*.68-u*size*.12)],fill=(145,151,154));dr.line([tuple(p+w*width-u*off),tuple(p-w*width-u*off)],fill=(238,240,243),width=2)
 return im

def run(n,size,frames,out):
 q=np.zeros((n,n,4));age=np.zeros((n,n));xy=geometry(n);pa=Painter();added=np.zeros(4);removed=added.copy();imgs=[];max_cfl=0.;minmass=0.;start=time.perf_counter();states=set();moves=0;prev=-1
 for f in range(frames):
  for _ in range(6):
   tool=pa.tick(DT);states.add(tool[4]);moves+=pa.i!=prev;prev=pa.i;q,age,A,R,cfl=step(q,age,xy,tool);added+=A;removed+=R;max_cfl=max(max_cfl,cfl);minmass=min(minmass,float(q.min()))
  imgs.append(render(q,age,tool,size))
 sim=time.perf_counter()-start;out.mkdir(parents=True,exist_ok=True);imgs[-1].save(out/'last.png');sample=Image.new('RGB',(size,size*12))
 for j,i in enumerate(np.linspace(0,len(imgs)-1,12,dtype=int)):sample.paste(imgs[i],(0,j*size))
 pal=sample.quantize(colors=128,method=Image.Quantize.MEDIANCUT);imgs=[im.quantize(palette=pal,dither=Image.Dither.NONE) for im in imgs];imgs[0].save(out/'paint-mixing.gif',save_all=True,append_images=imgs[1:],duration=50,loop=0,optimize=True,disposal=1)
 actual=q.sum((0,1));err=actual-added+removed;test=spectral(np.array([[[.5,.5,0,0]]]))[0,0];m={'grid':[n,n],'frames':frames,'fps':20,'steps':frames*6,'dt':DT,'simulation_and_render_seconds':sim,'total_seconds':time.perf_counter()-start,'added':added.tolist(),'removed':removed.tolist(),'final_mass':actual.tolist(),'relative_error':(err/np.maximum(added,1e-9)).tolist(),'volume_relative_error':float(err.sum()/max(added.sum(),1e-9)),'cfl':float(max_cfl),'minimum_mass':minmass,'finite':bool(np.isfinite(q).all() and np.isfinite(age).all()),'mixed_blue_yellow_linear_rgb':test.tolist(),'states':sorted(states),'waypoint_changes':moves,'gif_bytes':(out/'paint-mixing.gif').stat().st_size};(out/'measurements.json').write_text(json.dumps(m,indent=2));print(json.dumps(m,indent=2))
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--n',type=int,default=128);p.add_argument('--size',type=int,default=480);p.add_argument('--frames',type=int,default=260);p.add_argument('--out',type=Path,default=Path(__file__).resolve().parents[1]/'docs/previews');a=p.parse_args();run(a.n,a.size,a.frames,a.out)
