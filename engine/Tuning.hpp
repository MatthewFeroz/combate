#pragma once
#include <array>
#include <cstdint>

namespace fl {
struct MoveEdit {
    enum Part { Startup, Active, Recovery, Power, Count };
    struct Range { const char *name; int low,high,floor; };
    static constexpr Range ranges[]={{"Startup",-4,8,5},{"Active",-2,3,1},{"Recovery",-8,10,4},{"Power",-6,6,0}};
    static constexpr int powerStep=5;
    std::array<int8_t,Count> value{};
    constexpr float power() const {return 1+value[Power]*powerStep/100.f;}
    constexpr bool changed() const {return *this!=MoveEdit{};}
    constexpr bool operator==(const MoveEdit &) const =default;
};
struct Tuning {
    static constexpr int moveCount=16;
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
    std::array<MoveEdit,moveCount> edits{};
    constexpr Tuning() {
        for(int i=0;i<Count;i++) value[i]=ranges[i].base;
    }
    float scale(Setting setting) const {return float(value[setting])/100.f;}
    bool operator==(const Tuning &) const =default;
};
}
