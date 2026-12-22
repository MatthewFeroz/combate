#include "CombatSession.h"
#include "Contact.hpp"
#include "ExchangeFormat.h"
#include "Fitted.hpp"
#include "Hud.hpp"
#include "PinSurface.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <zlib.h>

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
    for(int i=1;i<=110;i++) pin.tick(i==1?Right|Throw:i==56?Throw:i>56?Guard:0,0);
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

static bool replay(const char* path,bool ribs) {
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
    if(ribs) {
        ribPose(path,preview);
        return true;
    }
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
    bool ribs=argc>2&&std::string(argv[1])=="--rib-pose";
    if(ribs) std::puts("file,tick,slot,id,owner,age,bridge,pressure,x,y,z,side_x,side_y,side_z,up_x,up_y,up_z,"
                       "front_x,front_y,front_z,root_x,root_y,root_z,head_x,head_y,head_z,"
                       "frame_hand,proxy_gap_mm,nx,ny,nz,wrist_x,wrist_y,wrist_z");
    for(int i=ribs?2:1;i<argc;i++) if(!replay(argv[i],ribs)) {
        std::fprintf(stderr,"Invalid or non-reproducible exchange: %s\n",argv[i]);
        return 1;
    }
    if(argc>1) return 0;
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
