#pragma once
#include "Rollback.hpp"

namespace fl {
struct NetplayPacket {
    static constexpr int limit=256;
    std::array<uint8_t,limit> bytes{};
    int size=0;
    std::span<const uint8_t> view() const {return {bytes.data(),size_t(size)};}
};

struct Stun {
    std::array<uint8_t,12> id{};
    NetplayPacket request() const;
    bool answer(std::span<const uint8_t> data,uint32_t &address,uint16_t &port) const;
};

struct Netplay {
    enum State { Off, Connecting, Fighting, Ended };
    enum Reason { None, Left, Lost, Version, Desync };
    static constexpr uint8_t version=1;
    static constexpr int checkEvery=30;
    static constexpr double silence=5;
    State state=Off;
    Reason reason=None;
    Rollback rollback;
    double ping=0;
    int match=0;
    bool wantsRematch=false,peerWantsRematch=false;
    void open(Game &game,int slot,int fighter,uint32_t session,uint32_t build,int delay=2);
    void leave();
    void rematch();
    bool receive(std::span<const uint8_t> data,double now);
    bool send(NetplayPacket &out,double now);
    void pass(double seconds);
    bool due() const {return state==Fighting&&ticks>=1&&rollback.canAdvance();}
    void step(uint16_t keys);
    bool hasPeer() const {return peer!=0;}
    bool wantsInput() const;
    bool waiting() const {return state==Fighting&&!rollback.canAdvance();}
    int slot() const {return local;}
    static uint32_t fingerprint(const Rig *rigs);
private:
    Game *game=nullptr;
    int local=0,fighters[2]{},inputDelay=2;
    uint32_t mine=0,peer=0,buildId=0;
    double heardAt=-1,sentAt=-1,peerStamp=0,peerStampAt=0,ticks=0;
    int peerFrame=0,peerLead=0,peerHas=0;
    int checkFrame=0,peerCheckFrame=0;
    std::array<uint32_t,32> checks{};
    uint32_t peerCheck=0;
    void begin(int number);
    void end(Reason why);
    void compareChecks();
    int lead() const;
};
}
