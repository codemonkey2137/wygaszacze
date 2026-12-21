cbuffer SimCB : register(b0)
{
    float2 gResolution;
    float gTime;
    float gDt;
    uint gMode;
    uint gHour;
    uint gMinute;
    uint gSecond;
    float gCalm;
    float gQuality;
    float gSecondPulse;
    float gPad0;
};

Texture2D<float4> gState : register(t0);
SamplerState gLinear : register(s0);
static const float PI = 3.14159265358979323846;

struct VSOut { float4 pos:SV_Position; float2 uv:TEXCOORD0; };
VSOut VSMain(uint id:SV_VertexID)
{
    VSOut o;
    float2 p = float2((id<<1)&2, id&2);
    o.uv = p;
    o.pos = float4(p*float2(2,-2)+float2(-1,1),0,1);
    return o;
}

bool SegOn(uint d, uint s)
{
    if (d == 0) return s != 6;
    if (d == 1) return s == 1 || s == 2;
    if (d == 2) return s == 0 || s == 1 || s == 6 || s == 4 || s == 3;
    if (d == 3) return s == 0 || s == 1 || s == 2 || s == 3 || s == 6;
    if (d == 4) return s == 5 || s == 6 || s == 1 || s == 2;
    if (d == 5) return s == 0 || s == 5 || s == 6 || s == 2 || s == 3;
    if (d == 6) return s == 0 || s == 5 || s == 6 || s == 4 || s == 2 || s == 3;
    if (d == 7) return s == 0 || s == 1 || s == 2;
    if (d == 8) return true;
    if (d == 9) return s == 0 || s == 1 || s == 2 || s == 3 || s == 5 || s == 6;
    return false;
}
float BoxMask(float2 p,float2 c,float2 h,float feather){float2 q=abs(p-c)-h;float d=length(max(q,0.0))+min(max(q.x,q.y),0.0);return 1.0-smoothstep(0.0,feather,d);}
float DigitMask(float2 uv,float cx,uint digit)
{
    float2 p=uv-float2(cx,0.50); const float w=0.028,h=0.0065,fy=0.076,fx=0.026,f=0.005; float m=0;
    if(SegOn(digit,0))m=max(m,BoxMask(p,float2(0,-fy),float2(w,h),f));
    if(SegOn(digit,6))m=max(m,BoxMask(p,float2(0,0),float2(w,h),f));
    if(SegOn(digit,3))m=max(m,BoxMask(p,float2(0,fy),float2(w,h),f));
    if(SegOn(digit,5))m=max(m,BoxMask(p,float2(-fx,-fy*.5),float2(h,fy*.43),f));
    if(SegOn(digit,1))m=max(m,BoxMask(p,float2(fx,-fy*.5),float2(h,fy*.43),f));
    if(SegOn(digit,4))m=max(m,BoxMask(p,float2(-fx,fy*.5),float2(h,fy*.43),f));
    if(SegOn(digit,2))m=max(m,BoxMask(p,float2(fx,fy*.5),float2(h,fy*.43),f));
    return m;
}
float ColonMask(float2 uv,float cx){float r=.0085;float2 a=uv-float2(cx,.465),b=uv-float2(cx,.535);return max(1-smoothstep(r,r+.004,length(a)),1-smoothstep(r,r+.004,length(b)));}
float ClockMask(float2 uv)
{
    uint h0=gHour/10,h1=gHour%10,m0=gMinute/10,m1=gMinute%10,s0=gSecond/10,s1=gSecond%10;float v=0;
    v=max(v,DigitMask(uv,.235,h0));v=max(v,DigitMask(uv,.315,h1));v=max(v,ColonMask(uv,.385));
    v=max(v,DigitMask(uv,.455,m0));v=max(v,DigitMask(uv,.535,m1));v=max(v,ColonMask(uv,.605));
    v=max(v,DigitMask(uv,.675,s0));v=max(v,DigitMask(uv,.755,s1));return v;
}
float EdgeMask(float2 uv){float2 e=1.5/gResolution;float c=ClockMask(uv);float gx=ClockMask(saturate(uv+float2(e.x,0)))-ClockMask(saturate(uv-float2(e.x,0)));float gy=ClockMask(saturate(uv+float2(0,e.y)))-ClockMask(saturate(uv-float2(0,e.y)));return saturate(length(float2(gx,gy))*1.6+c*.15);}
float MagneticB2(float2 uv){float b=0;[unroll]for(int i=0;i<3;i++){float a=gTime*(.21+.07*i)+2.0943951*i;float2 p=.5+float2(cos(a),sin(a))*float2(.30,.22);float2 d=uv-p;b+=.0065/(dot(d,d)+.0025);}b+=2.2*ClockMask(uv);return b*b;}

float3 NormalFromX(float2 uv,float strength)
{
    float2 e=1.0/gResolution;
    float l=gState.SampleLevel(gLinear,saturate(uv-float2(e.x,0)),0).x;
    float r=gState.SampleLevel(gLinear,saturate(uv+float2(e.x,0)),0).x;
    float u=gState.SampleLevel(gLinear,saturate(uv-float2(0,e.y)),0).x;
    float d=gState.SampleLevel(gLinear,saturate(uv+float2(0,e.y)),0).x;
    return normalize(float3((l-r)*strength,(u-d)*strength,1));
}
float3 FilmRainbow(float t){return .5+.5*cos(6.28318*(float3(.00,.33,.67)+t));}
float3 Tone(float3 x){x=max(x,0);x=x/(1+x);return pow(x,1.0/2.2);}

