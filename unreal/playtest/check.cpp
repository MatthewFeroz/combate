#include "CombatSession.h"
#include "ExchangeFormat.h"
#include "Hud.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <zlib.h>

#ifdef NDEBUG
#error Playtest checks require assertions
#endif

using namespace fl;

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

static std::vector<uint32_t> play(CombatSession& session,Lesson lesson,int hz) {
    auto& game=session.game;
    assert(game.panel==Play&&game.lesson==lesson&&game.training());
    assert(game.dummy==(!game.twoPlayers&&game.guardLesson()?HighGuard:Manual));
    const int button=lesson==Lesson::Sweep?Right|Throw:Kick;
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

static bool replay(const char* path) {
    CombatSession session;
    start(session,0,1,false);
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    auto size=file.tellg();
    uint32_t header[5];
    if(size<=std::streamoff(sizeof header)||size>ExchangeFormat::maxBytes) return false;
    if(!file.seekg(0).read((char*)header,sizeof header)) return false;
    auto [tag,version,models,bytes,checksum]=header;
    if(tag!=0x43584243||version!=ExchangeFormat::version||!bytes||bytes%4||bytes>ExchangeFormat::maxBytes||
       models!=crc32(0,(const Bytef*)session.rigs,sizeof session.rigs)) return false;
    std::vector<Bytef> compressed(size-std::streamoff(sizeof header));
    if(!file.read((char*)compressed.data(),compressed.size())) return false;
    std::vector<uint32_t> raw(bytes/4),simulated;
    uLongf length=bytes,consumed=compressed.size();
    if(uncompress2((Bytef*)raw.data(),&length,compressed.data(),&consumed)!=Z_OK||
       length!=bytes||consumed!=compressed.size()||crc32(0,(const Bytef*)raw.data(),bytes)!=checksum) return false;
    Exchange take;
    if(!ExchangeFormat::read(take,raw,session.rigs)) return false;
    session.review(std::move(take),"Playtest",0,1);
    session.command(Menu::Compare);
    auto preview=session.game.exchange();
    if(!ExchangeFormat::write(preview,simulated)||raw!=simulated) return false;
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
    for(int i=1;i<argc;i++) if(!replay(argv[i])) {
        std::fprintf(stderr,"Invalid or non-reproducible exchange: %s\n",argv[i]);
        return 1;
    }
    if(argc>1) return 0;
    for(int a:{0,1}) for(int b:{0,1}) for(bool shared:{false,true}) {
        CombatSession session;
        start(session,a,b,shared);
        auto& game=session.game;
        session.command(Menu::Accept);
        assert(game.panel==Select);
        session.command(Menu::Accept);
        assert(game.mode==(shared?Versus:Solo)&&game.lesson==Lesson::Off);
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
                for(int tick=1;tick<=100;tick++) {
                    if(tick==56) assert(game.fight.canPin(0));
                    session.advance(1./60,tick==1?Right|Throw:tick==56?Throw:tick>56?Guard:0,0);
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
}
