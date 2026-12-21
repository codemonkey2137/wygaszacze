Texture2D<float4> gPrev : register(t0);
RWTexture2D<float4> gNext : register(u0);
cbuffer TrailCB : register(b0) {
    float2 gBallUV;
    float2 gVelocityUV;
    float gDt;
    float gIntensity;
    float gFinishBurst;
    float gCalm;
};
[numthreads(8,8,1)]
void CSMain(uint3 id:SV_DispatchThreadID){
    uint w,h;gNext.GetDimensions(w,h);if(id.x>=w||id.y>=h)return;
    float2 uv=(float2(id.xy)+0.5)/float2(w,h);
    float2 back=uv-gVelocityUV*gDt*0.34;
    int2 p=int2(clamp(back*float2(w,h),float2(0,0),float2(w-1,h-1)));
    float4 old=gPrev.Load(int3(p,0));
    float decay=exp(-gDt*(gCalm>0.5?2.3:1.55));
    float d=distance(uv,gBallUV);
    float deposit=exp(-d*d/(2*0.0065*0.0065))*gIntensity;
    float2 q=uv-float2(0.5,0.5);
    float fire=exp(-dot(q,q)/(2*0.18*0.18))*gFinishBurst*(0.6+0.4*sin((atan2(q.y,q.x)+length(q)*34)*9));
    float3 c=old.rgb*decay+deposit*float3(0.2,0.72,1.0)+max(0,fire)*float3(1.0,0.46,0.12)*gDt;
    gNext[id.xy]=float4(min(c,4.0),1);
}
