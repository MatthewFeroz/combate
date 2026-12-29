#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "FighterExpression.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "FighterPose.generated.h"

class USkeletalMesh;

UCLASS(Transient)
class UFighterPose : public UAnimInstance
{
    GENERATED_BODY()
public:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    void Submit(const TArray<FTransform>& Pose,const fl::Fight* Fight,int32 Slot,const fl::FaceResponse& Expression);
};

struct FFighterSkeleton {
    struct FSide {
        int32 Collar,Shoulder,Elbow,Wrist,Hip,Knee,Ankle,Toe;
        int32 Finger[5][3];
    };
    struct FSurface {
        TWeakObjectPtr<USkeletalMeshComponent> Part;
        TArray<TStrongObjectPtr<UMaterialInterface>> Materials;
    };
    TArray<FSurface> Surfaces;
    TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Fluids;
    TWeakObjectPtr<USkeletalMeshComponent> Body,Face;
    TSharedPtr<struct FFightGarment> Garment;
    FSide Limbs[2];
    FVector3f Soles[2][128];
    struct FFootPatch {
        FVector Center=FVector::ZeroVector;
        double Load=0;
    };
    FFootPatch SoleContact[2][2];
    int32 Trunk[9];
    struct FRibBand {
        FVector Stretch=FVector::ZeroVector;
        double Back=0;
    };
    FRibBand Ribs[3];
    TArray<FTransform> Rest,Local,Global,FaceLocal;
    TArray<TPair<int32,int32>> Shared;
    bool Initialize(AActor& Actor,const FString& Name,int32 Kit);
    bool Bind(USkeletalMeshComponent& Skin,USkeletalMeshComponent& HeadMesh,USkeletalMesh& Gear);
    int32 RibSide(FVector3f Position) const;
    void Present(const fl::Fight& Fight,int32 Slot,bool Render,const fl::FaceResponse& Expression,
                 ETeleportType Teleport=ETeleportType::TeleportPhysics);
    void SetClay(UMaterialInterface* Material);
    void Soak(const fl::Fight& Fight,int32 Slot);
};
