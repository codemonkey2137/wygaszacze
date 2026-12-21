cbuffer Params:register(b0){uint w,h,n,pad;float dx,dy,brightness,grain;}
Texture2D<float4> frameTex:register(t0);
RWTexture2D<float4> result:register(u0);
SamplerState linearClamp:register(s0);
float hash(float2 p){return frac(sin(dot(p,float2(12.9898,78.233)))*43758.5453);}
float3 aces(float3 x){return saturate((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14));}
[numthreads(8,8,1)]
void CS(uint3 id:SV_DispatchThreadID){
 if(id.x>=w||id.y>=h)return;
 float side=max(1.,min((float)w,(float)h)-42.);
 float2 p=(float2(id.xy)+.5-.5*float2(w,h)-float2(dx,dy))/side+.5;
 if(any(p<0.)||any(p>1.)){result[id.xy]=float4(.012,.012,.014,1);return;}
 float3 c=frameTex.SampleLevel(linearClamp,p,0).bgr;
 float v=1-.18*saturate(dot(p-.5,p-.5)*2);
 c=aces(max(0.,c*brightness*v)*1.1)+(hash(floor(p*480.))-.5)*grain;
 result[id.xy]=float4(saturate(c),1);
}
