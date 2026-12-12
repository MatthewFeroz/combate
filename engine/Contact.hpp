#pragma once
#include "Fight.hpp"

namespace fl {
struct Contact {
    Vec point;
    float fraction=2;
    bool shoe=false;
};
Contact sweepStrike(const Fighter &fighter,const Rig &rig,const Pose &before,
    const Rig &opponent,const Pose &from,const Pose &to,int zone,Capsule initial,Capsule final);
}
