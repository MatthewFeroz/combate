#pragma once
#include "Fight.hpp"

namespace fl {
using HandShape=std::array<Capsule,20>;
HandShape handShape(const Rig &rig,const Pose &pose,int hand);
std::array<Capsule,4> gripTargets(const Fighter &fighter,const Pose &pose);
bool secureGrip(const Fight &fight,int index,Vec &point);
Site faceSite(const Rig &rig,const Pose &pose,Vec point);
struct Contact {
    Vec point;
    float fraction=2;
    bool shoe=false;
    int strikingPart=-1,guardPart=-1;
    Vec fistStep{},relativeStep{};
};
Contact sweepLow(const Fighter &source,const Rig &rig,const Pose &before,
    const Fighter &target,const Rig &opponent,const Pose &from,int zone);
Contact sweepStrike(const Fighter &fighter,const Rig &rig,const Pose &before,
    int targetId,const Rig &opponent,const Pose &from,const Pose &to,int zone,Capsule initial,Capsule final,bool covered);
}
