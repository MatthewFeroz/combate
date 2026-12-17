#pragma once
#include "CombatSession.h"
#include "FighterPose.h"
#include "Hud.hpp"
#include "ProceduralMeshComponent.h"

inline FVector Vector(fl::Vec Value) { return FVector(Value.x,Value.y,Value.z); }

struct FTrainingMat {
    TArray<FVector> Points,Normals;
    TArray<float> Load,Speed;
    int32 Frame=-1;
    double FallingSpeed[2]{};
    double HeightAt(const FVector& Point) const;
    void Build(UProceduralMeshComponent& Mesh);
    void Update(UProceduralMeshComponent& Mesh,const fl::Fight& Fight);
};

void BuildDojo(UProceduralMeshComponent& Mesh);
void BuildHarbor(UProceduralMeshComponent& Mesh);
void UpdateMarks(UProceduralMeshComponent& Mesh,const fl::Fight& Fight,const fl::Camera& Lens,const FTrainingMat& Floor,bool Clay);

struct FClipTake {
    FString Name;
    TArray<uint16> Keys;
    float Gap=0;
    bool Swap=false;
};

struct FClipReel {
    static constexpr int32 Warm=24,Hold=12,Drain=60;
    TArray<FClipTake> Takes;
    FString Folder,Reports;
    int32 Take=0,Frame=0,Serial=0;
    fl::Vec Aim{};
    float Range=0;
    void Follow(fl::Camera& Lens,const fl::Fight& Fight,float DeltaSeconds);
};

struct FRingsideState {
    fl::CombatSession Session;
    FClipReel Reel;
    FTrainingMat Floor;
    fl::Presentation Display{};
    fl::Hud Hud;
    FFighterSkeleton Skeleton[4];
    uint32 Resets=0;
    int32 DrillWarmup=0;
    float Elapsed=0;
    bool Capture=false,Ready=false,Dirty=true,Dragging=false,Panning=false;
    int32 Devices[2]={-1,-1};
    uint16 Keyboard[2]{},Buttons[2]{},Stick[2]{};
    FVector2f Axes[2]{};
#if WITH_EDITOR
    void MeasureContacts(const FTransform& Stage);
    FString FitFolder;
    void MeasureMovement(const FTransform& Stage);
#endif
    uint16 Keys(int32 Slot) const;
    void Dispatch(fl::Menu Action,int32 Back=1);
    bool Input(const FInputKeyEventArgs& Args);
    void Pointer(UGameViewportClient* Client);
    void Blur();
};
