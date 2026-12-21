#pragma once
#include "Math.hpp"
#include <array>

namespace fl {
struct Quat {
    Vec v;
    float w=1;
    Quat operator*(Quat other) const {
        return {v*other.w+other.v*w+cross(v,other.v),w*other.w-dot(v,other.v)};
    }
};
Quat quaternion(Basis basis);
Basis matrix(Quat turn);
struct RagdollPart {
    Vec at,speed,spin;
    Quat turn;
};
struct Ragdoll {
    static constexpr int count=17;
    std::array<RagdollPart,count> part{};
    Vec socket[2];
    std::array<float,count> slack{};
    float sink=0,age=0,quiet=0;
    bool live=false;
};
struct Rig;
struct Pose;
struct RagdollForces {
    float tone=0,friction=.6f,tuck=0;
    const Pose *target=nullptr,*other=nullptr;
    int otherId=0;
};
using RagdollLandings=std::array<float,Ragdoll::count>;
void trackBody(Ragdoll &body,const Rig &rig,int id,const Pose &pose,const Pose &before,float time);
void releaseBody(Ragdoll &body,const Rig &rig,int id,const Pose &pose);
void strikeBody(Ragdoll &body,int id,int bone,Vec point,Vec impulse);
constexpr float leaveTime=.2f;
Pose leaveBody(const Ragdoll &body,const Rig &rig,int id,const Pose &pose);
void driveBody(Ragdoll &body,const Rig &rig,int id,Vec velocity);
void shiftBody(Ragdoll &body,Vec offset);
void stepBody(Ragdoll &body,const Rig &rig,int id,const RagdollForces &forces,RagdollLandings &landed);
Pose bodyPose(const Ragdoll &body,const Rig &rig,int id,const Pose &previous);
struct Momentum {Vec center,velocity,angular;float energy=0;};
Momentum bodyMomentum(const Ragdoll &body,const Rig &rig,int id);
}
