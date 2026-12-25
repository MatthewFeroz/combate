#pragma once
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

namespace fl {
constexpr float pi = 3.14159265359f;
inline float sat(float value) { return std::clamp(value, 0.f, 1.f); }
inline float ease(float value) { value = sat(value); return value * value * (3 - 2 * value); }
inline float ramp(float low, float high, float value) { return ease((value - low) / (high - low)); }
inline float sq(float value) { return value * value; }
template<class Type> inline Type mix(Type begin, Type end, float amount) { return begin + (end - begin) * amount; }

namespace math {
constexpr double nearest=0x1.8p52;
struct Turn {
    double sine,cosine;
    unsigned quarter;
};
inline Turn reduce(float angle) {
    double shifted=angle*.63661977236758134+nearest,quarters=shifted-nearest;
    double r=(angle-quarters*0x1.921fb544p0)-quarters*0x1.0b4611a626331p-34,s=r*r;
    double sine=r+r*s*(-1./6+s*(1./120+s*(-1./5040+s*(1./362880+s*(-1./39916800)))));
    double cosine=1+s*(-1./2+s*(1./24+s*(-1./720+s*(1./40320+s*(-1./3628800)))));
    return {sine,cosine,unsigned(std::bit_cast<uint64_t>(shifted)&3)};
}
inline float sin(float angle) {
    Turn turn=reduce(angle);
    double value=turn.quarter&1?turn.cosine:turn.sine;
    return float(turn.quarter&2?-value:value);
}
inline float cos(float angle) {
    Turn turn=reduce(angle);
    double value=turn.quarter&1?turn.sine:turn.cosine;
    return float((turn.quarter+1)&2?-value:value);
}
inline float tan(float angle) {
    Turn turn=reduce(angle);
    return float(turn.quarter&1?-turn.cosine/turn.sine:turn.sine/turn.cosine);
}
inline double arc(double y,double x) {
    double rise=std::abs(y),run=std::abs(x),high=std::max(rise,run);
    if(std::isnan(rise+run)) return rise+run;
    double slope=high>0?std::min(rise,run)/high:0,base=0;
    if(slope>.26794919243112270) {
        slope=(slope*1.7320508075688773-1)/(slope+1.7320508075688773);
        base=.52359877559829887;
    }
    double s=slope*slope;
    double angle=base+(slope+slope*s*(-1./3+s*(1./5+s*(-1./7+s*(1./9+s*(-1./11+s*(1./13+s*(-1./15))))))));
    if(rise>run) angle=1.5707963267948966-angle;
    if(std::signbit(x)) angle=3.1415926535897932-angle;
    return std::copysign(angle,y);
}
inline float atan2(float y,float x) { return float(arc(y,x)); }
inline float asin(float sine) {
    return float(arc(sine,std::sqrt((1-double(sine))*(1+double(sine)))));
}
inline float acos(float cosine) {
    return float(arc(std::sqrt((1-double(cosine))*(1+double(cosine))),cosine));
}
inline float exp(float power) {
    if(power<-104) return 0;
    if(power>89) return INFINITY;
    double shifted=power*1.4426950408889634+nearest,doublings=shifted-nearest;
    double r=(power-doublings*0x1.62e42feep-1)-doublings*0x1.a39ef35793c76p-33;
    double value=1+r*(1+r*(1./2+r*(1./6+r*(1./24+r*(1./120+r*(1./720+r*(1./5040+r*(1./40320))))))));
    return float(value*std::bit_cast<double>((std::bit_cast<uint64_t>(shifted)+1023)<<52));
}
inline float cbrt(float volume) {
    if(volume==0) return volume;
    double size=std::abs(double(volume));
    double root=std::bit_cast<double>(std::bit_cast<uint64_t>(size)/3+0x2a9f7893782da1ceULL);
    for(int pass=0;pass<4;pass++) root-=(root-size/(root*root))/3;
    return float(std::copysign(root,volume));
}
}

struct Vec {
    float x = 0, y = 0, z = 0;
    constexpr bool operator==(const Vec &) const = default;
    constexpr Vec operator+(Vec other) const { return {x + other.x, y + other.y, z + other.z}; }
    constexpr Vec operator-(Vec other) const { return {x - other.x, y - other.y, z - other.z}; }
    constexpr Vec operator-() const { return {-x,-y,-z}; }
    constexpr Vec operator*(float scalar) const { return {x*scalar,y*scalar,z*scalar}; }
    constexpr Vec operator/(float scalar) const { return *this * (1.f/scalar); }
    Vec& operator+=(Vec other) { return *this = *this + other; }
    Vec& operator-=(Vec other) { return *this = *this - other; }
    Vec& operator*=(float scalar) { return *this = *this * scalar; }
};
constexpr Vec up{0,1,0}, right{1,0,0}, front{0,0,1};
inline float dot(Vec first, Vec second) { return first.x*second.x+first.y*second.y+first.z*second.z; }
inline Vec cross(Vec first, Vec second) { return {first.y*second.z-first.z*second.y,first.z*second.x-first.x*second.z,first.x*second.y-first.y*second.x}; }
inline float length2(Vec axis) { return dot(axis,axis); }
inline float length(Vec axis) { return std::sqrt(length2(axis)); }
inline Vec unit(Vec axis, Vec fallback = right) { float size = length(axis); return size > .00001f ? axis/size : fallback; }
inline Vec limit(Vec axis, float size) { return length2(axis) > size*size ? unit(axis)*size : axis; }
inline Vec flat(Vec axis) { return {axis.x,0,axis.z}; }
inline Vec closest(Vec point, Vec start, Vec end) {
    Vec line = end-start;
    return start + line*sat(dot(point-start,line) / std::max(length2(line),.000001f));
}
struct Basis {
    Vec x=right,y=up,z=front;
    bool operator==(const Basis &) const = default;
    Vec operator*(Vec value) const { return x*value.x+y*value.y+z*value.z; }
    Basis operator*(Basis other) const { return {*this*other.x,*this*other.y,*this*other.z}; }
    Basis inverse() const { return {{x.x,y.x,z.x},{x.y,y.y,z.y},{x.z,y.z,z.z}}; }
};
inline Basis yaw(float angle) {
    float cosine=math::cos(angle), sine=math::sin(angle);
    return {{cosine,0,-sine},up,{sine,0,cosine}};
}
inline Basis pitch(float angle) {
    float cosine=math::cos(angle), sine=math::sin(angle);
    return {right,{0,cosine,sine},{0,-sine,cosine}};
}
inline Basis roll(float angle) {
    float cosine=math::cos(angle), sine=math::sin(angle);
    return {{cosine,sine,0},{-sine,cosine,0},front};
}
inline Basis facing(Vec forward) { return {cross(up,forward),up,forward}; }
inline Basis turnAround(Vec axis,float angle) {
    float cosine=math::cos(angle),sine=math::sin(angle);
    auto rotate=[&](Vec value){return value*cosine+cross(axis,value)*sine+axis*(dot(axis,value)*(1-cosine));};
    return {rotate(right),rotate(up),rotate(front)};
}
inline Basis blendBasis(Basis first,Basis second,float fraction) {
    Vec vertical=unit(mix(first.y,second.y,fraction),second.y);
    Vec lateral=unit(cross(vertical,mix(first.z,second.z,fraction)),second.x);
    return {lateral,vertical,cross(lateral,vertical)};
}
inline Basis align(Vec from, Vec to) {
    from=unit(from); to=unit(to);
    Vec axis=cross(from,to);
    float cosine=dot(from,to);
    if (cosine < -.9999f) {
        axis=unit(cross(from,std::abs(from.y)>.9f ? right : up));
        return {axis*(2*axis.x)-right,axis*(2*axis.y)-up,axis*(2*axis.z)-front};
    }
    auto rotate=[&](Vec value){return value*cosine + cross(axis,value) + axis*(dot(axis,value)/(1+cosine));};
    return {rotate(right),rotate(up),rotate(front)};
}
inline Vec jointIK(Vec root, Vec &target, Vec pole, float nearLen, float farLen) {
    Vec axis=unit(target-root,-up);
    float reach=std::clamp(length(target-root),std::abs(nearLen-farLen)+.001f,nearLen+farLen-.0003f);
    target=root+axis*reach;
    float projection=(sq(nearLen)-sq(farLen)+sq(reach))/(2*reach);
    Vec normal=pole-axis*dot(pole,axis);
    if(length2(normal)<1.e-8f) normal=cross(axis,std::abs(axis.y)>.9f?right:up);
    return root+axis*projection+unit(normal)*std::sqrt(std::max(0.f,sq(nearLen)-sq(projection)));
}
inline Vec followHinge(Vec origin,Vec end,Vec desired,Vec previous,float travel) {
    if(length2(desired-previous)<=sq(travel)) return desired;
    Vec axis=unit(end-origin);
    Vec center=origin+axis*dot(desired-origin,axis);
    float radius=length(desired-center);
    if(radius<=travel*.5f) return desired;
    Vec toward=unit(desired-center);
    Vec prior=unit(previous-center-axis*dot(previous-center,axis),toward);
    if(length2(toward-prior)*sq(radius)<=sq(travel)) return desired;
    float angle=2*math::asin(travel/(2*radius));
    if(dot(cross(prior,toward),axis)<0) angle=-angle;
    return center+turnAround(axis,angle)*prior*radius;
}
}
