#pragma once
#include "Fight.hpp"

namespace fl {
struct MovementSample {
    uint32_t size=sizeof(MovementSample);
    int32_t id,slot,tick,frame,series,probe;
    Vec origin,marker;
    Pose pose;
};
}
