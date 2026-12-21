#!/usr/bin/env python3
"""X11 screensaver using the LiquidClock 1.5 CPU reference (no browser)."""
import argparse
import os
import sys
import time
from pathlib import Path
from datetime import datetime
import numpy as np
from PIL import Image
from Xlib import X, display, error
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import reference as lc

class Simulation:
    def __init__(self, n):
        self.n = n
        self.c = lc.init(n)
        self.v = np.zeros((n,n,2),np.float32)
        self.p = np.zeros((n,n),np.float32)
        self.integral = 0.
        self.t = 0.
        self.label = None
    def step(self, label):
        if label != self.label:
            self.m, self.V = lc.mask(self.n, label)
            self.label = label
        corr = lc.correlation(self.c,self.m)
        self.integral = float(np.clip(self.integral+lc.DT*(.7-corr),-2,5))
        lam = float(np.clip(55+180*(.7-corr)+20*self.integral,15,230))
        mu = lc.chemical(self.c,self.V,0.)
        self.v,a = lc.force(self.c,mu,self.v,self.t)
        r = lc.rhs_of(self.v)
        for _ in range(8):
            lc.cycle(self.p,r,a)
            if np.max(np.abs(r-lc.apply(self.p,a))) < 1e-4: break
        self.v = lc.project(self.v,self.p,a)
        out = np.maximum(self.v[:,:,0],0)+np.maximum(self.v[:,:,1],0)
        out[:,1:] += np.maximum(-self.v[:,:-1,0],0)
        out[1:,:] += np.maximum(-self.v[:-1,:,1],0)
        cfl = max(float(np.max(np.abs(self.v[:,:,0])+np.abs(self.v[:,:,1]))),float(out.max()))*lc.DT
        if cfl>.70: self.v *= .70/cfl
        self.c = lc.clock_exchange(lc.transport(self.c,mu,self.v),self.V,lam)
        self.t += lc.DT
        if not np.isfinite(self.c).all(): raise RuntimeError('Non-finite simulation state')

