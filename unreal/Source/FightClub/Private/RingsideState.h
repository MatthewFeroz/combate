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
    int32 ActiveMinX=1,ActiveMaxX=0,ActiveMinY=1,ActiveMaxY=0;
    int32 LoadMinX=1,LoadMaxX=0,LoadMinY=1,LoadMaxY=0;
    double FallingSpeed[2]{};
    double HeightAt(const FVector& Point) const;
    void Build(UProceduralMeshComponent& Mesh);
    void Update(UProceduralMeshComponent& Mesh,const fl::Fight& Fight);
};

struct FMarkCache {
    TArray<FVector> Positions,Normals;
    TArray<int32> Triangles;
    TArray<FColor> Colors;
    int32 LastFrame=-1,LastDropCount=-1;
    bool LastClay=false;
};

void BuildDojo(UProceduralMeshComponent& Mesh);
void UpdateMarks(UProceduralMeshComponent& Mesh,FMarkCache& Cache,const fl::Fight& Fight,const fl::Camera& Lens,const FTrainingMat& Floor,bool Clay);

struct FRingsideState {
    fl::CombatSession Session;
    FTrainingMat Floor;
    FMarkCache MarkCache;
    fl::Presentation Display{};
    fl::Hud Hud;
    FFighterSkeleton Skeleton[2];
    uint64 PresentedRevision=~0ULL;
    int32 PresentedIds[2]={-1,-1};
    uint32 Resets=0;
    float Elapsed=0;
    bool Capture=false,Ready=false,Dirty=true,Dragging=false,Panning=false;
    int32 Devices[2]={-1,-1};
    uint16 Keyboard[2]{},Buttons[2]{},Stick[2]{};
    uint16 Keys(int32 Slot) const;
    void Dispatch(fl::Menu Action,int32 Back=1);
    bool Input(const FInputKeyEventArgs& Args);
    void Pointer(UGameViewportClient* Client);
    void Blur();
};
