#include "CombatSession.h"
#include "CombatDrill.h"


namespace fl {
void CombatSession::rehearse(const CombatDrill& sequence,int fighter,int slot) {
    game.spacing=sequence.gap;
    game.lineup[slot]=fighter;
    game.lineup[1-slot]=1-fighter;
    command(Menu::Training);
    drill=&sequence;
    attacker=slot;
}

void CombatSession::clear() {
    ticks=0;
    for(int slot:{0,1}) {
        pending[slot]=0;
        consumed[slot]=held[slot]&attacks;
    }
}

void CombatSession::command(Menu action,int ticksBack) {
    if(action==Menu::None) return;
    if(game.panel==Pause&&action==Menu::Accept) action=game.pauseChoice();
    if(action==Menu::Step) {
        if(game.training()) tick(true);
        return;
    }
    auto panel=game.panel;
    auto resets=game.resets;
    int history=game.available;
    game.command(action,ticksBack);
    if(game.resets!=resets&&action!=Menu::Reset) drill=nullptr;
    if(game.dummy!=Manual||game.recording||game.panel==Inspect) drill=nullptr;
    if(game.panel!=panel||game.resets!=resets||action==Menu::PadSide||
       (action==Menu::Previous&&game.available<history)) clear();
}

void CombatSession::sample(uint16_t first,uint16_t second) {
    if(first||second) drill=nullptr;
    uint16_t inputs[]={first,second};
    for(int slot:{0,1}) {
        uint16_t keys=inputs[slot],edge=keys&~held[slot]&attacks;
        held[slot]=keys;
        consumed[slot]&=keys;
        if((game.panel!=Play&&game.panel!=Stepping)||game.complete()) consumed[slot]|=keys&attacks;
        else if(edge) {
            if(!slot&&game.study!=Idle&&!game.followUp(edge)) {
                command(studyCommands[readMove(edge,keys,true)]);
                consumed[slot]|=edge;
            } else pending[slot]=(keys&~attacks)|edge|(pending[slot]&attacks);
        }
    }
}

void CombatSession::tick(bool step) {
    auto input=[&](int slot) {
        uint16_t live=held[slot]&~consumed[slot];
        return pending[slot]?uint16_t(pending[slot]|(live&attacks)):live;
    };
    if(drill&&game.available<drill->duration) {
        const auto keys=drill->input(game.available+1,attacker);
        game.tick(keys[0],keys[1],step);
        if(game.available==drill->duration) game.panel=Stepping;
    } else game.tick(input(0),input(1),step);
    pending[0]=pending[1]=0;
    if(!game.muted&&game.cue.effect!=Silence) sounds.push_back(game.cue);
    game.cue={};
    if(game.panel!=Play) ticks=0;
}

int CombatSession::advance(double seconds,uint16_t first,uint16_t second) {
    sample(first,second);
    if(game.panel==Select) {
        ticks+=std::clamp(seconds,0.,.1)*ticksPerSecond;
        int count=int(ticks);
        ticks-=count;
        for(int i=0;i<count;i++) game.fight.tick(0,0);
        return count;
    }
    if(game.panel!=Play) return 0;
    if(seconds>.25) {
        command(Menu::Pause);
        return 0;
    }
    ticks+=std::max(seconds,0.)*ticksPerSecond*(game.slow?.25:1.);
    int count=0;
    while(ticks+1e-8>=1.&&game.panel==Play) {
        ticks-=1.;
        tick(false);
        count++;
    }
    return count;
}
}
