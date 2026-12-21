#include "CombatSession.h"
#include "Contact.hpp"
#include "Fitted.hpp"
#include "ReadExchange.h"
#include "Hud.hpp"
#include "PinSurface.h"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <string_view>
#include <fstream>

#ifdef NDEBUG
#error Playtest checks require assertions
#endif

using namespace fl;

static void pinSurface() {
    using namespace fl::surface;
    std::vector<Vec> low,high;
    Tree mesh;
    for(int i=0;i<6;i++) {
        float start=-.12f+.04f*i;
        int base=int(low.size());
        for(float x:{start,start+.04f}) for(float z:{-.12f,.12f}) {
            low.push_back({x,.41f+z*.5f,z});
            high.push_back({x,.42f+z*.5f,z});
        }
        mesh.faces.push_back({base,base+1,base+2,true});
        mesh.faces.push_back({base+3,base+1,base+2,true});
    }
    mesh.build(low);
    Sheet bottom,top;
    bottom.fit(mesh,low);
    top.fit(mesh,high);
    auto separated=verticalGap(bottom,top,{});
    assert(separated.samples==400&&separated.overlaps==0&&std::abs(separated.minimum-10)<.001f);
    auto reversed=verticalGap(top,bottom,{});
    assert(reversed.samples==400&&reversed.overlaps==400&&std::abs(reversed.median+10)<.001f);
    for(auto& p:high) p.y+=p.x-.01f;
    top.fit(mesh,high);
    auto tilted=verticalGap(bottom,top,{});
    assert(tilted.samples==400&&tilted.overlaps==200&&std::abs(tilted.minimum+95)<.001f);
    assert(std::abs(tilted.median)<.001f);
    assert(verticalGap(bottom,top,{.12f,0,0}).samples==200);
    assert(!verticalGap(bottom,top,{1,0,0}).samples);
    for(auto& f:mesh.faces) f.cloth=false;
    assert(!verticalGap(bottom,top,{}).samples);
}

static void start(CombatSession& session,int a,int b,bool shared) {
    auto& game=session.game;
    assert(std::ifstream("assets/grappler.rig",std::ios::binary).read((char*)&session.rigs[0],sizeof(Rig)));
    assert(std::ifstream("assets/striker.rig",std::ios::binary).read((char*)&session.rigs[1],sizeof(Rig)));
    game.boot(session.rigs);
    game.frontEnd=true;
    game.lineup={a,b};
    session.command(Menu::Title);
    session.command(shared?Menu::TwoPlayers:Menu::OnePlayer);
}

