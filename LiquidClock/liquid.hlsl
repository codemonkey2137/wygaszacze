// LiquidClock: grid units h=1, closed rectangular cell, MAC face velocities.
// All phase/flux accumulators are FP32. Only optical render targets are FP16.
cbuffer Params : register(b0) {
 uint N; uint Parity; uint Jump; uint InputN;
 float Dt; float Time; float Lambda; float MaskMean;
 float2 Cursor; float Stir; float Scale;
 float2 Screen; float Palette; float Led;
 float Speed; float Brightness; float2 Padding;
 float4 CorrectionRemove; float4 CorrectionAdd;
};
Texture2D<float4> T0:register(t0); Texture2D<float4> T1:register(t1);
Texture2D<float4> T2:register(t2); Texture2D<float4> T3:register(t3);
Texture2D<float4> T4:register(t4); Texture2D<float4> T5:register(t5);
Texture2D<float> Mask:register(t6);
RWTexture2D<float4> Dst:register(u0); RWTexture2D<float4> Dst2:register(u1);
RWTexture2D<float> ScalarDst:register(u2);
SamplerState LinearClamp:register(s0);
static const float3 K=float3(1.25,.50,1.00), W=float3(1.125,.4875,.9);
static const float Mobility=.30;
static const float Cross=.725, Alpha=1.30;
static const int2 E=int2(1,0), S=int2(0,1);
int2 clampP(int2 p,uint n){return clamp(p,int2(0,0),int2(n-1,n-1));}
bool inside(int2 p,uint n){return all(p>=0)&&all(p<int(n));}
float4 load0(int2 p){return T0.Load(int3(clampP(p,N),0));}
float4 load1(int2 p){return T1.Load(int3(clampP(p,N),0));}
float4 load2(int2 p){return T2.Load(int3(clampP(p,N),0));}
float4 load3(int2 p){return T3.Load(int3(clampP(p,N),0));}
float hash(uint2 p,uint salt){uint z=p.x*1597334677u^p.y*3812015801u^salt*2798796415u;z^=z>>16;z*=2246822519u;z^=z>>13;z*=3266489917u;z^=z>>16;return (z&0x00ffffffu)/16777216.;}
float noise(float2 p,uint salt){uint2 i=(uint2)floor(p);float2 f=frac(p);f=f*f*(3-2*f);return lerp(lerp(hash(i,salt),hash(i+uint2(1,0),salt),f.x),lerp(hash(i+uint2(0,1),salt),hash(i+1,salt),f.x),f.y)*2-1;}
// Multiscale prepared emulsion. All subsequent motion is numerical.
[numthreads(8,8,1)] void Init(uint3 id:SV_DispatchThreadID){
 if(any(id.xy>=N))return;float2 p=(id.xy+.5)*192./N;float3 c=float3(0,1,0);
 [unroll]for(uint level=0;level<3;level++){
  float spacing=level==0?29.:level==1?16.:9.5;int2 base=int2(floor(p/spacing));
  float best=1e3,rad=1,hue=0,core=0;uint salt=Jump+level*77;
  [unroll]for(int y=-1;y<=1;y++){[unroll]for(int x=-1;x<=1;x++){
   int2 cell=base+int2(x,y);uint2 g=asuint(cell);float2 center=(float2(cell)+.18+.64*float2(hash(g,salt),hash(g,salt+1)))*spacing;
   float rr=spacing*(.27+.20*hash(g,salt+2));float d=length(p-center)-rr;
   if(hash(g,salt+3)>(level==0?.12:level==1?.30:.48)&&d<best){best=d;rad=rr;hue=hash(g,salt+4);core=hash(g,salt+5);}
  }}
  float cover=1/(1+exp(clamp(best/.71,-40.,40.)));if(level>0)cover*=c.y>.5?1.:level==1?.72:.86;
  float a=hue>.20?1.:0.;float3 target=float3(a,0,1-a);
  if(level==0){float inner=(core>.44?1.:0.)/(1+exp(clamp((best+rad*.58)/.71,-40.,40.)));target=lerp(target,float3(0,1,0),inner);}
  if(level==2&&core>.50&&c.y<.5)target=float3(0,1,0);c=lerp(c,target,cover);
 }
 float3 q=float3(hash(id.xy,Jump+910),hash(id.xy,Jump+911),hash(id.xy,Jump+912));q/=max(1e-8,dot(q,float3(1,1,1)));Dst[id.xy]=float4(.985*c+.015*q,1);
}
[numthreads(8,8,1)] void InitSpinodal(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return; float2 p=(id.xy+.5)*192./N; float3 z=0; [unroll]for(uint k=0;k<3;k++){uint s=Jump+101*k; z[k]=1.35*(.18*noise(p/2,s)+.95*noise(p/6,s+1)+.65*noise(p/12,s+2)+.26*noise(p/30,s+3))*2.2;}z+=float3(.12,.60,-1.80);float3 c=exp(z);Dst[id.xy]=float4(c/dot(c,float3(1,1,1)),1);}
[numthreads(8,8,1)] void SeedSDF(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;float2 p=id.xy;bool m=Mask.Load(int3(id.xy,0))>.5;Dst[id.xy]=m?float4(p,-1,-1):float4(-1,-1,p);}
[numthreads(8,8,1)] void JFA(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;int2 p=id.xy;float4 best=load0(p);float da=best.x>=0?dot(best.xy-p,best.xy-p):1e20;float db=best.z>=0?dot(best.zw-p,best.zw-p):1e20;[unroll]for(int y=-1;y<=1;y++){[unroll]for(int x=-1;x<=1;x++){int2 q=p+int2(x,y)*int(Jump);if(!inside(q,N))continue;float4 v=load0(q);float a=dot(v.xy-p,v.xy-p),b=dot(v.zw-p,v.zw-p);if(v.x>=0&&a<da){da=a;best.xy=v.xy;}if(v.z>=0&&b<db){db=b;best.zw=v.zw;}}}Dst[p]=best;}
[numthreads(8,8,1)] void Potential(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;float4 a=load0(id.xy);float2 p=id.xy;float sd=(length(a.xy-p)-length(a.zw-p))*192./N;ScalarDst[id.xy]=max(sd,0)*.10+.35*tanh(sd/1.5);}
[numthreads(8,8,1)] void Chemical(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;int2 p=id.xy;float3 c=load0(p).xyz;float3 lap=load0(p-E).xyz+load0(p+E).xyz+load0(p-S).xyz+load0(p+S).xyz-4*c;float3 mu=2*W*c*(1-c)*(1-2*c)-K*lap;mu.x+=2*Alpha*c.x*c.z*c.z+Cross*lap.z;mu.z+=2*Alpha*c.z*c.x*c.x+Cross*lap.x;Dst[p]=float4(mu,0);}
float2 forceFace(int2 p,int2 q,float3 c,float3 mu,float old,float heat,float t,float g,float mix){if(!inside(q,N))return float2(0,0);float3 v=.5*(c+load0(q).xyz);float a=1/(1+9*v.y);float cap=-dot(v,load1(q).xyz-mu);float mar=-3*heat*t*(v.x+v.z);float buoy=(v.x-.25*v.y+.65*v.z-.45)*g;return float2(clamp((old+Dt*(1.9*cap+mar+buoy+mix))/(1+Dt*(.25+1/a)),-11.,11.),a);}
[numthreads(8,8,1)] void Force(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;int2 p=id.xy;float3 c=load0(p).xyz,mu=load1(p).xyz;float4 old=load2(p);float2 uv=(p+.5)/N;float2 g=float2(.9*sin(Time*.39),.95*cos(Time*.31));float2 t=uv-.5-float2(.22*sin(Time*.27),.18*cos(Time*.31));float heat=exp(-12*dot(t,t));float2 stirPos=uv-Cursor;float2 stick=Stir*24*exp(-140*dot(stirPos,stirPos))*float2(-stirPos.y,stirPos.x);float2 x=forceFace(p,p+E,c,mu,old.x,heat,t.x,g.x,-2.2*heat*t.y+stick.x);float2 y=forceFace(p,p+S,c,mu,old.y,heat,t.y,g.y,2.2*heat*t.x+stick.y);Dst[p]=float4(x.x,y.x,x.y,y.y);}
float divFace(int2 p){float2 v=load0(p).xy;return v.x+v.y-(p.x>0?load0(p-E).x:0)-(p.y>0?load0(p-S).y:0);}
[numthreads(8,8,1)] void PressureInit(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;int2 p=id.xy;float4 f=load0(p);Dst[p]=float4(load1(p).x,divFace(p),f.zw);}
// Packed multigrid texture: p, rhs, east mobility, south mobility.
float2 leftTop(int2 p){return float2(p.x>0?load0(p-E).z:0,p.y>0?load0(p-S).w:0);}
float pressureNeighbor(int2 p,float4 v,float2 lt){return lt.x*load0(p-E).x+lt.y*load0(p-S).x+v.z*load0(p+E).x+v.w*load0(p+S).x;}
[numthreads(8,8,1)] void RBGS(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;int2 p=id.xy;float4 v=load0(p);if(((p.x+p.y)&1)==int(Parity)){float2 lt=leftTop(p);float den=lt.x+lt.y+v.z+v.w;if(den>0)v.x=(pressureNeighbor(p,v,lt)-v.y)/den;}Dst[p]=v;}
// A single thread group owns the entire coarsest grid (16..64 cells wide).
// Red/black ordering is identical to RBGS; group barriers replace 48 dispatches.
groupshared float coarseP[4096];
[numthreads(16,16,1)] void CoarseSolve(uint lane:SV_GroupIndex){
 uint count=N*N;
 for(uint k=lane;k<count;k+=256){uint2 p=uint2(k%N,k/N);coarseP[k]=T0.Load(int3(p,0)).x;}
 GroupMemoryBarrierWithGroupSync();
 [loop]for(uint iter=0;iter<24;iter++){
  [unroll]for(uint color=0;color<2;color++){
   [loop]for(uint k=lane;k<count;k+=256){uint x=k%N,y=k/N;if(((x+y)&1)!=color)continue;
    int2 p=int2(x,y);float4 z=load0(p);float l=x>0?load0(p-E).z:0,t=y>0?load0(p-S).w:0;
    float sum=l*coarseP[x>0?k-1:k]+t*coarseP[y>0?k-N:k]+z.z*coarseP[x+1<N?k+1:k]+z.w*coarseP[y+1<N?k+N:k];
    float den=l+t+z.z+z.w;if(den>0)coarseP[k]=(sum-z.y)/den;
   }
   GroupMemoryBarrierWithGroupSync();
  }
 }
 for(uint k=lane;k<count;k+=256){uint2 p=uint2(k%N,k/N);float4 z=T0.Load(int3(p,0));z.x=coarseP[k];Dst[p]=z;}
}
float4 fine(int2 p){return T0.Load(int3(clampP(p,InputN),0));}
float residualFine(int2 p){float4 v=fine(p);float l=p.x>0?fine(p-E).z:0,t=p.y>0?fine(p-S).w:0;float ap=l*(fine(p-E).x-v.x)+t*(fine(p-S).x-v.x)+v.z*(fine(p+E).x-v.x)+v.w*(fine(p+S).x-v.x);return v.y-ap;}
[numthreads(8,8,1)] void PressureResidual(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;int2 p=id.xy;float4 v=load0(p);float2 lt=leftTop(p);float ap=lt.x*(load0(p-E).x-v.x)+lt.y*(load0(p-S).x-v.x)+v.z*(load0(p+E).x-v.x)+v.w*(load0(p+S).x-v.x);Dst[p]=float4(abs(v.y-ap),0,0,0);}
[numthreads(8,8,1)] void Restrict(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;int2 p=2*int2(id.xy);float rhs=residualFine(p)+residualFine(p+E)+residualFine(p+S)+residualFine(p+E+S);float ax=.5*(fine(p+E).z+fine(p+E+S).z),ay=.5*(fine(p+S).w+fine(p+E+S).w);Dst[id.xy]=float4(0,rhs,ax,ay);}
[numthreads(8,8,1)] void Prolong(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;float4 p=load0(id.xy);p.x+=T1.SampleLevel(LinearClamp,(id.xy+.5)/N,0).x;Dst[id.xy]=p;}
[numthreads(8,8,1)] void Gauge(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;float4 p=load0(id.xy);p.x-=T0.Load(int3(0,0,0)).x;Dst[id.xy]=p;}
[numthreads(8,8,1)] void Project(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;int2 p=id.xy;float4 f=load0(p);float v=load1(p).x;f.x=p.x+1<int(N)?f.x-f.z*(load1(p+E).x-v):0;f.y=p.y+1<int(N)?f.y-f.w*(load1(p+S).x-v):0;Dst[p]=f;}
[numthreads(8,8,1)] void VelMetric(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;int2 p=id.xy;float2 v=load0(p).xy;float outgoing=max(v.x,0)+max(v.y,0)+(p.x>0?max(-load0(p-E).x,0):0)+(p.y>0?max(-load0(p-S).y,0):0);Dst[id.xy]=float4(max(abs(v.x)+abs(v.y),outgoing),abs(divFace(p)),0,0);}
groupshared float4 sharedValues[64];
[numthreads(8,8,1)] void ReduceMax(uint3 id:SV_DispatchThreadID,uint3 gid:SV_GroupID,uint lane:SV_GroupIndex){float4 v=0;if(all(id.xy<InputN))v=T0.Load(int3(id.xy,0));sharedValues[lane]=v;GroupMemoryBarrierWithGroupSync();for(uint s=32;s>0;s>>=1){if(lane<s)sharedValues[lane]=max(sharedValues[lane],sharedValues[lane+s]);GroupMemoryBarrierWithGroupSync();}if(lane==0)Dst[gid.xy]=sharedValues[0];}
[numthreads(8,8,1)] void ReduceSum(uint3 id:SV_DispatchThreadID,uint3 gid:SV_GroupID,uint lane:SV_GroupIndex){float4 v=0;if(all(id.xy<InputN))v=T0.Load(int3(id.xy,0));sharedValues[lane]=v;GroupMemoryBarrierWithGroupSync();for(uint s=32;s>0;s>>=1){if(lane<s)sharedValues[lane]+=sharedValues[lane+s];GroupMemoryBarrierWithGroupSync();}if(lane==0)Dst[gid.xy]=sharedValues[0];}
float vscale(){return min(1.,.70/max(1e-8,Dt*T5.Load(int3(0,0,0)).x));}
[numthreads(8,8,1)] void ScaleVel(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;float4 v=load0(id.xy);v.xy*=vscale();Dst[id.xy]=v;}
float3 advFace(int2 p,int d){int2 q=p+(d==0?E:S);if(!inside(p,N)||!inside(q,N))return 0;float u=load2(p)[d];return Dt*u*(u>=0?load0(p).xyz:load0(q).xyz);}
[numthreads(8,8,1)] void BaseStep(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;int2 p=id.xy;float3 c=load0(p).xyz-advFace(p,0)-advFace(p,1)+advFace(p-E,0)+advFace(p-S,1);Dst[p]=float4(c,0);}
float3 minmod(float3 a,float3 b){return float3(a.x*b.x>0?sign(a.x)*min(abs(a.x),abs(b.x)):0,a.y*b.y>0?sign(a.y)*min(abs(a.y),abs(b.y)):0,a.z*b.z>0?sign(a.z)*min(abs(a.z),abs(b.z)):0);}
float3 corrFace(int2 p,int d){int2 delta=d==0?E:S,q=p+delta;if(!inside(q,N))return 0;float u=load2(p)[d];int2 up=u>=0?p:q;float3 c=load0(up).xyz;float3 slope=minmod(c-load0(up-delta).xyz,load0(up+delta).xyz-c);float3 w=.5*(load0(p).xyz+load0(q).xyz);float3 mob=Mobility*(.07+3.72*w*(1-w));float3 f=Dt*.5*abs(u)*(1-Dt*abs(u))*slope-Dt*mob*(load1(q).xyz-load1(p).xyz);return f-w*dot(f,float3(1,1,1))/max(dot(w,float3(1,1,1)),1e-8);}
[numthreads(8,8,1)] void Flux(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;Dst[id.xy]=float4(corrFace(id.xy,0),0);Dst2[id.xy]=float4(corrFace(id.xy,1),0);}
[numthreads(8,8,1)] void Ratio(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;int2 p=id.xy;float3 need=max(load1(p).xyz,0)+max(load2(p).xyz,0);if(p.x>0)need+=max(-load1(p-E).xyz,0);if(p.y>0)need+=max(-load2(p-S).xyz,0);Dst[p]=float4(saturate(max(load0(p).xyz,0)/(need+1e-12)),0);}
float3 limited(int2 p,int d){int2 q=p+(d==0?E:S);if(!inside(p,N)||!inside(q,N))return 0;float3 f=d==0?load1(p).xyz:load2(p).xyz;float3 a=load3(p).xyz,b=load3(q).xyz;float3 r=float3(f.x>0?a.x:f.x<0?b.x:1,f.y>0?a.y:f.y<0?b.y:1,f.z>0?a.z:f.z<0?b.z:1);return f*min(r.x,min(r.y,r.z));}
[numthreads(8,8,1)] void UpdatePhase(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;int2 p=id.xy;float3 c=load0(p).xyz-limited(p,0)-limited(p,1)+limited(p-E,0)+limited(p-S,1);float2 ac=max(c.xz,0);ac/=max(1.,ac.x+ac.y);ac.y=min(ac.y,1-ac.x);Dst[p]=float4(ac.x,max(0.,1-ac.x-ac.y),ac.y,1);}
// Disjoint face exchange: both endpoints evaluate the same flux from the immutable source.
[numthreads(8,8,1)] void ClockExchange(uint3 id:SV_DispatchThreadID){
 if(any(id.xy>=N))return; int2 p=int2(id.xy); int2 delta=Jump==0?E:S;
 int coordinate=Jump==0?p.x:p.y; bool first=(coordinate&1)==int(Parity);
 int2 left=first?p:p-delta,right=left+delta; float3 c=load0(p).xyz;
 if(inside(left,N)&&inside(right,N)){
  float dv=Mask.Load(int3(right,0))-Mask.Load(int3(left,0));
  float3 l=load0(left).xyz,r=load0(right).xyz;float bias=tanh(Lambda*dv*.12);
  float rate=1-exp(-Mobility*Lambda*Dt/6.*1.6);
  float flux=rate*((1-bias)*l.z*(1-r.z)-(1+bias)*r.z*(1-l.z))*.5;
  bool donorRight=flux<0;float3 donor=donorRight?r:l;float3 receiver=donorRight?l:r;
  float avail=receiver.x+receiver.y;float f=min(abs(flux),min(donor.z,avail));
  if(avail>1e-12){float fa=f*receiver.x/avail;float3 transfer=float3(fa,f-fa,-f);bool isDonor=first!=donorRight;c+=isDonor?transfer:-transfer;}

 }
 float2 ac=max(c.xz,0);ac/=max(1.,ac.x+ac.y);ac.y=min(ac.y,1-ac.x);Dst[p]=float4(ac.x,max(0.,1-ac.x-ac.y),ac.y,1);
}
[numthreads(8,8,1)] void PhaseMetric(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;float3 c=load0(id.xy).xyz;float m=Mask.Load(int3(id.xy,0));Dst[id.xy]=float4(c.x,c.z,c.z*m,c.z*c.z);}
[numthreads(8,8,1)] void CorrectMass(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;float3 c=load0(id.xy).xyz;float3 removed=c*CorrectionRemove.xyz;c=c-removed+dot(removed,float3(1,1,1))*CorrectionAdd.xyz;float2 ac=max(c.xz,0);ac/=max(1.,ac.x+ac.y);ac.y=min(ac.y,1-ac.x);Dst[id.xy]=float4(ac.x,max(0.,1-ac.x-ac.y),ac.y,1);}
[numthreads(8,8,1)] void PhaseHealth(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;float3 c=load0(id.xy).xyz;float lo=min(c.x,min(c.y,c.z)),hi=max(c.x,max(c.y,c.z));Dst[id.xy]=float4(max(0.,-lo),max(0.,hi-1),abs(dot(c,float3(1,1,1))-1),any(isnan(c))||any(isinf(c))?1:0);}
[numthreads(8,8,1)] void Resample(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;int2 p=id.xy;if(InputN>N){int2 q=p*2;Dst[p]=.25*(fine(q)+fine(q+E)+fine(q+S)+fine(q+E+S));}else Dst[p]=fine(p/2);}
[numthreads(8,8,1)] void Thickness(uint3 id:SV_DispatchThreadID){if(any(id.xy>=N))return;int2 p=id.xy;float3 weights=float3(.78,.12,1.08);float3 c=load0(p).xyz;float h0=dot(c,weights)-.38*(1-dot(c,c)),h=0;[unroll]for(int y=-1;y<=1;y++){[unroll]for(int x=-1;x<=1;x++){float3 q=load0(p+2*int2(x,y)).xyz;h+=(dot(q,weights)-.38*(1-dot(q,q)))*(x==0?2:1)*(y==0?2:1)/16.;}}Dst[p]=float4(.76*h0+.24*h,0,0,0);}
// Optical rendering. The text mask is never bound to the rendering stage.
struct VOut{float4 pos:SV_Position;float2 uv:TEXCOORD0;};
VOut VSMain(uint id:SV_VertexID){VOut o;float2 q=float2((id<<1)&2,id&2);o.pos=float4(q*float2(2,-2)+float2(-1,1),0,1);o.uv=q;return o;}
float thick(float2 uv){return T1.SampleLevel(LinearClamp,uv,0).x;}
float3 ledPlate(float2 uv){float2 p=uv-float2(.48,.43);float lamp=.62+.52*exp(-5.5*dot(p,p));float cell=max(4.,Screen.y/85.);float2 q=uv*Screen/cell*6.283185;float mesh=1.-Led*.018*(1.-cos(q.x)*cos(q.y));return lamp*mesh*float3(1.02,1.,.98);}
float3 absorption(float3 c){float3 a=float3(.08,1.25,4.2),b=float3(.035,.055,.10),d=float3(3.7,1.05,.10);if(Palette>.5&&Palette<1.5){a=float3(.20,2.3,.85);d=float3(2.2,.20,1.8);}else if(Palette>1.5){a=float3(2.2,.45,.12);d=float3(.13,1.5,2.35);b=float3(.22,.15,.08);}return c.x*a+c.y*b+c.z*d;}
// Dark-field transmission and broad/narrow softbox reflections; glyphs are still material only.
float3 phaseLight(float3 c){float3 a=float3(.82,.24,.055),b=float3(.055,.075,.105),d=float3(.045,.48,1.35);if(Palette>.5&&Palette<1.5){a=float3(.74,.08,.28);d=float3(.05,1.15,.59);}else if(Palette>1.5){a=float3(.025,.36,.68);d=float3(1.45,.63,.075); }return c.x*a+c.y*b+c.z*d;}
float4 Scene(VOut i):SV_Target{
 float2 uv=i.uv,d=1./N;float H=thick(uv),L=thick(uv-float2(d.x,0)),R=thick(uv+float2(d.x,0)),U=thick(uv-float2(0,d.y)),D=thick(uv+float2(0,d.y));
 float hx=(thick(uv+float2(d.x,-d.y))+2*R+thick(uv+d)-thick(uv-d)-2*L-thick(uv+float2(-d.x,d.y)))/8.;
 float hy=(thick(uv+float2(-d.x,d.y))+2*D+thick(uv+d)-thick(uv-d)-2*U-thick(uv+float2(d.x,-d.y)))/8.;
 float3 c=saturate(T0.SampleLevel(LinearClamp,uv,0).xyz);float slope=6.*clamp(N/256.,.5,2.);float3 normal=normalize(float3(-hx*slope,-hy*slope,1.));float n=1.33+.14*c.y;
 float2 ruv=uv+refract(float3(0,0,-1),normal,1/n).xy*.028;
 float3 gx=(T0.SampleLevel(LinearClamp,uv+float2(d.x,0),0).xyz-T0.SampleLevel(LinearClamp,uv-float2(d.x,0),0).xyz)*.5;
 float3 gy=(T0.SampleLevel(LinearClamp,uv+float2(0,d.y),0).xyz-T0.SampleLevel(LinearClamp,uv-float2(0,d.y),0).xyz)*.5;
 float edge=saturate(2.6*sqrt(dot(gx,gx)+dot(gy,gy)));float fres=.025+.975*pow(1-normal.z,5);
 float2 xx=ddx(ruv)/max(1e-8,abs(ddx(uv.x))),yy=ddy(ruv)/max(1e-8,abs(ddy(uv.y)));float focus=clamp(1/max(.45,abs(xx.x*yy.y-xx.y*yy.x)),.72,1.75);
 float curvature=L+R+U+D-4*H;float3 transmission=exp(-absorption(c)*max(.18,.32+.65*H));
 float3 col=phaseLight(c)*(.62+.52*transmission)*ledPlate(ruv)*lerp(1,focus,.52)*clamp(1-.48*curvature,.75,1.35);
 col*=1-.34*edge;
 float soft=pow(saturate(dot(normal,normalize(float3(-.38,-.50,.78)))),14);
 float sharp=pow(saturate(dot(normal,normalize(float3(.45,-.28,.85)))),90);
 col+=edge*(.24*soft*float3(.75,.86,1.)+.48*sharp*float3(1.,.91,.73)+.16*fres);
 col+=phaseLight(c)*edge*.14;
 float2 p=uv-.5;float vig=exp(-1.85*dot(p,p));float rd=min(min(uv.x,1-uv.x),min(uv.y,1-uv.y));
 float glass=smoothstep(.004,.045,rd);float rimOffset=(rd-.009)/.004;float rim=.017*exp(-rimOffset*rimOffset);col=col*vig*glass+rim*float3(.68,.82,1.);
 return float4(max(col*Brightness*(1+.025*sin(Time*.020944)),0),1);
}
float4 Down(VOut i):SV_Target{uint w,h;T0.GetDimensions(w,h);float2 d=.75/float2(w,h);float3 v=0;[unroll]for(int y=-1;y<=1;y++){[unroll]for(int x=-1;x<=1;x++){float3 c=T0.SampleLevel(LinearClamp,i.uv+float2(x,y)*d,0).rgb;v+=(Parity==0?max(c-.48,0):c)*(x==0?2:1)*(y==0?2:1)/16.;}}return float4(v,1);}
float3 aces(float3 x){return saturate(x*(2.51*x+.03)/(x*(2.43*x+.59)+.14));}
float4 Composite(VOut i):SV_Target{float2 p=i.uv-.5;float r=dot(p,p);float2 ab=p*r*.0015;float3 c=float3(T0.SampleLevel(LinearClamp,i.uv+ab,0).r,T0.SampleLevel(LinearClamp,i.uv,0).g,T0.SampleLevel(LinearClamp,i.uv-ab,0).b);float3 bloom=T1.SampleLevel(LinearClamp,i.uv,0).rgb*.25+T2.SampleLevel(LinearClamp,i.uv,0).rgb*.25+T3.SampleLevel(LinearClamp,i.uv,0).rgb*.20+T4.SampleLevel(LinearClamp,i.uv,0).rgb*.18+T5.SampleLevel(LinearClamp,i.uv,0).rgb*.12;c=pow(aces(c+.31*bloom),1/2.2);float grain=hash((uint2)i.pos.xy,193)-.5;return float4(saturate(c+grain*.003),1);}
