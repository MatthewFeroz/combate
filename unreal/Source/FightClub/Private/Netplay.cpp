#include "Netplay.h"
#include "CombatDrill.h"
#include "ExchangeFormat.h"

namespace fl {
namespace {
constexpr uint32_t magic=0x54424d43;
enum Kind : uint8_t { Hello, Inputs, Bye };

struct Writer {
    NetplayPacket &out;
    void put(uint32_t value,int count) {
        for(int i=0;i<count&&out.size<NetplayPacket::limit;i++) out.bytes[out.size++]=uint8_t(value>>8*i);
    }
};
struct Reader {
    std::span<const uint8_t> data;
    bool valid=true;
    uint32_t take(int count) {
        if(data.size()<size_t(count)) {valid=false;data={};return 0;}
        uint32_t value=0;
        for(int i=0;i<count;i++) value|=uint32_t(data[i])<<8*i;
        data=data.subspan(count);
        return value;
    }
};
uint32_t stamp(double now) {return uint32_t(int64_t(now*1000));}
}

NetplayPacket Stun::request() const {
    NetplayPacket packet;
    packet.bytes={0,1,0,0,0x21,0x12,0xa4,0x42};
    std::ranges::copy(id,packet.bytes.begin()+8);
    packet.size=20;
    return packet;
}

bool Stun::answer(std::span<const uint8_t> data,uint32_t &address,uint16_t &port) const {
    constexpr std::array<uint8_t,4> cookie{0x21,0x12,0xa4,0x42};
    if(data.size()<20||data[0]!=1||data[1]!=1||!std::ranges::equal(data.subspan(4,4),cookie)||!std::ranges::equal(data.subspan(8,12),id)) return false;
    for(auto rest=data.subspan(20);rest.size()>=4;) {
        const int kind=rest[0]<<8|rest[1];
        const size_t size=size_t(rest[2])<<8|rest[3],padded=(size+3)/4*4;
        if(rest.size()<4+size) return false;
        if(kind==0x20&&size>=8&&rest[5]==1) {
            port=uint16_t((rest[6]^cookie[0])<<8|(rest[7]^cookie[1]));
            address=0;
            for(int i=0;i<4;i++) address=address<<8|uint8_t(rest[8+i]^cookie[i]);
            return port&&address;
        }
        rest=rest.subspan(std::min(rest.size(),4+padded));
    }
    return false;
}

uint32_t Netplay::fingerprint(const Rig *rigs) {
    uint32_t mark=version;
    for(auto name:{"turn-pin","jab-string","kick-interrupt"}) for(int slot:{0,1}) {
        const auto &sequence=*std::ranges::find(drills,std::string_view(name),&CombatDrill::name);
        Fight fight;
        fight.reset(rigs,sequence.gap,slot?std::array{1,0}:std::array{0,1});
        for(int tick=1;tick<=sequence.duration;tick++) {
            auto keys=sequence.input(tick,slot);
            fight.tick(keys[0],keys[1]);
        }
        mark=std::rotl(mark,7)^ExchangeFormat::digest(fight);
    }
    return mark;
}

void Netplay::open(Game &versus,int slot,int fighter,uint32_t session,uint32_t build,int delay) {
    *this={};
    game=&versus;
    local=slot;
    fighters[slot]=fighter;
    mine=session;
    buildId=build;
    inputDelay=delay;
    state=Connecting;
}

void Netplay::end(Reason why) {
    if(state==Ended) return;
    state=Ended;
    reason=why;
}

void Netplay::leave() {if(state!=Off) end(None);}

void Netplay::begin(int number) {
    match=number;
    game->lineup={fighters[0],fighters[1]};
    game->lesson=Lesson::Off;
    game->panel=Play;
    game->command(Menu::Local);
    rollback.start(*game,local,inputDelay);
    state=Fighting;
    ticks=0;
    peerFrame=peerLead=peerHas=checkFrame=peerCheckFrame=0;
    checks={};
    wantsRematch=peerWantsRematch=false;
}

bool Netplay::wantsInput() const {
    return state==Fighting&&!(game->complete()&&game->fight.finishAge>2*Rollback::window);
}

void Netplay::rematch() {
    if(state==Fighting&&!wantsInput()) wantsRematch=true;
}

int Netplay::lead() const {
    return rollback.frame-peerFrame-int(ping*.5*ticksPerSecond+.5);
}

bool Netplay::receive(std::span<const uint8_t> data,double now) {
    if(state!=Connecting&&state!=Fighting) return false;
    Reader in{data};
    if(in.take(4)!=magic) return false;
    uint32_t protocol=in.take(1),kind=in.take(1),build=in.take(4),from=in.take(4),to=in.take(4);
    if(!in.valid||kind>Bye||!from||(peer&&from!=peer)||(to&&to!=mine)) return false;
    if(kind!=Hello&&to!=mine) return false;
    if(protocol!=version||build!=buildId) {end(Version);return false;}
    uint32_t sent=in.take(4),echo=in.take(4),slot=in.take(1),fighter=in.take(1);
    if(!in.valid||slot!=uint32_t(1-local)||fighter>1) return false;
    peer=from;
    heardAt=now;
    peerStamp=sent;
    peerStampAt=now;
    if(echo) {
        double sample=std::clamp(int32_t(stamp(now)-echo)/1000.,0.,2.);
        ping=ping>0?ping+.1*(sample-ping):sample;
    }
    if(kind==Bye) {end(in.take(1)==Desync?Desync:Left);return true;}
    if(state==Connecting) {
        fighters[1-local]=int(fighter);
        if(to==mine) begin(1);
    }
    if(kind!=Inputs||state!=Fighting) return true;
    int number=int(in.take(2)),frame=int(in.take(4)),gap=int8_t(in.take(1)),has=int(in.take(4));
    uint32_t again=in.take(1);
    int marked=int(in.take(4));
    uint32_t mark=in.take(4);
    int first=int(in.take(4)),count=int(in.take(1));
    if(!in.valid||frame<0||has<0||first<0||in.data.size()!=size_t(count)*2) return true;
    if(number==match+1&&wantsRematch) begin(number);
    if(number!=match) return true;
    peerWantsRematch|=again!=0;
    if(frame>=peerFrame) {peerFrame=frame;peerLead=gap;}
    peerHas=std::clamp(has,peerHas,rollback.sent());
    std::array<uint16_t,NetplayPacket::limit> keys{};
    for(int i=0;i<count;i++) keys[i]=uint16_t(in.take(2));
    rollback.receive(first,std::span(keys).first(count));
    if(marked>peerCheckFrame) {
        peerCheckFrame=marked;
        peerCheck=mark;
        compareChecks();
    }
    if(wantsRematch&&peerWantsRematch) begin(match+1);
    return true;
}

bool Netplay::send(NetplayPacket &packet,double now) {
    if(state==Off||reason==Left||reason==Lost||(state==Ended&&!peer&&reason!=Version)) return false;
    if(state!=Fighting&&sentAt>=0&&now-sentAt<.05) return false;
    if(heardAt<0) heardAt=now;
    if(state==Fighting&&now-heardAt>silence) {end(Lost);return false;}
    if(state==Connecting&&peer&&now-heardAt>3) {peer=0;heardAt=now;}
    sentAt=now;
    packet.size=0;
    Writer out{packet};
    out.put(magic,4);
    out.put(version,1);
    out.put(state==Connecting||reason==Version?Hello:state==Fighting?Inputs:Bye,1);
    out.put(buildId,4);
    out.put(mine,4);
    out.put(peer,4);
    out.put(std::max(1u,stamp(now)),4);
    out.put(peer?uint32_t(peerStamp)+stamp(now-peerStampAt):0,4);
    out.put(local,1);
    out.put(fighters[local],1);
    if(state==Ended) out.put(reason,1);
    if(state!=Fighting) return true;
    int first=std::max(peerHas,rollback.sent()-Rollback::capacity/2),count=std::min(rollback.sent()-first,64);
    out.put(match,2);
    out.put(rollback.frame,4);
    out.put(uint8_t(int8_t(std::clamp(lead(),-100,100))),1);
    out.put(rollback.received(),4);
    out.put(wantsRematch,1);
    out.put(checkFrame,4);
    out.put(checks[checkFrame/checkEvery%checks.size()],4);
    out.put(first,4);
    out.put(count,1);
    for(int i=0;i<count;i++) out.put(rollback.input(local,first+i),2);
    return true;
}

void Netplay::compareChecks() {
    if(!peerCheckFrame||peerCheckFrame>checkFrame||checkFrame-peerCheckFrame>=int(checks.size())*checkEvery) return;
    if(checks[peerCheckFrame/checkEvery%checks.size()]!=peerCheck) end(Desync);
}

void Netplay::pass(double seconds) {
    if(state!=Fighting) return;
    double ahead=(lead()-peerLead)*.5;
    ticks+=std::clamp(seconds,0.,.1)*ticksPerSecond*(1-std::clamp(ahead*.02,-.03,.06));
    if(!rollback.canAdvance()) ticks=std::min(ticks,1.);
}

void Netplay::step(uint16_t keys) {
    if(!due()) return;
    ticks-=1;
    rollback.press(wantsInput()?keys:0);
    rollback.advance();
    for(int next=checkFrame+checkEvery;next<=rollback.settled()&&next<rollback.frame;next+=checkEvery) {
        const Fight *fight=rollback.before(next);
        if(!fight) break;
        checkFrame=next;
        checks[next/checkEvery%checks.size()]=ExchangeFormat::digest(*fight);
    }
    compareChecks();
}
}