static void rounds(int a,int b,bool press) {
    CombatSession session;
    start(session,a,b,false);
    auto& game=session.game;
    session.command(Menu::Accept);
    assert(game.panel==Select&&game.mode==Solo);
    session.command(Menu::Accept);
    assert(game.panel==Play&&game.countdown);
    int ticks=0,catches=0,breaks=0,lands=0,pins=0,rounds=0;
    int jabs=0,misses=0,blocks=0,contests=0;
    int starts=0,grounded=0,riseCatches=0,ready=0,shortWindow=0;
    bool onMat=false;
    while(!game.complete()&&ticks<24000) {
        auto& fight=game.fight;
        auto& self=fight.player[0];
        int input=0;
        if(game.live()) {
            bool tap=!(self.input&attacks);
            if(fight.pin.owner==0) input=Guard;
            else if(fight.pin.owner==1) input=Far|(tap&&fight.pin.age>=Pin::entry?Throw:0);
            else if(fight.tie.owner==0) input=fight.tie.move==Clinch&&fight.tie.age==12?(self.judoka()?Far:Low):0;
            else if(fight.tie.owner==1||self.doll.active) input=Guard;
            else if(fight.canPin(0)&&tap) input=Throw;
            else if(self.phase()==Free||self.phase()==Shield) {
                int forward=dot(fight.player[1].pos-self.pos,fight.axis)>0?Right:Left;
                if(press) input=fight.separation()>.86f?forward|Guard:tap?forward|Throw:0;
                else input=fight.separation()>1.12f?forward:tap?Jab:0;
            }
        }
        auto serial=fight.serial;
        bool held=fight.tie.owner==0;
        auto& rival=fight.player[1];
        bool down=rival.doll.active;
        bool canMove=!down&&rival.move==Idle&&!rival.stun&&!rival.guardStun;
        bool moving=game.live()&&!fight.freeze&&fight.tie.owner<0&&fight.pin.owner<0;
        bool reaching=self.move==Clinch;
        int age=fight.tie.age;
        int round=game.round;
        assert(session.advance(1./60,input,0)==1);
        ++ticks;
        if(round!=game.round) {
            assert(game.round==round+1&&game.countdown&&game.lastRound.length());
            assert(game.exchange().recorded.back().winner>=0);
            continue;
        }
        if(press&&moving) {
            if(!reaching&&self.move==Clinch) {
                ++starts;
                onMat=down;
                grounded+=down;
                ready=0;
            }
            if((reaching||self.move==Clinch)&&canMove) ++ready;
        }
        if(fight.serial!=serial) {
            auto result=fight.last.result;
            if(result==Grabbed&&fight.tie.owner==0) {
                ++catches;
                riseCatches+=onMat;
                shortWindow+=ready<9;
            }
            if(result==Broken&&held&&(fight.player[1].input&Throw)) {
                ++breaks;
                assert(age<Tie::breakFrames);
            }
            contests+=result==Broken&&!held&&fight.pin.owner<0&&self.stun>0;
            lands+=result==Thrown&&fight.last.attacker==0;
            pins+=result==Pinned&&fight.pin.owner==0;
            if(fight.last.move==Lead&&fight.last.attacker==0) {
                ++jabs;
                misses+=result==Miss;
                blocks+=result==Blocked;
            }
        }
        if(game.scored&&game.round>rounds) ++rounds;
    }
    assert(game.complete()&&rounds>=2&&game.exchange().length());
    std::printf("  %d%d %-8s %d rounds, %d-%d, %d updates. ",a,b,press?"pressure":"jab",
                rounds,game.wins[0],game.wins[1],ticks);
    if(press) {
        assert(riseCatches<=grounded&&catches-riseCatches<=starts-grounded);
        std::printf("%d catches, %d CPU breaks, %d landings, %d pins, %d contests, "
                    "%d grab starts, %d/%d caught from ground starts, %d caught with <9 free ticks\n",
                    catches,breaks,lands,pins,contests,starts,riseCatches,grounded,shortWindow);
    }
    else std::printf("%d jabs, %d misses, %d blocks\n",jabs,misses,blocks);
    session.command(Menu::Accept);
    assert(game.round==1&&!game.wins[0]&&!game.wins[1]&&game.mode==Solo&&game.countdown);
    assert(!game.available&&!game.lastRound.length()&&game.fight.winner<0);
    while(game.countdown) session.advance(1./60,0,0);
    session.advance(1./60,Low,0);
    assert(game.fight.player[0].move==Chop);
}

static void breaks(int a,int b) {
    CombatSession session;
    start(session,a,b,true);
    auto& game=session.game;
    game.spacing=.8f;
    session.command(Menu::Training);
    session.command(Menu::Accept);
    assert(game.live()&&game.training()&&game.twoPlayers);
    for(int attacker:{0,1}) for(int delay:{0,Tie::breakFrames-1,Tie::breakFrames}) {
        session.sample(0,0);
        session.command(Menu::Reset);
        auto& fight=game.fight;
        auto advance=[&](int first,int second) {session.advance(1./60,attacker?second:first,attacker?first:second);};
        advance(facingKeys(Right|Throw,!attacker),0);
        for(int t=0;t<25&&fight.tie.owner<0;t++) advance(0,0);
        assert(fight.tie.owner==attacker);
        for(int t=0;t<delay;t++) advance(0,0);
        assert(fight.tie.age==delay);
        advance(0,Throw);
        assert((fight.last.result==Broken)==(delay<Tie::breakFrames));
    }
}

static void sparring(int a,int b) {
    CombatSession session;
    start(session,a,b,false);
    auto& game=session.game;
    auto& fight=game.fight;
    game.spacing=.8f;
    session.command(Menu::Training);
    session.command(Menu::Accept);
    game.dummy=Spar;
    game.seed=3724;
    session.advance(1./60,Right|Throw,0);
    for(int t=0;t<25&&fight.tie.owner<0;t++) session.advance(1./60,0,0);
    assert(fight.tie.owner==0&&fight.tie.age==0);
    int caught=game.available;
    while(fight.tie.owner==0&&game.available-caught<Tie::breakFrames) session.advance(1./60,0,0);
    int delay=game.available-caught;
    assert(delay>=Tie::escapeFrames-1&&delay<=Tie::breakFrames&&fight.last.result==Broken);
    assert((fight.player[1].input&Throw)&&game.breakAt==-1);
    std::vector<uint32_t> first,second;
    auto original=game.exchange();
    assert(ExchangeFormat::write(original,first));
    session.command(Menu::Previous,delay);
    assert(fight.tie.owner==0&&game.breakAt>=0);
    for(int i=0;i<delay;i++) session.command(Menu::Step);
    auto replayed=game.exchange();
    assert(ExchangeFormat::write(replayed,second)&&first==second);
    if(a) return;
    session.command(Menu::Reset);
    game.seed=3;
    for(int t=1;t<=80;t++) {
        bool trip=fight.tie.owner==0&&fight.tie.move==Clinch&&fight.tie.age==12;
        session.advance(1./60,t==1?Throw:trip?Far:0,0);
        assert(fight.last.result!=Broken);
    }
    assert(fight.last.result==Thrown&&fight.last.move==Trip);
}

