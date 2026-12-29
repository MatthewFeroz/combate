#include "Rollback.hpp"
#include <utility>

namespace fl {
MatchState MatchState::of(const Game &game) {
    return {game.fight,{game.wins[0],game.wins[1]},game.round,game.timer,game.countdown,game.head,game.available,
            game.seed,game.resets,game.shake,game.scored,game.panel};
}
void MatchState::restore(Game &game) const {
    game.fight=fight;
    for(int slot:{0,1}) game.wins[slot]=wins[slot];
    game.round=round;game.timer=timer;game.countdown=countdown;
    game.head=head;game.available=available;
    game.seed=seed;game.resets=resets;
    game.shake=shake;game.scored=scored;game.panel=panel;
}
void Rollback::start(Game &match,int localSlot,int inputDelay) {
    *this={};
    game=&match;
    local=localSlot;
    known[local]=std::clamp(inputDelay,0,maxDelay);
}
void Rollback::press(uint16_t input) {
    if(known[local]-frame>maxDelay) return;
    keys[local][known[local]++%capacity]=input;
}
void Rollback::receive(int first,std::span<const uint16_t> inputs) {
    int &next=known[1-local];
    if(first<0||first>next) return;
    for(size_t i=size_t(next-first);i<inputs.size()&&next<frame+capacity/2;i++,next++) {
        keys[1-local][next%capacity]=inputs[i];
        if(next<frame&&wrong<0&&used[next%capacity]!=inputs[i]) wrong=next;
    }
}
const Fight *Rollback::before(int tick) const {
    if(tick==frame) return &game->fight;
    return tick<0||tick>frame||frame-tick>window+1?nullptr:&saves[tick%saves.size()].fight;
}
uint16_t Rollback::predict() const {
    int last=known[1-local];
    return last?keys[1-local][(last-1)%capacity]:0;
}
void Rollback::simulate(int tick) {
    int slot=tick%capacity;
    saves[tick%saves.size()]=MatchState::of(*game);
    used[slot]=tick<known[1-local]?keys[1-local][slot]:predict();
    uint16_t pair[2];
    pair[local]=keys[local][slot];
    pair[1-local]=used[slot];
    game->cue={};
    game->tick(pair[0],pair[1]);
    if(game->cue.effect!=Silence&&game->cue.effect!=heard[slot].effect) {
        heard[slot]=game->cue;
        sounds.push_back(game->cue);
    }
    game->cue={};
}
void Rollback::advance() {
    if(!canAdvance()||known[local]<=frame) return;
    if(wrong>=0) {
        rewound++;
        deepest=std::max(deepest,frame-wrong);
        saves[wrong%saves.size()].restore(*game);
        for(int tick=std::exchange(wrong,-1);tick<frame;tick++) simulate(tick);
    }
    heard[frame%capacity]={};
    simulate(frame++);
}
}
