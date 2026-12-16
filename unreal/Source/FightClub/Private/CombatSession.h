#pragma once
#include "Game.hpp"


namespace fl {
inline Vec toUnreal(Vec value) {return {-value.z,value.x,value.y};}

struct CombatSession {
    CombatSession()=default;
    CombatSession(const CombatSession &)=delete;
    CombatSession &operator=(const CombatSession &)=delete;
    Rig rigs[2]{};
    Game game;
    std::vector<Cue> sounds;
    void command(Menu action,int ticksBack=1);
    void sample(uint16_t first,uint16_t second);
    void clear();
    int advance(double seconds,uint16_t first,uint16_t second);
private:
    double ticks=0;
    uint16_t pending[2]{},held[2]{},consumed[2]{};
    void tick(bool step);
};
}