static void camera(CombatSession& session) {
    auto& studio=session.game.studio;
    const auto position=studio.position;
    const auto revision=studio.revision;
    const auto draft=studio.draft;
    auto lens=[&](float aspect) {
        Presentation renderer;
        renderer.prepare(studio.shown(),0,0,0,aspect);
        renderer.frameStudio(studio);
        const auto& l=renderer.lens;
        assert(l.eye.y>=.08999f&&l.vertical.y>0&&std::abs(length(l.ray)-1)<.00001f);
        auto aim=l.project(l.center,renderer.ui);
        assert(std::abs(aim.x-(renderer.ui.width+studio.sidebar)*.5f)<.001f);
        assert(std::abs(aim.y-(renderer.ui.height-57)*.5f)<.001f);
        return l;
    };
    auto initial=lens(16.f/9);
    for(auto step:{Menu::OrbitRight,Menu::TiltUp,Menu::RaiseView,Menu::ZoomIn}) session.command(step);
    auto moved=lens(16.f/9);
    assert(moved.ray.y<initial.ray.y&&moved.center.y>initial.center.y&&moved.zoomX>initial.zoomX);
    assert(length(moved.axis-initial.axis)>.1f);
    for(auto step:{Menu::OrbitLeft,Menu::TiltDown,Menu::LowerView,Menu::ZoomOut})
        for(int i=0;i<35;i++) session.command(step);
    assert(studio.tilt==-.55f&&studio.zoom==.65f&&studio.lift==-1.5f);
    for(float aspect:{4.f/3,16.f/9,21.f/9}) lens(aspect);
    for(auto step:{Menu::OrbitRight,Menu::TiltUp,Menu::RaiseView,Menu::ZoomIn})
        for(int i=0;i<35;i++) session.command(step);
    assert(studio.tilt==1.16f&&studio.zoom==2.4f&&studio.lift==1.5f);
    for(float aspect:{4.f/3,16.f/9,21.f/9}) lens(aspect);
    studio.closeUp=true;
    session.command(Menu::ResetView);
    auto reset=lens(16.f/9);
    assert(!studio.closeUp&&reset.zoomX==initial.zoomX&&length(reset.eye-initial.eye)==0);
    assert(studio.position==position&&studio.revision==revision&&studio.draft==draft&&studio.original&&!studio.running);
}

static void breathing(int first,int second,int delay) {
    CombatSession session;
    start(session,first,second,false);
    session.command(Menu::FirstExchange);
    for(int i=0;i<delay;i++) session.advance(1./60,0,0);
    session.command(Menu::Studio);
    session.command(Menu::Closer);
    auto& s=session.game.studio;
    assert(s.running&&s.length()==440);
    float low=0,high=0,previous=0,peakStep=0;
    for(int i=0;i<=s.length();i++) {
        auto& fight=s.frames()[i];
        const auto& down=fight.player[1];
        float travel=fight.ribTravel(1,down.pose);
        assert(travel==s.recorded[i].ribTravel(1,s.recorded[i].player[1].pose));
        if(!down.doll.active||down.doll.ground<0) assert(travel==0);
        if(i>=80&&i<=330) {
            assert(down.doll.waiting(down.input));
            auto flat=down.pose;
            flat.expansion=0;
            auto a=targets(down,flat)[1],b=targets(down,down.pose)[1];
            Vec normal=flat.rotation[Waist].z;
            assert(length((a.from-normal*a.radius)-(b.from-normal*b.radius))<.000001f);
            assert(std::abs(dot(b.from-a.from,normal)+(b.radius-a.radius)-travel)<.000001f);
            low=std::min(low,travel);
            high=std::max(high,travel);
        }
        peakStep=std::max(peakStep,std::abs(travel-previous));
        previous=travel;
    }
    assert(!s.frames().back().player[1].doll.active&&high-low>.010f&&peakStep<.003f);
    session.command(Menu::Timeline,130);
    assert(!s.running&&session.advance(.1,0,0)==0&&s.position==130);
    auto stopped=s.shown();
    stopped.freeze=3;
    for(int i=0;i<3;i++) {
        stopped.tick(0,Duck);
        assert(stopped.player[1].breathPhase==s.shown().player[1].breathPhase);
        assert(stopped.player[1].pose.expansion==s.shown().player[1].pose.expansion);
    }
    Fight pin;
    pin.reset(session.rigs,.80f,std::array<int,2>{first,second});
    for(int i=1;i<=124;i++) pin.tick(i==1?Near|Throw:i==70?Throw:i>70?Guard:0,0);
    assert(pin.pin.owner==0&&pin.pin.pressure>.99f);
    assert(pin.ribTravel(0,pin.player[0].interrupted)==0);
    float phases[]={pin.player[0].breathPhase,pin.player[1].breathPhase};
    pin.timeout();
    for(int i=0;i<80;i++) {
        pin.tick(0,0);
        for(int slot:{0,1}) {
            auto& f=pin.player[slot];
            assert(f.breathPhase!=phases[slot]);
            phases[slot]=f.breathPhase;
        }
        auto& bottom=pin.player[1];
        assert(std::abs(bottom.pose.expansion)<=.4f*std::abs(bottom.landedBreath()));
    }
    for(auto kind:{Collapse::None,Collapse::Leg,Collapse::Fold}) {
        Fight result;
        result.reset(session.rigs,1.2f,std::array<int,2>{first,second});
        result.player[1].vitality=0;
        result.checkFinish();
        auto& down=result.player[1];
        assert(result.winner==0&&down.doll.active);
        down.doll.collapse=kind;
        float bottom=0,top=0;
        for(int i=0;i<400;i++) {
            result.tick(0,0);
            if(i<160) continue;
            assert(down.doll.ground>1.55f);
            if(kind!=Collapse::None) assert(result.ribTravel(1,down.doll.start)==0);
            float value=result.ribTravel(1,down.pose);
            bottom=std::min(bottom,value);
            top=std::max(top,value);
        }
        assert(top-bottom>.003f);
    }
    std::printf("  %d%d delay %d, sweep %.3f mm requested range, max step %.3f mm\n",
        first,second,delay,1000*(high-low),1000*peakStep);
}

