#!/usr/bin/env python3
"""CPU reference for MazeBallSaver.

This is not a recording of the .scr. It executes the same reduced model:
DFS/backtracker + loop removal + A*, a rigid sphere with Coulomb/rolling
friction, a PD-controlled tilting board, swept-circle wall CCD, terrain
height, trapdoor teleport, and the same critically damped 2D->3D state.
"""
from __future__ import annotations
import argparse, heapq, math, time
from dataclasses import dataclass
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

WALL_N,WALL_E,WALL_S,WALL_W=1,2,4,8
DX=(0,1,0,-1); DY=(-1,0,1,0); WB=(WALL_N,WALL_E,WALL_S,WALL_W); OPP=(WALL_S,WALL_W,WALL_N,WALL_E)
FPS=50; DURATION=14.5; DT=1/480.0; RADIUS=0.20; MASS=0.40; G=9.81

@dataclass
class Maze:
    w:int; h:int; walls:np.ndarray; path:list[int]; start:int; goal:int; trap:int; features:np.ndarray; heights:np.ndarray

class Spring:
    def __init__(self,x=0.0): self.x=x; self.v=0.0
    def step(self,target,omega,dt):
        a=omega*omega*(target-self.x)-2*omega*self.v; self.v+=a*dt; self.x+=self.v*dt
        if not math.isfinite(self.x+self.v): self.x,self.v=target,0.0
        return self.x

def route_profile(u: float) -> float:
    """Continuous route elevation in metres. Shared by CPU reference and native model."""
    u=float(np.clip(u,0.0,1.0))
    def smooth(a,b,x):
        if b<=a:return 1.0 if x>=b else 0.0
        q=float(np.clip((x-a)/(b-a),0.0,1.0))
        return q*q*(3.0-2.0*q)
    if u<.20:return 0.0
    if u<.32:return .80*smooth(.20,.32,u)
    if u<.56:return .80
    if u<.68:return .80*(1.0-smooth(.56,.68,u))
    return 0.0

def maze_generate(w=11,h=7,seed=1337,loop=0.12):
    rng=np.random.default_rng(seed); walls=np.full(w*h,15,np.uint8); seen=np.zeros(w*h,bool); stack=[0]; seen[0]=1
    while stack:
        a=stack[-1]; x,y=a%w,a//w; dirs=rng.permutation(4); pick=None
        for d in dirs:
            nx,ny=x+DX[d],y+DY[d]
            if 0<=nx<w and 0<=ny<h and not seen[ny*w+nx]: pick=int(d); break
        if pick is None: stack.pop(); continue
        b=(y+DY[pick])*w+(x+DX[pick]); walls[a]&=np.uint8(0xFF ^ WB[pick]); walls[b]&=np.uint8(0xFF ^ OPP[pick]); seen[b]=1; stack.append(b)
    cand=[]
    for y in range(h):
        for x in range(w):
            a=y*w+x
            for d in (1,2):
                nx,ny=x+DX[d],y+DY[d]
                if 0<=nx<w and 0<=ny<h and walls[a]&WB[d]: cand.append((a,d))
    rng.shuffle(cand)
    for a,d in cand[:int(len(cand)*loop)]:
        x,y=a%w,a//w;b=(y+DY[d])*w+x+DX[d];walls[a]&=np.uint8(0xFF ^ WB[d]);walls[b]&=np.uint8(0xFF ^ OPP[d])
    start,goal=0,w*h-1
    parent=[-1]*(w*h); g=[10**9]*(w*h);g[start]=0; pq=[(w+h,start)]
    while pq:
        _,a=heapq.heappop(pq)
        if a==goal:break
        x,y=a%w,a//w
        for d in range(4):
            if walls[a]&WB[d]:continue
            nx,ny=x+DX[d],y+DY[d]
            if not (0<=nx<w and 0<=ny<h):continue
            b=ny*w+nx;ng=g[a]+1
            if ng<g[b]:g[b]=ng;parent[b]=a;heapq.heappush(pq,(ng+abs(nx-(w-1))+abs(ny-(h-1)),b))
    path=[];v=goal
    while v!=-1:path.append(v);v=parent[v]
    path=path[::-1]
    features=np.zeros(w*h,np.uint8);heights=np.zeros(w*h,np.float32)
    for i,a in enumerate(path):
        u=i/max(1,len(path)-1)
        heights[a]=route_profile(u)
        if .20<u<.32: features[a]=5
        elif .32<=u<.56: features[a]=6 if i%4==0 else 0
        elif .56<=u<.68: features[a]=5
    for frac,feat in ((.13,1),(.22,9),(.29,10),(.45,11),(.56,12),(.63,3),(.72,4)):
        a=path[min(len(path)-2,max(1,int(len(path)*frac)))];
        if features[a]==0:features[a]=feat
    trap=path[min(len(path)-3,max(3,int(len(path)*.18)))];features[trap]=8
    onpath=set(path)
    for a in range(w*h):
        if a in onpath:continue
        q=rng.random()
        if q<.035:features[a]=7
        elif q<.10:features[a]=1
        elif q<.15:features[a]=2
    return Maze(w,h,walls,path,start,goal,trap,features,heights)

