#pragma once
#include "CombatSession.h"
#include "ExchangeLibrary.h"
#include "FighterPose.h"
#include "Hud.hpp"
#include "OnlineLink.h"
#include "ProceduralMeshComponent.h"

inline FVector Vector(fl::Vec Value) { return FVector(Value.x,Value.y,Value.z); }

struct FTrainingMat {
    TArray<FVector> Points,Normals;
    TArray<float> Load,Speed;
    TArray<FColor> Weave,Surface;
    int32 Frame=-1;
    double FallingSpeed[2]{};
    double HeightAt(const FVector& Point) const;
    void Build(UProceduralMeshComponent& Mesh);
    void Update(UProceduralMeshComponent& Mesh,const fl::Fight& Fight,const FFighterSkeleton& First,const FFighterSkeleton& Second);
};

void BuildDojo(UProceduralMeshComponent& Mesh);
void BuildHarbor(UProceduralMeshComponent& Mesh);
void UpdateMarks(UProceduralMeshComponent& Mesh,const fl::Fight& Fight,const fl::Camera& Lens,const FTrainingMat& Floor,bool Clay);

struct FClipTake {
    FString Name;
    TArray<uint16> Keys;
    float Gap=0;
    std::array<int,2> Lineup{0,1};
};

struct FClipReel {
    static constexpr int32 Warm=24,Hold=12,Drain=60;
    TArray<FClipTake> Takes;
    FString Folder,Reports;
    int32 Take=0,Frame=0,Serial=0;
    int32 First=0,Last=-1;
    TSet<int32> Sparse;
    bool Window() const {return Last>=0;}
    fl::Vec Aim{};
    float Range=0;
    void Follow(fl::Camera& Lens,const fl::Fight& Fight,float DeltaSeconds);
};

struct FFightPoseHistory {
    int32 Tick=-1;
    uint32 Revision=0;
    bool Reviewing=false;
    bool Advance(const fl::Game& Game,int32 Steps) {
        const bool Review=Game.panel==fl::Studio;
        const int32 Next=Review?Game.studio.position:Game.fight.frame;
        const uint32 Source=Review?Game.studio.revision:Game.resets;
        const bool Continuous=Tick>=0&&Review==Reviewing&&Revision==Source&&
            Next>=Tick&&Next-Tick<=FMath::Max(1,Steps);
        Tick=Next;
        Revision=Source;
        Reviewing=Review;
        return Continuous;
    }
};

struct FRingsideState {
    fl::CombatSession Session;
    FOnlineLink Link;
    FExchangeLibrary Captures;
    TSharedPtr<struct FStudioInspector> Inspector;
    bool Inspect(const FTransform& Stage,FArchive* Garment=nullptr,int32 First=0,bool StudyRig=false);
    bool InspectOne(const FTransform& Stage,const FString& Path,const FString& Stem,
                    int32 First,int32 Last,bool Resimulate,bool StudyCloth,bool StudyRig,bool GarmentPoses);
    bool InspectBatch(const FTransform& Stage);
    FString DaemonDir;
    double DaemonLastActive=0;
    double DaemonIdleSeconds=900;
    bool PollInspectDaemon(const FTransform& Stage);
    FClipReel Reel;
    FTrainingMat Floor;
    fl::Presentation Display{};
    fl::Hud Hud;
    FFighterSkeleton Skeleton[4];
    FFightPoseHistory PoseHistory;
    uint32 Resets=0;
    int32 DrillWarmup=0;
    float Elapsed=0;
    bool Capture=false,Ready=false,Dirty=true,Dragging=false,Panning=false,Seeking=false;
    int32 Shaping=-1;
    float ShapeGrip=0;
    bool WasForeground=false,DrawingSuspended=false;
    float ForegroundLimit=0;
    void SuspendDisplay();
    void ResumeDisplay();
    fl::Bindings Kept;
    void KeepControls();
    void LoadControls();
    void PlugIn(FInputDeviceId Device);
    void Unplug(FInputDeviceId Device);
    void Announce(int32 Player,fl::Brand Brand,const char* Change);
    std::string PadNotice;
    double PadNoticeUntil=0;
#if WITH_EDITOR
    void MeasureContacts(const FTransform& Stage);
    FString FitFolder;
    void MeasureMovement(const FTransform& Stage);
#endif
    void Dispatch(fl::Menu Action,int32 Back=1);
    bool Input(const FInputKeyEventArgs& Args);
    fl::Menu Selection(const fl::Pad& Pad,uint16 Push) const;
    void Sticks();
    bool TypeAddress(const FInputKeyEventArgs& Args);
#if PLATFORM_MAC && !WITH_EDITOR
    TSharedPtr<struct FMatchPointer> WindowPointer;
#endif
    void Pointer(UGameViewportClient* Client,const FInputKeyEventArgs* Button=nullptr);
    void Blur();
};