static std::vector<uint32_t> play(CombatSession& session,Lesson lesson,int hz) {
    auto& game=session.game;
    assert(game.panel==Play&&game.lesson==lesson&&game.training());
    assert(game.dummy==(!game.twoPlayers&&game.guardLesson()?HighGuard:Manual));
    const int button=lesson==Lesson::Sweep?Near|Throw:Kick;
    for(int frame=0;frame<hz*2;frame++) {
        int defense=game.twoPlayers&&game.guardLesson()?Guard:0;
        if(defense&&lesson==Lesson::MovingGuard&&frame>=hz/6&&frame<hz/3) defense|=Far;
        session.advance(1./hz,frame<hz/10?button:0,defense);
    }
    assert(game.available==120);
    const auto& event=game.fight.last;
    assert(event.move==(lesson==Lesson::Sweep?FootSweep:Round));
    assert(event.result==(lesson==Lesson::BodyKick?Hit:game.guardLesson()?Blocked:lesson==Lesson::Range?Miss:Thrown));
    assert(!game.guardLesson()||game.fight.player[1].vitality==maxVitality);
    auto take=game.exchange();
    assert(take.length()==120);
    if(game.guardLesson()) for(int tick=1;tick<=120;tick++) {
        int start=game.twoPlayers?11:10;
        bool step=lesson==Lesson::MovingGuard&&tick>=start&&tick<start+10;
        assert(take.inputs[tick-1].second==(step?Guard|Far:Guard));
    }
    std::vector<uint32_t> original,replay;
    Exchange loaded;
    assert(ExchangeFormat::write(take,original));
    assert(ExchangeFormat::read(loaded,original,session.rigs));
    session.review(std::move(loaded),"Playtest",0,1);
    assert(game.studio.inspecting&&game.studio.original);
    camera(session);
    session.command(Menu::Compare);
    auto preview=game.exchange();
    assert(ExchangeFormat::write(preview,replay)&&original==replay);
    session.command(Menu::Cancel);
    assert(game.panel==Play&&game.lesson==lesson);
    return original;
}

