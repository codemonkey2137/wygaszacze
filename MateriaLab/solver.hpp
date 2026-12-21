#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <numeric>
#include <random>
#include <string>
#include <vector>
#include <utility>

namespace materia {
constexpr int W=192,H=108,N=W*H;
constexpr float PI=3.14159265358979323846f;
constexpr const char* names[]={"Ferrofluid","Gallium","Honey","KineticSand","Jelly","MoltenGlass","SoapFoam","Oobleck","CrustedLava","SnowCrystals","ElectricDischarge","Silk"};
inline float sq(float x){return x*x;}
inline float sat(float x){return std::clamp(x,0.f,1.f);}
inline int id(int x,int y){return std::clamp(y,0,H-1)*W+std::clamp(x,0,W-1);}
struct V{float x=0,y=0,z=0;V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}V operator*(float s)const{return {x*s,y*s,z*s};}V operator/(float s)const{return *this*(1/s);}V& operator+=(V b){return *this=*this+b;}V& operator-=(V b){return *this=*this-b;}};
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline float norm(V a){return std::sqrt(dot(a,a));}
inline V unit(V a){return a/std::max(norm(a),1e-6f);}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
struct M{float a=1,b=0,c=0,d=1;M operator+(M q)const{return {a+q.a,b+q.b,c+q.c,d+q.d};}M operator-(M q)const{return {a-q.a,b-q.b,c-q.c,d-q.d};}M operator*(float s)const{return {a*s,b*s,c*s,d*s};}M operator*(M q)const{return {a*q.a+b*q.c,a*q.b+b*q.d,c*q.a+d*q.c,c*q.b+d*q.d};}V operator*(V q)const{return {a*q.x+b*q.y,c*q.x+d*q.y,0};}M T()const{return {a,c,b,d};}float det()const{return a*d-b*c;}};
inline M outer(V a,V b){return {a.x*b.x,a.x*b.y,a.y*b.x,a.y*b.y};}
inline M rot(float a){float c=std::cos(a),s=std::sin(a);return {c,-s,s,c};}
struct Grain{V p,v;M F{},C{0,0,0,0};float Jp=1;};
struct Node{V p,old;float T=1,age=0;bool link=true;int stream=0;};
struct Bubble{V p,v;float gas=4,film=1;};
struct Edge{int a,b;float rest,compliance;};
struct Solver{
 int mode=0,ticks=0,seconds=-1;float t=0,phase=0,omega=0;std::mt19937 rng{2137};
 std::vector<float> a,b,c,d,e,m,dist,mu,heat,depth;
 std::vector<uint32_t> pixels;
 std::vector<Grain> grains;std::vector<Node> nodes;std::vector<Bubble> bubbles;std::vector<Edge> edges;std::vector<V> gv;std::vector<float> gm;
 std::array<std::vector<V>,8> paths;std::array<size_t,8> pens{};
 static constexpr float dt=1.f/120;
 Solver(int k=0):a(N),b(N),c(N),d(N),e(N),m(N),dist(N),mu(N),heat(N),depth(N),pixels(N),gv(N),gm(N){reset(k);clock(21*3600+37*60);}
 float rnd(){return std::generate_canonical<float,24>(rng);}
 float lap(const std::vector<float>& f,int x,int y)const{int i=id(x,y);return f[id(x+1,y)]+f[id(x-1,y)]+f[id(x,y+1)]+f[id(x,y-1)]-4*f[i];}
 V grad(const std::vector<float>& f,int x,int y)const{return {.5f*(f[id(x+1,y)]-f[id(x-1,y)]),.5f*(f[id(x,y+1)]-f[id(x,y-1)]),0};}
 float sample(const std::vector<float>& f,V p)const{int x=int(p.x),y=int(p.y);float u=p.x-x,v=p.y-y;return (1-v)*((1-u)*f[id(x,y)]+u*f[id(x+1,y)])+v*((1-u)*f[id(x,y+1)]+u*f[id(x+1,y+1)]);}
 void reset(int k){
  mode=std::clamp(k,0,11);t=phase=omega=0;ticks=0;seconds=-1;rng.seed(2137+mode);
  for(auto* q:{&a,&b,&c,&d,&e,&m,&dist,&mu,&heat,&depth,&gm})std::fill(q->begin(),q->end(),0);
  grains.clear();nodes.clear();bubbles.clear();edges.clear();for(auto& path:paths)path.clear();pens.fill(0);
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){int i=id(x,y);float r=0;
   for(int j=0;j<7;j++){float xx=18+j*25,yy=29+(j%3)*24;r=std::max(r,std::exp(-(sq(x-xx)+sq(y-yy))/75));}
   if(mode==0){a[i]=.32f+.12f*r;b[i]=0;}
   if(mode==1){a[i]=.045f+.9f*r;heat[i]=.2f;}
   if(mode==7){a[i]=.15f*r;b[i]=0;}
   if(mode==8){heat[i]=.12f+.8f*r;a[i]=.7f-.35f*r;}
   if(mode==9){a[i]=.35f;b[i]=0;}
   if(mode==10){a[i]=float(x)/(W-1);b[i]=0;}
  }
  if(mode==3||mode==4){
   for(int y=14;y<H-9;y+=2)for(int x=8;x<W-8;x+=2){
    if(mode==4&&((x/24+y/25)%2))continue;
    Grain p;p.p={x+.5f*rnd(),y+.5f*rnd(),0};grains.push_back(p);
   }
  }
  if(mode==6)for(int y=6;y<H-5;y+=7)for(int x=6;x<W-5;x+=7){Bubble q;q.p={x+2*rnd(),y+2*rnd(),0};q.gas=8+8*rnd();bubbles.push_back(q);}
  if(mode==11){
   constexpr int X=49,Y=29;
   for(int j=0;j<Y;j++)for(int i=0;i<X;i++){V p={5+i*3.75f,4+j*3.5f,0};nodes.push_back({p,p,1,0,true});}
   auto add=[&](int i,int j,int dx,int dy,float k){int x=i+dx,y=j+dy;if(x>=0&&x<X&&y>=0&&y<Y){int a0=j*X+i,b0=y*X+x;edges.push_back({a0,b0,norm(nodes[a0].p-nodes[b0].p),k});}};
   for(int j=0;j<Y;j++)for(int i=0;i<X;i++){add(i,j,1,0,.000003f);add(i,j,0,1,.000003f);add(i,j,1,1,.000009f);add(i,j,-1,1,.000009f);add(i,j,2,0,.00015f);add(i,j,0,2,.00015f);}
  }
 }
 // Seven segments describe electrodes, molds, nozzles, seeds and embroidery UVs.
 void clock(int s){
  s=(s%86400+86400)%86400;if(s==seconds)return;seconds=s;
  int q[]={s/36000,s/3600%10,s/600%6,s/60%10,s/10%6,s%10};
  constexpr int bits[]={0x3f,6,0x5b,0x4f,0x66,0x6d,0x7d,7,0x7f,0x6f};
  constexpr int seg[7][4]={{0,0,16,0},{16,0,16,21},{16,21,16,42},{0,42,16,42},{0,21,0,42},{0,0,0,21},{0,21,16,21}};
  std::fill(dist.begin(),dist.end(),1000);for(auto& path:paths)path.clear();
  auto stroke=[&](int stream,V u,V v){V w=v-u;float n=std::max(dot(w,w),1e-6f);for(int y=0;y<H;y++)for(int x=0;x<W;x++){V z=V{float(x),float(y),0}-u;dist[id(x,y)]=std::min(dist[id(x,y)],norm(z-w*sat(dot(z,w)/n)));}int steps=std::max(1,int(std::sqrt(n)/1.15f));for(int j=0;j<=steps;j++)paths[stream].push_back(u+w*(float(j)/steps));};
  for(int j=0;j<6;j++){float x=11+j*28+(j>=2?4:0)+(j>=4?4:0);for(int z=0;z<7;z++)if(bits[q[j]]&(1<<z)){auto& r=seg[z];stroke(j,{x+r[0],33.f+r[1],0},{x+r[2],33.f+r[3],0});}}
  for(int k=0;k<2;k++)for(int y:{46,62}){int x=k?124:64;stroke(6+k,{float(x),float(y),0},{float(x),float(y),0});}
  for(int i=0;i<N;i++){m[i]=std::exp(-sq(dist[i])/15.f);if(mode==9&&m[i]>.8f&&i%19==0){float seed=std::min(a[i],std::max(0.f,.25f-b[i]));a[i]-=seed;b[i]+=seed;}}
 }
 void walls(V& p,V& v,float r=2){if(p.x<r){p.x=r;v.x=std::abs(v.x)*.2f;}if(p.x>W-1-r){p.x=W-1-r;v.x=-std::abs(v.x)*.2f;}if(p.y<r){p.y=r;v.y=std::abs(v.y)*.2f;}if(p.y>H-1-r){p.y=H-1-r;v.y=-std::abs(v.y)*.2f;}}
 // Conservative face transfers: equal and opposite, bound by available phase.
 void transfer(float mobility,float step){
  b=a;
  auto face=[&](int i,int j){float f=mobility*step*(mu[i]-mu[j]);if(mode==1)f*=1/(1+3*(heat[i]+heat[j]));float lim=std::max(0.f,f>0?std::min(a[i],1-a[j]):std::min(a[j],1-a[i]));f=std::clamp(f,-.24f*lim,.24f*lim);b[i]-=f;b[j]+=f;};
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){int i=id(x,y);if(x+1<W)face(i,i+1);if(y+1<H)face(i,i+W);}a.swap(b);
 }
 void ferro(){
  // B of point dipoles at depth z=7. Magnetic pressure is proportional to |B|^2.
  phase+=omega*dt;omega+=(.8f-omega)*dt*2;
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){int i=id(x,y);V B{};for(int k=0;k<3;k++){float th=phase+k*2*PI/3;V r={x-(W*.5f+44*std::cos(th)),y-(H*.5f+27*std::sin(th)),7};V moment={std::cos(th),std::sin(th),.65f};float r2=dot(r,r);B+=(r*(3*dot(moment,r)/r2)-moment)*(260/std::pow(r2,1.5f));}c[i]=dot(B,B)+.8f*m[i];d[i]=lap(a,x,y);}
  // Conserved amplitude equation: free energy with finite-wave-number instability.
  // mu = r*u + u^3 + k*(lap+k0^2)^2*u - magnetic pressure.
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){int i=id(x,y);float u=a[i]-.32f;mu[i]=-.19f*u+2*u*u*u+.085f*(lap(d,x,y)+2*.7f*d[i]+.49f*u)-.8f*c[i];}
  transfer(.8f,dt);
 }
 void metal(){
  // CH chemical potential, symmetric face mobility, oxide-dependent mobility.
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){int i=id(x,y);float u=a[i];heat[i]=sat(heat[i]+dt*(.03f*(1-heat[i])-.5f*std::abs(lap(a,x,y))));mu[i]=4*u*(1-u)*(1-2*u)-1.2f*lap(a,x,y)-1.9f*m[i];if(x==0||x==W-1||y==0||y==H-1)mu[i]+=.3f;}
  transfer(1.5f,dt);
 }
 void rope(){
  bool glass=mode==5;
  // One independent nozzle per glyph; its pen survives the second change.
  std::array<int,8> lastNode;lastNode.fill(-1);for(int i=0;i<int(nodes.size());i++)lastNode[nodes[i].stream]=i;
  for(int j=0;j<8;j++){auto& path=paths[j];if(path.empty()||(j>=6&&ticks%5))continue;V p=path[pens[j]++%path.size()];p.z=glass?9.f:6.f;int prev=lastNode[j];bool link=prev>=0&&norm(nodes[prev].old-p)<4.2f;nodes.push_back({p,p,1,0,link,j});}
  if(nodes.size()>2200){nodes.erase(nodes.begin(),nodes.begin()+(nodes.size()-2200));}
  std::vector<int> prev(nodes.size(),-1);lastNode.fill(-1);for(int i=0;i<int(nodes.size());i++){int stream=nodes[i].stream;prev[i]=lastNode[stream];lastNode[stream]=i;}
  for(auto& n:nodes){V vel=n.p-n.old;n.old=n.p;n.age+=dt;n.T=std::max(.08f,n.T-dt*(glass?.35f:.06f)*std::pow(n.T,4.f));float eta=std::exp((glass?2.8f:1.6f)*(1/std::max(n.T,.25f)-1));n.p+=vel*std::exp(-std::min(eta,90.f)*dt*.6f)+V{0,0,-45*dt*dt};if(n.p.z<.3f){n.p.z=.3f;n.p.x+=(n.old.x-n.p.x)*.14f;n.p.y+=(n.old.y-n.p.y)*.14f;}V v{};walls(n.p,v);}
  for(int it=0;it<5;it++)for(size_t j=0;j<nodes.size();j++){
   Node& n=nodes[j];int pj=prev[j];if(!n.link||pj<0)continue;Node& p=nodes[pj];V r=n.p-p.p;float len=norm(r),rest=1.1f;if(len>6.0f&&n.age>.15f){n.link=false;continue;}
   float compliance=(glass?.00003f:.00012f)*std::max(.1f,n.T);V corr=unit(r)*((len-rest)/(2+compliance/(dt*dt)));n.p-=corr;p.p+=corr;n.p.z=std::max(.3f,n.p.z);p.p.z=std::max(.3f,p.p.z);
   if(prev[pj]>=0&&p.link){Node& q=nodes[prev[pj]];V bend=(n.p+q.p)*.5f-p.p;float k=glass?.07f:.025f;p.p+=bend*k;n.p-=bend*(k*.5f);q.p-=bend*(k*.5f);}
  }
  // Rasterized thickness, not decorative trails: only extant nodes contribute.
  std::fill(a.begin(),a.end(),0);std::fill(heat.begin(),heat.end(),0);
  for(auto& n:nodes){int x=int(n.p.x+.25f*n.p.z),y=int(n.p.y-.5f*n.p.z);for(int dy=-3;dy<=3;dy++)for(int dx=-3;dx<=3;dx++){float w=std::exp(-(dx*dx+dy*dy)/4.f);int i=id(x+dx,y+dy);a[i]+=w*.37f;heat[i]=std::max(heat[i],w*n.T);}}
 }
 // 2D logarithmic singular-value projection, non-associated DP approximation.
 M project(M F,float& jp,bool sand){
  M Q=F.T()*F;float th=.5f*std::atan2(2*Q.b,Q.a-Q.d);M R=rot(th);M D=R.T()*Q*R;
  float s1=std::sqrt(std::max(D.a,.0025f)),s2=std::sqrt(std::max(D.d,.0025f));float l1=std::log(s1),l2=std::log(s2);float tr=l1+l2;
  float u=l1,v=l2;
  if(sand){float dev=.5f*(l1-l2);float cap=.035f+.45f*std::max(-tr,0.f);dev=std::clamp(dev,-cap,cap);float mean=std::clamp(tr*.5f,-.32f,.04f);u=mean+dev;v=mean-dev;jp=std::clamp(jp*std::exp(tr-u-v),.35f,2.f);}
  else{u=std::clamp(l1,-.38f,.38f);v=std::clamp(l2,-.38f,.38f);}
  return F*R*M{std::exp(u)/s1,0,0,std::exp(v)/s2}*R.T();
 }
 void materialPoints(){
  bool sand=mode==3;std::fill(gm.begin(),gm.end(),0);std::fill(gv.begin(),gv.end(),V{});
  constexpr float h=2,vol=4,ds=.25f; // grid spacing = 2 simulation pixels
  auto weights=[](float f){return std::array<float,3>{.5f*sq(1.5f-f),.75f-sq(f-1),.5f*sq(f-.5f)};};
  for(auto& p:grains){
   p.F=project((M{}+p.C*dt)*p.F,p.Jp,sand);
   float J=std::clamp(p.F.det(),.1f,5.f),G=sand?18.f:55.f,K=sand?42.f:95.f;
   M stress=(p.F*p.F.T()-M{})*G+M{}*(K*std::log(J)); // P F^T for compressible Neo-Hookean
   M affine=p.C-stress*(dt*vol*4*ds);
   V q=p.p/h;int bx=int(q.x-.5f),by=int(q.y-.5f);auto wx=weights(q.x-bx),wy=weights(q.y-by);
   for(int j=0;j<3;j++)for(int i=0;i<3;i++){int x=bx+i,y=by+j;if(x<0||x>=W/2||y<0||y>=H/2)continue;int k=id(x,y);float w=wx[i]*wy[j];V r={x*h-p.p.x,y*h-p.p.y,0};gm[k]+=w;gv[k]+=(p.v+affine*r)*w;}
  }
  for(int y=0;y<H/2;y++)for(int x=0;x<W/2;x++){int i=id(x,y);if(gm[i]<1e-8f)continue;V v=gv[i]/gm[i];V g=grad(m,x*2,y*2);float force=sand?-68.f:88.f;v+=(g*force+V{0,sand?24.f:7.f,0})*dt;v=v*std::exp(-dt*(sand?2.6f:1.1f));if((x<2&&v.x<0)||(x>W/2-3&&v.x>0))v.x=0;if((y<2&&v.y<0)||(y>H/2-3&&v.y>0))v.y=0;gv[i]=v*std::min(1.f,30/std::max(norm(v),1e-6f));}
  std::fill(a.begin(),a.end(),0);
  for(auto& p:grains){V q=p.p/h;int bx=int(q.x-.5f),by=int(q.y-.5f);auto wx=weights(q.x-bx),wy=weights(q.y-by);V v{};M C{0,0,0,0};for(int j=0;j<3;j++)for(int i=0;i<3;i++){int x=bx+i,y=by+j;if(x<0||x>=W/2||y<0||y>=H/2)continue;float w=wx[i]*wy[j];V u=gv[id(x,y)],r={x*h-p.p.x,y*h-p.p.y,0};v+=u*w;C=C+outer(u,r)*(w*4*ds);}
   p.C=C;p.v=v;p.p+=v*dt;walls(p.p,p.v,3);int x=int(p.p.x),y=int(p.p.y);for(int j=-2;j<=2;j++)for(int i=-2;i<=2;i++)a[id(x+i,y+j)]+=.28f*std::exp(-(i*i+j*j)/3.f);
  }
 }
 void foam(){
  // 2D bubble centres, Laplace pressure p=1/R, equal/opposite gas exchange.
  for(auto& q:bubbles){q.v+=grad(m,int(q.p.x),int(q.p.y))*dt*25;q.v.y+=dt*1.5f;q.film=std::max(0.f,q.film-dt*.004f*(1+q.p.y/H));}
  for(size_t i=0;i<bubbles.size();i++)for(size_t j=i+1;j<bubbles.size();j++){auto& p=bubbles[i];auto& q=bubbles[j];V d0=q.p-p.p;float l=norm(d0),r=std::sqrt(p.gas),s=std::sqrt(q.gas);if(l>r+s+2||l<1e-5f)continue;float f=std::max(0.f,r+s-l)*dt*9;V impulse=d0*(f/l);p.v-=impulse;q.v+=impulse;float g=dt*.16f*(1/r-1/s);g=std::clamp(g,-q.gas*.1f,p.gas*.1f);p.gas-=g;q.gas+=g;}
  for(auto& q:bubbles){q.v=q.v*.97f;q.p+=q.v*dt;walls(q.p,q.v,std::min(10.f,std::sqrt(q.gas)));}
  for(size_t i=0;i<bubbles.size();i++)if(bubbles[i].film<.08f||bubbles[i].gas<.45f){size_t k=i;float best=1e9;for(size_t j=0;j<bubbles.size();j++)if(i!=j){float d0=norm(bubbles[i].p-bubbles[j].p);if(d0<best){best=d0;k=j;}}if(k!=i){bubbles[k].gas+=bubbles[i].gas;bubbles.erase(bubbles.begin()+i);break;}}
 }
 void oobleck(){
  // Vertical elastic shaker; shear-dependent jamming volume fraction (WC).
  omega+=dt*(1.6f-omega)*3;phase+=omega*dt;
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){int i=id(x,y);float shear=norm(grad(b,x,y)),stress=std::max(.01f,shear*.6f);float f=std::exp(-.10f/stress);float jam=.64f*(1-f)+.51f*f;float eta=std::min(30.f,.12f/sq(std::max(.025f,1-.48f/jam)));float acceleration=(2.8f*lap(a,x,y)-1.3f*a[i])+(3.8f*m[i]*std::cos(phase*12))-eta*b[i];c[i]=b[i]+dt*acceleration;d[i]=a[i]+dt*c[i];}a.swap(d);b.swap(c);
 }
 void lava(){
  // Heat diffusion, Stefan-like reduced phase fraction and thermal tensile failure.
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){int i=id(x,y);float T=heat[i],cr=a[i],stress=b[i];d[i]=sat(T+dt*(.65f*lap(heat,x,y)+.52f*m[i]-.13f*std::pow(T,4.f)-.025f*T));float eq=sat((.6f-d[i])/.3f);e[i]=sat(cr+dt*.75f*(eq-cr));c[i]=std::max(0.f,stress+dt*(7*cr*std::abs(T-d[i])/dt+.16f*norm(grad(heat,x,y))-.3f*stress));if(c[i]>.8f&&cr>.3f){e[i]*=.30f;c[i]*=.15f;}}
  heat.swap(d);a.swap(e);b.swap(c);
 }
 void crystals(){
  // Hexagonal vapor diffusion, attachment at supersaturation, latent release to vapor.
  c=b; // snapshot of old solid; b is next solid
  d=a;
  auto edge=[&](int i,int j){float q=.42f*dt*(a[i]-a[j]);d[i]-=q;d[j]+=q;};
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){int i=id(x,y);if(x+1<W)edge(i,i+1);if(y+1<H){edge(i,i+W);int xx=x+(y%2?1:-1);if(xx>=0&&xx<W)edge(i,id(xx,y+1));}}
  for(int y=1;y<H-1;y++)for(int x=1;x<W-1;x++){int i=id(x,y);float solid=c[i],s=c[id(x-1,y)]+c[id(x+1,y)]+c[id(x,y-1)]+c[id(x,y+1)]+c[id(x+(y%2?1:-1),y-1)]+c[id(x+(y%2?1:-1),y+1)];float attach=std::min(d[i],dt*2.6f*std::max(0.f,d[i]-.19f)*sat(s));if(m[i]>.85f)attach+=std::min(d[i]-attach,dt*.5f*(1-solid));float melt=dt*.14f*(1-m[i])*solid;attach=std::clamp(attach,0.f,std::max(0.f,std::min(d[i],1-solid)));b[i]=sat(solid+attach-melt);d[i]+=melt-attach;if(x<3||x>W-4||y<3||y>H-4)d[i]+=dt*.12f*(.47f-d[i]);}
  a.swap(d);
 }
 void discharge(){
  // DBM: grounded growing channels, outer and clock electrodes at high potential.
  for(int i=0;i<N;i++)b[i]=std::max(0.f,b[i]-dt*.11f);
  for(int y=2;y<H-2;y++)if(y%4==0)b[id(2,y)]=1;
  for(int k=0;k<16;k++){for(int y=0;y<H;y++)for(int x=0;x<W;x++){int i=id(x,y);d[i]=b[i]>.5f?0.f:(x==W-1||y==0||y==H-1||m[i]>.78f?1.f:.25f*(a[id(x-1,y)]+a[id(x+1,y)]+a[id(x,y-1)]+a[id(x,y+1)]));}a.swap(d);}
  if(ticks%2==0){
   std::vector<std::pair<int,float>> choices;float total=0;
   for(int y=1;y<H-1;y++)for(int x=1;x<W-1;x++){int i=id(x,y);if(b[i]>.5f)continue;float nb=std::max({b[i-1],b[i+1],b[i-W],b[i+W]});if(nb>.65f){float w=sq(a[i])*(.15f+.85f*m[i]);total+=w;choices.emplace_back(i,total);}}
   for(int z=0;z<9&&total>1e-8f;z++){float u=rnd()*total;auto it=std::lower_bound(choices.begin(),choices.end(),u,[](auto p,float v){return p.second<v;});if(it!=choices.end())b[it->first]=1;}
  }
 }
 void cloth(){
  constexpr int X=49,Y=29;phase+=dt*.7f;float wind=std::cos(phase)*5;
  for(int j=0;j<Y;j++)for(int i=0;i<X;i++){auto& n=nodes[j*X+i];if(j==0){n.p={5+i*3.75f,4,0};n.old=n.p;continue;}V v=(n.p-n.old)*.997f;n.old=n.p;float pressure=wind+7*std::cos(n.p.x*.063f+phase)*std::sin(n.p.y*.052f-phase);n.p+=v+V{0,7,pressure}*(dt*dt);}
  // XPBD compliance with per-constraint multipliers accumulated per step.
  std::vector<float> lambda(edges.size(),0);
  for(int it=0;it<6;it++){
   for(size_t k=0;k<edges.size();k++){auto& e0=edges[k];auto& u=nodes[e0.a].p;auto& v=nodes[e0.b].p;V r=u-v;float l=norm(r),w1=e0.a<X?0.f:1.f,w2=e0.b<X?0.f:1.f,alpha=e0.compliance/(dt*dt);float dl=(-(l-e0.rest)-alpha*lambda[k])/(w1+w2+alpha);lambda[k]+=dl;V corr=unit(r)*dl;u+=corr*w1;v-=corr*w2;}
   for(int j=X;j<X*Y;j++){auto& p=nodes[j].p;p.z=std::clamp(p.z,-30.f,30.f);p.y=std::clamp(p.y,2.f,H-2.f);}
  }
 }
 void step(){++ticks;t+=dt;switch(mode){case 0:ferro();break;case 1:metal();break;case 2:case 5:rope();break;case 3:case 4:materialPoints();break;case 6:foam();break;case 7:oobleck();break;case 8:lava();break;case 9:crystals();break;case 10:discharge();break;case 11:cloth();break;}}
 static uint32_t color(V q){auto c=[](float v){return uint32_t(255*std::sqrt(sat(v/(1+std::max(0.f,v))))+.5f);};return (c(q.x)<<16)|(c(q.y)<<8)|c(q.z);}
 V light(V n)const{float diff=std::max(0.f,dot(n,unit({-.45f,-.55f,1})));float spec=std::pow(std::max(0.f,dot(n,unit({-.25f,-.32f,1}))),25);return {diff,spec,std::pow(1-std::max(n.z,0.f),4.f)};}
 void tri(V p,V q,V r,V uv0,V uv1,V uv2){
  float det=(q.x-p.x)*(r.y-p.y)-(q.y-p.y)*(r.x-p.x);if(std::abs(det)<1e-5f)return;V n=unit(cross(q-p,r-p));if(n.z<0)n=n*-1;V l=light(n);
  int x0=std::clamp(int(std::floor(std::min({p.x,q.x,r.x}))),0,W-1),x1=std::clamp(int(std::ceil(std::max({p.x,q.x,r.x}))),0,W-1),y0=std::clamp(int(std::floor(std::min({p.y,q.y,r.y}))),0,H-1),y1=std::clamp(int(std::ceil(std::max({p.y,q.y,r.y}))),0,H-1);
  for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){float u=((x-p.x)*(r.y-p.y)-(y-p.y)*(r.x-p.x))/det,v=((q.x-p.x)*(y-p.y)-(q.y-p.y)*(x-p.x))/det;if(u<0||v<0||u+v>1)continue;float z=p.z*(1-u-v)+q.z*u+r.z*v;int k=id(x,y);if(z<depth[k])continue;depth[k]=z;V tex=uv0*(1-u-v)+uv1*u+uv2*v;float ink=sample(m,tex),weave=.92f+.08f*std::cos(tex.x*PI)*std::cos(tex.y*PI);V base=V{.11f,.20f,.44f}*(1-ink)+V{.85f,.48f,.10f}*ink;pixels[k]=color(base*(weave*(.25f+l.x)) + V{.9f,.8f,.55f}*(l.y*.75f));}
 }
 const std::vector<uint32_t>& render(){
  if(mode==11){std::fill(pixels.begin(),pixels.end(),0x080b17);std::fill(depth.begin(),depth.end(),-1e9f);constexpr int X=49,Y=29;auto uv=[](int i){return V{5+(i%X)*3.75f,4+(i/X)*3.5f,0};};for(int y=0;y<Y-1;y++)for(int x=0;x<X-1;x++){int i=y*X+x;tri(nodes[i].p,nodes[i+1].p,nodes[i+X].p,uv(i),uv(i+1),uv(i+X));tri(nodes[i+1].p,nodes[i+X+1].p,nodes[i+X].p,uv(i+1),uv(i+X+1),uv(i+X));}return pixels;}
  if(mode==6){for(int y=0;y<H;y++)for(int x=0;x<W;x++){float f=1e9,s=1e9;const Bubble* p=nullptr;for(auto& q:bubbles){float v=sq(x-q.p.x)+sq(y-q.p.y)-q.gas;if(v<f){s=f;f=v;p=&q;}else s=std::min(s,v);}float film=std::exp(-std::abs(s-f)*.13f),h=p?p->film:0;float r=.5f+.5f*std::cos(PI*2*h*2.3f),g=.5f+.5f*std::cos(PI*2*h*2.8f),b0=.5f+.5f*std::cos(PI*2*h*3.4f);pixels[id(x,y)]=color(V{.018f,.035f,.055f}+V{r,g,b0}*(film*1.4f)+V{.10f,.14f,.22f}*std::exp(-std::abs(f)*.03f));}return pixels;}
  const auto& field=mode==9||mode==10?b:a;
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){int i=id(x,y);float h=field[i];V g=grad(field,x,y),n=unit({-2.8f*g.x,-2.8f*g.y,1});V l=light(n),q{.008f,.012f,.026f};float coverage=sat(h*1.8f);float fres=.05f+.95f*l.z;
   switch(mode){
    case 0:{float z=sat((h-.24f)*3);q+=V{.017f,.027f,.036f}*(z*(.6f+l.x))+V{.65f,.85f,.95f}*(z*(l.y+fres*.25f));break;}
    case 1:q+=V{.12f,.18f,.23f}*(coverage*l.x)+V{1.7f,1.9f,2.f}*(coverage*(l.y+.2f*fres));break;
    case 2:q+=V{1.3f,.39f,.025f}*(coverage*(.2f+l.x))+V{1.8f,1.2f,.45f}*(coverage*(l.y+.13f*fres));break;
    case 3:q+=V{.49f,.31f,.18f}*(coverage*(.18f+l.x))+V{.2f,.10f,.04f}*(coverage*std::min(1.f,norm(g)));break;
    case 4:q+=V{.10f,.85f,.60f}*(coverage*(.2f+l.x))+V{1.1f,1.3f,1.f}*(coverage*(l.y+.3f*fres));break;
    case 5:q+=V{.19f,.45f,.65f}*(coverage*(.18f+l.x))+V{2.1f,.57f,.10f}*(coverage*std::pow(heat[i],3.f))+V{.9f,1.3f,1.5f}*(coverage*(l.y+.4f*fres));break;
    case 7:{float z=sat(.5f+h);q+=V{.56f,.64f,.75f}*(z*(.25f+l.x))+V{.85f,.9f,1.f}*(z*l.y);break;}
    case 8:{float T=heat[i];q+=V{.065f,.050f,.045f}*(h*(.2f+l.x))+V{3.5f*sq(T),.85f*std::pow(T,3.f),.12f*std::pow(T,5.f)}*((1-h)*1.4f);break;}
    case 9:q+=V{.16f,.45f,.8f}*(coverage*(.35f+l.x))+V{1.4f,1.7f,2.1f}*(coverage*(l.y+.15f));break;
    case 10:{float glow=0;for(int j=-2;j<=2;j++)for(int k=-2;k<=2;k++)glow+=field[id(x+j,y+k)]*std::exp(-(j*j+k*k)/4.f);q+=V{.09f,.16f,.55f}*(glow*.23f)+V{1.4f,1.8f,2.9f}*std::pow(h,5.f);break;}
   }
   float vignette=1-.28f*sat(sq((x-W*.5f)/(W*.5f))+sq((y-H*.5f)/(H*.5f)));pixels[i]=color(q*vignette);
  }return pixels;
 }
 bool finite()const{auto ok=[](float q){return std::isfinite(q)&&std::abs(q)<1e6f;};for(auto* f:{&a,&b,&c,&d,&e,&heat,&mu})for(float q:*f)if(!ok(q))return false;for(auto& p:grains)if(!ok(p.p.x)||!ok(p.p.y)||!ok(p.v.x)||!ok(p.v.y)||!ok(p.F.det()))return false;for(auto& p:nodes)if(!ok(p.p.x)||!ok(p.p.y)||!ok(p.p.z))return false;for(auto& p:bubbles)if(!ok(p.gas)||p.gas<=0||!ok(p.p.x)||!ok(p.p.y))return false;return true;}
 double mass()const{if(mode==6){double q=0;for(auto& p:bubbles)q+=p.gas;return q;}return std::accumulate(a.begin(),a.end(),0.0);}
};
}
