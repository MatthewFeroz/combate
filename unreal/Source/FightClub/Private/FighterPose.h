#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Fight.hpp"
#include "FighterPose.generated.h"

UCLASS(Transient)
class UFighterPose : public UAnimInstance
{
    GENERATED_BODY()
public:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    void Submit(const TArray<FTransform>& Pose,const fl::Fight* Fight=nullptr,int32 Slot=0);
};

struct FFighterSkeleton {
    struct FSide {
        int32 Collar,Shoulder,Elbow,Wrist,Hip,Knee,Ankle,Toe;
        int32 Finger[5][3];
        FVector ArmUpper,ArmLower,LegUpper,LegLower;
        double ArmA=0,ArmB=0,LegA=0,LegB=0;
        FQuat ArmUpperInv,ArmLowerInv,HandInv,ToeAlign;
        FVector FingerAxis[5][3];
    };
    struct FSurface {
        TWeakObjectPtr<USkeletalMeshComponent> Part;
        TArray<TStrongObjectPtr<UMaterialInterface>> Materials;
    };
    TArray<FSurface> Surfaces;
    TWeakObjectPtr<USkeletalMeshComponent> Body,Face;
    FSide Limbs[2];
    FVector BindHipsOffset=FVector::ZeroVector;
    FVector3f Soles[2][128];
    int32 Trunk[9];
    TArray<FTransform> Rest,Local,Global,FaceLocal;
    TArray<TPair<int32,int32>> Shared;
    bool Initialize(AActor& Actor,const FString& Name);
    bool Bind(USkeletalMeshComponent& Skin,USkeletalMeshComponent& HeadMesh);
    void Present(const fl::Fight& Fight,int32 Slot);
    void SetClay(UMaterialInterface* Material);
};
