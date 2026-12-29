#pragma once
#include "Fight.hpp"
#include <string_view>

namespace fl {
struct Beat {
    int first=0;
    uint16_t keys=0;
    int last=0;
};

struct CombatDrill {
    const char* name;
    float gap;
    int duration;
    Beat attack[6],defense[6];
    bool grapplerOnly=false;

    constexpr std::array<uint16_t,2> input(int tick,int slot) const {
        auto read=[&](const auto& beats,bool attacking) {
            uint16_t keys=0;
            for(auto beat:beats)
                if(tick>=beat.first&&tick<=(beat.last?beat.last:beat.first)) keys|=beat.keys;
            if(slot) {
                if(keys&(Left|Right)) keys^=Left|Right;
                if((keys&(Far|Near))&&!(attacking&&(keys&Throw))) keys^=Far|Near;
            }
            return keys;
        };
        std::array<uint16_t,2> pair{};
        pair[slot]=read(attack,true);
        pair[1-slot]=read(defense,false);
        return pair;
    }
};

inline constexpr CombatDrill interruptedJab(const char* name,float gap) {
    return {name,gap,68,{{1,Right|Near,8},{9,Jab},{33,Far|Left,45}},{{5,Jab}}};
}

inline constexpr CombatDrill drills[]={
    {"jab-still",1.46f,68,{{9,Jab}},{}},
    {"jab-step",1.46f,68,{{1,Right,8},{9,Jab}},{}},
    {"jab-angle",1.46f,68,{{1,Right|Near,8},{9,Jab},{33,Far|Left,45}},{}},
    {"jab-guard",1.46f,68,{{1,Right|Near,8},{9,Jab},{33,Far|Left,45}},{{1,Guard,68}}},
    {"jab-retreat",1.46f,68,{{1,Right|Near,8},{9,Jab},{33,Far|Left,45}},{{1,Right,23}}},
    interruptedJab("jab-interrupt",1.46f),
    interruptedJab("jab-interrupt-close",1.418f),
    interruptedJab("jab-interrupt-wide",1.47f),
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
    {"clinch-break",.80f,64,{{1,Throw}},{{15,Throw}}},
    {"clinch-duck",.80f,64,{{1,Throw}},{{1,Duck,64}}},
    {"turn-brace",.80f,190,{{1,Left|Throw}},{{1,Guard,190}},true},
    {"turn-pin",.80f,355,{{1,Left|Throw},{80,Throw},{81,Guard|Near,190}},{{110,Throw|Near},{147,Throw|Far}},true}
};

inline constexpr CombatDrill movementDrills[]={
    {"kick-clash",1.32f,72,{{9,Low}},{{9,Low}}},
    {"jab-clash",1.12f,60,{{9,Jab}},{{9,Jab}}},
    {"knee-limp",1.35f,460,{{1,Low},{65,Low},{121,Right,128},{129,Low},{189,Right,192},{193,Low}},{{238,Right,300},{312,Left,378},{379,Near,406},{407,Guard,436}}},
    {"recover",1.05f,278,{{1,Jab}},{{38,Right,100}}},
    {"guard-reply",1.05f,264,{{1,Kick},{63,Right,72},{73,Kick},{135,Right,144},{145,Kick}},{{1,Guard,186},{187,Left,210},{211,Throw}}},
    {"leg-reply",1.05f,126,{{1,Low}},{{41,Left,48},{49,Low}}},
    {"jab-reply",1.05f,126,{{1,Jab}},{{41,Left,48},{49,Low}}},
    {"footwork",2.16f,216,{{25,Right,48},{73,Left,96},{121,Near,148},{149,Far,179},{180,Right|Near,191}},{}},
    {"footwork-turn",1.72f,180,{{13,Far,42},{43,Near,60},{61,Left|Far,75},{76,Right|Near,94},{103,Right,120},{121,Left,145}},{}},
    {"footwork-entry",1.72f,146,{{16,Right,31},{32,Jab},{60,Left|Far,79},{92,Near,108},{109,Guard,132}},{{1,Guard,59},{100,Right,110},{111,Jab}}},
    {"footwork-pad",2.16f,136,{{1,Right,4},{32,Right,35},{40,Right,52},{71,Left,75},{80,Left,94},{96,Guard,110}},{}},
    {"hook-close",.78f,60,{{1,Left|Jab}},{}},
    {"push-meet",.80f,68,{{1,Right|Kick}},{{1,Left|Kick}}},
    {"push-close",.66f,68,{{1,Right|Kick}},{{1,Guard,68}}},
    {"push-duck",.80f,68,{{1,Right|Kick}},{{1,Duck,68}}},
    {"push-head",1.49f,68,{{1,Right|Kick}},{{1,Duck,68}}},
    {"push-interrupt",1.f,77,{{7,Right|Kick}},{{1,Kick}}},
    {"roll-early",.80f,194,{{1,Left|Throw}},{{73,Right},{76,Right}},true},
    {"quick-rise",.80f,183,{{1,Left|Throw}},{{81,Right}},true},
    {"stay-down",.80f,233,{{1,Left|Throw},{96,Kick}},{{66,Duck,119},{122,Right},{124,Right}},true},
    {"get-up",.80f,177,{{1,Left|Throw}},{},true},
    {"ground-low",.80f,204,{{1,Left|Throw},{92,Left,100},{101,Low}},{},true},
    {"turn-down-kick",.80f,189,{{1,Left|Throw},{79,Kick}},{},true},
    {"turn-roll-away",.80f,189,{{1,Left|Throw},{79,Kick}},{{70,Right},{72,Right}},true},
    {"turn-roll-late",.80f,195,{{1,Left|Throw},{70,Kick}},{{89,Right},{91,Right}},true},
    {"ground-prone",.80f,193,{{1,Left|Throw},{81,Low}},{},true},
    {"ground-escape",.80f,227,{{1,Left|Throw},{92,Left,100},{101,Low}},{{104,Right},{106,Right}},true},
    {"ground-roll",.80f,227,{{1,Left|Throw},{92,Left,100},{101,Low}},{{81,Right},{83,Right}},true},
    {"turn-roll-tap",.80f,180,{{1,Left|Throw},{76,Low}},{{96,Right},{98,Right}},true},
    {"push-vs-round",1.f,72,{{1,Right|Kick}},{{3,Kick}}},
    {"rest-on-mat",.80f,469,{{1,Left|Throw}},{{64,Duck,359}},true}
};

enum class Exercise { Open, Defend, Miss, Interrupt, Count };
constexpr int exerciseCount=int(Exercise::Count);
constexpr bool practiced(Move move) {return move!=Idle&&!retired(move);}
constexpr int practicedCount=int(std::ranges::count_if(moves,[](const auto &move) {return practiced(move.id);}));
inline constexpr auto exerciseNames=[] {
    std::array<std::array<char,64>,practicedCount*exerciseCount> names{};
    int index=0;
    for(const auto& move:moves) if(practiced(move.id))
        for(auto ending:{"-open","-defend","-miss","-interrupt"}) {
            auto& name=names[index++];
            int n=0;
            for(const char* word:{"move-",move.name,ending}) for(;*word;++word)
                name[n++]=*word==' '?'-':*word>='A'&&*word<='Z'?*word-'A'+'a':*word;
        }
    return names;
}();
inline constexpr auto exercises=[] {
    std::array<CombatDrill,exerciseNames.size()> result{};
    int index=0;
    for(const auto& move:moves) if(practiced(move.id)) {
        int duration=isGrab(move.id)?164:move.total()+42;
        for(auto test:{Exercise::Open,Exercise::Defend,Exercise::Miss,Exercise::Interrupt}) {
            auto& drill=result[index];
            drill.name=exerciseNames[index++].data();
            drill.gap=test==Exercise::Miss?2.65f:
                      test==Exercise::Interrupt?std::min(move.spacing,moves[Lead].spacing):move.spacing;
            drill.duration=duration;
            drill.grapplerOnly=move.grapplerOnly;
            int start=test==Exercise::Interrupt?8:1;
            drill.attack[0]={start,uint16_t(move.keys|move.afterClinch)};
            if(test==Exercise::Interrupt) drill.defense[0]={1,Jab};
            if(test==Exercise::Defend) {
                if(isGrab(move.id)) drill.defense[0]={moves[Clinch].startup+4,Throw};
                else drill.defense[0]={1,uint16_t(Guard|(move.height==LowLine?Duck:0)),duration};
            }
        }
    }
    return result;
}();

inline constexpr const CombatDrill* findDrill(std::string_view name) {
    for(const auto& drill:drills) if(name==drill.name) return &drill;
    for(const auto& drill:movementDrills) if(name==drill.name) return &drill;
    for(const auto& drill:exercises) if(name==drill.name) return &drill;
    return nullptr;
}

inline constexpr bool validDrills(const auto& sequences) {
    for(const auto& drill:sequences) {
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
}
}
