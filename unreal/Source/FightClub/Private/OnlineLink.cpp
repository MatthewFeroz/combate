#include "OnlineLink.h"
#include "HAL/PlatformTime.h"
#include "IPAddress.h"
#include "Misc/Guid.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

static ISocketSubsystem* Network() {return ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);}

static std::string LocalAddress() {
    TArray<TSharedPtr<FInternetAddr>> Found;
    Network()->GetLocalAdapterAddresses(Found);
    std::string Best;
    for(const auto& Item:Found) {
        const auto Raw=Item->GetRawIp();
        if(Raw.Num()!=4||Raw[0]==127||(Raw[0]==169&&Raw[1]==254)) continue;
        const bool Tailnet=Raw[0]==100&&Raw[1]>=64&&Raw[1]<128;
        if(Best.empty()||Tailnet) Best=TCHAR_TO_UTF8(*Item->ToString(false));
    }
    return Best;
}

bool FOnlineLink::Open(fl::CombatSession& Session,int32 Slot,int32 LocalPort) {
    Close();
    auto Local=Network()->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
    Local->SetAnyAddress();
    Local->SetPort(LocalPort);
    Socket=Network()->CreateSocket(NAME_DGram,TEXT("Combate"),FNetworkProtocolTypes::IPv4);
    if(!Socket||!Socket->SetNonBlocking(true)||!Socket->Bind(*Local)) {
        End(Session,"COULD NOT OPEN THE NETWORK PORT");
        return false;
    }
    if(!Build) Build=fl::Netplay::fingerprint(Session.rigs);
    const auto Id=FGuid::NewGuid();
    auto& View=Session.game.online;
    Net=MakeUnique<fl::Netplay>();
    Net->open(Session.game,Slot,View.fighter,FMath::Max(1u,Id.A^Id.B^Id.C^Id.D),Build);
    View.step=Slot?fl::OnlineView::Joining:fl::OnlineView::Hosting;
    View.seat=Slot;
    View.notice.clear();
    View.waiting=View.leaving=View.ready=View.rivalReady=false;
    Hosting=!Slot;
    Started=FPlatformTime::Seconds();
    Sent=0;
    Sparring.dummy=fl::Spar;
    Sparring.seed=Id.A;
    return true;
}

void FOnlineLink::Host(fl::CombatSession& Session) {
    if(!Open(Session,0,Port)) return;
    Session.game.online.mine=LocalAddress();
    if(Port!=DefaultPort) Session.game.online.mine+=":"+std::to_string(Port);
}

void FOnlineLink::Join(fl::CombatSession& Session) {
    FString Target=UTF8_TO_TCHAR(Session.game.online.address.c_str()),Name,Digits;
    int32 TargetPort=DefaultPort;
    if(Target.Split(TEXT(":"),&Name,&Digits)) {
        Target=Name;
        TargetPort=FCString::Atoi(*Digits);
    }
    if(Target.IsEmpty()||TargetPort<1||TargetPort>65535) {
        Session.game.online.notice="TYPE THE ADDRESS SHOWN ON THE HOST'S SCREEN";
        return;
    }
    auto Address=Network()->GetAddressFromString(Target);
    if(!Address) {
        const auto Result=Network()->GetAddressInfo(*Target,nullptr,EAddressInfoFlags::Default,FNetworkProtocolTypes::IPv4,ESocketType::SOCKTYPE_Datagram);
        if(Result.Results.Num()) Address=Result.Results[0].Address;
    }
    if(!Address) {
        Session.game.online.notice="COULD NOT FIND THAT ADDRESS";
        return;
    }
    if(!Open(Session,1,0)) return;
    Address->SetPort(TargetPort);
    Peer=Address;
}

void FOnlineLink::End(fl::CombatSession& Session,std::string Notice) {
    if(Net&&Net->match) UE_LOG(LogTemp,Display,TEXT("Online ended in match %d after %d ticks, %d rewinds, deepest %d, ping %.0f ms: %s"),
        Net->match,Net->rollback.frame,Net->rollback.rewound,Net->rollback.deepest,Net->ping*1000,UTF8_TO_TCHAR(Notice.c_str()));
    Close();
    auto& Game=Session.game;
    Game.online.step=fl::OnlineView::Choosing;
    Game.command(fl::Menu::Title);
    Game.command(fl::Menu::Online);
    Game.online.notice=std::move(Notice);
    Session.clear();
}