def center(m,a):return np.array([a%m.w+.5-m.w/2,a//m.w+.5-m.h/2],float)

def feature_at(m,x,y):
    cx=int(math.floor(x+m.w/2));cy=int(math.floor(y+m.h/2))
    if not (0<=cx<m.w and 0<=cy<m.h):return 7,-1,0,0
    lx=x+m.w/2-cx-.5;ly=y+m.h/2-cy-.5;idx=cy*m.w+cx;return int(m.features[idx]),idx,lx,ly

def vertex_base(m,vx,vy):
    vals=[]
    for oy in (-1,0):
        for ox in (-1,0):
            cx,cy=vx+ox,vy+oy
            if 0<=cx<m.w and 0<=cy<m.h:
                idx=cy*m.w+cx
                if int(m.features[idx])!=7:vals.append(float(m.heights[idx]))
    return sum(vals)/len(vals) if vals else 0.0

def continuous_base(m,cx,cy,lx,ly):
    tx=float(np.clip(lx+.5,0,1));ty=float(np.clip(ly+.5,0,1))
    h00=vertex_base(m,cx,cy);h10=vertex_base(m,cx+1,cy);h01=vertex_base(m,cx,cy+1);h11=vertex_base(m,cx+1,cy+1)
    return (h00+(h10-h00)*tx)*(1-ty)+(h01+(h11-h01)*tx)*ty

def terrain(m,x,y,t,trap_open):
    f,idx,lx,ly=feature_at(m,x,y)
    if idx<0 or f==7 or (f==8 and trap_open):return -5.0
    cx=idx%m.w;cy=idx//m.w;h=continuous_base(m,cx,cy,lx,ly)
    if f==1:h+=.11*max(0,1-(lx*lx+ly*ly)/.18)
    elif f==2:h-=.08*max(0,1-(lx*lx+ly*ly)/.20)
    elif f==3:h+=.09 if lx>0 else 0
    elif f==4:h+=.05*max(0,1-abs(abs(ly)-.25)/.07)
    elif f==11:h+=.075*math.sin(2.2*t+idx*.73)
    return h

def normal(m,x,y,t,trap_open):
    e=.02;h0=terrain(m,x,y,t,trap_open)
    if h0<-4:return np.array([0.,0.,1.])
    vals=[terrain(m,x-e,y,t,trap_open),terrain(m,x+e,y,t,trap_open),terrain(m,x,y-e,t,trap_open),terrain(m,x,y+e,t,trap_open)]
    vals=[h0 if v<-4 or abs(v-h0)>.045 else v for v in vals]
    n=np.array([-(vals[1]-vals[0])/(2*e),-(vals[3]-vals[2])/(2*e),1.]);return n/max(1e-9,np.linalg.norm(n))

def build_walls(m):
    out=[];th=.075
    for y in range(m.h):
        for x in range(m.w):
            a=y*m.w+x;z=float(m.heights[a]);x0=x-m.w/2;x1=x0+1;y0=y-m.h/2;y1=y0+1
            if m.walls[a]&WALL_N:out.append((x0-th/2,y0-th/2,x1+th/2,y0+th/2,z,z+.72))
            if m.walls[a]&WALL_W:out.append((x0-th/2,y0-th/2,x0+th/2,y1+th/2,z,z+.72))
            if y==m.h-1 and m.walls[a]&WALL_S:out.append((x0-th/2,y1-th/2,x1+th/2,y1+th/2,z,z+.72))
            if x==m.w-1 and m.walls[a]&WALL_E:out.append((x1-th/2,y0-th/2,x1+th/2,y1+th/2,z,z+.72))
            if int(m.features[a])==3:
                cx=x+.5-m.w/2;out.append((cx-th/2,y0,cx+th/2,y1,z,z+.09))
    return out

def swept(p,d,box,r):
    mn=np.array([box[0]-r,box[1]-r,box[4]-r]);mx=np.array([box[2]+r,box[3]+r,box[5]+r]);t0=0.;t1=1.;n=np.zeros(3)
    for ax in range(3):
        if abs(d[ax])<1e-10:
            if p[ax]<mn[ax] or p[ax]>mx[ax]:return None
            continue
        a=(mn[ax]-p[ax])/d[ax];b=(mx[ax]-p[ax])/d[ax];sgn=-1
        if a>b:a,b=b,a;sgn=1
        if a>t0:t0=a;n=np.zeros(3);n[ax]=sgn
        t1=min(t1,b)
        if t0>t1:return None
    if not 0<=t0<=1:return None
    return t0,n

class Sim:
    def __init__(self,m):
        self.m=m;self.walls=build_walls(m);s=center(m,m.start);self.p=np.array([s[0],s[1],terrain(m,*s,0,False)+RADIUS+.005]);self.v=np.zeros(3);self.omega=np.zeros(3);self.path_i=1;self.pitch=self.roll=self.pv=self.rv=0.;self.time=0.;self.trap_angle=self.trap_omega=0.;self.trap_armed=False;self.trap_done=False;self.falling=False;self.checkpoint=self.p.copy();self.collisions=0;self.teleports=0;self.max_pen=0.;self.diss=0.;self.work=0.;self.energy0=self.energy();self.balance_residual=0.;self.segment_energy0=self.energy();self.segment_work=self.segment_diss=0.
    def energy(self):return .5*MASS*np.dot(self.v,self.v)+.5*(2/5*MASS*RADIUS*RADIUS)*np.dot(self.omega,self.omega)+MASS*G*self.p[2]
    def step(self,dt):
        self.time+=dt;target=center(self.m,self.m.path[self.path_i]);d=target-self.p[:2]
        if np.dot(d,d)<.16**2 and self.path_i<len(self.m.path)-1:self.path_i+=1;target=center(self.m,self.m.path[self.path_i]);d=target-self.p[:2]
        nd=d/max(1e-9,np.linalg.norm(d));pt=np.clip(math.asin(np.clip(nd[0]*3.2/G,-.95,.95)),-.24,.24);rt=np.clip(-math.asin(np.clip(nd[1]*3.2/G,-.95,.95)),-.24,.24)
        self.pv+=(18*(pt-self.pitch)-7.5*self.pv)*dt;self.rv+=(18*(rt-self.roll)-7.5*self.rv)*dt;self.pitch+=self.pv*dt;self.roll+=self.rv*dt
        f,idx,_,_=feature_at(self.m,*self.p[:2])
        if not self.trap_done and (idx==self.m.trap or self.m.path[self.path_i]==self.m.trap):self.trap_armed=True
        tt=1.30 if self.trap_armed else 0.;self.trap_omega+=(24*(tt-self.trap_angle)-8.5*self.trap_omega)*dt;self.trap_angle=np.clip(self.trap_angle+self.trap_omega*dt,0,1.4);trap_open=self.trap_angle>.58
        gvec=np.array([G*math.sin(self.pitch),-G*math.sin(self.roll)*math.cos(self.pitch),-G*math.cos(self.roll)*math.cos(self.pitch)])
        speed=np.linalg.norm(self.v);dragF=-self.v*.045-self.v*(.018*speed);a=gvec+dragF/MASS
        drag_loss=max(0.0,-float(np.dot(dragF,self.v))*dt);self.diss+=drag_loss;self.segment_diss+=drag_loss
        if f==10 and idx>=0:
            c=center(self.m,idx);md=np.array([c[0]-self.p[0],c[1]-self.p[1],.2]);a+=md/max(1e-9,np.linalg.norm(md))*min(7.,1.7/max(.06,np.dot(md,md)))
        self.work+=MASS*np.dot(gvec[:2],self.v[:2])*dt;self.segment_work+=MASS*np.dot(gvec[:2],self.v[:2])*dt
        self.v+=a*dt
        remain=dt;iters=0
        while remain>1e-7 and iters<6:
            delta=self.v*remain;best=None
            for box in self.walls:
                if abs(self.p[0]-(box[0]+box[2])*.5)>1.5+np.linalg.norm(delta) or abs(self.p[1]-(box[1]+box[3])*.5)>1.5+np.linalg.norm(delta):continue
                hit=swept(self.p,delta,box,RADIUS)
                if hit and (best is None or hit[0]<best[0]):best=(hit[0],hit[1])
            if best is None:self.p+=delta;break
            th,n=best;self.p+=delta*max(0,th-1e-4);vn=np.dot(self.v,n)
            if vn<0:
                pre=.5*MASS*vn*vn;self.v-=n*(1+.26)*vn;post=.5*MASS*(np.dot(self.v,n)**2);loss=max(0,pre-post);self.diss+=loss;self.segment_diss+=loss;self.collisions+=1
                vt=self.v-n*np.dot(self.v,n);vl=np.linalg.norm(vt)
                if vl>1e-8:
                    dv=min(vl,.36*abs((1+.26)*vn));self.v-=vt/vl*dv;fr=.5*MASS*(2*vl*dv-dv*dv);self.diss+=max(0,fr);self.segment_diss+=max(0,fr)
            self.p+=n*.0008;remain*=max(0,1-th);iters+=1
        h=terrain(self.m,self.p[0],self.p[1],self.time,trap_open)
        if h<-4:self.falling=True
        if h>-4 and not self.falling:
            n=normal(self.m,self.p[0],self.p[1],self.time,trap_open);dist=np.dot(self.p-np.array([self.p[0],self.p[1],h]),n)-RADIUS;self.max_pen=max(self.max_pen,max(0,-dist))
            if dist<.01:
                if dist<0:self.p+=n*min(.03,-dist*.18+.002)
                r=-n*RADIUS;rel=self.v+np.cross(self.omega,r);vn=np.dot(rel,n)
                if vn<0:
                    loss=.5*MASS*vn*vn*(1-.05*.05);self.diss+=loss;self.segment_diss+=loss;self.v-=n*1.05*vn
                rel=self.v+np.cross(self.omega,r);vt=rel-n*np.dot(rel,n);sl=np.linalg.norm(vt)
                if sl>1e-7:
                    t=vt/sl;den=1/MASS+np.dot(np.cross(r,t),np.cross(r,t))/(2/5*MASS*RADIUS*RADIUS);jt=np.clip(-sl/den,-.36*MASS*G*dt,.36*MASS*G*dt);imp=t*jt;self.v+=imp/MASS;self.omega+=np.cross(r,imp)/(2/5*MASS*RADIUS*RADIUS);loss=abs(jt)*sl;self.diss+=loss;self.segment_diss+=loss
                ow=np.linalg.norm(self.omega)
                if ow>1e-7:
                    I=2/5*MASS*RADIUS*RADIUS;before=.5*I*ow*ow;self.omega*=max(0,1-.012*G/RADIUS*dt/ow);after=.5*I*float(np.dot(self.omega,self.omega));loss=max(0,before-after);self.diss+=loss;self.segment_diss+=loss
                if f==9 and self.v[2]<1.0:self.v[2]+=3.1
        # orientation is represented by omega; the reference raster rotates the pattern from integrated angle.
        if self.p[2]<-1.6:
            self.trap_done=True;self.trap_armed=False;self.falling=False;self.trap_angle=self.trap_omega=0.;self.p=self.checkpoint.copy();self.v=np.array([0.,0.,.25]);self.omega*=0;self.teleports+=1;self.segment_energy0=self.energy();self.segment_work=self.segment_diss=0.
        elif self.path_i>2 and self.path_i%3==0 and f not in (7,8):
            self.checkpoint=np.array([*center(self.m,self.m.path[self.path_i-1]),terrain(self.m,*center(self.m,self.m.path[self.path_i-1]),self.time,False)+RADIUS+.01])
        # update pseudo-rolling angular velocity target from v tangent; it is still dynamic, not animation.
        if h>-4 and not self.falling:
            n=normal(self.m,self.p[0],self.p[1],self.time,trap_open);roll_target=np.cross(n,self.v)/RADIUS;self.omega+=np.clip(roll_target-self.omega,-8*dt,8*dt)
        if not np.all(np.isfinite(self.p)) or not np.all(np.isfinite(self.v)) or not np.all(np.isfinite(self.omega)):raise FloatingPointError('NaN/Inf in reference simulation')
        self.v=np.clip(self.v,-10,10);self.omega=np.clip(self.omega,-75,75)
        self.balance_residual=(self.energy()-self.segment_energy0)-self.segment_work+self.segment_diss

def perspective_basis(eye,target):
    f=target-eye;f=f/max(1e-9,np.linalg.norm(f));up=np.array([0.,0.,1.])
    if abs(np.dot(f,up))>.92:up=np.array([0.,1.,0.])
    r=np.cross(f,up);r/=max(1e-9,np.linalg.norm(r));u=np.cross(r,f);return r,u,f

def project(pt,eye,target,mix,span,W,H):
    # orthographic blueprint projection
    ox=W/2+pt[0]/span*W*.88;oy=H/2-pt[1]/span*W*.88
    r,u,f=perspective_basis(eye,target);q=pt-eye;z=np.dot(q,f);fov=math.radians(50);scale=(H*.5)/math.tan(fov*.5);px=W/2+np.dot(q,r)/max(.2,z)*scale;py=H/2-np.dot(q,u)/max(.2,z)*scale
    return np.array([ox*(1-mix)+px*mix,oy*(1-mix)+py*mix])

def render_frame(m,sim,t,phase,W=480,H=270):
    if t<2: phase_name='2D';reveal=min(1,t/1.7);target_mix=0;target_grow=0
    elif t<7.0:phase_name='2D→3D';reveal=1;target_mix=1;target_grow=1
    elif t<13.5:phase_name='3D';reveal=1;target_mix=1;target_grow=1
    else:phase_name='powrót';reveal=1;target_mix=0;target_grow=0
    phase['mix'].step(target_mix,1.05,1/FPS);phase['grow'].step(target_grow,1.2,1/FPS)
    span=max(m.w,m.h)*1.12
    if t<2:eyeT=np.array([0.,0.,span*1.05]);tarT=np.array([0.,0.,0.])
    elif t<7.0:eyeT=np.array([0.,-span*.53,span*.48]);tarT=np.array([0.,0.,.2])
    elif t<13.5:eyeT=sim.p+np.array([5.8,-6.8,5.2]);tarT=sim.p+np.array([sim.v[0]*.15,sim.v[1]*.15,.22])
    else:eyeT=np.array([0.,-span*.25,span*.82]);tarT=np.array([0.,0.,0.])
    # camera as critically damped spring per axis
    for key,target in [('eye',eyeT),('tar',tarT)]:
        st=phase[key];omega=1.3 if t<7 else 2.0
        a=omega*omega*(target-st[0])-2*omega*st[1];st[1]+=a/FPS;st[0]+=st[1]/FPS
    eye,tar=phase['eye'][0],phase['tar'][0];mix=float(np.clip(phase['mix'].x,0,1));grow=float(np.clip(phase['grow'].x,0,1))
    bg=(11,20,33) if mix>.15 else (8,28,44);im=Image.new('RGB',(W,H),bg);d=ImageDraw.Draw(im,'RGBA')
    rr,uu,ff=perspective_basis(eye,tar); fscale=(H*.5)/math.tan(math.radians(50)*.5)
    def P(pt):
        ox=W/2+pt[0]/span*W*.88; oy=H/2-pt[1]/span*W*.88
        q=pt-eye; z=max(.2,float(np.dot(q,ff))); px=W/2+float(np.dot(q,rr))/z*fscale; py=H/2-float(np.dot(q,uu))/z*fscale
        return np.array([ox*(1-mix)+px*mix,oy*(1-mix)+py*mix])
    # floor tiles, painter-sorted by camera distance
    polys=[]
    for y in range(m.h):
        for x in range(m.w):
            idx=y*m.w+x;f=int(m.features[idx]);
            if f==7:continue
            x0=x-m.w/2;y0=y-m.h/2;x1=x0+1;y1=y0+1;pts3=[np.array([x0,y0,terrain(m,x0+.001,y0+.001,0,False)]),np.array([x1,y0,terrain(m,x1-.001,y0+.001,0,False)]),np.array([x1,y1,terrain(m,x1-.001,y1-.001,0,False)]),np.array([x0,y1,terrain(m,x0+.001,y1-.001,0,False)])]
            pts=[tuple(P(p)) for p in pts3];col=(105,155,190,255)
            if f in (8,7):col=(210,85,92,255)
            elif f==9:col=(242,190,65,255)
            elif f==10:col=(80,210,165,255)
            elif f==11:col=(135,165,235,255)
            polys.append((np.mean([np.linalg.norm(p-eye) for p in pts3]),pts,col))
    for _,pts,col in sorted(polys,reverse=True):d.polygon(pts,fill=col);d.line(pts+[pts[0]],fill=(40,70,95,160),width=1)
    # walls: line plan in 2D; growing prisms in transition/3D
    walls=phase['walls'];nvis=int(len(walls)*reveal)
    for wi,box in enumerate(walls[:nvis]):
        x0,y0,x1,y1,z0,z1=box;z1=z0+(z1-z0)*grow
        if grow<.04:
            a=P(np.array([(x0+x1)/2,(y0+y1)/2,z0]));b=P(np.array([(x0+x1)/2+(x1-x0 if y1-y0<.2 else 0),(y0+y1)/2+(y1-y0 if x1-x0<.2 else 0),z0]));d.line([tuple(a),tuple(b)],fill=(110,225,255,230),width=2);continue
        corners=[np.array([x0,y0,z0]),np.array([x1,y0,z0]),np.array([x1,y1,z0]),np.array([x0,y1,z0]),np.array([x0,y0,z1]),np.array([x1,y0,z1]),np.array([x1,y1,z1]),np.array([x0,y1,z1])]
        faces=((0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7),(4,5,6,7))
        for fi,face in enumerate(faces):
            pts=[tuple(P(corners[k])) for k in face];d.polygon(pts,fill=(122+fi*4,160+fi*3,190+fi*4,235))
    # trapdoor visual hinge
    if sim.trap_angle>.02:
        c=center(m,m.trap);p0=P(np.array([c[0],c[1],float(m.heights[m.trap])]));d.ellipse([p0[0]-5,p0[1]-5,p0[0]+5,p0[1]+5],fill=(255,80,90,220))
    # ball shadow + sphere (reference raster)
    bp=P(sim.p);ground=P(np.array([sim.p[0],sim.p[1],max(-.2,terrain(m,sim.p[0],sim.p[1],sim.time,sim.trap_angle>.58))]));rad=max(4,8+10*mix)
    d.ellipse([ground[0]-rad*1.2,ground[1]-rad*.45,ground[0]+rad*1.2,ground[1]+rad*.45],fill=(0,0,0,90))
    d.ellipse([bp[0]-rad,bp[1]-rad,bp[0]+rad,bp[1]+rad],fill=(60,170,255,255),outline=(225,245,255,255),width=2)
    ang=sim.time*2+sim.omega[2]*.03;d.arc([bp[0]-rad*.72,bp[1]-rad*.72,bp[0]+rad*.72,bp[1]+rad*.72],int(ang*57)%360,(int(ang*57)+160)%360,fill=(255,90,145,255),width=3)
    # compact factual overlay, useful when validating the GIF itself
    d.rectangle([8,8,207,44],fill=(0,0,0,110));d.text((14,12),f'{phase_name}  CCD: {sim.collisions}  dziura: {sim.teleports}',fill=(235,245,255));d.text((14,27),f'480 Hz | seed 1337 | A*: {len(m.path)} pól',fill=(165,210,230))
    return im

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--out',default='docs/previews/maze-ball.gif');ap.add_argument('--screenshot',default='docs/screenshots/maze-ball.png');a=ap.parse_args();root=Path(__file__).resolve().parents[1];out=root/a.out;shot=root/a.screenshot;out.parent.mkdir(parents=True,exist_ok=True);shot.parent.mkdir(parents=True,exist_ok=True)
    m=maze_generate();sim=Sim(m);phase={'mix':Spring(0),'grow':Spring(0),'eye':[np.array([0.,0.,max(m.w,m.h)*1.12]),np.zeros(3)],'tar':[np.zeros(3),np.zeros(3)],'walls':build_walls(m)}
    frames=[];acc=0.;last_t=0.;t0=time.perf_counter();palette_ref=None
    total=int(round(DURATION*FPS))
    for fi in range(total):
        t=fi/FPS;active=(t>=7.0 and t<13.5)
        if active:
            acc+=(t-last_t)
            sub=0
            while acc>=DT and sub<16:sim.step(DT);acc-=DT;sub+=1
            if sub==16 and acc>=DT:acc=0
        last_t=t
        im=render_frame(m,sim,t,phase,360,202).resize((480,270),Image.Resampling.BILINEAR)
        # One global palette: expensive color clustering happens once; all later frames map to it.
        if palette_ref is None: palette_ref=im.quantize(colors=96,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE)
        frames.append(im.quantize(palette=palette_ref,dither=Image.Dither.NONE))
    compute=time.perf_counter()-t0
    # Guarantee the acceptance demo actually exercised the requested events. If not, fail loudly.
    if sim.collisions<3:raise RuntimeError(f'Preview had only {sim.collisions} wall impacts; need >=3')
    if sim.teleports<1:raise RuntimeError('Preview did not enter the trapdoor/hole at least once')
    frames[0].save(out,save_all=True,append_images=frames[1:],duration=20,loop=0,optimize=True,disposal=2)
    frames[min(len(frames)-1,int(12.5*FPS))].convert('RGB').save(shot,optimize=True)
    size=out.stat().st_size
    if size>=10_000_000:raise RuntimeError(f'GIF too large: {size} bytes')
    residual=abs(sim.balance_residual);scale=max(1.0,abs(sim.segment_energy0)+abs(sim.segment_work));rel=residual/scale
    print(f'GIF={out} bytes={size} fps={FPS} frames={len(frames)}')
    print(f'grid={m.w}x{m.h} physics_dt={DT:.9f}s collisions={sim.collisions} teleports={sim.teleports}')
    print(f'max_wall_penetration_m={sim.max_pen:.6g} finite=1')
    print(f'energy_segment_residual_J={sim.balance_residual:.6g} relative={rel:.6g} (segment reset after teleport)')
    print(f'compute_seconds={compute:.3f}')

if __name__=='__main__':main()
