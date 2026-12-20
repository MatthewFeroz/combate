#pragma once
#include <array>

namespace fl {
struct Tuning {
    enum Setting { Pace, Acceleration, Damage, Injury, Cost, Regen, Gray, Healing, Count };
    struct Range { const char *name; int low,high,step,base; };
    static constexpr Range ranges[]={
        {"Walk speed",70,130,5,100},
        {"Acceleration",60,140,5,100},
        {"Strike damage",25,175,5,100},
        {"Strike injuries",0,200,5,100},
        {"Attack cost",0,200,5,100},
        {"Stamina recovery",0,200,5,100},
        {"Gray health",0,100,5,30},
        {"Healing per second",0,20,1,6}
    };
    std::array<int,Count> value{};
    constexpr Tuning() {
        for(int i=0;i<Count;i++) value[i]=ranges[i].base;
    }
    float scale(Setting setting) const {return float(value[setting])/100.f;}
    bool operator==(const Tuning &) const =default;
};
}