static void practice(int a,int b,int slot) {
    CombatSession session;
    start(session,a,b,true);
    auto& game=session.game;
    auto& fight=game.fight;
    game.spacing=.90f;
    session.command(Menu::Training);
    session.command(Menu::Accept);
    assert(game.panel==Play&&game.training()&&!fight.infiniteHealth);
    Presentation display;
    Hud hud;
    assert(std::ifstream("assets/type.bin",std::ios::binary).read((char*)display.ui.glyphs,sizeof(display.ui.glyphs)));
    auto toggle=[&](bool visible){
        hud.layout(display,game);
        int found=0;
        for(const auto& w:hud.widgets) if(w.action==Menu::InfiniteHealth) {
            assert(hud.pick({w.left+w.width*.5f,w.top+w.height*.5f}).action==w.action);
            for(const auto& item:hud.widgets) if(&item!=&w)
                assert(item.left>=w.left+w.width||w.left>=item.left+item.width||item.top>=w.top+w.height||w.top>=item.top+item.height);
            ++found;
        }
        assert(found==int(visible));
    };
    auto drill=[&](bool infinite) {
        float damage=0;
        int contacts=0;
        for(int t=1;t<=600&&fight.winner<0&&damage<maxVitality*1.25f;t++) {
            const auto &p=fight.player[slot];
            int input=p.phase()==Free?(fight.separation()>.96f?facingKeys(Right,slot==0):Cross):0;
            int serial=fight.serial;
            session.advance(1./60,slot?0:input,slot?input:0);
            if(infinite) {
                assert(fight.winner<0);
                for(auto &f:fight.player) {
                    assert(f.vitality==maxVitality&&f.recoverable==0&&f.body.peak(Crown,RightEye)==0);
                    assert(f.body.hand(0)==0&&f.body.hand(sideStride)==0);
                }
            }
            if(fight.serial!=serial&&fight.last.hits) {
                auto &hit=fight.last;
                assert(hit.damage>0&&hit.localDamage>0&&hit.attacker==slot);
                if(infinite) assert(hit.result==Hit&&fight.player[1-slot].stun);
                if(!contacts) assert(hit.staminaLoss>0&&fight.player[slot].balance<100&&fight.player[1-slot].balance<100);
                damage+=hit.damage;
                contacts++;
            }
        }
        std::printf("Practice %d%d P%d infinite %d hits %d dmg %.2f winner %d\n",a,b,slot+1,infinite,contacts,damage,fight.winner);
        assert(contacts>=2&&(infinite?damage>maxVitality:fight.winner==slot));
    };
    toggle(true);
    drill(false);
    session.command(Menu::InfiniteHealth);
    assert(fight.infiniteHealth&&fight.winner<0&&game.available==0);
    session.command(Menu::Reset);
    assert(fight.infiniteHealth);
    drill(true);
    auto take=game.exchange();
    Exchange loaded;
    std::vector<uint32_t> original,encoded;
    assert(ExchangeFormat::write(take,original));
    assert(ExchangeFormat::read(loaded,original,session.rigs));
    for(const auto &state:loaded.recorded) assert(state.infiniteHealth);
    assert(ExchangeFormat::write(loaded,encoded)&&encoded==original);
    take.mode=Solo;
    assert(!ExchangeFormat::write(take,encoded));
    take.mode=Lab;
    take.recorded.back().infiniteHealth=false;
    assert(!ExchangeFormat::write(take,encoded));
    session.review(std::move(loaded),"Practice",0,1);
    session.command(Menu::Compare);
    auto preview=game.exchange();
    assert(ExchangeFormat::write(preview,encoded)&&encoded==original);
    session.command(Menu::Cancel);
    session.command(Menu::Pause);
    session.command(Menu::Right);
    session.command(Menu::Up);
    assert(game.panel==Pause&&game.pauseChoice()==Menu::InfiniteHealth);
    toggle(true);
    session.command(Menu::Accept);
    assert(game.panel==Pause&&!fight.infiniteHealth&&!game.available);
    session.command(Menu::Pause);
    drill(false);
    for(auto mode:{Menu::Local,Menu::Cpu,Menu::Roster,Menu::Title}) {
        if(!game.training()||game.panel!=Play) {
            session.command(Menu::Title);
            session.command(Menu::Training);
            session.command(Menu::Accept);
        }
        assert(!fight.infiniteHealth);
        session.command(Menu::InfiniteHealth);
        assert(fight.infiniteHealth);
        session.command(mode);
        assert(!fight.infiniteHealth);
        toggle(false);
        session.command(Menu::InfiniteHealth);
        assert(!fight.infiniteHealth);
        if(mode==Menu::Local||mode==Menu::Cpu) {
            assert(game.mode==(mode==Menu::Local?Versus:Solo));
            session.command(Menu::Pause);
            toggle(false);
            session.command(Menu::InfiniteHealth);
            assert(!fight.infiniteHealth);
        }
    }
}

