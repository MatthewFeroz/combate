#include "Platform.hpp"
#include <emscripten.h>

namespace fl {
void platformInit() {}
EM_JS(int, createTouch, (int cpu,int training,int pause,int reset,int swap,int mute), {
    Module.fightTouch=createFightControls({cpu,training,pause,reset,swap,mute});
    return Module.fightTouch?1:0;
});
bool initTouch() {
    return createTouch(int(Menu::Cpu),int(Menu::Training),int(Menu::Pause),int(Menu::Reset),int(Menu::Swap),int(Menu::Mute));
}
EM_JS(int, touchPortrait, (), {return Module.fightTouch.portrait.matches;});
EM_JS(void, touchPresented, (), {Module.fightTouch.presented();});
EM_JS(int, readTouch, (), {return Module.fightTouch.read();});
uint16_t touchInput() {return readTouch();}
EM_JS(int, updateTouch, (int paused,int training,int done,int winner,int countdown,int round,int seconds,int firstWins,int secondWins,int firstHealth,int secondHealth,int muted,int forward,int grappling,const char *hint,const char *first,const char *second), {
    return Module.fightTouch.update(paused,training,done,winner,countdown,round,seconds,firstWins,secondWins,firstHealth,secondHealth,muted,forward,grappling,UTF8ToString(hint),UTF8ToString(first),UTF8ToString(second));
});
Menu touchMenu(const Game &game) {
    const Fight &fight=game.fight;
    const Fighter &player=fight.player[0];
    const char *hint="";
    char combo[64];
    if(!game.training()&&game.timer==0) hint="Time expired";
    else if(fight.visionStop()) hint="Vision stoppage";
    else if(fight.pin.owner>=0) {
        const auto &pin=fight.pin;
        if(pin.escaping) hint=fight.last.result==Broken?"Escaped":"Released";
        else if(pin.owner) hint=pin.age<Pin::entry?"Tap Grab to escape":"Up or down + Grab to turn out";
        else if(pin.lane&&(pin.posted||player.balance<Pin::postCost)) hint="Opponent breaking free";
        else if(pin.lane) hint=pin.lane==Far?"Guard + up to hold":"Guard + down to hold";
        else hint="Guard to hold · Grab to release";
    } else if(fight.tie.owner>=0) {
        if(fight.tie.owner==1&&fight.tie.age<Tie::escapeFrames) hint="Tap Grab to break";
        else if(fight.tie.owner==1&&fight.tie.move!=Clinch) hint="Hold Guard to brace";
        else if(fight.tie.move!=Clinch) hint=moves[fight.tie.move].name;
        else if(fight.tie.owner==1) hint="Guard knee · Break throw";
        else hint=player.judoka()?"Jab to sweep · Cross to throw":"Low to knee · Grab to trip";
    }
    else if(player.doll.active&&player.doll.thrownBy!=Idle&&player.doll.ground<0) hint="Hold Guard to brace";
    else if(fight.canPin(0)) hint="Tap Grab to pin";
    else if(player.doll.canRoll()) hint="Slide up or down to roll";
    else if((game.reaction()<35||fight.winner>=0)&&fight.last.route>FirstJab&&(fight.last.hits>1||fight.last.trap)) {
        const Impact &hit=fight.last;
        std::snprintf(combo,sizeof combo,"%s%s · %s",hit.attacker?"CPU ":"",boxing[hit.route].label,hit.trap?"Frame trap":hit.hits==3?"3 hits":"2 hits");
        hint=combo;
    } else if(fight.winner>=0) hint="";
    else if(player.move!=Idle) hint=moves[player.move].name;
    else if(player.guarding) hint=player.duck>.5f?"Low guard":"Guard";
    else if(player.duck>.5f) hint="Duck";
    bool done=(game.complete()||game.training())&&fight.winner>=0&&fight.finishAge>=75;
    return Menu(updateTouch(game.panel!=Play,game.training(),done,fight.winner,game.countdown,game.round,
        (game.timer+59)/60,game.wins[0],game.wins[1],std::ceil(player.vitality),std::ceil(fight.player[1].vitality),game.muted,
        dot(player.forward,fight.axis)>0,fight.tie.owner>=0||fight.pin.owner>=0||fight.canPin(0),hint,player.stats().name,fight.player[1].stats().name));
}
EM_JS(void, pollWebPads, (int *pads), {
    if (!navigator.getGamepads) return;
    let devices;
    try { devices=navigator.getGamepads(); } catch { return; }
    const slots=Module.padSlots ||= [-1,-1];
    for(let slot=0;slot<2;slot++) if(!devices[slots[slot]]) slots[slot]=-1;
    for(const device of devices) {
        if(!device || slots.includes(device.index)) continue;
        const free=slots.indexOf(-1);
        if(free!==-1) slots[free]=device.index;
    }
    for(let player=0;player<2;player++) {
        const pad=devices[slots[player]];
        if(!pad) continue;
        const pressed=index=>pad.buttons[index] && pad.buttons[index].value>.31;
        let keys=8192;
        if(pressed(14)||pad.axes[0]<-.37) keys|=1;
        if(pressed(15)||pad.axes[0]>.37) keys|=2;
        if(pressed(12)||pad.axes[1]<-.37) keys|=4;
        if(pressed(13)||pad.axes[1]>.37) keys|=8;
        if(pressed(5)||pressed(7)) keys|=16;
        if(pressed(6)) keys|=32;
        if(pressed(2)) keys|=64;
        if(pressed(3)) keys|=128;
        if(pressed(0)) keys|=256;
        if(pressed(1)) keys|=512;
        if(pressed(4)) keys|=1024;
        if(pressed(9)) keys|=2048;
        if(pressed(8)) keys|=4096;
        HEAP32[(pads>>2)+player]=keys;
    }
});
void readPads(int *pads) {pollWebPads(pads);}
}
