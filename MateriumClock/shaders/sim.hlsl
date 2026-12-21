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

Texture2D<float4> gIn : register(t0);
RWTexture2D<float4> gOut : register(u0);

static const float PI = 3.14159265358979323846;

int2 ClampCell(int2 p)
{
    int2 hi = int2(gResolution) - 1;
    return clamp(p, int2(0,0), hi);
}

float4 Cell(int2 p)
{
    return gIn.Load(int3(ClampCell(p), 0));
}

float4 SampleBilinear(float2 uv)
{
    float2 p = saturate(uv) * (gResolution - 1.0);
    int2 i = int2(floor(p));
    float2 f = frac(p);
    float4 a = Cell(i);
    float4 b = Cell(i + int2(1,0));
    float4 c = Cell(i + int2(0,1));
    float4 d = Cell(i + int2(1,1));
    return lerp(lerp(a,b,f.x), lerp(c,d,f.x), f.y);
}

float LapX(int2 p)
{
    float c = Cell(p).x;
    return Cell(p+int2(1,0)).x + Cell(p-int2(1,0)).x + Cell(p+int2(0,1)).x + Cell(p-int2(0,1)).x - 4.0*c;
}

float LapY(int2 p)
{
    float c = Cell(p).y;
    return Cell(p+int2(1,0)).y + Cell(p-int2(1,0)).y + Cell(p+int2(0,1)).y + Cell(p-int2(0,1)).y - 4.0*c;
}

float2 GradX(int2 p)
{
    return 0.5 * float2(Cell(p+int2(1,0)).x - Cell(p-int2(1,0)).x,
                        Cell(p+int2(0,1)).x - Cell(p-int2(0,1)).x);
}

float2 GradY(int2 p)
{
    return 0.5 * float2(Cell(p+int2(1,0)).y - Cell(p-int2(1,0)).y,
                        Cell(p+int2(0,1)).y - Cell(p-int2(0,1)).y);
}

