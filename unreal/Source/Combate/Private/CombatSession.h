#pragma once
#include "Game.hpp"


namespace fl {
struct CombatDrill;
inline Vec toUnreal(Vec value) {return {-value.z,value.x,value.y};}

struct CombatSession {
    CombatSession()=default;
    CombatSession(const CombatSession &)=delete;
    CombatSession &operator=(const CombatSession &)=delete;
    Rig rigs[2]{};
    Game game;
    std::vector<Cue> sounds;
    void rehearse(const CombatDrill& sequence,int fighter,int slot);
    bool rehearsing() const {return drill!=nullptr;}
    void command(Menu action,int ticksBack=1);
    void sample(uint16_t first,uint16_t second);
    void clear();
    int advance(double seconds,uint16_t first,uint16_t second);
private:
    const CombatDrill* drill=nullptr;
    int attacker=0;
    double ticks=0;
    uint16_t pending[2]{},held[2]{},consumed[2]{};
    void tick(bool step);
};
}
