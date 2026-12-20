#pragma once
#include "Fight.hpp"

namespace fl {
using HandShape=std::array<Capsule,20>;
HandShape handShape(const Rig &rig,const Pose &pose,int hand);
std::array<Capsule,4> gripTargets(const Fighter &fighter,const Pose &pose);
std::array<Capsule,4> gripClothing(const Fighter &fighter,const Pose &pose);
struct GripContact {
    float gap=10.f,second=10.f;
    Vec point,normal;
    int digits=0;
};
GripContact fingerContact(const HandShape &shape,const std::array<Capsule,4> &zones,Vec fallback);
float sasaeGap(const Fight &fight);
bool secureGrip(const Fight &fight,int index,Vec &point,bool &unsupported);
Site faceSite(const Rig &rig,const Pose &pose,Vec point);
struct Contact {
    Vec point;
    float fraction=2;
    bool shoe=false;
    int strikingPart=-1,guardPart=-1;
    Vec fistStep{},relativeStep{};
    std::array<float,2> thighShare{};
    float thighWeight=0;
    Vec normal{};
};
Capsule lowerTorso(const Pose &pose,int id,Vec hip);
Contact sweepClash(const Fight &fight,const Pose (&prior)[2]);
Contact checkPush(const Fight &fight,const Pose (&prior)[2],int index);
Contact sweepLow(const Fighter &source,const Rig &rig,const Pose &before,
    const Fighter &target,const Rig &opponent,const Pose &from,int zone);
Contact sweepStrike(const Fighter &fighter,const Rig &rig,const Pose &before,
    int targetId,const Rig &opponent,const Pose &from,const Pose &to,int zone,Capsule initial,Capsule final,bool covered,bool fittedShin);
}