float Hash21(float2 p)
{
    p = frac(p * float2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return frac(p.x * p.y);
}

bool SegOn(uint d, uint s)
{
    // segment order: top, upper-right, lower-right, bottom, lower-left, upper-left, middle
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

float BoxMask(float2 p, float2 c, float2 h, float feather)
{
    float2 q = abs(p-c)-h;
    float d = length(max(q,0.0)) + min(max(q.x,q.y),0.0);
    return 1.0 - smoothstep(0.0, feather, d);
}

float DigitMask(float2 uv, float cx, uint digit)
{
    float2 p = uv - float2(cx, 0.50);
    const float w = 0.028;
    const float h = 0.0065;
    const float fy = 0.076;
    const float fx = 0.026;
    const float f = 0.005;
    float m = 0.0;
    if (SegOn(digit,0)) m = max(m, BoxMask(p,float2(0,-fy),float2(w,h),f));
    if (SegOn(digit,6)) m = max(m, BoxMask(p,float2(0,0),float2(w,h),f));
    if (SegOn(digit,3)) m = max(m, BoxMask(p,float2(0,fy),float2(w,h),f));
    if (SegOn(digit,5)) m = max(m, BoxMask(p,float2(-fx,-fy*0.50),float2(h,fy*0.43),f));
    if (SegOn(digit,1)) m = max(m, BoxMask(p,float2(fx,-fy*0.50),float2(h,fy*0.43),f));
    if (SegOn(digit,4)) m = max(m, BoxMask(p,float2(-fx,fy*0.50),float2(h,fy*0.43),f));
    if (SegOn(digit,2)) m = max(m, BoxMask(p,float2(fx,fy*0.50),float2(h,fy*0.43),f));
    return m;
}

float ColonMask(float2 uv, float cx)
{
    float2 d0 = uv-float2(cx,0.465);
    float2 d1 = uv-float2(cx,0.535);
    float r = 0.0085;
    return max(1.0-smoothstep(r,r+0.004,length(d0)),1.0-smoothstep(r,r+0.004,length(d1)));
}

float ClockMask(float2 uv)
{
    uint h0 = gHour / 10;
    uint h1 = gHour % 10;
    uint m0 = gMinute / 10;
    uint m1 = gMinute % 10;
    uint s0 = gSecond / 10;
    uint s1 = gSecond % 10;
    float v = 0.0;
    v = max(v, DigitMask(uv, 0.235, h0));
    v = max(v, DigitMask(uv, 0.315, h1));
    v = max(v, ColonMask(uv, 0.385));
    v = max(v, DigitMask(uv, 0.455, m0));
    v = max(v, DigitMask(uv, 0.535, m1));
    v = max(v, ColonMask(uv, 0.605));
    v = max(v, DigitMask(uv, 0.675, s0));
    v = max(v, DigitMask(uv, 0.755, s1));
    return v;
}

float ClockMaskOffset(float2 uv, float2 duv)
{
    return ClockMask(saturate(uv + duv));
}

float MagneticB2(float2 uv)
{
    float b = 0.0;
    [unroll] for (int i=0;i<3;i++)
    {
        float a = gTime*(0.21+0.07*i) + 2.0943951*i;
        float2 p = float2(0.5,0.5) + float2(cos(a),sin(a))*float2(0.30,0.22);
        float2 d = uv-p;
        b += 0.0065 / (dot(d,d)+0.0025);
    }
    float clock = ClockMask(uv);
    b += 2.2*clock;
    return b*b;
}

float MuFerro(int2 p)
{
    float c = Cell(p).x;
    float lap = LapX(p);
    float2 uv = (float2(p)+0.5)/gResolution;
    float local = c*(1.0-c)*(1.0-2.0*c);
    return local - 0.72*lap - 0.065*MagneticB2(uv);
}

float LapMuFerro(int2 p)
{
    float c = MuFerro(p);
    return MuFerro(p+int2(1,0))+MuFerro(p-int2(1,0))+MuFerro(p+int2(0,1))+MuFerro(p-int2(0,1))-4.0*c;
}

float2 MagneticGradient(float2 uv)
{
    float2 e = 1.0/gResolution;
    return 0.5*float2(MagneticB2(uv+float2(e.x,0))-MagneticB2(uv-float2(e.x,0)),
                      MagneticB2(uv+float2(0,e.y))-MagneticB2(uv-float2(0,e.y)));
}

float EdgeMask(float2 uv)
{
    float2 e = 1.5/gResolution;
    float c = ClockMask(uv);
    float gx = ClockMaskOffset(uv,float2(e.x,0))-ClockMaskOffset(uv,float2(-e.x,0));
    float gy = ClockMaskOffset(uv,float2(0,e.y))-ClockMaskOffset(uv,float2(0,-e.y));
    return saturate(length(float2(gx,gy))*1.6 + c*0.15);
}

[numthreads(8,8,1)]
void InitCS(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= (uint)gResolution.x || id.y >= (uint)gResolution.y) return;
    float2 uv = (float2(id.xy)+0.5)/gResolution;
    float2 p = uv-0.5;
    float radial = exp(-dot(p,p)*7.0);
    float stripe = 0.5 + 0.5*cos(uv.x*13.0 + uv.y*7.0);
    float clock = ClockMask(uv);
    float4 q = float4(0,0,0,0);
    if (gMode == 0) { q.x = saturate(0.50 + 0.28*cos(uv.x*7.0)*cos(uv.y*5.0) + 0.20*radial); q.y=0.15; }
    else if (gMode == 1) { q.x = saturate(0.12 + 0.88*radial); q.y = 0.02; }
    else if (gMode == 2) { q.x = saturate(0.05 + 0.50*smoothstep(0.72,0.15,uv.y)*radial); q.y = 0.78; }
    else if (gMode == 3) { q.x = saturate(0.68 + 0.08*cos(uv.x*18.0)); q.y = 0.18; }
    else if (gMode == 4) { q.x = 0.38 + 0.06*radial; q.y = 0.0; }
    else if (gMode == 5) { q.x = 0.58 + 0.18*radial; q.y = 0.94 - 0.12*uv.y; }
    else if (gMode == 6) { q.x = saturate(0.48 + 0.24*cos(uv.x*17.0)*cos(uv.y*13.0)); q.y = 0.70 + 0.18*stripe; }
    else if (gMode == 7) { q.x = 0.42 + 0.03*cos(uv.x*9.0); q.y = 0.0; }
    else if (gMode == 8) { q.x = 0.66 + 0.12*radial; q.y = 0.82 - 0.34*uv.y; }
    else if (gMode == 9) { q.x = clock*0.80; q.y = 0.82*(1.0-q.x); }
    else if (gMode == 10) { q.x = 0.0; q.y = lerp(0.08,0.95,clock); }
    else { q.x = 0.50 + 0.03*cos(uv.x*2.0*PI)*cos(uv.y*2.0*PI); q.y = 0.0; }
    gOut[id.xy] = q;
}

[numthreads(8,8,1)]
void SimCS(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= (uint)gResolution.x || id.y >= (uint)gResolution.y) return;
    int2 ip = int2(id.xy);
    float2 uv = (float2(id.xy)+0.5)/gResolution;
    float4 s0 = Cell(ip);
    float2 v0 = s0.zw;
    float2 back = uv - v0 * gDt * 0.055;
    float4 q = SampleBilinear(back);
    float c = q.x;
    float a = q.y;
    float2 v = q.zw;
    float lapC = LapX(ip);
    float lapA = LapY(ip);
    float2 gradC = GradX(ip);
    float clock = ClockMask(uv);
    float edge = EdgeMask(uv);
    float calm = lerp(1.0,0.46,saturate(gCalm));

    if (gMode == 0)
    {
        float2 gradB = MagneticGradient(uv);
        v += gDt * (0.32*gradB - 1.8*v - 0.08*gradC) * calm;
        c += gDt * 0.52 * LapMuFerro(ip);
        c += gDt * 0.018 * (clock-c);
        a = saturate(0.96*a + 0.04*saturate(length(gradB)*8.0));
    }
    else if (gMode == 1)
    {
        float oxide = saturate(a);
        float mobility = 1.0/(1.0+10.0*oxide);
        float2 e = 1.0/gResolution;
        float2 gradClock = 0.5*float2(ClockMaskOffset(uv,float2(e.x,0))-ClockMaskOffset(uv,float2(-e.x,0)),
                                      ClockMaskOffset(uv,float2(0,e.y))-ClockMaskOffset(uv,float2(0,-e.y)));
        v += gDt * (2.1*gradClock*mobility - (2.8+8.0*oxide)*v - 0.22*gradC);
        c += gDt * mobility * (0.42*lapC + 1.25*(clock-c)*clock);
        float interfaceAmt = saturate(length(gradC)*6.0);
        a += gDt*(0.13*interfaceAmt*(1.0-a)-0.012*a);
    }
    else if (gMode == 2)
    {
        float temp = saturate(a);
        float eta = exp(3.2*(1.0-temp));
        float scan = smoothstep(-0.02,0.02,0.5+0.46*sin(gTime*0.33)-uv.x);
        float nozzle = clock * scan;
        c += gDt*(0.80*nozzle - 0.045*c + 0.08*lapC/eta);
        v.y += gDt*(0.36 - 0.12*gradC.y);
        v.x += gDt*(0.18*lapC - 0.12*gradC.x);
        v *= exp(-gDt*(0.8+0.55*eta));
        a += gDt*(0.07*(0.56-a) + 0.035*lapA);
    }
    else if (gMode == 3)
    {
        float2 slope = gradC * float2(gResolution.x/gResolution.y,1.0);
        float sl = length(slope);
        const float tanPhi = 0.62;
        float excess = max(0.0,sl-tanPhi);
        c += gDt*(2.2*excess*lapC - 0.38*clock + 0.20*edge);
        a += gDt*(0.90*clock*(1.0-a)-0.05*a + 0.06*lapA);
        v = float2(0,0);
    }
    else if (gMode == 4)
    {
        float u = c;
        float vel = a;
        float target = 0.34 + 0.34*clock;
        float stiffness = 24.0;
        float damping = 5.2;
        float acc = stiffness*(target-u) + 8.0*lapC - damping*vel + gSecondPulse*clock*7.0*calm;
        vel += gDt*acc;
        u += gDt*vel;
        c = u; a = vel;
        v = float2(0,0);
    }
    else if (gMode == 5)
    {
        float temp = saturate(a);
        float viscosity = exp(5.5*(0.72-temp));
        float mobility = 1.0/(1.0+viscosity);
        float2 buoy = float2(0,-0.22*(temp-0.45));
        v += gDt*(buoy - (1.0+2.8*viscosity)*v - 0.08*gradC);
        c += gDt*(0.15*mobility*lapC - 0.38*clock + 0.24*edge);
        a += gDt*(0.10*lapA - 0.055*(a-0.28) + 0.18*edge*(0.9-a));
    }
    else if (gMode == 6)
    {
        float local = c*(1.0-c)*(1.0-2.0*c);
        c += gDt*(0.50*lapC - 0.34*local + 0.44*(clock-0.5)*edge);
        a += gDt*(0.085*lapA - 0.13*(uv.y-0.25) - 0.025*(a-0.52));
        a = saturate(a);
        v = float2(0,0);
    }
    else if (gMode == 7)
    {
        float drive = sin(gTime*2.0*PI*7.0)*clock*calm;
        float shear = length(gradC)*10.0 + length(v)*4.0;
        float jam = saturate((shear-0.40)*2.8);
        float visc = lerp(0.75,9.0,jam);
        v += gDt*float2(-2.2*gradC.x, -2.2*gradC.y + 2.6*drive);
        v *= exp(-gDt*visc);
        c += gDt*(0.13*lapC + 0.52*drive - 0.15*(c-0.42));
        a = lerp(a,jam,saturate(gDt*6.0));
    }
    else if (gMode == 8)
    {
        float temp = saturate(a);
        float crust = saturate((0.55-temp)*4.0);
        float mobility = 1.0/(1.0+30.0*crust);
        v += gDt*(float2(0,-0.20*(temp-0.5)) - (1.4+12.0*crust)*v - 0.10*gradC);
        c += gDt*mobility*(0.18*lapC - 0.08*(c-0.60));
        a += gDt*(0.10*lapA - 0.045*(a-0.24) + 0.75*edge*(1.0-a)*calm);
    }
    else if (gMode == 9)
    {
        float phi = saturate(c);
        float sup = saturate(a);
        float2 gr = gradC;
        float theta = atan2(gr.y,gr.x);
        float anis = 1.0 + 0.28*cos(6.0*theta);
        float reaction = phi*(1.0-phi)*(phi-0.46 + 0.70*sup);
        float seed = clock*(1.0-phi);
        float dphi = 0.72*anis*anis*lapC + 2.8*reaction + 0.80*seed;
        phi += gDt*dphi;
        sup += gDt*(0.22*lapA - 0.44*max(dphi,0.0));
        c = saturate(phi); a = saturate(sup); v = float2(0,0);
    }
    else if (gMode == 10)
    {
        float potential = a;
        float avgP = 0.25*(Cell(ip+int2(1,0)).y+Cell(ip-int2(1,0)).y+Cell(ip+int2(0,1)).y+Cell(ip-int2(0,1)).y);
        float target = lerp(0.04,1.0,clock);
        potential = lerp(avgP,target,saturate(clock*0.24 + 0.015));
        float2 gp = GradY(ip);
        float E = length(gp)*18.0;
        float deterministic = Hash21(float2(id.xy)*0.073 + floor(gTime*24.0));
        float growth = smoothstep(0.52,1.25,E) * (0.42+0.58*deterministic) * (1.0-c);
        growth *= saturate(0.22 + 1.8*clock + 0.8*edge);
        c = saturate(c + gDt*3.2*growth*calm - gDt*0.08*c);
        a = saturate(potential);
        v = float2(0,0);
    }
    else
    {
        float h = c;
        float vel = a;
        // Divergence-free analytic wind from stream function psi = sin(2pi x + wt) sin(2pi y).
        float wx = 2.0*PI*cos(2.0*PI*uv.y)*sin(2.0*PI*uv.x+gTime*0.42);
        float wy = -2.0*PI*cos(2.0*PI*uv.x+gTime*0.42)*sin(2.0*PI*uv.y);
        float embroidered = clock;
        float stiffness = lerp(8.5,21.0,embroidered);
        float acc = stiffness*lapC - 2.7*vel + 0.013*(wx+wy)*calm;
        vel += gDt*acc;
        h += gDt*vel;
        c = h; a = vel; v = float2(0,0);
    }

    c = clamp(c,-0.20,1.20);
    a = clamp(a,-1.50,1.50);
    v = clamp(v,float2(-2.0,-2.0),float2(2.0,2.0));
    gOut[id.xy] = float4(c,a,v);
}
