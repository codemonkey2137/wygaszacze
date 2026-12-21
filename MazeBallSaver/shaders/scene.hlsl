cbuffer FrameCB : register(b0) {
    row_major float4x4 gWorld;
    row_major float4x4 gView;
    row_major float4x4 gProjPerspective;
    row_major float4x4 gProjOrtho;
    row_major float4x4 gLightVP0;
    row_major float4x4 gLightVP1;
    float4 gCameraPos_Time;
    float4 gBallPos_Radius;
    float4 gSceneParams;      // projectionMix, wallGrowth, reveal, blueprint
    float4 gRenderParams;     // ballMaterial, brightness, calm, objectKind
    float4 gBoardParams;      // pitch, roll, teleportFlash, speed
    float4 gViewportParams;   // width, height, invW, invH
    float4 gExtra;            // trapAngle, pendulumAngle, squash, finishBurst
    int gShadowCascade;
    float gShadowSplit;
    float2 gPad;
};

struct VSIn {
    float3 pos : POSITION;
    float3 nrm : NORMAL;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
    float4 aux : TEXCOORD1; // material, reveal, baseZ, wallFlag
};
struct VSOut {
    float4 pos : SV_POSITION;
    float3 world : TEXCOORD0;
    float3 nrm : TEXCOORD1;
    float2 uv : TEXCOORD2;
    float4 color : COLOR0;
    float4 aux : TEXCOORD3;
    float4 sh0 : TEXCOORD4;
    float4 sh1 : TEXCOORD5;
};

float4 MorphProject(float4 viewPos) {
    float4 a=mul(viewPos,gProjOrtho);
    float4 b=mul(viewPos,gProjPerspective);
    float k=saturate(gSceneParams.x);
    // Homogeneous interpolation keeps one continuous scene while the lens changes.
    return lerp(a,b,k);
}

VSOut VSMain(VSIn i) {
    VSOut o;
    float3 p=i.pos;
    if(i.aux.w<0.5 && i.aux.x>20.5 && i.aux.x<21.5) p.z += 0.085*sin(2.2*gCameraPos_Time.w+i.aux.z);
    if(i.aux.w<0.5 && i.aux.x>17.5 && i.aux.x<18.5) { float a=gExtra.x; p.z -= abs(i.uv.x-0.5)*sin(a)*0.72; p.x += (i.uv.x-0.5)*(1-cos(a))*0.18; }
    if(i.aux.w>0.5) {
        float distToBall=distance(p.xy,gBallPos_Radius.xy);
        float localDelay=saturate((1.8-distToBall)/1.8)*0.18;
        float grow=saturate((gSceneParams.y-localDelay)*1.28);
        // growth state is integrated as a critically damped spring on CPU.
        p.z=i.aux.z+(p.z-i.aux.z)*grow;
    }
    float4 w=mul(float4(p,1),gWorld);
    float4 v=mul(w,gView);
    o.pos=MorphProject(v);
    o.world=w.xyz;
    o.nrm=normalize(mul(float4(i.nrm,0),gWorld).xyz);
    o.uv=i.uv;o.color=i.color;o.aux=i.aux;
    o.sh0=mul(w,gLightVP0);o.sh1=mul(w,gLightVP1);
    return o;
}

Texture2DArray<float> gShadow : register(t0);
SamplerComparisonState gShadowCmp : register(s0);
SamplerState gLinear : register(s1);

float ShadowPCF(float4 sh,int layer) {
    float3 ndc=sh.xyz/max(sh.w,1e-5);
    float2 uv=float2(ndc.x*0.5+0.5,-ndc.y*0.5+0.5);
    float depth=ndc.z;
    if(any(uv<0)||any(uv>1)||depth<=0||depth>=1)return 1;
    uint w,h,layers,levels;gShadow.GetDimensions(0,w,h,layers,levels);
    float2 texel=1.0/float2(w,h);
    float sum=0;
    [unroll] for(int y=-1;y<=1;y++) [unroll] for(int x=-1;x<=1;x++)
        sum+=gShadow.SampleCmpLevelZero(gShadowCmp,float3(uv+float2(x,y)*texel,layer),depth-0.0014);
    return sum/9.0;
}

float3 hashPalette(float id) {
    if(id<1.5)return float3(0.82,0.90,0.98);
    if(id<2.5)return float3(0.97,0.72,0.62);
    if(id<3.5)return float3(0.66,0.90,0.76);
    if(id<4.5)return float3(0.95,0.84,0.48);
    return float3(0.72,0.68,0.96);
}