static void repeatInput(int slot,int hz) {
    auto run=[&](int button,bool between,bool cancel) {
        CombatSession session;
        start(session,0,1,true);
        auto &game=session.game;
        game.spacing=.80f;
        session.command(Menu::Training);
        session.command(Menu::Accept);
        assert(game.training()&&game.twoPlayers&&game.live());
        int first=slot?0:button,second=slot?button:0;
        int hold=button==Throw?20:button==Jab?10:4;
        auto frames=[&](int count) {
            for(int i=0;i<count*hz/ticksPerSecond;++i) session.advance(1./hz,first,second);
        };
        frames(hold);
        session.sample(0,0);
        if(!between) session.advance(1./60,0,0);
        session.sample(first,second);
        if(cancel) {
            session.command(Menu::Studio);
            assert(game.panel==Studio);
            session.command(Menu::Cancel);
        }
        if(!between) session.advance(1./60,first,second);
        frames(between?30:28);
        auto take=game.exchange();
        assert(take.length()==hold+30);
        auto keys=[&](int i) {return slot?take.inputs[i].second:take.inputs[i].first;};
        assert(keys(hold-1)==button);
        if(cancel) {
            for(int i=hold;i<take.length();++i) assert(!(keys(i)&attacks));
        } else {
            assert(!keys(hold)&&keys(hold+1)==button);
            if(button&directions) assert(take.recorded[hold+2].player[slot].footwork.burst==10);
            if(button==Throw) assert(take.recorded[hold+6].tie.move==Clinch);
        }
        std::vector<uint32_t> words;
        assert(ExchangeFormat::write(take,words));
        return words;
    };
    for(int key:{int(slot?Right:Left),int(Jab),int(Throw)}) assert(run(key,true,false)==run(key,false,false));
    run(Jab,true,true);
}

static void retreatingGrip(int slot) {
    CombatSession session;
    start(session,0,0,true);
    auto &f=session.game.fight;
    f.reset(session.rigs,.80f,{0,0});
    auto step=[&](int tick) {
        int grab=tick==1?facingKeys(Left|Throw,slot==0):0;
        int retreat=facingKeys(Left,slot==1);
        f.tick(slot?retreat:grab,slot?grab:retreat);
    };
    for(int t=1;t<=16;t++) step(t);
    assert(f.player[slot].gripLackedSupport&&!f.serial);
    Exchange take,loaded;
    take.recorded.push_back(f);
    int away=facingKeys(Left,slot==1);
    take.inputs.push_back({uint16_t(slot?away:0),uint16_t(slot?0:away)});
    step(17);
    assert(f.last.result==Miss&&f.last.move==Sasae&&f.last.unsupported);
    take.recorded.push_back(f);
    std::vector<uint32_t> raw,rerun;
    assert(ExchangeFormat::write(take,raw)&&ExchangeFormat::read(loaded,raw,session.rigs));
    assert(loaded.recorded.front().player[slot].gripLackedSupport);
    session.review(std::move(loaded),"Retreat",0,1);
    session.command(Menu::Compare);
    auto preview=session.game.exchange();
    assert(ExchangeFormat::write(preview,rerun)&&rerun==raw);
}

static void impacts(const char* path,const Exchange& take) {
    constexpr const char* events[]={"","miss","hit","block","crush","counter","break","land","ko","grab","pin","release","clash"};
    static_assert(std::size(events)==Clash+1);
    auto name=std::filesystem::path(path).stem().string();
    for(int t=1;t<=take.length();++t) {
        const auto &after=take.recorded[t],&before=take.recorded[t-1];
        if(after.serial==before.serial) continue;
        for(const auto &h:{after.last,after.trade}) {
            if(h.result==Quiet) continue;
            int a=h.attacker,b=1-a;
            const Fighter &p=after.player[a],&v=after.player[b];
            float added=0,peak=0;
            int site=SiteCount;
            for(int i=0;i<SiteCount;i++) {
                float value=p.body.injury(Site(i));
                added+=std::max(0.f,value-before.player[a].body.injury(Site(i)));
                if(value>peak) {site=i;peak=value;}
            }
            std::printf("%s,%d,%d,%d,%d,%s,%s,%s,%s,%.4f,%.4f,%.4f,%d,%d,%.4f,%.4f,%.4f,%.4f,%s,%.4f,%.4f,%d,%d,%d,%d,%d,%d,%d,%.5f,%.5f,%d,%d\n",
                name.c_str(),t,a+1,p.id,v.id,moves[h.move].name,boxing[h.route].label,events[h.result],
                h.site==SiteCount?"":siteNames[h.site],h.damage,h.localDamage,h.impulse,h.hits,h.gap,h.totalDamage,
                before.player[b].vitality-v.vitality,before.player[b].balance-v.balance,p.balance,
                site==SiteCount?"":siteNames[site],peak,added,int(p.body.critical()),int(v.body.critical()),int(v.guarding),
                int(h.shoe),int(v.doll.active),int(p.downKick()),h.advantage,v.doll.ground,h.fraction,v.guardStun,v.stun);
        }
    }
}

