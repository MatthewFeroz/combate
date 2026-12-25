#pragma once
#include "Game.hpp"
#include <span>

namespace fl {
struct MatchState {
    Fight fight;
    std::array<int,2> wins{};
    int round=1,timer=0,countdown=0,head=0,available=0;
    uint32_t seed=0,resets=0;
    float shake=0;
    bool scored=false;
    Panel panel=Play;
    static MatchState of(const Game &game);
    void restore(Game &game) const;
};

struct Rollback {
    static constexpr int window=8,capacity=128,maxDelay=8;
    int frame=0;
    std::vector<Cue> sounds;
    void start(Game &match,int localSlot,int inputDelay);
    void press(uint16_t keys);
    void receive(int first,std::span<const uint16_t> keys);
    bool canAdvance() const {return frame-known[1-local]<window;}
    void advance();
    int settled() const {return wrong>=0?wrong:std::min(frame,known[1-local]);}
    const Fight *before(int tick) const;
    int sent() const {return known[local];}
    int received() const {return known[1-local];}
    uint16_t input(int slot,int tick) const {return keys[slot][tick%capacity];}
    int rewound=0,deepest=0;
private:
    Game *game=nullptr;
    int local=0,wrong=-1;
    int known[2]{};
    std::array<uint16_t,capacity> keys[2]{},used{};
    std::array<Cue,capacity> heard{};
    std::array<MatchState,window+2> saves{};
    uint16_t predict() const;
    void simulate(int tick);
};
}
