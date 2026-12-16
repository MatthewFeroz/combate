#pragma once
#include "CombatSession.h"
#include "FighterPose.h"
#include "Hud.hpp"
#include "ProceduralMeshComponent.h"

inline FVector Vector(fl::Vec Value) { return FVector(Value.x,Value.y,Value.z); }

void BuildHarbor(UProceduralMeshComponent& Mesh);
void UpdateMarks(UProceduralMeshComponent& Mesh,const fl::Fight& Fight,const fl::Camera& Lens,bool Clay);

struct FRingsideState {
    fl::CombatSession Session;
    fl::Presentation Display{};
    fl::Hud Hud;
    FFighterSkeleton Skeleton[2];
    uint32 Resets=0;
    int32 DrillWarmup=0;
    float Elapsed=0;
    bool Capture=false,Ready=false,Dirty=true,Dragging=false,Panning=false;
    int32 Devices[2]={-1,-1};
    uint16 Keyboard[2]{},Buttons[2]{},Stick[2]{};
#if WITH_EDITOR
    void MeasureContacts(const FTransform& Stage);
#endif
    uint16 Keys(int32 Slot) const;
    void Dispatch(fl::Menu Action,int32 Back=1);
    bool Input(const FInputKeyEventArgs& Args);
    void Pointer(UGameViewportClient* Client);
    void Blur();
};