float DistributionGGX(float3 N,float3 H,float rough){float a=rough*rough,a2=a*a,NdotH=max(dot(N,H),0.0),d=NdotH*NdotH*(a2-1)+1;return a2/max(3.14159265*d*d,1e-5);}
float GeometrySchlickGGX(float NdotV,float r){float k=(r+1);k=k*k/8;return NdotV/max(NdotV*(1-k)+k,1e-5);}
float GeometrySmith(float3 N,float3 V,float3 L,float r){return GeometrySchlickGGX(max(dot(N,V),0),r)*GeometrySchlickGGX(max(dot(N,L),0),r);}
float3 FresnelSchlick(float c,float3 F0){return F0+(1-F0)*pow(1-c,5);}

struct PSOut { float4 color:SV_Target0; float4 aux:SV_Target1; };
PSOut PSMain(VSOut i) {
    clip(gSceneParams.z-i.aux.y);
    PSOut o;
    float3 N=normalize(i.nrm),V=normalize(gCameraPos_Time.xyz-i.world);
    float3 L=normalize(float3(-0.45,-0.65,0.62)),H=normalize(V+L);
    float material=i.aux.x;
    float3 base=i.color.rgb;
    float rough=0.58,metal=0.0;
    if(gRenderParams.w>0.5){
        // Ball: cheerful physical material; pattern is tied to surface coordinates, not time.
        float bands=0.5+0.5*sin(9*i.uv.x+5*sin(6*i.uv.y));
        base=lerp(float3(0.1,0.55,0.95),float3(1.0,0.35,0.55),bands);
        if(gRenderParams.x<0.5){metal=0.72;rough=0.22;}else{metal=0.05;rough=0.08;base*=0.72;}
    } else {
        if(material>1.5)base=lerp(base,hashPalette(material),0.55);
        float micro=0.025*sin(i.world.x*73.0)*sin(i.world.y*61.0);
        base*=1+micro;rough=(i.aux.w>0.5)?0.42:0.72;
    }
    float3 F0=lerp(0.04.xxx,base,metal);
    float NDF=DistributionGGX(N,H,rough),G=GeometrySmith(N,V,L,rough);
    float3 F=FresnelSchlick(max(dot(H,V),0),F0);
    float3 spec=NDF*G*F/max(4*max(dot(N,V),0)*max(dot(N,L),0),1e-4);
    float3 kd=(1-F)*(1-metal);
    float NdotL=max(dot(N,L),0);
    float camDist=distance(gCameraPos_Time.xyz,i.world);
    float shadow=(camDist<gShadowSplit)?ShadowPCF(i.sh0,0):ShadowPCF(i.sh1,1);
    float horizon=saturate(0.45+0.55*N.z);
    float ao=lerp(0.66,1.0,horizon);
    float3 ambient=base*float3(0.22,0.27,0.34)*ao;
    float3 lit=ambient+(kd*base/3.14159265+spec)*float3(1.0,0.96,0.90)*NdotL*shadow*2.15;
    if(gRenderParams.w>0.5){float3 R=reflect(-V,N);float sky=saturate(R.z*0.5+0.5);float3 env=lerp(float3(0.05,0.08,0.14),float3(0.60,0.78,1.0),sky);lit+=env*FresnelSchlick(max(dot(N,V),0),F0)*(gRenderParams.x<0.5?0.48:0.72);}
    float blueprint=gSceneParams.w;
    float grid=1-smoothstep(0.015,0.045,min(abs(frac(i.world.x)-0.5),abs(frac(i.world.y)-0.5)));
    float3 tech=lerp(float3(0.035,0.11,0.18),float3(0.45,0.92,1.0),saturate((i.aux.w>0.5?0.78:0.10)+grid*0.25));
    lit=lerp(lit,tech,blueprint);
    lit*=gRenderParams.y;
    if(gBoardParams.z>0)lit+=float3(0.25,0.55,1.0)*gBoardParams.z*0.45;
    o.color=float4(lit,1);
    float depth=distance(gCameraPos_Time.xyz,i.world);
    o.aux=float4(N*0.5+0.5,depth/80.0);
    return o;
}

struct ShadowOut{float4 pos:SV_POSITION;};
ShadowOut VSShadow(VSIn i){
    ShadowOut o;float3 p=i.pos;
    if(i.aux.w<0.5 && i.aux.x>20.5 && i.aux.x<21.5) p.z += 0.085*sin(2.2*gCameraPos_Time.w+i.aux.z);
    if(i.aux.w<0.5 && i.aux.x>17.5 && i.aux.x<18.5) { float a=gExtra.x; p.z -= abs(i.uv.x-0.5)*sin(a)*0.72; p.x += (i.uv.x-0.5)*(1-cos(a))*0.18; }
    if(i.aux.w>0.5){float distToBall=distance(p.xy,gBallPos_Radius.xy);float localDelay=saturate((1.8-distToBall)/1.8)*0.18;float grow=saturate((gSceneParams.y-localDelay)*1.28);p.z=i.aux.z+(p.z-i.aux.z)*grow;}
    float4 w=mul(float4(p,1),gWorld);o.pos=mul(w,gShadowCascade==0?gLightVP0:gLightVP1);return o;
}