float4 PSMain(VSOut i):SV_Target
{
    float2 uv=i.uv;
    float4 s=gState.SampleLevel(gLinear,uv,0);
    float c=s.x,a=s.y;
    float clock=ClockMask(uv),edge=EdgeMask(uv);
    float3 n=NormalFromX(uv,18.0);
    float3 l=normalize(float3(-.35,-.45,.82));
    float3 v=float3(0,0,1);
    float ndl=saturate(dot(n,l));
    float spec=pow(saturate(dot(reflect(-l,n),v)),48.0);
    float vign=smoothstep(.82,.22,length(uv-.5));
    float3 col=0;

    if(gMode==0)
    {
        float B=MagneticB2(uv);
        float spike=pow(saturate(c*.72+B*.045),5.0);
        col=float3(.006,.008,.010)+(0.10+0.32*ndl)*c+spec*(.65+spike*1.6);
        col+=float3(.10,.12,.14)*spike;
    }
    else if(gMode==1)
    {
        float oxide=saturate(a);
        float3 metal=lerp(float3(.28,.31,.33),float3(.76,.80,.82),ndl*.75+spec);
        col=metal*(.35+.90*saturate(c))*(1-.22*oxide)+spec*1.35;
        col+=float3(.11,.07,.04)*oxide*edge;
    }
    else if(gMode==2)
    {
        float thick=saturate(c);
        float transmission=exp(-2.2*thick);
        col=lerp(float3(.08,.018,.002),float3(1.15,.42,.035),thick);
        col*=.42+.72*ndl;
        col+=float3(1.3,.62,.12)*spec*.55+transmission*float3(.20,.045,.006);
    }
    else if(gMode==3)
    {
        float comp=saturate(a);
        float snow=saturate(.62+.52*c);
        col=lerp(float3(.40,.30,.18),float3(.90,.96,1.04),snow);
        col*=.52+.58*ndl;
        col+=float3(.14,.28,.45)*comp*.18+spec*.18;
    }
    else if(gMode==4)
    {
        float h=saturate(c);
        float3 base=lerp(float3(.10,.025,.18),float3(.88,.16,.72),h);
        float sss=pow(saturate(dot(-n,l)),2.0)*.55+.18;
        col=base*(.45+.50*ndl)+float3(1.0,.32,.78)*sss+spec*.38;
    }
    else if(gMode==5)
    {
        float temp=saturate(a);
        float3 hot=lerp(float3(.08,.20,.27),float3(1.5,.48,.06),temp);
        float stress=saturate(length(float2(ddx(temp),ddy(temp)))*45.0);
        col=hot*(.26+.72*ndl)+FilmRainbow(temp*2.5+stress)*stress*.42+spec*.68;
    }
    else if(gMode==6)
    {
        float t=saturate(a);
        float rim=saturate(length(float2(ddx(c),ddy(c)))*28.0);
        col=float3(.03,.035,.045)+FilmRainbow(t*3.7+c*1.9)*(.16+.48*rim);
        col+=float3(.88,.92,1.0)*spec*.45+float3(.45,.55,.72)*saturate(c)*.16;
    }
    else if(gMode==7)
    {
        float jam=saturate(a);
        col=lerp(float3(.36,.31,.22),float3(.92,.91,.80),saturate(c+.35));
        col*=.50+.55*ndl;
        col+=lerp(float3(.10,.02,.18),float3(.26,.65,1.0),jam)*jam*.35+spec*.25;
    }
    else if(gMode==8)
    {
        float temp=saturate(a);
        float crust=saturate((.58-temp)*3.2);
        float crack=max(edge,saturate(length(float2(ddx(temp),ddy(temp)))*22.0));
        float3 hot=float3(2.1,.38,.015)*pow(temp,2.4)+float3(.8,.06,0)*pow(temp,5.0);
        col=lerp(hot,float3(.015,.012,.011)+.08*ndl,crust);
        col+=hot*crack*(1-crust*.65)*1.3;
    }
    else if(gMode==9)
    {
        float phi=saturate(c);
        float sparkle=pow(spec,1.5)*phi;
        col=float3(.008,.025,.045)+phi*float3(.22,.70,1.05)*(.34+.68*ndl)+sparkle*1.5;
        col+=FilmRainbow(a*.8+phi*.3)*edge*.14;
    }
    else if(gMode==10)
    {
        float channel=saturate(c);
        float2 e=2.0/gResolution;
        float glow=channel;
        glow+=.35*(gState.SampleLevel(gLinear,saturate(uv+float2(e.x,0)),0).x+gState.SampleLevel(gLinear,saturate(uv-float2(e.x,0)),0).x+
                    gState.SampleLevel(gLinear,saturate(uv+float2(0,e.y)),0).x+gState.SampleLevel(gLinear,saturate(uv-float2(0,e.y)),0).x);
        col=float3(.002,.003,.012)+float3(.12,.34,1.8)*glow*.52+float3(1.2,1.4,2.0)*pow(channel,2.5);
        col*=lerp(1.0,.70,gCalm);
    }
    else
    {
        float h=c;
        float weave=.5+.5*sin(uv.x*gResolution.x*.52)*sin(uv.y*gResolution.y*.48);
        float satin=pow(saturate(dot(n,normalize(float3(.55,-.25,.80)))),22.0);
        float3 base=lerp(float3(.045,.09,.19),float3(.22,.52,.86),.35+.45*weave);
        float3 thread=lerp(float3(.72,.18,.10),float3(1.0,.68,.18),weave);
        col=base*(.42+.55*ndl)+satin*.55;
        col=lerp(col,thread,clock*.78);
    }

    col*=lerp(.70,1.0,vign);
    return float4(Tone(col),1);
}
