#!/usr/bin/env python3
"""CPU reference preview generator for MateriumClock.

This is deliberately independent from D3D11. It integrates reduced 2-D versions of
all twelve material models and writes the actual frames it computed to GIF/PNG.
Run from repository root:
    python reference/make_preview.py
"""
from __future__ import annotations
import argparse
import math
from pathlib import Path
from typing import Callable

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
PREV = ROOT / "docs" / "previews"
SHOT = ROOT / "docs" / "screenshots"
H, W = 90, 160
Y, X = np.mgrid[0:H, 0:W]
UVX = (X + 0.5) / W
UVY = (Y + 0.5) / H
PI = math.pi

MATERIALS = [
    "ferrofluid", "gallium", "honey", "sand-snow", "gel", "molten-glass",
    "soap-foam", "oobleck", "lava", "crystals", "electric", "silk"
]

SEGMENTS = {
    0: (1,1,1,1,1,1,0), 1: (0,1,1,0,0,0,0), 2: (1,1,0,1,1,0,1),
    3: (1,1,1,1,0,0,1), 4: (0,1,1,0,0,1,1), 5: (1,0,1,1,0,1,1),
    6: (1,0,1,1,1,1,1), 7: (1,1,1,0,0,0,0), 8: (1,1,1,1,1,1,1),
    9: (1,1,1,1,0,1,1),
}


def lap(a: np.ndarray) -> np.ndarray:
    return np.roll(a,1,0)+np.roll(a,-1,0)+np.roll(a,1,1)+np.roll(a,-1,1)-4*a


def grad(a: np.ndarray) -> tuple[np.ndarray,np.ndarray]:
    gx = 0.5*(np.roll(a,-1,1)-np.roll(a,1,1))
    gy = 0.5*(np.roll(a,-1,0)-np.roll(a,1,0))
    return gx, gy


def norm01(a: np.ndarray) -> np.ndarray:
    lo, hi = float(np.nanmin(a)), float(np.nanmax(a))
    if not math.isfinite(lo+hi) or hi-lo < 1e-8:
        return np.zeros_like(a, dtype=np.float32)
    return np.clip((a-lo)/(hi-lo),0,1).astype(np.float32)


def box(mask: np.ndarray, cx: float, cy: float, hx: float, hy: float) -> None:
    mask |= (np.abs(UVX-cx) <= hx) & (np.abs(UVY-cy) <= hy)


def digit_mask(digit: int, cx: float, out: np.ndarray) -> None:
    on = SEGMENTS[int(digit)]
    fy, fx, w, h = 0.076, 0.026, 0.028, 0.0065
    if on[0]: box(out,cx,0.5-fy,w,h)
    if on[6]: box(out,cx,0.5,w,h)
    if on[3]: box(out,cx,0.5+fy,w,h)
    if on[5]: box(out,cx-fx,0.5-fy*0.5,h,fy*0.43)
    if on[1]: box(out,cx+fx,0.5-fy*0.5,h,fy*0.43)
    if on[4]: box(out,cx-fx,0.5+fy*0.5,h,fy*0.43)
    if on[2]: box(out,cx+fx,0.5+fy*0.5,h,fy*0.43)


