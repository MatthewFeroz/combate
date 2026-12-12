#pragma once
#include "Fight.hpp"

namespace fl {
struct SkinJoint {
    Basis rotation;
    Vec translation;
    Vec place(Vec point) const { return rotation*point+translation; }
};
using Palette=std::array<SkinJoint,skinCount>;
Palette deform(const Rig &rig,const Pose &pose);
}
