#include "OnlineLink.h"
#include "Async/Async.h"
#include "Dom/JsonObject.h"
#include "HAL/PlatformTime.h"
#include "HttpModule.h"
#include "IPAddress.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/Guid.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

static ISocketSubsystem* Network() {return ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);}

struct FOnlineLink::FReply {
    bool Done=false;
    int32 Status=0;
    TSharedPtr<FJsonObject> Body;
};

static TArray<FString> LocalAddresses() {
    TArray<TSharedPtr<FInternetAddr>> Found;
    Network()->GetLocalAdapterAddresses(Found);
    TArray<FString> Names;
    for(const auto& Item:Found) {
        const auto Raw=Item->GetRawIp();
        if(Raw.Num()!=4||Raw[0]==127||(Raw[0]==169&&Raw[1]==254)) continue;
        const bool Tailnet=Raw[0]==100&&Raw[1]>=64&&Raw[1]<128;
        Names.Insert(Item->ToString(false),Tailnet?0:Names.Num());
    }
    return Names;
}

static TSharedPtr<FInternetAddr> Resolve(const FString& Name,int32 Port) {
    auto Address=Network()->GetAddressFromString(Name);
    if(!Address) {
        const auto Result=Network()->GetAddressInfo(*Name,nullptr,EAddressInfoFlags::Default,FNetworkProtocolTypes::IPv4,ESocketType::SOCKTYPE_Datagram);
        if(Result.Results.Num()) Address=Result.Results[0].Address;
    }
    if(Address) Address->SetPort(Port);
    return Address;
}

static bool IsCode(const FString& Text) {
    if(Text.Len()!=5) return false;
    for(TCHAR Letter:Text) if(!FChar::IsAlnum(Letter)) return false;
    return true;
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
    auto& View=Session.game.online;
    const auto Local=LocalAddresses();
    View.code.clear();
    View.mine=Local.Num()?TCHAR_TO_UTF8(*Local[0]):"";
    if(Local.Num()&&Port!=DefaultPort) View.mine+=":"+std::to_string(Port);
    OpenRoom();
    View.finding=Room.Used;
}

void FOnlineLink::Join(fl::CombatSession& Session) {
    FString Target=UTF8_TO_TCHAR(Session.game.online.address.c_str()),Name,Digits;
    int32 TargetPort=DefaultPort;
    if(Target.Split(TEXT(":"),&Name,&Digits)) {
        Target=Name;
        TargetPort=FCString::Atoi(*Digits);
    }
    if(!Rooms.IsEmpty()&&IsCode(Target)) {
        if(!Open(Session,1,0)) return;
        OpenRoom();
        Room.Code=Target.ToUpper();
        return;
    }
    if(Target.IsEmpty()||TargetPort<1||TargetPort>65535) {
        Session.game.online.notice=Rooms.IsEmpty()?"TYPE THE ADDRESS SHOWN ON THE HOST'S SCREEN":"TYPE THE CODE SHOWN ON THE HOST'S SCREEN";
        return;
    }
    const auto Address=Resolve(Target,TargetPort);
    if(!Address) {
        Session.game.online.notice="COULD NOT FIND THAT ADDRESS";
        return;
    }
    if(!Open(Session,1,0)) return;
    Doors={Address};
}

void FOnlineLink::OpenRoom() {
    if(Rooms.IsEmpty()) return;
    Room.Used=true;
    const auto Id=FGuid::NewGuid();
    FMemory::Memcpy(Room.Stun.id.data(),&Id,Room.Stun.id.size());
    Room.Lookup=Async(EAsyncExecution::Thread,[] {return Resolve(TEXT("stun.cloudflare.com"),3478);});
}

void FOnlineLink::Ask(const FString& Path) {
    TArray<FString> Addresses;
    for(const auto& Name:LocalAddresses()) if(Addresses.Num()<7) Addresses.Add(FString::Printf(TEXT("\"%s:%d\""),*Name,Socket->GetPortNo()));
    if(!Room.Public.IsEmpty()) Addresses.Add(TEXT("\"")+Room.Public+TEXT("\""));
    const auto Request=FHttpModule::Get().CreateRequest();
    Request->SetVerb(TEXT("POST"));
    Request->SetURL(Rooms+TEXT("/rooms")+Path);
    Request->SetHeader(TEXT("Content-Type"),TEXT("application/json"));
    Request->SetContentAsString(FString::Printf(TEXT("{\"token\":\"%s\",\"addresses\":[%s]}"),*Room.Token,*FString::Join(Addresses,TEXT(","))));
    Request->SetTimeout(6);
    const auto Reply=MakeShared<FReply>();
    Request->OnProcessRequestComplete().BindLambda([Reply](FHttpRequestPtr,FHttpResponsePtr Response,bool) {
        if(Response) {
            Reply->Status=Response->GetResponseCode();
            FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Response->GetContentAsString()),Reply->Body);
        }
        Reply->Done=true;
    });
    Room.Reply=Reply;
    Request->ProcessRequest();
}

void FOnlineLink::CloseRoom() {
    if(!Hosting||!Socket||Room.Token.IsEmpty()) return;
    Ask(TEXT("/")+Room.Code+TEXT("/close"));
    Room.Token.Empty();
}

