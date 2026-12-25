#include "CombatSession.h"
#include "ExchangeFormat.h"
#include "Hud.hpp"
#include <cassert>
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <future>

#ifdef NDEBUG
#error Playtest checks require assertions
#endif

using namespace fl;
namespace fs=std::filesystem;

static auto encode(Exchange take) {
    std::vector<uint32_t> bytes;
    assert(ExchangeFormat::write(take,bytes));
    return bytes;
}

static void save(const fs::path& folder,const std::string& name,const auto& values) {
    if(folder.empty()) return;
    std::ofstream out(folder/name,std::ios::binary);
    assert(out.write(reinterpret_cast<const char*>(values.data()),values.size()*sizeof(values.front())));
}

static void screen(Game& game,const fs::path& folder,const std::string& name,Menu action,Point point) {
    Hud hud;
    Presentation view;
    assert(std::ifstream("assets/type.bin",std::ios::binary).read((char*)view.ui.glyphs,sizeof(view.ui.glyphs)));
    hud.layout(view,game);
    assert(hud.pick(point).action==action);
    for(auto& stroke:view.ui.vertices)
        assert(std::isfinite(stroke.point.x)&&std::isfinite(stroke.point.y));
    save(folder,name+".strokes",view.ui.vertices);
}

static void countdown(CombatSession& session,int hz) {
    auto& game=session.game;
    assert(game.practicing()&&game.practice.ready==ticksPerSecond&&!game.available);
    for(int i=0;i<hz;i++) session.advance(1./hz,0,0);
    assert(!game.practice.ready&&!game.available);
}

static void begin(CombatSession& session,int a,int b) {
    auto& game=session.game;
    assert(std::ifstream("assets/grappler.rig",std::ios::binary).read((char*)&session.rigs[0],sizeof(Rig)));
    assert(std::ifstream("assets/striker.rig",std::ios::binary).read((char*)&session.rigs[1],sizeof(Rig)));
    game.boot(session.rigs);
    game.frontEnd=true;
    game.lineup={a,b};
    session.command(Menu::Title);
    session.command(Menu::RetryFinish);
    assert(!game.practicing());
    session.command(Menu::Accept);
    session.command(Menu::Accept);
    assert(game.mode==Solo);
    session.command(Menu::RetryFinish);
    assert(!game.practicing());
}

static bool trial(int a,int b,bool time,const fs::path& folder) {
    CombatSession session;
    begin(session,a,b);
    auto& game=session.game;
    if(time) {
        game.timer=52;
        game.wins[0]=1;
        game.fight.player[1].vitality-=5;
        game.think=100;
    }
    for(int i=0;i<18000&&!game.complete();i++) {
        if(time&&game.timer==28) {
            session.command(Menu::Pause);
            session.command(Menu::Accept);
        }
        session.advance(1./60,0,0);
    }
    assert(game.canRetryFinish());
    assert(!time||game.timer==0);
    for(int i=0;i<(b?700:40);i++) session.advance(1./60,0,0);
    auto match=game.exchange();
    auto original=encode(match);
    auto seed=game.seed;
    auto score=std::pair(game.wins[0],game.wins[1]);
    auto name=std::to_string(a)+std::to_string(b)+(time?"-time":"-fight");
    screen(game,folder,name+"-result",Menu::RetryFinish,{210,670});
    session.command(Menu::RetryFinish);
    assert(!game.complete()&&game.mode==Lab);
    int length=game.practice.length;
    int start=0;
    while(start<match.length()&&(match.recorded[start].frame!=game.fight.frame||
        match.recorded[start].freeze!=game.fight.freeze)) ++start;
    assert(length>0&&start+length<=match.length());
    Exchange expected;
    expected.inputs.assign(match.inputs.begin()+start,match.inputs.begin()+start+length);
    expected.recorded.assign(match.recorded.begin()+start,match.recorded.begin()+start+length+1);
    expected.marker=length;
    if(time) assert(length==52&&expected.inputs.back().timeout&&expected.inputs[23].clearFootwork);
    screen(game,folder,name+"-ready",Menu::Cancel,{640,696});
    countdown(session,30);
    for(auto& keys:expected.inputs) session.advance(1./60,keys.first,Throw);
    assert(game.practiceDone()&&game.available==length);
    assert(encode(game.exchange())==encode(expected));
    float shake=game.shake;
    for(int i=0;i<32;++i) session.advance(1./60,Jab,Kick);
    assert(!game.shake);
    assert(encode(game.exchange())==encode(expected));
    save(folder,name+"-original.raw",encode(expected));
    session.command(Menu::RetryFinish);
    countdown(session,120);
    for(int i=0;i<length;i++) {
        session.advance(1./60,Guard,0);
        if(i==length/2) screen(game,folder,name+"-active",Menu::RetryFinish,{241,696});
    }
    assert(game.practiceDone());
    auto defended=game.exchange();
    if(!time) {
        assert(game.practice.originalHealth[0]==0);
        if(expected.recorded.front().player[0].doll.active) {
            assert(game.fight.player[0].vitality==0&&game.fight.last.result==Knockout);
            assert(game.fight.last.attacker==1);
        } else assert(game.fight.player[0].vitality>0);
    }
    for(int i=0;i<defended.length();i++) {
        assert(defended.inputs[i].first==Guard);
        assert(defended.inputs[i].second==expected.inputs[i].second);
    }
    save(folder,name+"-guard.raw",encode(defended));
    screen(game,folder,name+"-done",Menu::Accept,{1000,696});
    std::printf("%s at round %d, %d ticks, P1 original %.2f, guard %.2f, CPU original %.2f, guard %.2f, shake %.3f to zero\n",
        name.c_str(),match.round,length,game.practice.originalHealth[0],game.fight.player[0].vitality,
        game.practice.originalHealth[1],game.fight.player[1].vitality,shake);
    session.review(defended,"Practice",0,1);
    assert(!game.studio.canApply);
    session.command(Menu::Compare);
    assert(encode(game.exchange())==encode(defended));
    session.command(Menu::Pause);
    assert(game.practiceDone());
    session.command(Menu::Cancel);
    assert(game.canRetryFinish()&&std::pair(game.wins[0],game.wins[1])==score&&game.seed==seed);
    assert(encode(game.exchange())==original);
    session.command(Menu::RetryFinish);
    countdown(session,60);
    session.advance(1./60,Cross,0);
    assert(game.exchange().inputs.front().first==Cross);
    session.command(Menu::Reset);
    assert(!game.available&&game.practice.ready);
    session.command(Menu::Accept);
    assert(!game.practicing()&&game.mode==Solo&&!game.complete()&&game.round==1&&game.countdown);
    assert(!game.available&&game.lastRound.length()==0&&!game.wins[0]&&!game.wins[1]);
    return !time&&defended.recorded.back().player[0].vitality>0;
}

