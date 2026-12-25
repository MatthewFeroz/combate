#pragma once
#include "CoreMinimal.h"
#include "Async/Future.h"
#include "CombatSession.h"

struct FExchangeLibrary {
    ~FExchangeLibrary();
    void Save(const fl::Game& Game);
    bool Open(fl::CombatSession& Session,int32 Direction=0);
    void Reveal();
    bool Load(fl::CombatSession& Session,const FString& Path,const char* Label);
    void Update();
    const char* Notice=nullptr;
    bool CanOpen=false;
private:
    TArray<TFuture<bool>> Pending;
    FString Selected;
    double Until=0;
    void Notify(const char* Message,bool Review=false);
    void Finish();
};
