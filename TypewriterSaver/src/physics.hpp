#pragma once
#include <array>
#include <string>
#include <cmath>
#include <algorithm>
#include <cstdint>
struct Mark{int row,col;wchar_t ch;double pressure;};
struct Machine{
 static constexpr double dt=1./8000, pitch=.00254, limit=.83, e=.24;
 static constexpr std::array<double,3>I{2.5e-5,1.8e-5,4e-5},rest{.11,.09,.13};
 std::wstring text=L"PAPER REMEMBERS WHAT THE NIGHT FORGETS. THE OLD MACHINE WRITES IN SILENCE. EVERY LETTER LEAVES A SMALL DARK TRACE. ";
 std::array<double,3>q{},v{};std::array<Mark,400>marks{};size_t count=0,index=0;uint32_t rng=713;
 double t=0,x=0,u=0,goal=0,age=0,next=.2,paper=0,ribbon=0,bell=-100,impact=0,preSum=0,postSum=0,loss=0,error=0,trial=0,peak=0;
 int col=0,row=0,page=0,width=28,rate=72,hits=0,bells=0,returns=0,bounces=0,typos=0;bool active=false,struck=false,free=false,ret=false,bad=false;wchar_t ch=L' ',correction=0;
 double random(){rng=1664525u*rng+1013904223u;return double(rng)/4294967296.;}
 void stamp(double p){if(count<marks.size())marks[count++]={row,col,ch,p};}
 void step(){
  t+=dt;
  if(!active&&!free&&!ret&&t>=next){
   if(correction){ch=correction;correction=0;col=std::max(0,col-1);x=col*pitch;goal=x;}
   else{ch=text.empty()?L' ':text[index++%text.size()];if(ch==L'\r'||ch==L'\n'||ch==L'\t')ch=L' ';if(ch!=L' '&&random()<.018){correction=ch;ch=ch!=L'X'?L'X':L'Z';++typos;}}
   active=true;struck=false;age=0;q={};v={};
  }
  if(active){
   age+=dt;double torque=age<.095&&!struck?.38:0.,f1=.21*(q[0]-q[1]),f2=.32*(q[1]-q[2]);std::array<double,3>f{torque-f1,f1-f2,f2};
   for(int i=0;i<3;i++){v[i]+=dt*(f[i]-rest[i]*q[i]-.0018*v[i])/I[i];q[i]+=dt*v[i];if(q[i]<0){q[i]=0;v[i]=std::max(0.,-.12*v[i]);}}
   if(q[2]>=limit&&v[2]>0){
    trial=std::max(trial,q[2]-limit);q[2]=limit;double pre=.5*I[2]*v[2]*v[2];v[2]*=-e;double post=.5*I[2]*v[2]*v[2];preSum+=pre;postSum+=post;loss+=pre-post;error=std::max(error,std::abs(post-e*e*pre));impact=pre;++hits;
    if(!struck){struck=true;stamp(std::min(1.,pre/.025));ribbon+=.001;goal=(col+1)*pitch;free=true;}else{++bounces;stamp(std::min(.22,pre/.025));}
   }
   double en=.5*.21*std::pow(q[0]-q[1],2)+.5*.32*std::pow(q[1]-q[2],2),qm=0,vm=0;for(int i=0;i<3;i++){en+=.5*I[i]*v[i]*v[i]+.5*rest[i]*q[i]*q[i];qm=std::max(qm,std::abs(q[i]));vm=std::max(vm,std::abs(v[i]));}peak=std::max(peak,en);
   if((age>.24&&qm<.025&&vm<1.5)||age>.75){active=false;next=t+std::max(.04,60./rate-age)*(.82+.36*random());q={};v={};}
  }
  if(free){u+=dt*(1.6-2.8*u)/.65;x+=dt*u;if(x>=goal){x=goal;u=0;free=false;++col;if(col==width-3){bell=t;++bells;}if(col>=width)ret=true;}}
  if(ret&&!active){u+=dt*(-11.-5*u)/.65;x+=dt*u;if(x<=0){x=u=0;ret=false;col=0;++row;paper+=.00423;++returns;next=std::max(next,t+.25);if(row>=12){row=0;paper=0;++page;count=0;}}}
  for(int i=0;i<3;i++)if(!std::isfinite(q[i])||!std::isfinite(v[i]))bad=true;
  if(!std::isfinite(x)||!std::isfinite(u))bad=true;
  if(bad){q={};v={};x=col*pitch;u=0;active=free=ret=false;next=t+1;}
 }
};