class Screen:
    def __init__(self, xid, windowed):
        self.d = display.Display()
        self.s = self.d.screen()
        self.external = xid is not None
        self.mask = X.ExposureMask|X.StructureNotifyMask
        if self.external:
            self.win = self.d.create_resource_object('window',xid)
        else:
            self.mask |= X.KeyPressMask|X.ButtonPressMask|X.PointerMotionMask
            w,h = (800,600) if windowed else (self.s.width_in_pixels,self.s.height_in_pixels)
            self.win = self.s.root.create_window(0,0,w,h,0,self.s.root_depth,X.InputOutput,X.CopyFromParent,background_pixel=self.s.black_pixel,event_mask=self.mask,override_redirect=not windowed)
            self.win.set_wm_name('LiquidClock - Optical Emulsion')
            self.win.change_property(self.d.intern_atom('_NET_WM_NAME'), self.d.intern_atom('UTF8_STRING'), 8, 'LiquidClock — Optical Emulsion'.encode('utf-8'))
            if not windowed:
                pix = self.win.create_pixmap(1,1,1)
                gc = pix.create_gc(foreground=0); pix.fill_rectangle(gc,0,0,1,1); gc.free()
                cursor = pix.create_cursor(pix,(0,0,0),(0,0,0),0,0)
                self.win.change_attributes(cursor=cursor); cursor.free(); pix.free()
            self.win.map(); self.d.sync()
            if not windowed: self.win.set_input_focus(X.RevertToPointerRoot,X.CurrentTime)
        self.win.change_attributes(event_mask=self.mask)
        geo = self.win.get_geometry(); self.depth = geo.depth
        fmt = next((f for f in self.d.display.info.pixmap_formats if f.depth == self.depth),None)
        if not fmt or fmt.bits_per_pixel != 32 or self.d.display.info.image_byte_order != X.LSBFirst:
            raise RuntimeError('Requires a 32-bit little-endian X11 TrueColor pixel format')
        visual_id = self.win.get_attributes().visual
        visual = next((v for a in self.s.allowed_depths for v in a.visuals if v.visual_id==visual_id),None)
        if not visual or (visual.red_mask,visual.green_mask,visual.blue_mask)!=(0xff0000,0xff00,0xff):
            raise RuntimeError('Unsupported X11 visual masks')
        self.gc = self.win.create_gc(foreground=self.s.black_pixel)
        self.size = (geo.width,geo.height); self.dirty = True
        self.started=time.monotonic(); self.mouse=None
    def events(self):
        while self.d.pending_events():
            ev = self.d.next_event()
            if ev.type==X.DestroyNotify: return False
            if ev.type==X.ConfigureNotify:
                self.size=(ev.width,ev.height); self.dirty=True
            if ev.type==X.Expose: self.dirty=True
            if not self.external:
                if ev.type in (X.KeyPress,X.ButtonPress): return False
                if ev.type==X.MotionNotify:
                    pos=(ev.root_x,ev.root_y)
                    if time.monotonic()-self.started<1.5 or self.mouse is None: self.mouse=pos
                    elif max(abs(pos[i]-self.mouse[i]) for i in (0,1))>8: return False
        return True
    def paint(self, im):
        w,h=self.size; sz=max(1,min(w,h)); x=(w-sz)//2; y=(h-sz)//2
        if self.dirty: self.win.fill_rectangle(self.gc,0,0,w,h); self.dirty=False
        im=im.resize((sz,sz),Image.Resampling.BILINEAR)
        raw=im.tobytes('raw','BGRX'); stride=sz*4
        # Keep each PutImage request below X11's ordinary request size.
        limit=int(self.d.display.info.max_request_length)*4-64
        rows=max(1,min(sz,limit//stride))
        if stride>limit: raise RuntimeError('Window exceeds supported X11 request size')
        for top in range(0,sz,rows):
            count=min(rows,sz-top)
            self.win.put_image(self.gc,x,y+top,sz,count,X.ZPixmap,self.depth,0,raw[top*stride:(top+count)*stride])
        self.d.flush()
    def close(self):
        try:
            self.gc.free()
            if not self.external: self.win.destroy()
            self.d.sync()
        except (error.XError,error.ConnectionClosedError): pass
        self.d.close()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--grid',type=int,choices=(64,96,128,192,256),default=96)
    p.add_argument('--resolution',type=int,choices=(240,360,480,640),default=360)
    p.add_argument('--fps',type=int,choices=(10,15,20,30),default=20)
    p.add_argument('--seconds',action='store_true'); p.add_argument('--window',action='store_true')
    p.add_argument('--window-id',type=lambda x:int(x,0)); p.add_argument('--frames',type=int,default=0,help='Exit after N frames (test)')
    p.add_argument('--preroll',type=int,default=120)
    args=p.parse_args()
    if args.frames<0 or args.preroll<0: p.error('negative frame count')
    xid=args.window_id
    if xid is None and os.environ.get('XSCREENSAVER_WINDOW'): xid=int(os.environ['XSCREENSAVER_WINDOW'],0)
    screen=Screen(xid,args.window); sim=Simulation(args.grid)
    label=lambda: datetime.now().strftime('%H:%M:%S' if args.seconds else '%H:%M')
    try:
        for _ in range(args.preroll):
            if not screen.events(): return
            sim.step(label())
        screen.started=time.monotonic(); screen.mouse=None
        count=0
        while screen.events():
            start=time.monotonic(); sim.step(label()); screen.paint(lc.render(sim.c,sim.t,args.resolution)); count+=1
            if args.frames and count>=args.frames: break
            time.sleep(max(0.,1/args.fps-(time.monotonic()-start)))
        if args.frames:
            if count != args.frames or not np.isfinite(sim.c).all():
                raise RuntimeError(f'Frame test incomplete: {count}/{args.frames}')
            print(f'PASS: {count} frames, finite=True')
    finally: screen.close()
if __name__=='__main__': main()