void FOnlineLink::TickRoom(fl::CombatSession& Session,double Now) {
    auto& View=Session.game.online;
    if(Room.Lookup.IsValid()&&Room.Lookup.IsReady()) Room.Finder=Room.Lookup.Consume();
    if(Room.Finder&&Now-Room.Asked>(Room.Public.IsEmpty()?.3:15)) {
        const auto Question=Room.Stun.request();
        int32 Written=0;
        Socket->SendTo(Question.bytes.data(),Question.size,Written,*Room.Finder);
        Room.Asked=Now;
    }
    const bool Ready=!Room.Public.IsEmpty()||Now-Started>2;
    if(!Room.Reply) {
        if(!Ready||(Room.Found&&(!Hosting||Now-Room.Found<2))) return;
        Room.Found=Now;
        Ask(Hosting?Room.Code.IsEmpty()?FString():TEXT("/")+Room.Code:TEXT("/")+Room.Code+TEXT("/join"));
        return;
    }
    if(!Room.Reply->Done) return;
    const auto Reply=MoveTemp(Room.Reply);
    Room.Reply.Reset();
    const auto Body=Reply->Body;
    if(Reply->Status!=200||!Body) {
        if(!Hosting) End(Session,Reply->Status==404?"NO MATCH WITH THAT CODE":Reply->Status==429?"TOO MANY TRIES. WAIT A MINUTE":"ROOM CODES ARE NOT WORKING RIGHT NOW");
        else if(Room.Code.IsEmpty()||Reply->Status==404) {
            Room.Code.Empty();
            View.code.clear();
            View.finding=false;
        }
        return;
    }
    if(Hosting&&Room.Code.IsEmpty()) {
        Room.Code=Body->GetStringField(TEXT("code"));
        Room.Token=Body->GetStringField(TEXT("token"));
        View.code=TCHAR_TO_UTF8(*Room.Code);
        UE_LOG(LogTemp,Display,TEXT("Online room %s is open"),*Room.Code);
        View.finding=false;
        return;
    }
    const TSharedPtr<FJsonObject>* Guest=nullptr;
    if(Hosting&&(!Body->TryGetObjectField(TEXT("guest"),Guest)||(*Guest)->GetIntegerField(TEXT("number"))==Room.Guest)) return;
    if(Hosting) Room.Guest=(*Guest)->GetIntegerField(TEXT("number"));
    const TArray<TSharedPtr<FJsonValue>>* Names=nullptr;
    if(!(Hosting?**Guest:*Body).TryGetArrayField(TEXT("addresses"),Names)) return;
    Doors.Reset();
    for(const auto& Name:*Names) {
        FString Host,Digits;
        if(Doors.Num()<8&&Name->AsString().Split(TEXT(":"),&Host,&Digits))
            if(const auto Door=Network()->GetAddressFromString(Host)) {
                Door->SetPort(FCString::Atoi(*Digits));
                Doors.Add(Door);
            }
    }
    Knocking=Now;
    if(!Hosting) Started=Now;
}

void FOnlineLink::End(fl::CombatSession& Session,std::string Notice) {
    if(Net&&Net->match) UE_LOG(LogTemp,Display,TEXT("Online ended in match %d after %d ticks, %d rewinds, deepest %d, ping %.0f ms: %s"),
        Net->match,Net->rollback.frame,Net->rollback.rewound,Net->rollback.deepest,Net->ping*1000,UTF8_TO_TCHAR(Notice.c_str()));
    CloseRoom();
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
        const std::span<const uint8_t> Data{Buffer,size_t(FMath::Max(0,Bytes))};
        uint32 Address=0;
        uint16 Door=0;
        if(Room.Used&&Room.Stun.answer(Data,Address,Door)) {
            Room.Public=FString::Printf(TEXT("%d.%d.%d.%d:%d"),Address>>24,Address>>16&255,Address>>8&255,Address&255,Door);
            continue;
        }
        const bool Known=Net->hasPeer();
        if(Net->receive(Data,Now)&&(!Known||!Peer)) Peer=From->Clone();
    }
}

void FOnlineLink::Send(double Now) {
    fl::NetplayPacket Packet;
    int32 Written=0;
    const bool Known=Peer&&Net->hasPeer();
    if((!Known&&(!Doors.Num()||(Hosting&&Now-Knocking>10)))||!Net->send(Packet,Now)) return;
    if(Known) Socket->SendTo(Packet.bytes.data(),Packet.size,Written,*Peer);
    else for(const auto& Door:Doors) Socket->SendTo(Packet.bytes.data(),Packet.size,Written,*Door);
}

int32 FOnlineLink::Tick(fl::CombatSession& Session,double Seconds,uint16 Keys) {
    auto& Game=Session.game;
    auto& View=Game.online;
    const double Now=FPlatformTime::Seconds();
    Receive(Now);
    if(Room.Used&&Net->state==fl::Netplay::Connecting) TickRoom(Session,Now);
    if(!Net) return 0;
    if(!Hosting&&Net->state==fl::Netplay::Connecting&&Now-Started>10) {
        End(Session,Room.Used?"COULD NOT CONNECT TO THE OTHER PLAYER":"NO ANSWER FROM "+View.address);
        return 0;
    }
    int32 Steps=0;
    if(Net->state==fl::Netplay::Fighting) {
        if(!View.playing()) {
            View.step=fl::OnlineView::Fighting;
            Session.clear();
            UE_LOG(LogTemp,Display,TEXT("Online match started as player %d"),Net->slot()+1);
            CloseRoom();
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
    Doors.Reset();
    Room={};
    Net.Reset();
}
