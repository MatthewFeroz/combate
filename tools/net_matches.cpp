#include "Netplay.h"
#include "ExchangeFormat.h"
#include <cstdio>
#include <cstring>
#include <future>
#include <memory>

using namespace fl;

namespace {
struct Line {const char *name;double delay,jitter,loss;};
constexpr Line lines[]={{"lan",.001,.001,0},{"good",.030,.004,.005},{"far",.070,.012,.02},{"bad",.100,.035,.10}};

struct Noise {
    uint64_t state;
    double next() {
        state=state*6364136223846793005ull+1442695040888963407ull;
        return double((state^(state>>31))>>11&0xffffffffffffull)/double(1ull<<48);
    }
};
struct Flight {double at;int to;NetplayPacket packet;};
struct Outcome {bool passed=false;int matches=0,frames=0,rewinds=0,deepest=0,stalls=0,spread=0,sounds=0;std::string why;};

bool load(const char *path,Rig &rig) {
    FILE *file=std::fopen(path,"rb");
    if(!file) return false;
    bool valid=std::fread(&rig,sizeof rig,1,file)==1&&std::fgetc(file)==EOF;
    std::fclose(file);
    return valid;
}

struct Seat {
    Game game,bot;
    Netplay net;
    std::vector<uint32_t> marks;
    int match=0;
};

Outcome play(const Rig *rigs,uint32_t build,const Line &line,int lineup,int seed,int matches) {
    Outcome result;
    auto fail=[&](std::string why) {result.why=std::move(why);return result;};
    auto seats=std::make_unique<Seat[]>(2);
    Noise noise{uint64_t(seed)*7919+lineup*31+uint64_t(line.delay*1e4)+1};
    std::vector<Flight> air;
    double clock[2]={0,0},rate[2]={1,1.0015};
    for(int i:{0,1}) {
        seats[i].game.boot(rigs);
        seats[i].bot.dummy=Spar;
        seats[i].bot.seed=seed*977+i*501+lineup;
        seats[i].net.open(seats[i].game,i,lineup>>i&1,100+i,build);
    }
    std::vector<uint16_t> truth[2];
    auto audit=[&](int match) -> std::string {
        auto &a=seats[0],&b=seats[1];
        auto straight=std::make_unique<Game>();
        straight->boot(rigs);
        straight->lineup={lineup&1,lineup>>1&1};
        straight->command(Menu::Local);
        size_t end=std::min(a.marks.size(),b.marks.size());
        for(size_t t=0;t<end;t++) {
            uint32_t mark=ExchangeFormat::digest(straight->fight);
            for(auto *seat:{&a,&b}) if(seat->marks[t]!=mark)
                return "match "+std::to_string(match)+" frame "+std::to_string(t)+" differs from the uninterrupted fight";
            straight->tick(truth[0][t],truth[1][t]);
        }
        return end>600?"":"match "+std::to_string(match)+" was too short";
    };
    for(int step=0;step<60*60*12*matches;step++) {
        double real=step/120.;
        for(auto &flight:air) if(flight.at<=real) {
            seats[flight.to].net.receive(flight.packet.view(),clock[flight.to]);
            flight.to=-1;
        }
        std::erase_if(air,[](auto &flight) {return flight.to<0;});
        for(int i:{0,1}) {
            if(real<.35*i) continue;
            auto &seat=seats[i];
            auto &roll=seat.net.rollback;
            for(int slice=noise.next()<.002?6:1;slice>0;slice--) {
                double span=rate[i]/120.;
                clock[i]+=span;
                uint16_t keys=0;
                if(seat.net.state==Netplay::Fighting) {
                    seat.bot.fight=seat.game.fight;
                    keys=seat.bot.opponent(i);
                }
                if(seat.net.match!=seat.match) {
                    seat.match=seat.net.match;
                    seat.marks.clear();
                    truth[i].clear();
                }
                result.stalls+=seat.net.waiting();
                for(seat.net.pass(span);seat.net.due();) seat.net.step(keys);
                while(int(truth[i].size())<roll.sent()) truth[i].push_back(roll.input(i,int(truth[i].size())));
                while(int(seat.marks.size())<std::min(roll.settled()+1,roll.frame)) {
                    auto *fight=roll.before(int(seat.marks.size()));
                    if(!fight) return fail("a settled frame was dropped");
                    seat.marks.push_back(ExchangeFormat::digest(*fight));
                }
            }
            result.sounds+=int(roll.sounds.size());
            roll.sounds.clear();
            NetplayPacket packet;
            if((step+i)%2==0&&seat.net.send(packet,clock[i])) for(int copy=noise.next()<.01?2:1;copy>0;copy--)
                if(noise.next()>=line.loss) air.push_back({real+line.delay+noise.next()*line.jitter,1-i,packet});
            if(seat.net.state==Netplay::Ended) return fail("ended early, reason "+std::to_string(seat.net.reason));
        }
        auto &a=seats[0].net,&b=seats[1].net;
        if(a.state==Netplay::Fighting&&b.state==Netplay::Fighting&&a.match==b.match) {
            if(a.rollback.frame>300) result.spread=std::max(result.spread,std::abs(a.rollback.frame-b.rollback.frame));
            auto done=[](Seat &seat) {return seat.game.complete()&&seat.game.fight.finishAge>90;};
            if(done(seats[0])&&done(seats[1])&&!a.wantsRematch&&!b.wantsRematch) {
                if(auto why=audit(a.match);!why.empty()) return fail(why);
                result.matches++;
                for(auto *net:{&a,&b}) {
                    result.frames+=net->rollback.frame;
                    result.rewinds+=net->rollback.rewound;
                    result.deepest=std::max(result.deepest,net->rollback.deepest);
                }
                if(result.matches==matches) {result.passed=true;return result;}
                a.rematch();b.rematch();
            }
        }
    }
    return fail("never finished");
}

bool refusals(const Rig *rigs,uint32_t build) {
    auto pair=[&](uint32_t other) {
        auto seats=std::make_unique<Seat[]>(2);
        for(int i:{0,1}) {
            seats[i].game.boot(rigs);
            seats[i].net.open(seats[i].game,i,i,7+i,i?other:build);
        }
        return seats;
    };
    auto run=[](Seat *seats,double from,double to,bool silent=false) {
        for(double now=from;now<to;now+=1./60) for(int i:{0,1}) {
            NetplayPacket packet;
            for(seats[i].net.pass(1./60);seats[i].net.due();) seats[i].net.step(0);
            if(seats[i].net.send(packet,now)&&!(silent&&i)) seats[1-i].net.receive(packet.view(),now);
        }
    };
    bool passed=true;
    auto expect=[&](const char *name,bool good) {std::printf("%-34s %s\n",name,good?"ok":"FAILED");passed&=good;};
    auto mixed=pair(build+1);
    run(mixed.get(),0,1);
    expect("different builds refuse to play",mixed[0].net.reason==Netplay::Version&&mixed[1].net.reason==Netplay::Version);
    auto left=pair(build);
    run(left.get(),0,1);
    left[0].net.leave();
    run(left.get(),1,2);
    expect("leaving tells the other player",left[1].net.reason==Netplay::Left);
    auto lost=pair(build);
    run(lost.get(),0,1);
    run(lost.get(),1,8,true);
    expect("a dead connection ends the match",lost[0].net.reason==Netplay::Lost);
    auto split=pair(build);
    run(split.get(),0,4);
    split[1].game.fight.player[0].pos.x=std::nextafter(split[1].game.fight.player[0].pos.x,9.f);
    run(split.get(),4,6);
    expect("a one-bit difference is caught",split[0].net.reason==Netplay::Desync&&split[1].net.reason==Netplay::Desync);
    auto fuzz=pair(build);
    run(fuzz.get(),0,1);
    Noise noise{99};
    for(int n=0;n<200000;n++) {
        NetplayPacket packet;
        fuzz[0].net.send(packet,1);
        for(int flips=1+int(noise.next()*6);flips>0;flips--)
            packet.bytes[4+size_t(noise.next()*(packet.size-4))]=uint8_t(noise.next()*256);
        packet.size=int(noise.next()*(packet.size+1));
        auto copy=std::make_unique<Netplay>(fuzz[1].net);
        if(n%50==0) copy->receive(packet.view(),1);
        fuzz[1].net.receive(packet.view().first(size_t(std::min(packet.size,21))),1);
    }
    expect("damaged packets are survived",fuzz[1].net.state!=Netplay::Connecting);
    const Stun lookup{{0xb7,0xe7,0xa7,0x01,0xbc,0x34,0xd6,0x86,0xfa,0x87,0xdf,0xae}};
    const std::array<uint8_t,44> found{1,1,0,24,0x21,0x12,0xa4,0x42,0xb7,0xe7,0xa7,0x01,0xbc,0x34,0xd6,0x86,0xfa,0x87,0xdf,0xae,
        0x80,0x22,0,5,'t','e','s','t','!',' ',' ',' ',0,0x20,0,8,0,1,0xa1,0x47,0xe1,0x12,0xa6,0x43};
    uint32_t address=0;
    uint16_t port=0;
    bool read=lookup.answer(found,address,port)&&address==0xc0000201&&port==32853;
    for(size_t size=0;size<found.size();size++) read&=!lookup.answer(std::span(found).first(size),address,port);
    expect("an internet address is read back",read);
    return passed;
}
}