static void pin(const fs::path& folder) {
    CombatSession session;
    auto& game=session.game;
    Exchange original;
    int pinTick=0,postTick=0,breakTick=0;
    for(uint32_t seed=3783;!breakTick;seed++) {
        assert(seed<4183);
        begin(session,1,0);
        while(game.countdown) session.advance(1./60,0,0);
        Game partner;
        partner.dummy=Spar;
        game.seed=seed;
        partner.seed=seed^0x9e3779b9U;
        game.wins[1]=1;
        game.timer=215;
        for(int i=0;i<240&&!game.complete();i++) {
            partner.fight=game.fight;
            session.advance(1./60,partner.opponent(0),0);
        }
        if(!game.canRetryFinish()||game.timer) continue;
        original=game.exchange();
        pinTick=postTick=0;
        for(int i=1;i<=original.length();i++) {
            const auto &now=original.recorded[i],&before=original.recorded[i-1];
            if(now.serial!=before.serial&&now.last.result==Pinned&&now.pin.owner==1) pinTick=i;
            if(pinTick&&now.pin.posted&&!before.pin.posted) postTick=i;
            if(postTick&&now.serial!=before.serial&&now.last.result==Broken) breakTick=i;
        }
    }
    session.command(Menu::RetryFinish);
    int start=original.length()-game.practice.length;
    assert(start>0&&start<pinTick&&game.fight.pin.owner==1);
    screen(game,folder,"pin-ready",Menu::RetryFinish,{241,696});
    game.pad[0]=true;
    screen(game,folder,"pin-pad",Menu::Cancel,{640,696});
    game.pad[0]=false;
    countdown(session,60);
    for(int i=start;i<original.length();i++) session.advance(1./60,original.inputs[i].first,0);
    auto repeated=game.exchange();
    Exchange expected;
    expected.inputs.assign(original.inputs.begin()+start,original.inputs.end());
    expected.recorded.assign(original.recorded.begin()+start,original.recorded.end());
    expected.marker=expected.length();
    assert(encode(repeated)==encode(expected));
    session.command(Menu::RetryFinish);
    countdown(session,60);
    for(int i=start;i<original.length();i++) {
        session.advance(1./60,i==pinTick?Throw|Far:0,0);
        if(i==pinTick-1) screen(game,folder,"pin-set",Menu::Cancel,{640,696});
    }
    auto escape=game.exchange();
    int event=0;
    for(int i=1;i<=escape.length();i++) {
        assert(escape.inputs[i-1].second==original.inputs[start+i-1].second);
        if(escape.recorded[i].serial!=escape.recorded[i-1].serial&&escape.recorded[i].last.result==Broken) event=start+i;
    }
    assert(event==pinTick+Pin::bridgeFrames);
    save(folder,"pin-original.raw",encode(repeated));
    save(folder,"pin-bridge.raw",encode(escape));
    session.command(Menu::RetryFinish);
    session.advance(.10,0,0);
    session.advance(1./60,Jab,0);
    session.advance(1./60,0,0);
    session.advance(1./60,Throw|Far,0);
    while(game.practice.ready) session.advance(1./60,0,0);
    assert(game.available==0);
    session.advance(1./60,0,0);
    auto first=game.exchange().inputs.front().first;
    if(first!=(Throw|Far)) {
        std::fprintf(stderr,"Countdown tap expected %d on tick %d, got %d.\n",Throw|Far,start+1,first);
        std::exit(1);
    }
    assert(game.fight.pin.escaping&&game.fight.last.result==Broken);
    std::printf("Pin entry tap during countdown escaped on first live tick %d.\n",start+1);
    session.command(Menu::RetryFinish);
    session.advance(1./60,Throw,0);
    session.command(Menu::RetryFinish);
    countdown(session,60);
    session.advance(1./60,0,0);
    assert(game.exchange().inputs.front().first==0&&!game.fight.pin.escaping);
    session.command(Menu::Pause);
    assert(encode(game.exchange())==encode(original));
    std::printf("Pin retry, same CPU inputs, original escape %d, earlier bridge escaped at %d.\n",breakTick,event);
}

