#pragma once
#include "CombatSession.h"
#include "Netplay.h"
#include "CoreMinimal.h"

struct FOnlineLink {
    static constexpr int32 DefaultPort=47600;
    int32 Port=DefaultPort;
    bool Bot=false;
    ~FOnlineLink() {Close();}
    void Host(fl::CombatSession& Session);
    void Join(fl::CombatSession& Session);
    void Command(fl::CombatSession& Session,fl::Menu Action);
    int32 Tick(fl::CombatSession& Session,double Seconds,uint16 Keys);
    void Close();
    bool Active() const {return Net.IsValid();}
private:
    TUniquePtr<fl::Netplay> Net;
    class FSocket* Socket=nullptr;
    TSharedPtr<class FInternetAddr> Peer;
    fl::Game Sparring;
    bool Hosting=false;
    uint32 Build=0;
    double Started=0,Sent=0;
    bool Open(fl::CombatSession& Session,int32 Slot,int32 LocalPort);
    void End(fl::CombatSession& Session,std::string Notice={});
    void Receive(double Now);
    void Send(double Now);
};