def clock_mask(hour: int, minute: int, second: int) -> np.ndarray:
    m = np.zeros((H,W),dtype=bool)
    ds=(hour//10,hour%10,minute//10,minute%10,second//10,second%10)
    for d,cx in zip(ds,(.235,.315,.455,.535,.675,.755)):
        digit_mask(d,cx,m)
    for cx in (.385,.605):
        m |= ((UVX-cx)**2+(UVY-.465)**2 < .009**2)
        m |= ((UVX-cx)**2+(UVY-.535)**2 < .009**2)
    # one compact blur-like dilation; still derived from the exact seven-segment geometry
    f=m.astype(np.float32)
    f=np.clip(f+0.22*(np.roll(f,1,0)+np.roll(f,-1,0)+np.roll(f,1,1)+np.roll(f,-1,1)),0,1)
    return f


def edge_of(m: np.ndarray) -> np.ndarray:
    gx,gy=grad(m)
    return np.clip(np.sqrt(gx*gx+gy*gy)*2.5,0,1)


def magnetic_b2(t: float, mask: np.ndarray) -> np.ndarray:
    b=np.zeros((H,W),np.float32)
    for i in range(3):
        a=t*(.21+.07*i)+2.0943951*i
        px=.5+math.cos(a)*.30; py=.5+math.sin(a)*.22
        r2=(UVX-px)**2+(UVY-py)**2
        b += .0065/(r2+.0025)
    b += 2.2*mask
    return b*b


def normal_light(height: np.ndarray, strength: float=4.0) -> tuple[np.ndarray,np.ndarray]:
    gx,gy=grad(height)
    nx=-gx*strength; ny=-gy*strength; nz=np.ones_like(nx)
    inv=1/np.sqrt(nx*nx+ny*ny+nz*nz)
    nx*=inv; ny*=inv; nz*=inv
    lx,ly,lz=-.35,-.45,.82
    nd=np.clip(nx*lx+ny*ly+nz*lz,0,1)
    spec=np.clip(nz,0,1)**24
    return nd,spec


def rgb(base: tuple[float,float,float], scale: np.ndarray) -> np.ndarray:
    return np.dstack([scale*base[0],scale*base[1],scale*base[2]])


def film(t: np.ndarray) -> np.ndarray:
    return .5+.5*np.cos(2*PI*(t[...,None]+np.array([0,.33,.67],np.float32)))


def to_image(col: np.ndarray) -> Image.Image:
    col=np.maximum(col,0)
    col=col/(1+col)
    col=np.power(np.clip(col,0,1),1/2.2)
    arr=(col*255+.5).astype(np.uint8)
    im=Image.fromarray(arr,'RGB').resize((240,135),Image.Resampling.BICUBIC)
    return im


def init_state(name: str) -> dict[str,np.ndarray]:
    p2=(UVX-.5)**2+(UVY-.5)**2
    radial=np.exp(-7*p2).astype(np.float32)
    stripe=(.5+.5*np.cos(UVX*13+UVY*7)).astype(np.float32)
    if name=="ferrofluid": return {"c":np.clip(.50+.28*np.cos(UVX*7)*np.cos(UVY*5)+.20*radial,0,1).astype(np.float32),"a":np.full((H,W),.15,np.float32)}
    if name=="gallium": return {"c":np.clip(.12+.88*radial,0,1).astype(np.float32),"a":np.full((H,W),.02,np.float32)}
    if name=="honey": return {"c":np.clip(.05+.50*np.clip((.72-UVY)/.57,0,1)*radial,0,1).astype(np.float32),"a":np.full((H,W),.78,np.float32)}
    if name=="sand-snow": return {"c":np.clip(.68+.08*np.cos(UVX*18),0,1).astype(np.float32),"a":np.full((H,W),.18,np.float32)}
    if name=="gel": return {"c":(.38+.06*radial).astype(np.float32),"a":np.zeros((H,W),np.float32)}
    if name=="molten-glass": return {"c":(.58+.18*radial).astype(np.float32),"a":np.clip(.94-.12*UVY,0,1).astype(np.float32)}
    if name=="soap-foam": return {"c":np.clip(.48+.24*np.cos(UVX*17)*np.cos(UVY*13),0,1).astype(np.float32),"a":np.clip(.70+.18*stripe,0,1).astype(np.float32)}
    if name=="oobleck": return {"c":(.42+.03*np.cos(UVX*9)).astype(np.float32),"v":np.zeros((H,W),np.float32),"a":np.zeros((H,W),np.float32)}
    if name=="lava": return {"c":(.66+.12*radial).astype(np.float32),"a":np.clip(.82-.34*UVY,0,1).astype(np.float32)}
    if name=="crystals": return {"c":np.zeros((H,W),np.float32),"a":np.full((H,W),.82,np.float32)}
    if name=="electric": return {"c":np.zeros((H,W),np.float32),"a":np.zeros((H,W),np.float32)}
    return {"c":(.50+.03*np.cos(UVX*2*PI)*np.cos(UVY*2*PI)).astype(np.float32),"v":np.zeros((H,W),np.float32)}


def step_ferro(s,m,t,dt):
    c=s['c']; b2=magnetic_b2(t,m)
    mu=c*(1-c)*(1-2*c)-.72*lap(c)-.065*b2
    c += dt*.38*lap(mu)
    c += dt*.012*(m-c)
    s['c']=np.clip(c,-.1,1.1)
    s['a']=.94*s['a']+.06*norm01(b2)


def step_gallium(s,m,t,dt):
    c,a=s['c'],s['a']; mobility=1/(1+10*np.clip(a,0,1))
    c += dt*mobility*(.42*lap(c)+1.2*(m-c)*m)
    gx,gy=grad(c); interface=np.clip(np.sqrt(gx*gx+gy*gy)*6,0,1)
    a += dt*(.13*interface*(1-a)-.012*a)
    s['c']=np.clip(c,0,1.2); s['a']=np.clip(a,0,1)


def step_honey(s,m,t,dt):
    c,a=s['c'],s['a']; eta=np.exp(3.2*(1-np.clip(a,0,1)))
    scan=np.clip((.5+.46*math.sin(t*.33)-UVX)*35+.5,0,1)
    c += dt*(.8*m*scan-.045*c+.08*lap(c)/eta)
    c=.965*c+.035*np.roll(c,1,axis=0)
    lateral=int(round(1.5*math.sin(t*1.1)))
    c=.985*c+.015*np.roll(c,lateral,axis=1)
    a += dt*(.07*(.56-a)+.035*lap(a))
    s['c']=np.clip(c,0,1.2);s['a']=np.clip(a,0,1)


def step_sand(s,m,t,dt):
    c,a=s['c'],s['a']; gx,gy=grad(c); slope=np.sqrt(gx*gx+gy*gy)*20
    excess=np.maximum(0,slope-.62)
    c += dt*(1.9*excess*lap(c)-.34*m+.20*edge_of(m))
    a += dt*(.9*m*(1-a)-.05*a+.06*lap(a))
    s['c']=np.clip(c,.05,1);s['a']=np.clip(a,0,1)


def step_gel(s,m,t,dt):
    u,v=s['c'],s['a']; target=.34+.34*m
    pulse=1.0 if int(t*5)%5==0 else 0.0
    acc=24*(target-u)+8*lap(u)-5.2*v+pulse*m*1.8
    v += dt*acc;u += dt*v
    s['c']=u;s['a']=v


def step_glass(s,m,t,dt):
    c,T=s['c'],s['a']; visc=np.exp(5.5*(.72-np.clip(T,0,1)));mob=1/(1+visc)
    c += dt*(.15*mob*lap(c)-.34*m+.22*edge_of(m))
    T += dt*(.10*lap(T)-.055*(T-.28)+.18*edge_of(m)*(1-T))
    s['c']=np.clip(c,0,1);s['a']=np.clip(T,0,1)


def step_foam(s,m,t,dt):
    c,a=s['c'],s['a']; local=c*(1-c)*(1-2*c)
    c += dt*(.50*lap(c)-.34*local+.44*(m-.5)*edge_of(m))
    a += dt*(.085*lap(a)-.10*(UVY-.25)-.025*(a-.52))
    s['c']=np.clip(c,0,1);s['a']=np.clip(a,0,1)


def step_oobleck(s,m,t,dt):
    h,v,a=s['c'],s['v'],s['a']; gx,gy=grad(h); shear=np.sqrt(gx*gx+gy*gy)*10+np.abs(v)*4
    jam=np.clip((shear-.40)*2.8,0,1);visc=.75+8.25*jam
    drive=math.sin(t*2*PI*7)*m
    v += dt*(2.3*lap(h)+2.5*drive);v *= np.exp(-dt*visc)
    h += dt*v
    a += np.clip(dt*6,0,1)*(jam-a)
    s['c']=np.clip(h,-.1,1.1);s['v']=v;s['a']=np.clip(a,0,1)


def step_lava(s,m,t,dt):
    c,T=s['c'],s['a']; crust=np.clip((.55-T)*4,0,1);mob=1/(1+30*crust)
    c += dt*mob*(.18*lap(c)-.08*(c-.6))
    T += dt*(.10*lap(T)-.045*(T-.24)+.70*edge_of(m)*(1-T))
    s['c']=np.clip(c,0,1);s['a']=np.clip(T,0,1)


def step_crystal(s,m,t,dt):
    phi,sup=s['c'],s['a']; gx,gy=grad(phi);theta=np.arctan2(gy,gx);anis=1+.28*np.cos(6*theta)
    reaction=phi*(1-phi)*(phi-.46+.70*sup);dphi=.72*anis*anis*lap(phi)+2.8*reaction+.8*m*(1-phi)
    phi += dt*dphi;sup += dt*(.22*lap(sup)-.44*np.maximum(dphi,0))
    s['c']=np.clip(phi,0,1);s['a']=np.clip(sup,0,1)


def step_electric(s,m,t,dt):
    ch,p=s['c'],s['a']
    # Jacobi iterations approximate Laplace(phi)=0 with the clock as an electrode.
    for _ in range(3):
        avg=.25*(np.roll(p,1,0)+np.roll(p,-1,0)+np.roll(p,1,1)+np.roll(p,-1,1))
        p=(1-(.24*m+.015))*avg+(.24*m+.015)*(.04+.96*m)
    gx,gy=grad(p);E=np.sqrt(gx*gx+gy*gy)*18
    deterministic=.5+.5*np.sin((X*12.9898+Y*78.233+math.floor(t*24)*37.719))
    growth=np.clip((E-.52)/.73,0,1)*(.42+.58*deterministic)*(1-ch)*np.clip(.22+1.8*m+.8*edge_of(m),0,2)
    ch=np.clip(ch+dt*3.2*growth-dt*.08*ch,0,1)
    s['c']=ch;s['a']=np.clip(p,0,1)


def step_silk(s,m,t,dt):
    h,v=s['c'],s['v'];wx=2*PI*np.cos(2*PI*UVY)*np.sin(2*PI*UVX+t*.42);wy=-2*PI*np.cos(2*PI*UVX+t*.42)*np.sin(2*PI*UVY)
    stiff=8.5+12.5*m; acc=stiff*lap(h)-2.7*v+.013*(wx+wy)
    v += dt*acc;h += dt*v
    s['c']=h;s['v']=v

STEPS: dict[str,Callable] = {
    "ferrofluid":step_ferro,"gallium":step_gallium,"honey":step_honey,"sand-snow":step_sand,
    "gel":step_gel,"molten-glass":step_glass,"soap-foam":step_foam,"oobleck":step_oobleck,
    "lava":step_lava,"crystals":step_crystal,"electric":step_electric,"silk":step_silk,
}


def render(name: str, s: dict[str,np.ndarray], m: np.ndarray, t: float) -> Image.Image:
    c=s['c']; nd,spec=normal_light(c,5.0); edge=edge_of(m)
    if name=="ferrofluid":
        b=norm01(magnetic_b2(t,m));sp=np.clip(c*.72+b*.45,0,1)**5; col=rgb((.10,.12,.14),.08+.55*np.clip(c,0,1)*nd)+rgb((1.0,1.05,1.1),spec*(.35+1.2*sp))
    elif name=="gallium":
        ox=np.clip(s['a'],0,1);scale=(.25+.85*np.clip(c,0,1))*(.45+.65*nd)*(1-.2*ox);col=rgb((.72,.76,.80),scale)+rgb((1.1,1.15,1.2),spec*.7)+rgb((.12,.07,.03),ox*edge)
    elif name=="honey":
        th=np.clip(c,0,1);col=rgb((1.35,.42,.025),(.25+.75*nd)*th)+rgb((.20,.025,.002),1-th)+rgb((1,.55,.08),spec*.25)
    elif name=="sand-snow":
        snow=np.clip(.55+.55*c,0,1);base=np.dstack([.45+.45*snow,.36+.58*snow,.25+.75*snow]);col=base*(.45+.62*nd[...,None])+rgb((.15,.28,.45),np.clip(s['a'],0,1)*.15)
    elif name=="gel":
        h=np.clip(c,0,1);base=np.dstack([.16+.75*h,.03+.14*h,.22+.58*h]);col=base*(.45+.55*nd[...,None])+rgb((1,.32,.78),.18+.32*(1-nd))+rgb((1,1,1),spec*.2)
    elif name=="molten-glass":
        T=np.clip(s['a'],0,1);hot=np.dstack([.08+1.4*T,.18+.30*T,.26-.18*T]);stress=norm01(np.sqrt(sum(g*g for g in grad(T))));col=hot*(.25+.70*nd[...,None])+film(T*2.5+stress)*stress[...,None]*.35+rgb((1,1,1),spec*.3)
    elif name=="soap-foam":
        a=np.clip(s['a'],0,1);rim=norm01(np.sqrt(sum(g*g for g in grad(c))));col=np.dstack([np.full_like(c,.03),np.full_like(c,.035),np.full_like(c,.045)])+film(a*3.7+c*1.9)*(.13+.50*rim)[...,None]+rgb((.9,.95,1.0),spec*.16)
    elif name=="oobleck":
        jam=np.clip(s['a'],0,1);base=np.dstack([.38+.52*np.clip(c,0,1),.34+.55*np.clip(c,0,1),.24+.56*np.clip(c,0,1)]);col=base*(.48+.55*nd[...,None])+rgb((.22,.55,1.0),jam*.30)
    elif name=="lava":
        T=np.clip(s['a'],0,1);cr=np.clip((.58-T)*3.2,0,1);hot=np.dstack([2.0*T**2.2,.35*T**2.4,.015*T**2.8]);dark=rgb((.018,.014,.012),.6+.3*nd);col=hot*(1-cr[...,None])+dark*cr[...,None]+hot*edge[...,None]*.8
    elif name=="crystals":
        ph=np.clip(c,0,1);col=rgb((.20,.72,1.05),ph*(.30+.7*nd))+rgb((1,1,1),spec*ph*.6)+film(np.clip(s['a'],0,1))*(edge*.10)[...,None]+rgb((.005,.02,.04),np.ones_like(c))
    elif name=="electric":
        ch=np.clip(c,0,1);glow=ch+.25*(np.roll(ch,1,0)+np.roll(ch,-1,0)+np.roll(ch,1,1)+np.roll(ch,-1,1));col=rgb((.10,.32,1.8),glow*.52)+rgb((1.2,1.4,2.0),ch**2.4)+rgb((.002,.003,.012),np.ones_like(ch))
    else:
        weave=.5+.5*np.sin(X*.52)*np.sin(Y*.48);base=np.dstack([.045+.15*weave,.09+.35*weave,.19+.60*weave]);col=base*(.42+.55*nd[...,None])+rgb((.8,.26,.10),m*(.65+.25*weave))+rgb((1,1,1),spec*.25)
    vign=np.clip((.82-np.sqrt((UVX-.5)**2+(UVY-.5)**2))/.60,0,1)
    col*= (.72+.28*vign)[...,None]
    return to_image(col)


def simulate(name: str, frames: int, substeps: int, dt: float) -> list[Image.Image]:
    state=init_state(name);out=[]
    for frame in range(frames):
        t=frame*(dt*substeps)
        second=(40+frame//4)%60
        mask=clock_mask(21,37,second)
        if name=="crystals" and frame==0:
            state['c']=np.maximum(state['c'],mask*.7)
        if name=="electric" and frame==0:
            state['a']=.04+.96*mask
        for _ in range(substeps):
            STEPS[name](state,mask,t,dt)
            for k,v in state.items():
                if not np.isfinite(v).all():
                    raise RuntimeError(f"{name}: niefinitywna wartość w polu {k}, frame={frame}")
        out.append(render(name,state,mask,t))
    return out


def save_material(name: str, frames: int, substeps: int, dt: float) -> tuple[Path,Path]:
    images=simulate(name,frames,substeps,dt)
    PREV.mkdir(parents=True,exist_ok=True);SHOT.mkdir(parents=True,exist_ok=True)
    gif=PREV/f"{name}.gif";png=SHOT/f"{name}.png"
    pal=[im.convert('P',palette=Image.Palette.ADAPTIVE,colors=64) for im in images]
    pal[0].save(gif,save_all=True,append_images=pal[1:],duration=80,loop=0,optimize=True,disposal=2)
    images[-1].save(png,optimize=True)
    if gif.stat().st_size >= 10*1024*1024:
        raise RuntimeError(f"{gif.name} ma >=10 MB")
    return gif,png


def main() -> int:
    ap=argparse.ArgumentParser()
    ap.add_argument('--material',choices=['all',*MATERIALS],default='all')
    ap.add_argument('--frames',type=int,default=24)
    ap.add_argument('--substeps',type=int,default=3)
    ap.add_argument('--dt',type=float,default=.035)
    args=ap.parse_args()
    names=MATERIALS if args.material=='all' else [args.material]
    for name in names:
        gif,png=save_material(name,args.frames,args.substeps,args.dt)
        print(f"{name:14s} GIF={gif.stat().st_size:7d} B  PNG={png.stat().st_size:7d} B")
    return 0

if __name__=='__main__':
    raise SystemExit(main())
