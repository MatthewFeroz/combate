#pragma once
#include "Fight.hpp"

namespace fl {
constexpr float riseTime=1.46f;
int recoveryFrames(const Fighter &fighter);
struct StrikeMotion {
    float load=0, turn=0, reach=0, shift=0, recoil=0;
    float pivot=0, lift=0, swing=0, bend=0, fold=0;
    float pelvis=0, counterArm=0, counterHand=0;
};
StrikeMotion strikeMotion(const Fighter &fighter,float age);
Vec kickAnkle(const Fighter &fighter,const StrikeMotion &motion,const Rig &rig,Vec hip,Vec planted,Vec &pole);
Basis shoeAxis(Vec shin,Vec pole,Vec forward);
float soleHeight(Basis rotation,const Rig &rig,int foot);
Basis jointFrame(Vec axis,Vec secondary);
void placeClinch(Fight &fight,float age);
void clinchFeet(const Fight &fight,int index,float age,Vec (&feet)[2],Pose &pose);
Pose fallenPose(const Fighter &fighter,const Rig &rig,const Pose *standing=nullptr);
}
