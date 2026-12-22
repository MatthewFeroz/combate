#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace fl {
constexpr float pi = 3.14159265359f;
inline float sat(float value) { return std::clamp(value, 0.f, 1.f); }
inline float ease(float value) { value = sat(value); return value * value * (3 - 2 * value); }
inline float ramp(float low, float high, float value) { return ease((value - low) / (high - low)); }
inline float sq(float value) { return value * value; }
template<class Type> inline Type mix(Type begin, Type end, float amount) { return begin + (end - begin) * amount; }

struct Vec {
    float x = 0, y = 0, z = 0;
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
inline Vec limit(Vec axis, float size) {
    float l2 = length2(axis);
    if (l2 <= size * size) return axis;
    float len = std::sqrt(l2);
    return (len > .00001f ? axis / len : right) * size;
}
inline Vec flat(Vec axis) { return {axis.x,0,axis.z}; }
inline Vec closest(Vec point, Vec start, Vec end) {
    Vec line = end-start;
    return start + line*sat(dot(point-start,line) / std::max(length2(line),.000001f));
}
struct Basis {
    Vec x=right,y=up,z=front;
    Vec operator*(Vec value) const { return x*value.x+y*value.y+z*value.z; }
    Basis operator*(Basis other) const { return {*this*other.x,*this*other.y,*this*other.z}; }
    Basis inverse() const { return {{x.x,y.x,z.x},{x.y,y.y,z.y},{x.z,y.z,z.z}}; }
};
inline Basis yaw(float angle) {
    float cosine=std::cos(angle), sine=std::sin(angle);
    return {{cosine,0,-sine},up,{sine,0,cosine}};
}
inline Basis pitch(float angle) {
    float cosine=std::cos(angle), sine=std::sin(angle);
    return {right,{0,cosine,sine},{0,-sine,cosine}};
}
inline Basis roll(float angle) {
    float cosine=std::cos(angle), sine=std::sin(angle);
    return {{cosine,sine,0},{-sine,cosine,0},front};
}
inline Basis facing(Vec forward) { return {cross(up,forward),up,forward}; }
inline Basis turnAround(Vec axis,float angle) {
    float cosine=std::cos(angle),sine=std::sin(angle);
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
    Vec diff=target-root;
    float dist=length(diff);
    Vec axis=dist>.00001f?diff/dist:-up;
    float reach=std::clamp(dist,std::abs(nearLen-farLen)+.001f,nearLen+farLen-.0003f);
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
    float angle=2*std::asin(travel/(2*radius));
    if(dot(cross(prior,toward),axis)<0) angle=-angle;
    return center+turnAround(axis,angle)*prior*radius;
}
}