int main(int count,char **values) {
    Rig rigs[2];
    const char *base=count>1?values[1]:"assets";
    if(!load((std::string(base)+"/grappler.rig").c_str(),rigs[0])||!load((std::string(base)+"/striker.rig").c_str(),rigs[1])) {
        std::fputs("Could not read the fighter rigs.\n",stderr);
        return 2;
    }
    int seeds=count>2?std::atoi(values[2]):1;
    uint32_t build=Netplay::fingerprint(rigs);
    std::printf("simulation fingerprint %08x\n",build);
    bool passed=refusals(rigs,build);
    std::vector<std::pair<std::string,std::future<Outcome>>> jobs;
    for(auto &line:lines) for(int lineup=0;lineup<4;lineup++) for(int seed=0;seed<seeds;seed++)
        jobs.emplace_back(line.name,std::async(std::launch::async,[&,lineup,seed] {return play(rigs,build,line,lineup,seed,2);}));
    std::puts("line   lineup  matches  frames  rewinds  deepest  stalled  spread  result");
    int index=0;
    for(auto &[name,job]:jobs) {
        auto r=job.get();
        int lineup=index++/seeds%4;
        std::printf("%-6s %c vs %c  %6d  %6d  %7d  %7d  %7d  %6d  %s\n",name.c_str(),"GS"[lineup&1],"GS"[lineup>>1],
                    r.matches,r.frames,r.rewinds,r.deepest,r.stalls,r.spread,r.passed?"ok":r.why.c_str());
        passed&=r.passed;
    }
    return passed?0:1;
}
