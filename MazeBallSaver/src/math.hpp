#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mb {
constexpr float kPi = 3.14159265358979323846f;

struct Vec2 {
    float x{}, y{};
    Vec2() = default;
    Vec2(float X, float Y) : x(X), y(Y) {}
    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    Vec2 operator/(float s) const { return {x / s, y / s}; }
    Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
};
inline float dot(Vec2 a, Vec2 b) { return a.x*b.x + a.y*b.y; }
inline float lengthSq(Vec2 v) { return dot(v,v); }
inline float length(Vec2 v) { return std::sqrt(lengthSq(v)); }
inline Vec2 normalize(Vec2 v) { const float l=length(v); return l>1e-8f ? v/l : Vec2{}; }

struct Vec3 {
    float x{}, y{}, z{};
    Vec3() = default;
    Vec3(float X, float Y, float Z) : x(X), y(Y), z(Z) {}
    Vec3 operator+(const Vec3& o) const { return {x+o.x,y+o.y,z+o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x-o.x,y-o.y,z-o.z}; }
    Vec3 operator-() const { return {-x,-y,-z}; }
    Vec3 operator*(float s) const { return {x*s,y*s,z*s}; }
    Vec3 operator/(float s) const { return {x/s,y/s,z/s}; }
    Vec3& operator+=(const Vec3& o) { x+=o.x;y+=o.y;z+=o.z;return *this; }
    Vec3& operator-=(const Vec3& o) { x-=o.x;y-=o.y;z-=o.z;return *this; }
    Vec3& operator*=(float s) { x*=s;y*=s;z*=s;return *this; }
};
inline float dot(Vec3 a, Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec3 cross(Vec3 a, Vec3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float lengthSq(Vec3 v){return dot(v,v);}
inline float length(Vec3 v){return std::sqrt(lengthSq(v));}
inline Vec3 normalize(Vec3 v){const float l=length(v); return l>1e-8f?v/l:Vec3{};}
inline Vec3 clampLength(Vec3 v,float maxLen){const float l2=lengthSq(v); if(l2<=maxLen*maxLen) return v; const float inv=maxLen/std::sqrt(l2); return v*inv;}
inline bool finite(Vec3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
inline float clampf(float v,float a,float b){return std::max(a,std::min(b,v));}
inline float saturate(float v){return clampf(v,0.f,1.f);}
inline float smoothstep(float a,float b,float x){const float t=saturate((x-a)/(b-a));return t*t*(3.f-2.f*t);}

struct Quat {
    float w{1}, x{}, y{}, z{};
    Quat()=default;
    Quat(float W,float X,float Y,float Z):w(W),x(X),y(Y),z(Z){}
};
inline Quat qmul(Quat a,Quat b){
    return {a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z,
            a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
            a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
            a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w};
}
inline Quat qnormalize(Quat q){
    const float l=std::sqrt(q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z);
    if(!(l>1e-8f)||!std::isfinite(l)) return {};
    const float s=1.f/l; return {q.w*s,q.x*s,q.y*s,q.z*s};
}
inline Quat qfromAngularVelocity(Vec3 omega,float dt){
    const float a=length(omega)*dt;
    if(a<1e-7f) return qnormalize({1.f,0.5f*omega.x*dt,0.5f*omega.y*dt,0.5f*omega.z*dt});
    const Vec3 n=normalize(omega); const float h=0.5f*a, s=std::sin(h);
    return {std::cos(h),n.x*s,n.y*s,n.z*s};
}

struct Aabb { Vec3 min{}, max{}; };

inline uint64_t splitmix64(uint64_t& x){
    uint64_t z=(x+=0x9E3779B97F4A7C15ull);
    z=(z^(z>>30))*0xBF58476D1CE4E5B9ull;
    z=(z^(z>>27))*0x94D049BB133111EBull;
    return z^(z>>31);
}
class Rng {
    uint64_t s_;
public:
    explicit Rng(uint64_t seed):s_(seed?seed:0x9e3779b97f4a7c15ull){}
    uint32_t u32(){return static_cast<uint32_t>(splitmix64(s_)>>32);}
    float unit(){return (u32()>>8)*(1.0f/16777216.0f);}
    int range(int lo,int hi){return lo + int(u32()%uint32_t(hi-lo+1));}
    float range(float lo,float hi){return lo+(hi-lo)*unit();}
};
}
