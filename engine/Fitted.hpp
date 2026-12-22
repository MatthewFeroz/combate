#pragma once
#include "Deform.hpp"
#include "Motion.hpp"

namespace fl {
struct BackSupport {
    Vec spine[5],collar;
    float clavicle,arm;
};
constexpr BackSupport fittedBack[]={
    {{{0,.046691f,-.001211f},{0,.059642f,.013773f},{0,.068884f,.006854f},{0,.095498f,-.006383f},{0,.113706f,-.024910f}},
     {.013198f,.103448f,-.031162f},.174738f,.525149f},
    {{{0,.044402f,-.003398f},{0,.073924f,.017071f},{0,.078765f,.007837f},{0,.094804f,-.006337f},{0,.122155f,-.026761f}},
     {.015958f,.113227f,-.035503f},.187740f,.576204f}
};
inline Vec ribPivot(const Fighter &fighter,const Rig &rig,const Pose &pose) {
    const auto &back=fittedBack[fighter.id];
    const auto &r=pose.rotation;
    Vec hips=pose.at[Root]+r[Root]*((rig.bind[Hip]+rig.bind[RHip])*.5f-rig.bind[Root]);
    return hips+r[Root]*back.spine[0]+partway(pose,Root,Waist,.4f)*back.spine[1]+
        partway(pose,Root,Waist,.8f)*back.spine[2]+r[Waist]*back.spine[3];
}
inline Vec collarPivot(const Fighter &fighter,const Rig &rig,const Pose &pose,int side) {
    const auto &back=fittedBack[fighter.id];
    Vec collar=back.collar;
    if(side) collar.x=-collar.x;
    return ribPivot(fighter,rig,pose)+partway(pose,Waist,Chest,.65f)*back.spine[4]+pose.rotation[Chest]*collar;
}
inline Vec fittedShoulder(const Fighter &fighter,const Rig &rig,const Pose &pose,int side,Vec socket) {
    Vec pivot=collarPivot(fighter,rig,pose,side);
    return pivot+unit(socket-pivot)*fittedBack[fighter.id].clavicle;
}

inline void fitElbow(const Fighter &fighter,const Rig &rig,Pose &pose,int side,float weight=1) {
    int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
    Vec &hand=pose.at[wrist],&bend=pose.at[elbow];
    Vec socket=pose.at[shoulder];
    float span=fittedBack[fighter.id].arm;
    if(length2(hand-socket)<sq(span-.16f)) return;
    Vec pivot=fittedShoulder(fighter,rig,pose,side,socket);
    Vec goal=mix(hand,softenReach(pivot,hand,span,.036f),weight);
    if(length2(goal-hand)<1.e-12f) return;
    Vec pole=align(hand-socket,goal-socket)*(bend-socket);
    hand=goal;
    bend=jointIK(socket,hand,pole,rig.span(shoulder,elbow),rig.span(elbow,wrist));
}
}
