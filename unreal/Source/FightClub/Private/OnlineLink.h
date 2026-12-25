#pragma once
#include "CombatSession.h"
#include "Netplay.h"
#include "Async/Future.h"
#include "CoreMinimal.h"

struct FOnlineLink {
    static constexpr int32 DefaultPort=47600;
    int32 Port=DefaultPort;
    bool Bot=false;
    FString Rooms;
    ~FOnlineLink() {Close();}
    void Host(fl::CombatSession& Session);
    void Join(fl::CombatSession& Session);
    void Command(fl::CombatSession& Session,fl::Menu Action);
    int32 Tick(fl::CombatSession& Session,double Seconds,uint16 Keys);
    void Close();
    bool Active() const {return Net.IsValid();}
private:
    using FAddress=TSharedPtr<class FInternetAddr>;
    struct FReply;
    struct FRoom {
        bool Used=false;
        FString Code,Token,Public;
        FAddress Finder;
        TFuture<FAddress> Lookup;
        TSharedPtr<FReply> Reply;
        fl::Stun Stun;
        double Asked=0,Found=0;
        int32 Guest=0;
    };
    TUniquePtr<fl::Netplay> Net;
    class FSocket* Socket=nullptr;
    FAddress Peer;
    TArray<FAddress> Doors;
    FRoom Room;
    fl::Game Sparring;
    bool Hosting=false;
    uint32 Build=0;
    double Started=0,Sent=0,Knocking=0;
    bool Open(fl::CombatSession& Session,int32 Slot,int32 LocalPort);
    void End(fl::CombatSession& Session,std::string Notice={});
    void Receive(double Now);
    void Send(double Now);
    void OpenRoom();
    void CloseRoom();
    void Ask(const FString& Path);
    void TickRoom(fl::CombatSession& Session,double Now);
};
