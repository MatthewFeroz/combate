#pragma once
#include "Game.hpp"
#include <memory>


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
    void rehearse(const CombatDrill& sequence,int fighter,int slot,bool loop=false,bool mirror=false);
    bool rehearsing() const {return drill!=nullptr;}
    void command(Menu action,int ticksBack=1);
    void review(Exchange take,std::string name,int index,int total);
    void sample(uint16_t first,uint16_t second);
    void clear();
    uint16_t take(int slot) {return latch[slot].take(held[slot]&~consumed[slot]);}
    int advance(double seconds,uint16_t first,uint16_t second);
private:
    struct Finish {
        Game result;
        Fight start;
        std::vector<ReplayInput> inputs;
    };
    std::unique_ptr<Finish> finish;
    void retryFinish();
    void leavePractice(bool rematch);
    void practiceTick(uint16_t first);
    Panel priorPanel=Play;
    void studioCommand(Menu action,int arg);
    const CombatDrill* drill=nullptr;
    bool repeat=false;
    int attacker=0;
    double ticks=0,studioTicks=0;
    struct InputLatch {
        uint16_t sent=0,pending=0,tap=0,direction=0,release=0,repeatKeys=0;
        void sample(uint16_t keys,uint16_t prior,uint16_t edge);
        uint16_t take(uint16_t live);
    } latch[2];
    uint16_t held[2]{},consumed[2]{};
    void tick(bool step);
};
}
