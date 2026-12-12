#include "Platform.hpp"
#include <emscripten.h>

namespace fl {
void platformInit() {}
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
