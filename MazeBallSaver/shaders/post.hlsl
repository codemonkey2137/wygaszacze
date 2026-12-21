Texture2D<float4> gScene : register(t0);
Texture2D<float4> gAux : register(t1);
Texture2D<float4> gTrail : register(t2);
SamplerState gLinear : register(s0);
cbuffer PostCB : register(b0){
    float2 gInvSize;
    float2 gBallUV;
    float2 gBallVelocityUV;
    float gSpeed;
    float gCalm;
    float gBrightness;
    float gQuality;
};
struct O{float4 p:SV_POSITION;float2 uv:TEXCOORD0;};
O VSMain(uint id:SV_VertexID){O o;float2 p=float2((id<<1)&2,id&2);o.uv=float2(p.x,1-p.y);o.p=float4(p*float2(2,-2)+float2(-1,1),0,1);return o;}
float aoAt(float2 uv,float depth,float3 n){
    if(gQuality<2)return 1;
    float occ=0;static const float2 dirs[8]={float2(1,0),float2(-1,0),float2(0,1),float2(0,-1),float2(.7,.7),float2(-.7,.7),float2(.7,-.7),float2(-.7,-.7)};
    [unroll]for(int k=0;k<8;k++){float4 a=gAux.SampleLevel(gLinear,uv+dirs[k]*gInvSize*(3+gQuality),0);float dd=a.a-depth;occ+=saturate(-dd*65.0)*saturate(dot(n,a.rgb*2-1));}
    return 1-0.36*occ/8;
}
float4 PSMain(O i):SV_Target{
    float4 center=gScene.Sample(gLinear,i.uv);float4 aux=gAux.Sample(gLinear,i.uv);float3 n=aux.rgb*2-1;float ao=aoAt(i.uv,aux.a,n);
    float3 col=center.rgb*ao;
    float3 bloom=0;float wsum=0;[unroll]for(int y=-2;y<=2;y++) [unroll]for(int x=-2;x<=2;x++){float w=1.0/(1+abs(x)+abs(y));float3 s=gScene.Sample(gLinear,i.uv+float2(x,y)*gInvSize*2).rgb;bloom+=max(s-0.82,0)*w;wsum+=w;}col+=bloom/wsum*0.16;
    // Velocity-driven temporal-looking streak made only from current-frame samples.
    if(gCalm<0.5&&gSpeed>0.4){float2 v=gBallVelocityUV*min(1.0,gSpeed/6.0);float3 mb=0;[unroll]for(int k=0;k<5;k++){float t=(k-2)*0.22;mb+=gScene.Sample(gLinear,i.uv-v*t).rgb;}col=lerp(col,mb/5,0.12*saturate(gSpeed/5));}
    float coc=saturate(abs(aux.a-0.18)*3.2-0.08)*(gCalm>0.5?0.2:0.65);if(coc>0.01){float3 b=0;[unroll]for(int k=0;k<6;k++){float a=6.2831853*k/6;b+=gScene.Sample(gLinear,i.uv+float2(cos(a),sin(a))*gInvSize*(2+5*coc)).rgb;}col=lerp(col,b/6,coc*0.32);}
    col+=gTrail.Sample(gLinear,i.uv).rgb*0.34;
    float2 q=i.uv-0.5;float vig=1-0.18*saturate(dot(q,q)*2.1);col*=vig*gBrightness;
    col=col/(1+col);col=pow(max(col,0),1/2.2);return float4(col,1);
}
