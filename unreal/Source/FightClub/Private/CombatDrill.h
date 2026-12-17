#pragma once
#include "Fight.hpp"
#include <string_view>

namespace fl {
struct Beat {
    int first;
    uint16_t keys;
    int last=0;
};

struct CombatDrill {
    const char* name;
    float gap;
    int duration;
    Beat attack[6],defense[6];

    constexpr std::array<uint16_t,2> input(int tick,int slot) const {
        auto read=[&](const auto& beats) {
            uint16_t keys=0;
            for(auto beat:beats)
                if(tick>=beat.first&&tick<=(beat.last?beat.last:beat.first)) keys|=beat.keys;
            if(slot) {
                if(keys&(Left|Right)) keys^=Left|Right;
                if(keys&(Far|Near)) keys^=Far|Near;
            }
            return keys;
        };
        std::array<uint16_t,2> pair{};
        pair[slot]=read(attack);
        pair[1-slot]=read(defense);
        return pair;
    }
};

inline constexpr CombatDrill drills[]={
    {"jab-still",1.46f,68,{{9,Jab}},{}},
    {"jab-step",1.46f,68,{{1,Right,8},{9,Jab}},{}},
    {"jab-angle",1.46f,68,{{1,Right|Near,8},{9,Jab},{33,Far|Left,45}},{}},
    {"jab-guard",1.46f,68,{{1,Right|Near,8},{9,Jab},{33,Far|Left,45}},{{1,Guard,68}}},
    {"jab-retreat",1.46f,68,{{1,Right|Near,8},{9,Jab},{33,Far|Left,45}},{{1,Right,23}}},
    {"jab-interrupt",1.46f,68,{{1,Right|Near,8},{9,Jab},{33,Far|Left,45}},{{5,Jab}}},
    {"jab-early",1.46f,68,{{1,Right|Near,8},{9,Jab},{33,Far|Left,45}},{{2,Jab}}},
    {"jab-race",1.44f,68,{{1,Right,8},{9,Jab}},{{7,Jab}}},
    {"jab-windup",1.58f,68,{{1,Right,8},{9,Jab}},{{5,Jab}}},
    {"jab-meet",1.20f,68,{{9,Jab}},{{9,Jab}}},
    {"jab-offset",1.20f,68,{{9,Jab}},{{7,Jab}}},
    {"jab-string",.73f,84,{{2,Right,9},{10,Jab},{23,Cross},{35,Jab}},{{16,Guard,84}}},
    {"hook-hit",.86f,60,{{1,Left|Jab}},{}},
    {"hook-guard",.72f,60,{{1,Left|Jab}},{{1,Guard,60}}},
    {"hook-miss",1.22f,60,{{1,Left|Jab}},{}},
    {"hook-interrupt",.86f,60,{{1,Left|Jab}},{{1,Jab}}},
    {"kick-hit",1.22f,80,{{1,Kick}},{}},
    {"kick-guard",1.22f,80,{{1,Kick}},{{1,Guard,80}}},
    {"kick-miss",1.91f,80,{{1,Kick}},{}},
    {"kick-interrupt",1.22f,80,{{1,Kick}},{{1,Jab}}},
    {"clinch-break",.80f,64,{{1,Right|Throw}},{{15,Throw}}},
    {"clinch-duck",.80f,64,{{1,Right|Throw}},{{1,Duck,64}}},
    {"turn-brace",.80f,175,{{1,Left|Throw}},{{1,Guard,175}}},
    {"turn-pin",.80f,340,{{1,Left|Throw},{65,Throw},{66,Guard|Near,175}},{{95,Throw|Near},{132,Throw|Far}}}
};

inline constexpr const CombatDrill* findDrill(std::string_view name) {
    for(const auto& drill:drills) if(name==drill.name) return &drill;
    return nullptr;
}

static_assert([] {
    for(const auto& drill:drills) {
        if(!*drill.name||findDrill(drill.name)!=&drill||drill.gap<.61f||drill.gap>3.02f||drill.duration<1) return false;
        for(const auto& beats:{drill.attack,drill.defense}) {
            for(int i=0;i<int(std::size(drill.attack));i++) {
                const auto& beat=beats[i];
                if(!beat.keys&&!beat.first&&!beat.last) continue;
                if(!beat.keys||beat.first<1||beat.first>drill.duration||
                   (beat.last&&(beat.last<beat.first||beat.last>drill.duration))) return false;
            }
        }
        for(int t=1;t<=drill.duration;t++) for(auto keys:drill.input(t,0))
            if((keys&(Left|Right))==(Left|Right)||(keys&(Near|Far))==(Near|Far)) return false;
    }
    return true;
}());
}
