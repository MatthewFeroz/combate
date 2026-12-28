#include "ExchangeLibrary.h"
#include "ExchangeFormat.h"
#include "Async/Async.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/Compression.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace {
using Format=fl::ExchangeFormat;
constexpr uint32 Magic=0x43584243;
struct FTakeHeader {
    uint32 Tag=Magic,Version=Format::version,Models,Bytes,Checksum;
};
static_assert(sizeof(FTakeHeader)==20);

FString Folder() {
    if(FParse::Param(FCommandLine::Get(),TEXT("IsolatedCaptures"))) return FPaths::ProjectSavedDir()/TEXT("Captures");
    return FPaths::Combine(FPlatformProcess::UserSettingsDir(),TEXT("Combate/Captures"));
}

uint32 ModelHash(const fl::Rig* Rigs) {
    return FCrc::MemCrc32(Rigs,2*sizeof(fl::Rig));
}

bool Store(fl::Exchange& Take,uint32 Models,const FString& Path) {
    std::vector<uint32_t> Data;
    if(!Format::write(Take,Data)) return false;
    int32 Bytes=int32(Data.size()*sizeof(uint32));
    FTakeHeader Header{Magic,Format::version,Models,uint32(Bytes),FCrc::MemCrc32(Data.data(),Bytes)};
    int32 Limit=FCompression::CompressMemoryBound(NAME_Zlib,Bytes,COMPRESS_BiasSpeed);
    if(Limit<=0) return false;
    TArray<uint8> File;
    File.SetNumUninitialized(sizeof(Header)+Limit);
    FMemory::Memcpy(File.GetData(),&Header,sizeof(Header));
    if(!FCompression::CompressMemory(NAME_Zlib,File.GetData()+sizeof(Header),Limit,Data.data(),Bytes,COMPRESS_BiasSpeed)) return false;
    File.SetNum(sizeof(Header)+Limit,EAllowShrinking::No);
    auto& Manager=IFileManager::Get();
    const FString Temp=Path+TEXT(".partial");
    if(!Manager.MakeDirectory(*FPaths::GetPath(Path),true)) return false;
    if(!FFileHelper::SaveArrayToFile(File,*Temp,&Manager,FILEWRITE_NoReplaceExisting)||!Manager.Move(*Path,*Temp,false)) {
        Manager.Delete(*Temp,false);
        return false;
    }
    UE_LOG(LogTemp,Display,TEXT("Combate capture saved %s, tick %d/%d, %u bytes, state %08x"),*Path,Take.marker,Take.length(),uint32(File.Num()),Header.Checksum);
    return true;
}

const char* Restore(const FString& Path,fl::Exchange& Take,const fl::Rig* Rigs) {
    auto Size=IFileManager::Get().FileSize(*Path);
    TArray<uint8> File;
    FTakeHeader Header;
    if(Size<=int64(sizeof(Header))||Size>Format::maxBytes||!FFileHelper::LoadFileToArray(File,*Path)||File.Num()!=Size)
        return "Could not read capture";
    FMemory::Memcpy(&Header,File.GetData(),sizeof(Header));
    if(Header.Tag!=Magic||Header.Version<1||Header.Version>Format::version) return "This capture uses another format";
    if(Header.Models!=ModelHash(Rigs)) return "This capture uses different fighters";
    if(!Header.Bytes||Header.Bytes%4||Header.Bytes>Format::maxBytes) return "Invalid capture size";
    std::vector<uint32_t> Data(Header.Bytes/4);
    if(!FCompression::UncompressMemory(NAME_Zlib,Data.data(),Header.Bytes,File.GetData()+sizeof(Header),Size-sizeof(Header))||
        FCrc::MemCrc32(Data.data(),Header.Bytes)!=Header.Checksum||!Format::read(Take,Data,Rigs,Header.Version))
        return "Capture is damaged";
    UE_LOG(LogTemp,Display,TEXT("Combate capture opened %s, tick %d/%d, state %08x"),*Path,Take.marker,Take.length(),Header.Checksum);
    return nullptr;
}
}

void FExchangeLibrary::Notify(const char* Message,bool Review) {
    Notice=Message;
    Until=FPlatformTime::Seconds()+3.;
    CanOpen=Review;
}