static void ribPose(const char* path,const Exchange& take) {
    std::string source=path;
    for(size_t pos=0;(pos=source.find('"',pos))!=std::string::npos;pos+=2) source.insert(pos,1,'"');
    for(int t=0;t<=take.length();++t) {
        const auto& frame=take.recorded[t];
        if(frame.pin.owner<0) continue;
        for(int slot:{0,1}) {
            const auto& body=frame.player[slot];
            const auto& rig=frame.rigs[body.id];
            const auto& pose=body.pose;
            Vec hub=ribPivot(body,rig,pose);
            Basis axis=partway(pose,Waist,Chest,.65f);
            std::printf("\"%s\",%d,%d,%d,%d,%d,%.4f,%.4f",source.c_str(),t,slot+1,body.id,frame.pin.owner+1,
                        frame.pin.age,frame.pin.bridge,frame.pin.pressure);
            for(Vec v:{hub,axis.x,axis.y,axis.z,pose.at[Root],pose.at[Head]})
                std::printf(",%.7f,%.7f,%.7f",v.x,v.y,v.z);
            if(slot==frame.pin.owner) {
                const auto& down=frame.player[1-slot];
                int hand=dot(cross(up,down.forward),frame.pin.destination-down.pos)>0;
                auto shape=handShape(frame.rigs[down.id],down.pose,hand);
                auto hit=fingerContact(shape,gripClothing(body,pose),up);
                auto socket=pose.at[Shoulder+hand*sideStride];
                Vec offset=pose.rotation[Chest].inverse()*(down.pose.at[Wrist+hand*sideStride]-socket);
                std::printf(",%c,%.3f,%.5f,%.5f,%.5f,%.6f,%.6f,%.6f",hand?'R':'L',hit.gap*1000,
                            hit.normal.x,hit.normal.y,hit.normal.z,offset.x,offset.y,offset.z);
            } else std::printf(",,,,,,,,");
            std::puts("");
        }
    }
}

static bool replay(const char* path,bool inspect,bool ribs) {
    CombatSession session;
    start(session,0,1,false);
    std::vector<uint32_t> raw,simulated;
    Exchange take;
    if(!readExchange(path,session.rigs,take,raw)) return false;
    if(inspect) {impacts(path,take);return true;}
    session.review(std::move(take),"Playtest",0,1);
    session.command(Menu::Compare);
    auto preview=session.game.exchange();
    if(!ExchangeFormat::write(preview,simulated)||raw!=simulated) return false;
    if(ribs) {ribPose(path,preview);return true;}
    constexpr const char* events[]={"","miss","hit","block","crush","counter","break","land","ko","grab","pin","release","clash"};
    static_assert(std::size(events)==Clash+1);
    std::printf("%s  %d ticks exact\n",path,preview.length());
    for(int t=1;t<=preview.length();t++) {
        auto& frame=preview.recorded[t];
        if(frame.serial==preview.recorded[t-1].serial) continue;
        for(auto& hit:{frame.last,frame.trade}) if(hit.result!=Quiet)
            std::printf("  %3d  P%d  %s  %s  %s  %.2f damage\n",t,hit.attacker+1,moves[hit.move].name,
                events[hit.result],hit.site==SiteCount?"":siteNames[hit.site],hit.damage);
    }
    return true;
}

