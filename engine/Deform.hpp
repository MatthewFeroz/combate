#pragma once
#include "Fight.hpp"

namespace fl {
struct SkinJoint {
    Basis rotation;
    Vec translation;
    Vec place(Vec point) const { return rotation*point+translation; }
};
using Fingers=std::array<SkinJoint,handSegments>;
inline int wristIndex(int hand) {return hand?42:78;}
inline Fingers articulate(const Rig &rig,const Pose &pose,int hand) {
    int wrist=Wrist+hand*sideStride,base=wristIndex(hand);
    const Basis &rotation=pose.rotation[wrist];
    SkinJoint palm{rotation,pose.at[wrist]-rotation*rig.skeleton[base]};
    Fingers fingers;
    for(int part=0;part<handSegments;part++) {
        bool start=part==0||part==5||part==9||part==13||part==17;
        const auto &parent=start?palm:fingers[part-1];
        Vec bind=rig.skeleton[base+1+part];
        Vec bend=rig.curl[hand][part];
        float angle=length(bend);
        Basis axes=parent.rotation;
        if(angle>.0001f) axes=axes*turnAround(bend/angle,angle*pose.curl(hand,std::clamp((part-1)/4,0,4)));
        fingers[part]={axes,parent.place(bind)-axes*bind};
    }
    return fingers;
}
using Palette=std::array<SkinJoint,skinCount>;
Palette deform(const Rig &rig,const Pose &pose);
struct SkinTransform {
    Vec spin;
    float scalar=0;
    Vec dual;
    float offset=0;
};
SkinTransform dualQuaternion(const SkinJoint &joint);
inline Basis partialRotation(Basis offset,float amount) {
    auto turn=dualQuaternion({offset,{}});
    if(turn.scalar<0) turn.spin=-turn.spin;
    float angle=2*math::atan2(length(turn.spin),std::abs(turn.scalar));
    return turnAround(unit(turn.spin),angle*amount);
}
inline float turnBetween(Basis from,Basis to) {
    return math::acos(std::clamp(.5f*(dot(from.x,to.x)+dot(from.y,to.y)+dot(from.z,to.z)-1),-1.f,1.f));
}
inline Basis partway(const Pose &pose,int from,int to,float share) {
    return partialRotation(pose.rotation[to]*pose.rotation[from].inverse(),share)*pose.rotation[from];
}
inline void seatHead(const Rig &rig,Pose &pose) {
    const auto &rest=rig.skeleton;
    pose.at[Head]=pose.at[Neck]+pose.rotation[Neck]*(rest[111]-rig.bind[Neck])+partway(pose,Neck,Head,.33f)*(rest[113]-rest[111])
        +pose.rotation[Head]*(rig.bind[Head]-rest[113]);
}
inline void seatSpine(const Rig &rig,Pose &pose,Vec breath) {
    const auto &bind=rig.bind;
    const auto &rest=rig.skeleton;
    const auto &turn=pose.rotation;
    Vec lumbar=pose.at[Root]+turn[Root]*(rest[34]-bind[Root])+partway(pose,Root,Waist,.4f)*(rest[35]-rest[34])
        +partway(pose,Root,Waist,.8f)*(rest[36]-rest[35]);
    Vec ribs=lumbar+turn[Waist]*(rest[112]-rest[36])+partway(pose,Waist,Chest,.65f)*(rest[37]-rest[112])+breath;
    pose.at[Waist]=lumbar+turn[Waist]*(bind[Waist]-rest[36]);
    pose.at[Chest]=ribs+turn[Chest]*(bind[Chest]-rest[37]);
    pose.at[Neck]=ribs+turn[Chest]*(bind[Neck]-rest[37]);
    seatHead(rig,pose);
}
struct ArmShape {
    float bend,reach,grip,tension;
};
struct SupportPoint {
    int16_t position[3];
    int8_t normal[3];
    uint8_t bones[4],weights[4];
    int8_t correction[5];
};
struct SupportSurface {
    const SupportPoint *data;
    size_t count;
    const SupportPoint *begin() const { return data; }
    const SupportPoint *end() const { return data + count; }
};
SupportSurface supportSurface(int id);
ArmShape armShape(const Fighter &fighter,const Pose &pose,int side);
float supportHeight(const Rig &rig,const Fighter &fighter,const Pose &pose,bool trunkOnly=false);
}
