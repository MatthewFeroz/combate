#pragma once
#include "Inspection.hpp"
#include <string>
#include <vector>

namespace fl {
struct ReplayInput {
    uint16_t first=0,second=0;
    bool restartLoop=false,timeout=false,clearFootwork=false;
};
struct Exchange {
    static constexpr int capacity=10*ticksPerSecond;
    std::vector<ReplayInput> inputs;
    std::vector<Fight> recorded;
    int marker=0,mode=0,round=1;
    int length() const {return int(inputs.size());}
};
struct StudioReplay : Exchange {
    static constexpr float sidebar=332;
    struct Scene {const char *title,*drill;};
    static constexpr Scene scenes[]={
        {"Last exchange",nullptr},{"Jab and recover","recover"},{"Knee and limp","knee-limp"},
        {"Footwork","footwork"},{"Guard and grab","guard-reply"},{"Step and jab","jab-step"},
        {"Body kick","kick-hit"},{"Counter","jab-interrupt"},{"Throw and rise","get-up"},
        {"Kick clash","kick-clash"},{"Jab clash","jab-clash"},{"Close jab string","jab-string"},{"Cover body kick","kick-guard"},
        {"Roll under pressure","ground-roll"},{"Hook guard","hook-guard"},
        {"Roll on landing","roll-early"},{"Quick rise","quick-rise"},{"Stay down","stay-down"},
        {"Push kick clash","push-meet"},{"Push against duck","push-duck"},{"Push to head","push-head"},
        {"Short hook","hook-close"},{"Push interrupted","push-interrupt"},
        {"Kick after sasae","turn-down-kick"},{"Roll clear","turn-roll-away"},{"Late roll","turn-roll-late"},
        {"Roll on impact","turn-roll-tap"},{"Push versus body kick","push-vs-round"},
        {"Breathing on the mat","rest-on-mat"}
    };
    static constexpr const char* trials[]={"Lands","Blocked","Misses","Interrupted"};
    struct Reading {
        int contact=0,guarded=0,hit=0,block=0;
        bool knockout=false,blockedOut=false,beaten=false;
        float damage=0,speed=0;
    };
    Move move=Lead;
    int trial=0;
    bool editing=false;
    Reading before,after;
    MoveEdit& edit() {return draft.edits[move];}
    void reshape(int part,int value) {
        auto numbers=edited(move,edit());
        const auto limit=editRange(move,part);
        numbers[part]=std::clamp(value,std::min(limit[0],numbers[part]),std::max(limit[1],numbers[part]));
        edit()=editTo(move,numbers);
    }
    void nudge(int part,int direction) {
        const int now=edited(move,edit())[part];
        if(part<MoveEdit::Power) {reshape(part,now+direction);return;}
        const auto& range=MoveEdit::ranges[part];
        int step=direction>0?range.low:range.high;
        while(step>range.low-1&&step<range.high+1&&(powered(move,step)-now)*direction<=0) step+=direction;
        reshape(part,direction>0?std::max(now,powered(move,step)):std::min(now,powered(move,step)));
    }
    std::array<int,3> phases(const MoveEdit& change) const {
        const auto numbers=edited(move,change);
        return {numbers[0]+athletes[recorded.front().player[0].id].delay,numbers[1],numbers[2]};
    }
    float edge(int part) const {
        const auto now=phases(draft.edits[move]);
        float ticks=0;
        for(int i=0;i<=part;i++) ticks+=now[i];
        return 24+ticks*tickWidth();
    }
    float tickWidth() const {
        int longest=0;
        for(int part=0;part<3;part++) longest+=phases({})[part]+MoveEdit::ranges[part].high;
        const auto now=phases(draft.edits[move]);
        return (sidebar-48)/std::max(longest,now[0]+now[1]+now[2]);
    }
    Tuning draft,preset;
    float angle=0,zoom=1,tilt=0,lift=0;
    bool hasPreset=false;
    const char *notice=nullptr;
    std::vector<Fight> preview;
    std::string saved;
    int clip=0,clips=0;
    uint32_t revision=0;
    bool inspecting=false,closeUp=false,canApply=true,fabric=false,markers=true;
    Inspection audit;
    void refresh() {audit={};revision++;closeUp=false;}
    void recenter() {angle=tilt=lift=0;zoom=1;closeUp=false;}
    void orbit(float horizontal,float vertical) {
        angle=std::remainder(angle+horizontal,2*pi);
        tilt=std::clamp(tilt+vertical,-.55f,1.16f);
    }
    void pan(float amount) {lift=std::clamp(lift+amount/zoom,-1.5f,1.5f);}
    void magnify(float factor) {zoom=std::clamp(zoom*factor,.65f,2.4f);}
    int scene=0,position=0,row=0;
    bool original=false,running=false,slow=false,guides=false,localFile=false;
    const std::vector<Fight>& frames() const {return original?recorded:preview;}
    const Fight& shown() const {return frames()[position];}
};
}