int main(int argc,char** argv) {
    if(argc==2&&std::string_view(argv[1])=="--practice") {
        for(int slot:{0,1}) for(int hz:{30,60,120}) repeatInput(slot,hz);
        for(int slot:{0,1}) retreatingGrip(slot);
        for(int a:{0,1}) for(int b:{0,1}) for(int slot:{0,1}) practice(a,b,slot);
        return 0;
    }
    bool inspect=argc>1&&std::string_view(argv[1])=="--impacts";
    if(inspect) {
        if(argc<3) return 1;
        std::puts("case,tick,attacker,source,target,move,string,event,site,damage,local_damage,impulse,hits,gap,combo_total,hp_loss,stamina_loss,attacker_stamina,attacker_site,attacker_peak,attacker_added,attacker_critical,target_critical,guarding,shoe,ground,ground_kick,advantage,ground_s,fraction,guard_stun,stun");
    }
    bool ribs=argc>1&&std::string_view(argv[1])=="--rib-pose";
    if(ribs&&argc<3) return 1;
    if(ribs) std::puts("file,tick,slot,id,owner,age,bridge,pressure,x,y,z,side_x,side_y,side_z,up_x,up_y,up_z,"
                       "front_x,front_y,front_z,root_x,root_y,root_z,head_x,head_y,head_z,"
                       "frame_hand,proxy_gap_mm,nx,ny,nz,wrist_x,wrist_y,wrist_z");
    for(int i=(inspect||ribs)?2:1;i<argc;i++) if(!replay(argv[i],inspect,ribs)) {
        std::fprintf(stderr,"Invalid or non-reproducible exchange: %s\n",argv[i]);
        return 1;
    }
    if(argc>1) return 0;
    for(int a:{0,1}) for(int b:{0,1}) {
        breaks(a,b);
        sparring(a,b);
        for(bool pressure:{false,true}) rounds(a,b,pressure);
    }
    std::puts("8 solo matches and rematches, 24 human break checks, 4 CPU break rewinds and 2 clinch conversions passed.");
    pinSurface();
    for(int a:{0,1}) for(int b:{0,1}) for(int delay:{0,30}) breathing(a,b,delay);
    for(int a:{0,1}) for(int b:{0,1}) for(bool shared:{false,true}) {
        CombatSession session;
        start(session,a,b,shared);
        auto& game=session.game;
        session.command(Menu::Accept);
        assert(game.panel==Select);
        session.command(Menu::Accept);
        assert(game.mode==(shared?Versus:Solo)&&game.lesson==Lesson::Off);
        session.command(Menu::Orbit);
        session.command(Menu::OrbitRight);
        assert(!game.view.focus&&!game.orbitKeys());
        session.command(Menu::Title);
        Presentation renderer;
        Hud hud;
        hud.names[0]="Grappler";hud.names[1]="Striker";
        assert(std::ifstream("assets/type.bin",std::ios::binary).read((char*)renderer.ui.glyphs,sizeof(renderer.ui.glyphs)));
        hud.layout(renderer,game);
        auto first=hud.pick({300,478});
        assert(first.action==Menu::FirstExchange);
        session.command(first.action);
        assert(game.twoPlayers==shared);
        for(int target:{1,2,3}) {
            session.command(Menu::Orbit);
            assert(game.view.focus==target&&game.orbitKeys()!=shared);
            auto view=game.view;
            session.command(Menu::OrbitRight);
            session.command(Menu::TiltUp);
            if(shared) assert(game.view.azimuth==view.azimuth&&game.view.elevation==view.elevation);
            else {
                assert(game.view.azimuth>view.azimuth&&game.view.elevation>view.elevation);
                for(int i=0;i<50;i++) session.command(Menu::TiltUp);
                assert(game.view.elevation==1.32f);
                session.command(Menu::ZoomIn);
                assert(game.view.range<1);
                session.command(Menu::ResetView);
                assert(game.view.azimuth==view.azimuth&&game.view.elevation==view.elevation&&game.view.range==1);
            }
            session.command(Menu::Pause);
            assert(!game.orbitKeys());
            session.command(Menu::Pause);
        }
        session.command(Menu::Orbit);
        assert(!game.view.focus&&!game.orbitKeys());
        for(auto page:{Lesson::BodyKick,Lesson::Guard,Lesson::MovingGuard,Lesson::Range,Lesson::Sweep}) {
            hud.layout(renderer,game);
            assert(hud.pick({1110,698}).action==Menu::Accept);
            auto reference=play(session,page,60);
            for(int hz:{30,120}) {
                session.command(Menu::Reset);
                assert(play(session,page,hz)==reference);
            }
            session.command(Menu::Pause);
            session.command(Menu::Accept);
            assert(game.panel==Play&&game.lesson==page);
            if(page==Lesson::Sweep) {
                session.command(Menu::Reset);
                for(int tick=1;tick<=114;tick++) {
                    if(tick==70) assert(game.fight.canPin(0));
                    session.advance(1./60,tick==1?Near|Throw:tick==70?Throw:tick>70?Guard:0,0);
                }
                assert(game.fight.pin.owner==0&&game.fight.last.result==Pinned);
            }
            session.command(Menu::Accept);
        }
        assert(game.panel==Play&&game.training()&&game.dummy==Manual&&game.lesson==Lesson::Off);
        session.command(Menu::Title);
        session.command(Menu::Up);
        session.command(Menu::Accept);
        assert(game.lesson==Lesson::BodyKick);
        session.command(Menu::Accept);
        assert(game.lesson==Lesson::Guard);
        game.pad[1]=true;
        session.advance(1./60,0,0);
        assert(game.dummy==Manual);
        game.pad[1]=false;
        session.advance(1./60,0,0);
        assert(game.dummy==(shared?Manual:HighGuard));
        session.command(Menu::Training);
        assert(game.dummy==Manual&&game.lesson==Lesson::Off);
        session.advance(1./60,Jab,0);
        assert(game.fight.player[0].move==Lead);
    }
    std::puts("120 first exchanges at 30/60/120 Hz passed, including camera bounds and reset, original/preview parity, guard timing, pin follow-up, retry, pause, skip and free input.");
    return 0;
}
