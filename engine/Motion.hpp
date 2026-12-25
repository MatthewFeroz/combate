#pragma once
#include "Fight.hpp"
#include <vector>

namespace fl {
void steadyArms(const Ragdoll &motion,const Rig &rig,Pose &pose,const Pose &prior);
void jointLimits(const Fighter &body,const Rig &rig,Pose &pose,const Pose &prior,const Pose &start);
void stopAt(Pose &pose,const Pose &before,float time);
constexpr float jabExtensionBand=.030f;
inline float jabReach(float distance,float span) {
    float spare=span-distance;
    if(std::abs(spare)>=jabExtensionBand) return std::min(distance,span);
    return span-sq(spare+jabExtensionBand)/(4*jabExtensionBand);
}
constexpr float riseTime=1.46f, rollDuration=Doll::sideDuration;
constexpr float bracePlant=.58f,rearPlant=Doll::rearPlant;
inline std::array<float,2> closestFractions(Vec a,Vec b,Vec c,Vec d) {
    Vec u=b-a,v=d-c,w=c-a;
    float uv=dot(u,v),uu=length2(u),vv=length2(v);
    float alpha=sat((dot(w,u)*vv-dot(w,v)*uv)/std::max(1.e-10f,uu*vv-uv*uv));
    float beta=sat((uv*alpha-dot(w,v))/std::max(1.e-10f,vv));
    alpha=sat((dot(w,u)+uv*beta)/std::max(1.e-10f,uu));
    return {alpha,beta};
}
struct StrikeMotion {
    float load=0, turn=0, reach=0, shift=0, recoil=0;
    float pivot=0, lift=0, swing=0, bend=0, fold=0;
    float pelvis=0, counterArm=0, counterHand=0, outside=0, elapsed=0;
};
StrikeMotion strikeMotion(const Fighter &fighter,float age);
struct SasaeStep {
    float age;
    float plant() const {return ramp(0,10,age);}
    float close() const {return ramp(9,Tie::blockFrame,age);}
    float pivot() const {return ramp(6,22,age);}
    float tip() const {return ramp(Tie::blockFrame-1,Tie::sasaeFrames,age);}
    float clear() const {return ramp(21,31,age);}
    Vec catchPoint(const Tie &tie,Vec side,int lead) const {
        Vec from=tie.soles[1-tie.owner][lead]-tie.anchor;
        float depth=std::clamp(dot(from,tie.direction)-.062f,.035f,.104f);
        return tie.anchor+tie.direction*depth-side*.245f;
    }
};
Vec kickAnkle(const Fighter &fighter,const Fighter &other,const StrikeMotion &motion,const Rig &rig,Vec hip,Vec planted,Vec &pole);
Basis shoeAxis(Vec shin,Vec pole,Vec forward);
inline Basis kickDeflection(const Fighter &fighter,float elapsed) {
    Vec shift=fighter.rebound*(elapsed*math::exp(-14*elapsed));
    return align(fighter.contactKnee,fighter.contactKnee+shift);
}
inline Vec softenReach(Vec origin,Vec target,float span,float blend) {
    Vec path=target-origin;
    float start=span-.001f-blend;
    if(length2(path)<=sq(start)) return target;
    return origin+unit(path)*(span-.001f-blend*math::exp((start-length(path))/blend));
}
inline Vec freeAnkle(Vec hip,Vec ankle,const Rig &rig,int side) {
    float span=rig.span(Hip+side,Knee+side)+rig.span(Knee+side,Ankle+side);
    float airborne=ramp(.01f,.12f,ankle.y-rig.bind[Ankle+side].y);
    return mix(ankle,softenReach(hip,ankle,span-.028f,.040f),airborne);
}
inline Vec elbowRoom(Vec shoulder,Vec target,float upper,float lower,Vec direction) {
    float span=std::sqrt(sq(upper)+sq(lower)+2*upper*lower*math::cos(143.f*pi/180));
    Vec reach=target-shoulder;
    if(length2(reach)>sq(span+.026f)) return target;
    float spare=length(reach)-span;
    return target+unit(reach,direction)*(.026f*math::exp((spare-.026f)/.026f)-spare);
}
inline Vec ballPivot(int id) {return id?Vec{0,-.081151f,.148546f}:Vec{0,-.073209f,.137777f};}
inline float forefootCompression(int id,float flex) {
    return id?.00465f*math::sin(1.48f*flex):.00862f*(1-sq(1-flex/1.10f));
}
inline Vec bendToes(Vec point,Vec pivot,Basis bend) {
    return mix(point,pivot+bend*(point-pivot),ramp(-.027f,.020f,point.z-pivot.z));
}
float soleHeight(Basis rotation,const Rig &rig,int foot,float flex=0);
Basis jointFrame(Vec axis,Vec secondary);
void placeWrist(Pose &pose,const Rig &rig,int side,Vec goal,Vec pole);
void guideArm(Pose &pose,const Rig &rig,int side,Vec target,Vec pole,float weight);
void limitWrist(Pose &pose,const Pose &previous,const Rig &rig,int side,float localStep=0);
Vec shoulderSocket(const Pose &pose,const Rig &rig,int side,Vec offset);
void placeClinch(Fight &fight,float age);
bool keyedThrow(Move move);
constexpr bool holdsSleeve(Move move,float age) {return move==ShoulderThrow&&age<21;}
Vec sleeveHold(const Fighter &thrower);
void placeThrow(Fight &fight,float age);
namespace keyed {
using Solids=std::vector<Capsule>;
Vec apart(const Capsule &mine,const Capsule &other,Vec fallback);
Solids fittedTrunk(const Pose &pose,int id);
Solids fittedLegs(const Pose &pose,int id);
std::array<Capsule,3> armLinks(const Pose &pose,int id,int hand);
Solids fittedArm(const Pose &pose,int id,int hand);
Solids fittedRibs(const Pose &pose,int id);
}
float throwOverlap(const Pose &thrower,int throwerId,const Pose &thrown,int thrownId);
std::array<Pose,2> throwPose(const Fight &fight,const Tie &tie,float age,const Pose (&prior)[2]);
void clinchFeet(const Fight &fight,int index,float age,Vec (&feet)[2],Pose &pose);
Vec floorHinge(Vec root,Vec end,Vec hinge,float floor);
void supportHands(Pose &pose,const Rig &rig);
void planRise(Fighter &fighter,Vec opponent);
void planRoll(Fighter &fighter,Vec opponent);
void clearMat(Pose &pose,const Rig &rig,const Fighter &fighter);
Pose risePose(const Fighter &fighter,const Rig &rig,const Pose &guard);
Pose fallenPose(const Fighter &fighter,const Rig &rig,const Fighter &other,const Pose *standing=nullptr);
}
