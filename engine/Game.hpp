#pragma once
#include "Controls.hpp"
#include "Studio.hpp"
#include <vector>

namespace fl {
enum Mode { Lab, Versus, Solo };
enum Panel { Play, Pause, Help, Stepping, Title, Select, Studio, Lobby, Setup };
enum Dummy { Manual, HighGuard, LowGuard, Crouch, GuardJab, RepeatJab, RepeatCross, Spar, Loop };
enum class Lesson { Off, BodyKick, Guard, MovingGuard, Range, Sweep };
enum class Menu {
    None, Training, Local, Cpu, Pause, Controls, Reset, Swap, Dummy, Record,
    Step, Slow, Volumes, Closer, Farther, Hud, Mute, Up, Down, Left, Right,
    Accept, Cancel, Orbit, Clay, Catch, ZoomIn, ZoomOut,
    Studio, Tune, Timeline, Compare, Scene, Defaults, Apply, NextEvent, SavePreset, LoadPreset,
    Capture, OpenCapture, WatchCapture, BrowseCapture, RevealCapture, Inspect, NextIssue, FocusIssue, PageIssue, Markers, Fabric, Bookmark, ResetView,
    MovePage, Shape,
    OrbitLeft, OrbitRight, TiltUp, TiltDown, RaiseView, LowerView,
    FirstExchange, InfiniteHealth, RetryFinish,
    Online, Host, Join,
    Setup, SetupTab, SetupRow, Bind,
    Title, Roster, FirstFighter, SecondFighter, Previous, Meter, Study, StudyLead, StudyDrive, StudyBodyCross, StudyHook, StudyChop, StudyRound, StudyPush, StudyKnee, StudyTrip, StudyTurn, StudyClinch, StudySweep, StudyOsoto, StudyBodyDrop, StudyHipThrow
};
constexpr Menu studyCommands[]={Menu::None,Menu::StudyLead,Menu::StudyDrive,Menu::StudyBodyCross,Menu::StudyHook,Menu::StudyChop,Menu::StudyRound,Menu::StudyPush,Menu::StudyKnee,Menu::StudyTrip,Menu::StudyTurn,Menu::StudyClinch,Menu::StudySweep,Menu::StudyOsoto,Menu::StudyBodyDrop,Menu::StudyHipThrow};
static_assert(std::size(studyCommands)==MoveCount);
constexpr Menu studyCommand(uint16_t press,uint16_t keys) {
    Move move=readMove(press,keys,true),pick=move==Clinch?throwToward(keys&directions,true):Idle;
    return studyCommands[pick?pick:move];
}
struct LabView {
    int focus=0;
    bool clay=false,catchHit=false,meter=false;
    float azimuth=0,elevation=.09f,range=1,offset=0;
    void center(int target) {
        focus=target;
        azimuth=focus==2?.51f:focus==3?-.51f:0.f;
        elevation=.09f;range=1;offset=0;
    }
    void rotate(float turn,float tilt) {
        azimuth+=turn;
        elevation=std::clamp(elevation+tilt,-.82f,1.32f);
    }
    void zoom(float amount) {
        if(!focus) focus=1;
        range=std::clamp(range*math::exp(-amount),.32f,2.6f);
    }
};
enum Sound { Silence, Swing, Strike, Cover, Ground, Bell, Fracture };
inline Region strikeRegion(const Impact& hit) {
    if(hit.damage<=0||(hit.result!=Hit&&hit.result!=Counter&&hit.result!=Knockout)) return None;
    if(!isPunch(hit.move)&&!isKick(hit.move)) return None;
    if(hit.region==Skull&&(hit.site==Crown||hit.site==Jaw||eyeSite(hit.site))) return Skull;
    if(hit.region==Torso&&(hit.site==Ribs||hit.site==Pelvis)) return Torso;
    return hit.region==Base?Base:None;
}
struct Cue {
    Sound effect=Silence;
    float gain=0,pan=0;
    Region region=None;
    float impulse=0;
};
struct LabFrame {
    Fight fight;
    Dummy dummy;
    int cursor,recorded,think,botKeys,breakAt;
    uint32_t seed;
    bool recording,twoPlayers;
    ReplayInput keys{};
};
struct OnlineView {
    enum Step { Choosing, Hosting, Joining, Fighting };
    Step step=Choosing;
    int seat=0,row=0,fighter=0,ping=0;
    bool waiting=false,leaving=false,ready=false,rivalReady=false,rooms=false,finding=false;
    std::string address,mine,code,notice;
    bool playing() const {return step==Fighting;}
};
struct FinishPractice {
    int ready=0,length=0;
    std::array<float,2> originalHealth{};
};
struct Game {
    Fight fight;
    LabView view;
    Tuning trainingTuning;
    StudioReplay studio;
    const Fight &displayed() const {return panel==Studio?studio.shown():fight;}
    Mode mode=Lab;
    Panel panel=Play,underlay=Play;
    Dummy dummy=Manual;
    Move study=Idle;
    Lesson lesson=Lesson::Off;
    std::array<int,2> lineup{0,1};
    bool frontEnd=false,twoPlayers=false;
    OnlineView online;
    int keyboardPlayers() const {return twoPlayers&&!online.playing()?2:1;}
    Layout layout(int player) const {return online.playing()?Single:player?SharedRight:twoPlayers?SharedLeft:Single;}
    bool onePilot() const {return online.playing()||practicing()||mode==Solo;}
    Layout editing(int player) const {return controls.plugged(player)?Layout(FirstPad+player):player?SharedRight:controls.edit.split?SharedLeft:Single;}
    Layout editing() const {return editing(controls.edit.player);}
    bool offers(int setting) const {
        bool gamepad=isPad(editing());
        return setting==Controls::Split?!gamepad&&!controls.edit.player:setting==Controls::Copy?gamepad:true;
    }
    const Pad *holding(int player) const {return onePilot()?controls.latest():controls.seated(player);}
    Layout device(int player) const {return !pad[player]?layout(player):player&&!onePilot()?SecondPad:FirstPad;}
    std::string button(int player,Command action) const {
        auto held=holding(player);
        return controls.bindings.name(device(player),action,held&&held->sony());
    }
    std::string menuButton(Command action) const {
        auto held=controls.latest();
        return Bindings{}.name(FirstPad,action,held&&held->sony());
    }
    bool padMenus() const {return controls.plugged()&&!controls.typing;}
    uint16_t input(int player) const {
        return controls.read(player,player<keyboardPlayers()?layout(player):LayoutCount,onePilot()&&!player);
    }
    bool volumes=false,hidden=false,slow=false,muted=false,recording=false;
    Controls controls;
    bool pad[2]{},scored=false;
    bool guardLesson() const {return lesson==Lesson::Guard||lesson==Lesson::MovingGuard;}
    int wins[2]{},round=1,timer=3600,countdown=0,menuRow=0;
    int cursor=0,recorded=0,think=0,botKeys=0,breakAt=-1;
    uint32_t seed=3721,resets=0;
    std::array<uint16_t,Exchange::capacity> tape{};
    std::vector<LabFrame> history;
    Exchange lastRound;
    FinishPractice practice;
    int head=0,available=0;
    float spacing=1.22f,studySpacing=1.22f,shake=0;
    Cue cue;
    static constexpr Menu titleItems[]={Menu::Cpu,Menu::Local,Menu::Online,Menu::Training,Menu::FirstExchange,Menu::OpenCapture,Menu::Setup};
    static constexpr Menu pauseItems[]={Menu::Pause,Menu::Reset,Menu::Controls,Menu::Setup,Menu::WatchCapture,Menu::Mute,Menu::Roster,Menu::Title};
    static constexpr Menu trainingItems[]={Menu::Dummy,Menu::Record,Menu::InfiniteHealth,Menu::Farther,Menu::Slow,Menu::Orbit,Menu::Meter,Menu::Volumes,Menu::Catch,Menu::Study,Menu::Clay,Menu::Hud,Menu::Studio};
    static constexpr int pauseCount=int(std::size(pauseItems));
    Menu choice() const {return panel==Title?titleItems[menuRow]:menuRow<pauseCount?pauseItems[menuRow]:trainingItems[menuRow-pauseCount];}
    void boot(const Rig *models);
    void reset(bool all);
    void command(Menu command,int ticksBack=1);
    void setup(Menu command,int choice);
    void bind(int code);
    void seatPads();
    void tick(uint16_t first,uint16_t second,bool step=false);
    void remember();
    Exchange exchange() const;
    const Fight &past(int ticksBack) const;
    void rewind(int ticksBack=1);
    uint16_t opponent(int slot=1);
    bool complete() const {return wins[0]>=2||wins[1]>=2;}
    bool canRetryFinish() const {return frontEnd&&mode==Solo&&panel==Play&&complete()&&fight.winner>=0&&available;}
    bool practicing() const {return practice.length>0;}
    bool practiceDone() const {return practicing()&&(fight.winner>=0||available>=practice.length);}
    bool live() const {return panel==Play&&!countdown&&fight.winner<0;}
    bool training() const {return mode==Lab;}
    bool followUp(int keys) const {
        if(fight.pin.owner>=0||fight.player[1].doll.active) return true;
        int choices=Low|Jab|(fight.player[0].judoka()?Cross|Kick|directions:0);
        return fight.tie.owner==0&&fight.tie.move==Clinch&&(keys&choices);
    }
    Site mainInjury(int player) const;
    int reaction() const {return std::max(0,fight.frame-fight.last.frame);}
};
}
