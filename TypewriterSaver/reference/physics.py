import math
DT=1/8000
I=(2.5e-5,1.8e-5,4.0e-5)
K1,K2=.21,.32
REST=(.11,.09,.13)
D=.0018
LIMIT=.83
PITCH=.00254
MASS=.65
SPRING=1.6
E=.24
TEXT='PAPER REMEMBERS WHAT THE NIGHT FORGETS. THE OLD MACHINE WRITES IN SILENCE. EVERY LETTER LEAVES A SMALL DARK TRACE. '
class Machine:
 def __init__(self,width=28,rate=72):
  self.width=width;self.rate=rate;self.t=0.;self.q=[0.]*3;self.v=[0.]*3;self.x=0.;self.u=0.;self.col=0;self.row=0;self.goal=0.;self.ret=False;self.free=False;self.active=False;self.struck=False;self.age=0.;self.next=.2;self.index=0;self.ch=' ';self.marks=[];self.bells=[];self.returns=0;self.hits=0;self.loss=0.;self.error=0.;self.maxpen=0.;self.maxtrial=0.;self.maxenergy=0.;self.ribbon=0.;self.paper=0.;self.page=0;self.bounce=0;self.drive=0.;self.damp=0.;self.contact_before=0.;self.contact_after=0.;self.finite=True;self.rng=713;self.typos=0;self.correction=None;self.back=False
 def random(self):
  self.rng=(1664525*self.rng+1013904223)&0xffffffff;return self.rng/4294967296
 def step(self):
  dt=DT;self.t+=dt
  if not self.active and not self.free and not self.ret and self.t>=self.next:
   if self.correction is not None:
    self.ch=self.correction;self.correction=None;self.back=True;self.col=max(0,self.col-1);self.x=self.col*PITCH;self.goal=self.x
   else:
    self.back=False;self.ch=TEXT[self.index%len(TEXT)];self.index+=1
    if self.ch!=' ' and self.random()<.018:
     self.correction=self.ch;self.ch='X' if self.ch!='X' else 'Z';self.typos+=1
   self.active=True;self.struck=False;self.age=0.;self.q[:]=[0.,0.,0.];self.v[:]=[0.,0.,0.]
  if self.active:
   self.age+=dt;q=self.q;v=self.v
   torque=.38 if self.age<.095 and not self.struck else 0.
   f1=K1*(q[0]-q[1]);f2=K2*(q[1]-q[2]);forces=(torque-f1,f1-f2,f2)
   for i in range(3):
    a=(forces[i]-REST[i]*q[i]-D*v[i])/I[i];self.drive+=(torque*v[i]*dt if i==0 else 0);self.damp+=D*v[i]*v[i]*dt;v[i]+=dt*a;q[i]+=dt*v[i]
    if q[i]<0:q[i]=0;v[i]=max(0.,-.12*v[i])
   if q[2]>=LIMIT and v[2]>0:
    self.maxtrial=max(self.maxtrial,q[2]-LIMIT);q[2]=LIMIT;pre=.5*I[2]*v[2]**2;v[2]*=-E;post=.5*I[2]*v[2]**2;self.contact_before+=pre;self.contact_after+=post;self.loss+=pre-post;self.error=max(self.error,abs(post-E*E*pre));self.hits+=1
    if not self.struck:
     self.struck=True;self.marks.append((self.page,self.row,self.col,self.ch,min(1.,pre/.025),self.t));self.ribbon+=.001;self.goal=(self.col+1)*PITCH;self.free=True
    else:self.bounce+=1;self.marks.append((self.page,self.row,self.col,self.ch,min(.22,pre/.025),self.t))
   self.maxpen=max(self.maxpen,max(0.,q[2]-LIMIT));self.maxenergy=max(self.maxenergy,sum(.5*I[i]*v[i]**2+.5*REST[i]*q[i]**2 for i in range(3))+.5*K1*(q[0]-q[1])**2+.5*K2*(q[1]-q[2])**2)
   if self.age>.24 and max(abs(z) for z in q)<.025 and max(abs(z) for z in v)<1.5 or self.age>.75:
    self.active=False;self.next=self.t+max(.04,60/self.rate-self.age)*(.82+.36*self.random());self.q[:]=[0.]*3;self.v[:]=[0.]*3
  if self.free:
   self.u+=dt*(SPRING-2.8*self.u)/MASS;self.x+=dt*self.u
   if self.x>=self.goal:
    self.x=self.goal;self.u=0.;self.free=False;self.col+=1
    if self.col==self.width-3:self.bells.append(self.t)
    if self.col>=self.width:self.ret=True
  if self.ret and not self.active:
   self.u+=dt*(-11.-5*self.u)/MASS;self.x+=dt*self.u
   if self.x<=0:
    self.x=0.;self.u=0.;self.ret=False;self.col=0;self.row+=1;self.paper+=.00423;self.returns+=1;self.next=max(self.next,self.t+.25)
    if self.row>=12:self.row=0;self.paper=0.;self.page+=1;self.marks.clear()
 def stats(self):
  return dict(seconds=self.t,hits=self.hits,characters=sum(1 for m in self.marks if m[4]>.22),bell_count=len(self.bells),returns=self.returns,typos=self.typos,bounce=self.bounce,contact_pre_J=self.contact_before,contact_post_J=self.contact_after,contact_loss_J=self.loss,contact_error_J=self.error,max_penetration_rad=self.maxpen,max_trial_overshoot_rad=self.maxtrial,peak_mechanical_J=self.maxenergy,finite=all(map(math.isfinite,[*self.q,*self.v,self.x,self.u,self.maxenergy])),dt=DT)
