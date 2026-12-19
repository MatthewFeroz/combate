#pragma once
#include "CoreMinimal.h"
#include "Fight.hpp"
#include <vector>
#include "ProceduralMeshComponent.h"

struct FFighterSkeleton;
struct FGarmentPattern;

struct FGarmentPose {
    struct FSupport {
        FVector3f A,Line;
        float Inverse,Radius,Taper;
        void Project(FVector3f& Point,float Weight) const;
    };
    TSharedPtr<const FGarmentPattern> Pattern;
    FSupport Arms[2][2]{};
    TArray<FSupport,TInlineAllocator<8>> Touch;
    void Solve(const TArray<FMatrix44f>& Bones,TArray<FVector3f>& Positions) const;
    void Apply(const TArray<FMatrix44f>& Bones,const FTransform3f& Stage,int32 Start,std::vector<fl::Vec>& Points) const;
};

struct FFightGarment {
    TWeakObjectPtr<USkeletalMeshComponent> Source;
    TWeakObjectPtr<UProceduralMeshComponent> Cloth;
    FGarmentPose Pose;
    TArray<FVector> Points,Normals;
    TArray<FVector3f> Axes;
    TArray<FVector2D> UV;
    TArray<int32> Triangles;
    TArray<FColor> Colors;
    TArray<FProcMeshTangent> Tangents;

    bool Bind(USkeletalMeshComponent& Part,int32 Material);
    void Fit(const FFighterSkeleton& Actor,const fl::Fight& Fight,int32 Slot,bool Render);
};
