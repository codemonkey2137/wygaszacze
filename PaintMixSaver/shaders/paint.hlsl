// Normalized palette width 1, height unit arbitrary, time seconds.
// h = sum(q), q = pigment mass / cell area. Shared face donor flux.
cbuffer Params:register(b0){float4 tool;float4 controls;float4 display;int4 dims;};
Texture2D<float4> Q:register(t0);Texture2D<float> Age:register(t1);
Texture2D<float4> Pressure:register(t2);Texture2D<float4> Vel:register(t3);
RWTexture2D<float4> Out:register(u0);RWTexture2D<float> OutAge:register(u1);
SamplerState linearClamp:register(s0);
int N(){return dims.x;}
int2 bound(int2 p){return clamp(p,0,N()-1);}
float heightAt(int2 p){return dot(Q.Load(int3(bound(p),0)),float4(1,1,1,1));}
float2 direction(){float s=length(tool.zw);return s>1e-6?tool.zw/s:float2(1,0);}
float2 local(float2 p){float2 u=direction(),d=p-tool.xy;return float2(dot(d,u),dot(d,float2(-u.y,u.x)));}
float contact(float2 l){int k=dims.y;if(k==1)return exp(-(pow(l.x/.045,2)+pow(abs(l.y/.18),8)));if(k==2){float j=round((l.y+.12)/.006);return j>=0&&j<41?exp(-(pow(l.x/.052,2)+pow((l.y+.12-j*.006)/.0025,2))):0;}if(k==3)return exp(-(pow(l.x/.022,2)+pow(abs(l.y/.24),8)));return 0;}
[numthreads(8,8,1)]void PressureCS(uint3 id:SV_DispatchThreadID){int2 p=id.xy;if(any(p>=N()))return;float h=heightAt(p);float lap=heightAt(p+int2(1,0))+heightAt(p-int2(1,0))+heightAt(p+int2(0,1))+heightAt(p-int2(0,1))-4*h;float c=contact(local((p+.5)/N()));Out[p]=float4(.22*h-.012*lap+2.6*c,c*tool.zw,0);}
float pressureAt(int2 p){return Pressure.Load(int3(bound(p),0)).x;}
[numthreads(8,8,1)]void VelocityCS(uint3 id:SV_DispatchThreadID){int2 p=id.xy;if(any(p>=N()))return;float h=heightAt(p);float2 grad=float2(pressureAt(p+int2(1,0))-pressureAt(p-int2(1,0)),pressureAt(p+int2(0,1))-pressureAt(p-int2(0,1)))*(.5*N());float2 force=-grad+180*Pressure.Load(int3(p,0)).yz;float f=length(force),tau=min(2.4,.65+.12*Age.Load(int3(p,0))/max(h,1e-8));float stress=h*f*.024;float s=min(.20/(N()*controls.x),.15*h*pow(max(0,stress-tau)/2.8,1/.65));Out[p]=float4(s*force/max(f,1e-8),0,0);}
float face(int2 p,int2 q,int axis){return .5*(Vel.Load(int3(p,0))[axis]+Vel.Load(int3(q,0))[axis])*controls.x*N();}
[numthreads(8,8,1)]void TransportCS(uint3 id:SV_DispatchThreadID){int2 p=id.xy;if(any(p>=N()))return;float4 q=Q.Load(int3(p,0)),r=q;float age=Age.Load(int3(p,0)),a=age;[unroll]for(int axis=0;axis<2;axis++){int2 offset=axis==0?int2(1,0):int2(0,1);[unroll]for(int sign=-1;sign<=1;sign+=2){int2 j=p+offset*sign;if(any(j<0)||any(j>=N()))continue;float f=face(p,j,axis)*sign;int2 donor=f>=0?p:j;r-=f*Q.Load(int3(donor,0));a-=f*Age.Load(int3(donor,0));}}
float2 uv=(p+.5)/N();if(dims.z!=0){float rr=dot(uv-tool.xy,uv-tool.xy)/(.035*.035);if(rr<6)r[dims.w]+=controls.x*7*exp(-rr*1.8);}
if(controls.y>0){float2 l=local(uv);float f=min(.9,controls.x*22*exp(-(pow(l.x/.055,2)+pow(abs(l.y/.48),8))));r*=1-f;a*=1-f;}
r=max(r,0);a=max(a,0)+controls.x*dot(r,float4(1,1,1,1));if(any(isnan(r))||any(isinf(r))||isnan(a)||isinf(a)){r=0;a=0;}Out[p]=r;OutAge[p]=a;}
[numthreads(8,8,1)]void ResampleCS(uint3 id:SV_DispatchThreadID){int2 p=id.xy;if(any(p>=N()))return;int old=(int)display.w;if(old>N()){int k=old/N();float4 q=0;float a=0;for(int y=0;y<k;y++)for(int x=0;x<k;x++){int2 j=p*k+int2(x,y);q+=Q.Load(int3(j,0));a+=Age.Load(int3(j,0));}Out[p]=q/(k*k);OutAge[p]=a/(k*k);}else{int2 j=p/(N()/old);Out[p]=Q.Load(int3(j,0));OutAge[p]=Age.Load(int3(j,0));}}
struct Vertex{float4 pos:SV_Position;float2 uv:TEXCOORD0;};
Vertex VS(uint i:SV_VertexID){Vertex o;float2 p=float2((i<<1)&2,i&2);o.uv=p;o.pos=float4(p*float2(2,-2)+float2(-1,1),0,1);return o;}
static const float4 absorption[6]={float4(.12,5.2,.35,.035),float4(.18,3.8,.28,.035),float4(.38,.22,2.5,.035),float4(1.3,.07,4.3,.035),float4(4.7,.07,.32,.035),float4(5.4,.09,.13,.035)};
float3 pigment(float4 q){float H=dot(q,float4(1,1,1,1));float4 c=q/max(H,1e-8);float R[6];[unroll]for(int j=0;j<6;j++){float a=1+dot(c,absorption[j]),b=sqrt(max(a*a-1,1e-8)),r=1/(a+b),z=exp(-2*b*H*4),den=1-r*r*z+1e-8;float R0=r*(1-z)/den,T=(1-r*r)*sqrt(z)/den;R[j]=R0+T*T*.85/max(1-.85*R0,1e-5);}return saturate(float3(.04*R[3]+.62*R[4]+.34*R[5],.03*R[1]+.43*R[2]+.45*R[3]+.09*R[4],.57*R[0]+.38*R[1]+.05*R[2]));}
float hh(float2 p){return dot(Q.SampleLevel(linearClamp,p,0),float4(1,1,1,1));}
float4 PS(Vertex i):SV_Target{float2 uv=i.uv;uv.x=(uv.x-.5)*display.x+.5;uv+=display.yz;if(any(uv<0)||any(uv>1))return float4(.04,.04,.04,1);float h=hh(uv),dx=1.0/N();float2 g=float2(hh(uv+float2(dx,0))-hh(uv-float2(dx,0)),hh(uv+float2(0,dx))-hh(uv-float2(0,dx)))*(.5*N());float3 n=normalize(float3(-.065*g,1)),L=normalize(float3(-.53,-.42,.73)),H=normalize(L+float3(0,0,1));float nd=saturate(dot(n,L)),nh=saturate(dot(n,H)),nv=max(.01,n.z);float wet=exp(-Age.SampleLevel(linearClamp,uv,0)/max(h,1e-7)/40);float rough=.32-.14*wet,alpha=rough*rough,aa=alpha*alpha;float D=aa/(3.14159265*pow(nh*nh*(aa-1)+1,2)+1e-7),spec=min(1.7,D*.045/(4*nv*max(nd,.05)))*nd;float shadow=1;[unroll]for(int j=1;j<=8;j*=2)shadow=min(shadow,exp(-max(0,hh(uv-j*dx)-h-j*.045)*1.6));float3 c=pigment(Q.SampleLevel(linearClamp,uv,0))*(.34+.85*nd)*(.55+.45*shadow)+spec*saturate(h*5);
float2 l=local(uv);if(dims.y>0){float w=dims.y==1?.18:(dims.y==2?.12:.24);float depth=-l.x;if(depth>.015&&depth<.12&&abs(l.y)<w*(1-.32*saturate((depth-.015)/.105))){if(dims.y==2){float k=abs(frac((l.y+.12)/.006+.5)-.5);if(k<.34)c=lerp(float3(.16,.075,.025),float3(.45,.23,.09),k*2);}else c=lerp(float3(.32,.35,.37),float3(.9,.92,.94),exp(-pow((depth-.018)/.004,2)));}}else if(dims.z!=0&&abs(uv.x-tool.x)<.015&&uv.y<tool.y-.012&&uv.y>tool.y-.06)c=float3(.45,.48,.5);
float grain=.004*sin(uv.x*3113+uv.y*1939)*cos(uv.y*2711-uv.x*1733);c=(c+grain)*(1-.18*dot(uv-.5,uv-.5))*controls.z;return float4(pow(saturate(c),1/2.2),1);}
