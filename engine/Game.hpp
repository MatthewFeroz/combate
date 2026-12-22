#pragma once
#include "Keyboard.hpp"
#include <vector>

namespace fl {
enum Mode { Lab, Versus, Solo };
enum Panel { Play, Pause, Help, Stepping, Title };
enum Dummy { Manual, HighGuard, LowGuard, Crouch, GuardJab, RepeatJab, RepeatCross, Spar, Loop };
enum class Menu {
    None, Training, Local, Cpu, Title, Pause, Controls, Reset, Swap, Dummy, Record,
    Step, Slow, Volumes, Closer, Farther, Hud, Mute, Up, Down, OnePlayer, TwoPlayers,
    Accept, Cancel, PadSide, Orbit, Clay, Catch, ZoomIn, ZoomOut,
    Previous, Meter, Study, StudyLead, StudyDrive, StudyBodyCross, StudyHook, StudyChop, StudyRound, StudyPush, StudyKnee, StudyTrip, StudyTurn, StudyClinch
};
constexpr Menu studyCommands[]={Menu::None,Menu::StudyLead,Menu::StudyDrive,Menu::StudyBodyCross,Menu::StudyHook,Menu::StudyChop,Menu::StudyRound,Menu::StudyPush,Menu::StudyKnee,Menu::StudyTrip,Menu::StudyTurn,Menu::StudyClinch};
static_assert(std::size(studyCommands)==Clinch+1);
struct LabView {
    int focus=0;
    bool clay=false,catchHit=false,meter=false;
    float azimuth=0,elevation=.09f,range=1,offset=0;
    void zoom(float amount) {
        if(!focus) focus=1;
        range=std::clamp(range*std::exp(-amount),.32f,2.6f);
    }
};
enum Sound { Silence, Swing, Strike, Cover, Ground, Bell, Fracture };
struct Cue {
    Sound effect=Silence;
    float gain=0,pan=0;
};
struct LabFrame {
    Fight fight;
    Dummy dummy;
    int cursor,recorded,think,botKeys;
    uint32_t seed;
    bool recording;
};
struct Game {
    Fight fight;
    LabView view;
    Mode mode=Lab;
    Panel panel=Play,underlay=Play;
    Dummy dummy=Manual;
    Move study=Idle;
    bool swapped=false,volumes=false,hidden=false,slow=false,muted=false,recording=false;
    bool twoPlayers=false;
    bool pad[2]{},padSwap=false,scored=false;
    int wins[2]{},round=1,timer=3600,countdown=0,menuRow=0;
    int cursor=0,recorded=0,think=0,botKeys=0;
    uint32_t seed=3721,resets=0;
    std::array<uint16_t,600> tape{};
    std::vector<LabFrame> history;
    int head=0,available=0;
    float spacing=1.22f,studySpacing=1.22f,shake=0;
    Cue cue;
    void boot(const Rig *models);
    void reset(bool all);
    void command(Menu command,int ticksBack=1);
    void tick(uint16_t first,uint16_t second,bool step=false);
    void remember();
    const Fight &past(int ticksBack) const;
    void rewind(int ticksBack=1);
    uint16_t opponent();
    bool complete() const {return wins[0]>=2||wins[1]>=2;}
    bool live() const {return panel==Play&&!countdown&&fight.winner<0;}
    bool training() const {return mode==Lab;}
    int keyboardPlayers() const {return twoPlayers?2:1;}
    KeyboardLayout layout(int player) const {return player?SharedRight:twoPlayers?SharedLeft:Single;}
    bool followUp(int keys) const {
        if(fight.pin.owner>=0) return true;
        int choices=Low|Throw|(fight.player[0].judoka()?Jab|Cross:0);
        if(fight.tie.owner==0&&fight.tie.move==Clinch&&(keys&choices)) return true;
        return (keys&Throw)&&fight.player[1].doll.canRoll()&&!fight.player[1].doll.pinUsed;
    }
    Site mainInjury(int player) const;
    int reaction() const {return std::max(0,fight.frame-fight.last.frame);}
};
}