void FExchangeLibrary::Update() {
    if(FPlatformTime::Seconds()>=Until) Notice=nullptr;
    for(int32 I=Pending.Num()-1;I>=0;--I) if(Pending[I].IsReady()) {
        bool Saved=Pending[I].Get();
        Pending.RemoveAt(I);
        Notify(Saved?"Exchange saved":"Could not save exchange",Saved);
    }
}

void FExchangeLibrary::Finish() {
    for(auto& Task:Pending) Task.Wait();
    Update();
}
FExchangeLibrary::~FExchangeLibrary() {Finish();}

FString FExchangeLibrary::Save(const fl::Game& Game) {
    Update();
    if(Pending.Num()>=3) {Notify("Still saving three exchanges");return {};}
    auto Take=Game.exchange();
    if(!Take.length()) {Notify("Play an exchange first");return {};}
    const FString Stamp=FDateTime::Now().ToString(TEXT("%Y-%m-%d_%H-%M-%S-%s"));
    const FString Name=Stamp+TEXT("_")+FGuid::NewGuid().ToString(EGuidFormats::Digits)+TEXT(".cmb"),Path=Folder()/Name;
    uint32 Models=ModelHash(Game.fight.rigs);
    Pending.Add(Async(EAsyncExecution::ThreadPool,[Path,Models,Take=MoveTemp(Take)]() mutable {
        return Store(Take,Models,Path);
    }));
    Notify("Saving exchange");
    return Name;
}

bool FExchangeLibrary::Watch(fl::CombatSession& Session) {
    Finish();
    const FString Name=Save(Session.game);
    Finish();
    return !Name.IsEmpty()&&CanOpen&&Open(Session,0,Name);
}

bool FExchangeLibrary::Load(fl::CombatSession& Session,const FString& Path,const char* Label) {
    fl::Exchange Take;
    if(auto* Error=Restore(Path,Take,Session.rigs)) {
        Notify(Error);
        UE_LOG(LogTemp,Error,TEXT("Combate could not load capture: %s"),UTF8_TO_TCHAR(Error));
        return false;
    }
    Selected.Reset();
    Session.review(MoveTemp(Take),Label,0,1);
    return true;
}

void FExchangeLibrary::Reveal() {
    const FString Path=Folder()/Selected;
    if(Selected.IsEmpty()||!IFileManager::Get().FileExists(*Path)) {
        Notify("Capture no longer available");
        return;
    }
    FPlatformProcess::ExploreFolder(*FPaths::ConvertRelativePathToFull(Path));
}

bool FExchangeLibrary::Open(fl::CombatSession& Session,int32 Direction,const FString& Wanted) {
    Finish();
    TArray<FString> Names;
    IFileManager::Get().FindFiles(Names,*(Folder()/TEXT("*.cmb")),true,false);
    Names.Sort([](const FString& A,const FString& B){return A>B;});
    if(Names.IsEmpty()&&Wanted.IsEmpty()) {Notify("No saves yet. Press Tab in a fight.");return false;}
    int32 Index=Direction?Names.IndexOfByKey(Selected):Wanted.IsEmpty()?0:Names.IndexOfByKey(Wanted);
    if(Index<0&&!Wanted.IsEmpty()) {Notify("Could not open the saved exchange");return false;}
    if(Index<0) Index=0;
    else Index=(Index+Names.Num()+Direction)%Names.Num();
    const char* Failure=nullptr;
    for(int32 Attempt=0;Attempt<Names.Num();++Attempt) {
        fl::Exchange Take;
        const FString& Name=Names[Index];
        if(auto* Problem=Restore(Folder()/Name,Take,Session.rigs)) {
            Failure=Problem;
            if(!Wanted.IsEmpty()) break;
            Index=(Index+Names.Num()+(Direction<0?-1:1))%Names.Num();
            continue;
        }
        Selected=Name;
        FString Label=Name.Left(10)+TEXT("  ")+Name.Mid(11,8).Replace(TEXT("-"),TEXT(":"));
        Session.review(MoveTemp(Take),TCHAR_TO_UTF8(*Label),Index,Names.Num());
        Session.game.studio.localFile=true;
        Notice=nullptr;
        if(Failure) Notify("Skipped an unreadable capture");
        return true;
    }
    Notify(Failure);
    return false;
}