static void matches() {
    auto match=[](int a,int b,int n) {
        CombatSession session;
        begin(session,a,b);
        auto& game=session.game;
        Game partner;
        partner.dummy=Spar;
        partner.seed=3721+n;
        for(int t=0;t<24000&&!game.complete();t++) {
            partner.fight=game.fight;
            session.advance(1./60,game.live()?partner.opponent(0):0,0);
        }
        assert(game.canRetryFinish());
        const bool won=game.wins[0]==2,lost=game.wins[1]==2;
        for(int i=0;i<n*125;i++) session.advance(1./60,0,0);
        auto original=game.exchange();
        assert(original.length()==Exchange::capacity||original.recorded.front().frame==0||original.recorded.back().finishAge==155);
        session.command(Menu::RetryFinish);
        int start=0;
        while(start<original.length()&&(original.recorded[start].frame!=game.fight.frame||
              original.recorded[start].freeze!=game.fight.freeze)) ++start;
        int end=start+game.practice.length;
        assert(end<=original.length());
        countdown(session,60);
        for(int t=start;t<end;t++) session.advance(1./60,original.inputs[t].first,Throw|Kick);
        assert(game.practiceDone());
        Exchange expected;
        expected.inputs.assign(original.inputs.begin()+start,original.inputs.begin()+end);
        expected.recorded.assign(original.recorded.begin()+start,original.recorded.begin()+end+1);
        expected.marker=expected.length();
        const int contacts=expected.recorded.back().serial-expected.recorded.front().serial;
        assert(encode(expected)==encode(game.exchange()));
        session.command(Menu::Cancel);
        assert(encode(original)==encode(game.exchange()));
        return std::array{int(won),int(lost),contacts};
    };
    std::vector<std::future<std::array<int,3>>> runs;
    for(int a:{0,1}) for(int b:{0,1}) for(int n:{1,2,3}) runs.push_back(std::async(std::launch::async,match,a,b,n));
    int wins=0,losses=0,contacts=0;
    for(auto& run:runs) {
        auto [won,lost,events]=run.get();
        wins+=won;
        losses+=lost;
        contacts+=events;
    }
    assert(wins&&losses&&wins+losses==12);
    std::printf("12 additional full CPU matches, %d P1 wins, %d P1 losses, %d events in identical retries.\n",wins,losses,contacts);
}

int main(int argc,char** argv) {
    assert(argc<=2);
    if(argc==2&&std::string_view(argv[1])=="--pin") {pin({});return 0;}
    fs::path folder=argc==2?argv[1]:"";
    if(!folder.empty()) assert(fs::create_directory(folder));
    int survived=0;
    for(int a:{0,1}) for(int b:{0,1}) for(bool time:{false,true}) survived+=trial(a,b,time,folder);
    assert(survived>0&&survived<4);
    pin(folder);
    matches();
    std::puts("All finish retries, defense changes, Studio comparisons, returns and rematches passed.");
}
