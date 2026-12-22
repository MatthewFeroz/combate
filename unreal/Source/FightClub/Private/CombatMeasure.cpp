#include "RingsideState.h"
#if WITH_EDITOR
#include "CombatDrill.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"

namespace {
struct FMarkerSample {
    FVector Point{};
    double Distance=DBL_MAX;
    FString Part;
};

FMarkerSample NearestSurface(const FFighterSkeleton& Skeleton,FVector Marker) {
    FMarkerSample Best;
    TInlineComponentArray<USkeletalMeshComponent*> Parts(Skeleton.Body->GetOwner());
    for(auto* Part:Parts) {
        auto* Asset=Part->GetSkeletalMeshAsset();
        if(!Asset) continue;
        const auto& LOD=Asset->GetResourceForRendering()->LODRenderData[0];
        TArray<FMatrix44f> Matrices;
        TArray<FVector3f> Points;
        TArray<uint32> Indices;
        Part->GetCurrentRefToLocalMatrices(Matrices,0);
        USkinnedMeshComponent::ComputeSkinnedPositions(Part,Points,Matrices,LOD,*Part->GetSkinWeightBuffer(0));
        LOD.MultiSizeIndexContainer.GetIndexBuffer(Indices);
        const FTransform Transform=Part->GetComponentTransform();
        const FVector Local=Transform.InverseTransformPosition(Marker);
        for(int32 I=0;I<Indices.Num();I+=3) {
            FVector A(Points[Indices[I]]),B(Points[Indices[I+1]]),C(Points[Indices[I+2]]);
            if(((B-A)^(C-A)).SizeSquared()<1.e-12) continue;
            FVector Point=Transform.TransformPosition(FMath::ClosestPointOnTriangleToPoint(Local,A,B,C));
            double Distance=FVector::Dist(Point,Marker);
            if(Distance<Best.Distance) Best={Point,Distance,Part->GetName()};
        }
    }
    return Best;
}
}

#include "/Users/mattferoz/.t3/worktrees/fight-club/fight-club-stance-footw-98e9932888556676/.build/gait/fitted.inl"
#include "/Users/mattferoz/.t3/worktrees/fight-club/fight-club-stance-footw-98e9932888556676/.build/gait/pad.inl"
#include "/Users/mattferoz/.t3/worktrees/fight-club/fight-club-stance-footw-98e9932888556676/.build/gait/body.inl"
void FRingsideState::MeasureContacts(const FTransform& Stage) {
    FString GaitPath;
    if(FParse::Value(FCommandLine::Get(),TEXT("BodySample="),GaitPath)) return SurfacePoses(*this,Stage,GaitPath);
    if(FParse::Value(FCommandLine::Get(),TEXT("PadCsv="),GaitPath)) return CheckPad(*this,GaitPath);
    if(FParse::Value(FCommandLine::Get(),TEXT("GaitCsv="),GaitPath)) return InspectGait(*this,Stage,GaitPath);
    fl::CombatSession Trial;
    Trial.game.boot(Session.rigs);
    const auto& Fight=Trial.game.fight;
    int32 Count=0;
    for(const auto& Drill:fl::drills) for(int32 Id:{0,1}) for(int32 Slot:{0,1}) {
        Trial.rehearse(Drill,Id,Slot);
        for(int32 Tick=1;Tick<=Drill.duration;Tick++) {
            int32 Serial=Fight.serial;
            if(Trial.advance(1./fl::ticksPerSecond,0,0)!=1) return;
            for(int32 I:{0,1}) Skeleton[Fight.player[I].id].Present(Fight,I);
            if(Serial==Fight.serial) continue;
            for(const auto* Event:{&Fight.last,&Fight.trade}) {
                if(!Event->stunFrames&&!(Event->result==fl::Grabbed&&Fight.tie.owner>=0)) continue;
                FVector Marker=Stage.TransformPosition(Vector(fl::toUnreal(Event->point))*100);
                int32 Source=Fight.player[Event->attacker].id;
                auto From=NearestSurface(Skeleton[Source],Marker);
                auto To=NearestSurface(Skeleton[1-Source],Marker);
                if(From.Part.IsEmpty()||To.Part.IsEmpty()) return;
                UE_LOG(LogTemp,Display,TEXT("FightContact %s,%d,%d,%d,%d,%s,%s,%.3f,%s,%.3f,%.3f"),
                    UTF8_TO_TCHAR(Drill.name),Id+1,Slot+1,Tick,Event->attacker+1,UTF8_TO_TCHAR(fl::moves[Event->move].name),
                    *From.Part,From.Distance*10,*To.Part,To.Distance*10,FVector::Dist(From.Point,To.Point)*10);
                Count++;
            }
        }
    }
    UE_LOG(LogTemp,Display,TEXT("FightContactCount %d"),Count);
}
#endif
