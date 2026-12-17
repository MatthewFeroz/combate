#pragma once
#include "Fight.hpp"

namespace fl {
void stopAt(Pose &pose,const Pose &before,float time);
constexpr float jabExtensionBand=.030f;
inline float jabReach(float distance,float span) {
    float spare=span-distance;
    if(std::abs(spare)>=jabExtensionBand) return std::min(distance,span);
    return span-sq(spare+jabExtensionBand)/(4*jabExtensionBand);
}
constexpr float riseTime=1.46f, rollDuration=.49f;
constexpr float bracePlant=.58f,rearPlant=.97f;
struct StrikeMotion {
    float load=0, turn=0, reach=0, shift=0, recoil=0;
    float pivot=0, lift=0, swing=0, bend=0, fold=0;
    float pelvis=0, counterArm=0, counterHand=0, outside=0;
};
StrikeMotion strikeMotion(const Fighter &fighter,float age);
Vec kickAnkle(const Fighter &fighter,const Fighter &other,const StrikeMotion &motion,const Rig &rig,Vec hip,Vec planted,Vec &pole);
Basis shoeAxis(Vec shin,Vec pole,Vec forward);
inline Vec softenReach(Vec origin,Vec target,float span,float blend) {
    Vec path=target-origin;
    float start=span-.001f-blend;
    if(length2(path)<=sq(start)) return target;
    return origin+unit(path)*(span-.001f-blend*std::exp((start-length(path))/blend));
}
inline Vec freeAnkle(Vec hip,Vec ankle,const Rig &rig,int side) {
    float span=rig.span(Hip+side,Knee+side)+rig.span(Knee+side,Ankle+side);
    float airborne=ramp(.01f,.12f,ankle.y-rig.bind[Ankle+side].y);
    return mix(ankle,softenReach(hip,ankle,span-.028f,.040f),airborne);
}
inline Vec elbowRoom(Vec shoulder,Vec target,float upper,float lower,Vec direction) {
    float span=std::sqrt(sq(upper)+sq(lower)+2*upper*lower*std::cos(143.f*pi/180));
    Vec reach=target-shoulder;
    if(length2(reach)>sq(span+.026f)) return target;
    float spare=length(reach)-span;
    return target+unit(reach,direction)*(.026f*std::exp((spare-.026f)/.026f)-spare);
}
inline Vec ballPivot(int id) {return id?Vec{0,-.081151f,.148546f}:Vec{0,-.073209f,.137777f};}
inline float forefootCompression(int id,float flex) {
    return id?.00465f*std::sin(1.48f*flex):.00862f*(1-sq(1-flex/1.10f));
}
inline Vec bendToes(Vec point,Vec pivot,Basis bend) {
    return mix(point,pivot+bend*(point-pivot),ramp(-.027f,.020f,point.z-pivot.z));
}
float soleHeight(Basis rotation,const Rig &rig,int foot,float flex=0);
Basis jointFrame(Vec axis,Vec secondary);
void placeWrist(Pose &pose,const Rig &rig,int side,Vec goal,Vec pole);
void guideArm(Pose &pose,const Rig &rig,int side,Vec target,Vec pole,float weight);
void limitWrist(Pose &pose,const Pose &previous,const Rig &rig,int side);
Vec shoulderSocket(const Pose &pose,const Rig &rig,int side,Vec offset);
void placeClinch(Fight &fight,float age);
void clinchFeet(const Fight &fight,int index,float age,Vec (&feet)[2],Pose &pose);
Pose fallenPose(const Fighter &fighter,const Rig &rig,const Pose *standing=nullptr);
}
