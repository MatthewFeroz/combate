#pragma once
#include "Game.hpp"

namespace fl {
struct Voice {
    Sound effect=Silence;
    float left=0,right=0,age=0,phase=0,filtered=0;
    float next(float step,float noise) {
        age+=step;
        if(age>.56f) { effect=Silence;return 0; }
        filtered+=.19f*(noise-filtered);
        if(effect==Swing) return 1.2f*filtered*std::exp(-sq((age-.062f)*24));
        if(effect==Bell) return (.26f*std::sin(2*pi*613*age)+.1f*std::sin(2*pi*1510*age))*std::exp(-12*age);
        float pitch=effect==Cover?138:effect==Ground?48:79;
        phase+=step*2*pi*pitch*(.77f+1.15f*std::exp(-55*age));
        float thud=.68f*std::sin(phase)*std::exp(-(effect==Ground?15:24)*age);
        float slap=noise*std::exp(-123*age)*(effect==Cover?.26f:.67f);
        if(effect==Fracture) slap+=noise*.53f*std::exp(-sq((age-.038f)*155));
        return thud+slap+filtered*.77f*std::exp(-17*age);
    }
};
}