void FOnlineLink::Command(fl::CombatSession& Session,fl::Menu Action) {
    auto& View=Session.game.online;
    const bool Back=Action==fl::Menu::Pause||Action==fl::Menu::Cancel;
    if(Action==fl::Menu::Mute||Action==fl::Menu::Hud) Session.game.command(Action);
    if(Back&&!View.playing()) End(Session);
    else if(Back) View.leaving=!View.leaving;
    else if(Action==fl::Menu::Accept&&View.leaving) {
        Net->leave();
        const double Now=FPlatformTime::Seconds();
        for(int32 Copy=0;Copy<4;++Copy) Send(Now+Copy*.06);
        End(Session);
    } else if(Action==fl::Menu::Accept) Net->rematch();
}

void FOnlineLink::Receive(double Now) {
    uint8 Buffer[512];
    int32 Bytes=0;
    auto From=Network()->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
    for(int32 Count=0;Count<256&&Socket->RecvFrom(Buffer,sizeof Buffer,Bytes,*From);++Count) {
        const bool Known=Net->hasPeer();
        if(Known&&Peer&&!(*From==*Peer)) continue;
        Net->receive({Buffer,size_t(FMath::Max(0,Bytes))},Now);
        if(Hosting&&!Known&&Net->hasPeer()) Peer=From->Clone();
    }
}

void FOnlineLink::Send(double Now) {
    fl::NetplayPacket Packet;
    int32 Written=0;
    if(Peer&&Net->send(Packet,Now)) Socket->SendTo(Packet.bytes.data(),Packet.size,Written,*Peer);
}

int32 FOnlineLink::Tick(fl::CombatSession& Session,double Seconds,uint16 Keys) {
    auto& Game=Session.game;
    auto& View=Game.online;
    const double Now=FPlatformTime::Seconds();
    Receive(Now);
    if(!Hosting&&Net->state==fl::Netplay::Connecting&&Now-Started>10) {
        End(Session,"NO ANSWER FROM "+View.address);
        return 0;
    }
    int32 Steps=0;
    if(Net->state==fl::Netplay::Fighting) {
        if(!View.playing()) {
            View.step=fl::OnlineView::Fighting;
            Session.clear();
            UE_LOG(LogTemp,Display,TEXT("Online match started as player %d"),Net->slot()+1);
        }
        if(Bot) {
            Sparring.fight=Game.fight;
            Keys=Sparring.opponent(Net->slot());
        }
        Session.sample(View.leaving?0:Keys,0);
        for(Net->pass(Seconds);Net->due();++Steps) Net->step(Session.take(0));
        auto& Heard=Net->rollback.sounds;
        if(!Game.muted) Session.sounds.insert(Session.sounds.end(),Heard.begin(),Heard.end());
        Heard.clear();
        View.ping=int(Net->ping*1000+.5);
        View.waiting=Net->waiting();
        View.ready=Net->wantsRematch;
        View.rivalReady=Net->peerWantsRematch;
        if(Bot&&!Net->wantsInput()) Net->rematch();
    }
    if(Now-Sent>=.9/fl::ticksPerSecond) {
        Sent=Now;
        Send(Now);
    }
    if(Net->state==fl::Netplay::Ended) {
        constexpr const char* Notices[]={"","THE OTHER PLAYER LEFT","CONNECTION LOST","BOTH PLAYERS NEED THE SAME VERSION OF COMBATE","THE TWO GAMES STOPPED MATCHING"};
        const auto Reason=Net->reason;
        for(int32 Copy=1;Copy<4;++Copy) Send(Now+Copy*.06);
        End(Session,Notices[Reason]);
    }
    return Steps;
}

void FOnlineLink::Close() {
    if(Socket) {
        Socket->Close();
        Network()->DestroySocket(Socket);
    }
    Socket=nullptr;
    Peer.Reset();
    Net.Reset();
}
