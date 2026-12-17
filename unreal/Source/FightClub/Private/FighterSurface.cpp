#include "FighterPose.h"
#include "Components/LODSyncComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GroomComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

bool FFighterSkeleton::Initialize(AActor& Actor,const FString& Name,int32 Kit) {
    Actor.SetActorEnableCollision(false);
    if(auto* Sync=Actor.FindComponentByClass<ULODSyncComponent>()) {
        Sync->ForcedLOD=0;
        Sync->MinLOD=0;
        Sync->UpdateLOD();
    }
    TInlineComponentArray<UGroomComponent*> Grooms(&Actor);
    for(auto* Groom:Grooms) {
        if(Name==TEXT("Fighter01")&&Groom->GetFName()==TEXT("Hair")) {
            Groom->SetGroomAsset(nullptr,nullptr);
            Groom->SetComponentTickEnabled(false);
        } else {
            Groom->SetLightingChannels(false,true,false);
            Groom->SetUseCards(Groom->GetFName()!=TEXT("Eyelashes"));
            for(int32 Slot=0;Slot<Groom->GetNumMaterials();++Slot) {
                if(Groom->GetMaterialGeometryType(Slot)!=EHairGeometryType::Cards) continue;
                if(auto* Hair=Groom->CreateDynamicMaterialInstance(Slot)) {
                    Hair->SetScalarParameterValue(TEXT("HairRoughness"),.68f);
                    Hair->SetScalarParameterValue(TEXT("MelaninVariationFine"),.22f);
                    Hair->SetScalarParameterValue(TEXT("MelaninVariationRough"),.12f);
                }
            }
            Groom->AddTickPrerequisiteActor(Actor.GetAttachParentActor());
        }
    }
    TInlineComponentArray<USkeletalMeshComponent*> Parts(&Actor);
    for(auto* Part:Parts) {
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        if(!Part->GetSkeletalMeshAsset()) continue;
        UE_LOG(LogTemp,Display,TEXT("Combate part %s mesh %s anim %s post %s leader %s"),
            *Part->GetName(),*GetNameSafe(Part->GetSkeletalMeshAsset()),*GetNameSafe(Part->GetAnimInstance()),
            *GetNameSafe(Part->GetPostProcessInstance()),*GetNameSafe(Part->LeaderPoseComponent.Get()));
        if(Part->GetFName()==TEXT("Body")) Body=Part;
        if(Part->GetFName()==TEXT("Face")) Face=Part;
    }
    if(!Body.IsValid()||!Face.IsValid()) return false;
    const FString OutfitPath=FString::Printf(TEXT("/Game/FightGear/SK_%s.SK_%s"),*Name,*Name);
    auto* Gear=LoadObject<USkeletalMesh>(nullptr,*OutfitPath);
    if(!Gear||!Gear->GetNumMaterials()) {
        UE_LOG(LogTemp,Error,TEXT("Missing fight gear %s"),*OutfitPath);
        return false;
    }
    bool Dressed=false;
    for(auto* Part:Parts) {
        if(Part==Body.Get()||Part==Face.Get()||!Part->GetSkeletalMeshAsset()) continue;
        Part->SetSkeletalMeshAsset(Gear);
        Part->EmptyOverrideMaterials();
        if(Kit) {
            auto* Fabric=Part->CreateDynamicMaterialInstance(0);
            if(!Fabric) return false;
            Fabric->SetScalarParameterValue(TEXT("Kit"),Kit);
        }
        Part->SetForcedLOD(1);
        UE_LOG(LogTemp,Display,TEXT("Combate outfit %s"),*GetNameSafe(Part->GetSkeletalMeshAsset()));
        Part->SetLeaderPoseComponent(Body.Get(),true);
        Dressed=true;
    }
    return Dressed&&Bind(*Body.Get(),*Face.Get());
}

void FFighterSkeleton::SetClay(UMaterialInterface* Material) {
    if(!Body.IsValid()) return;
    if(Material&&Surfaces.IsEmpty()) {
        TInlineComponentArray<USkeletalMeshComponent*> Parts(Body->GetOwner());
        for(auto* Part:Parts) {
            if(!Part->GetSkeletalMeshAsset()||(Part!=Body.Get()&&Part!=Face.Get())) continue;
            auto& Surface=Surfaces.AddDefaulted_GetRef();
            Surface.Part=Part;
            for(int32 Slot=0;Slot<Part->GetNumMaterials();++Slot) {
                auto* Original=Part->GetMaterial(Slot);
                Surface.Materials.Emplace(Original);
                if(Original&&Original->GetBlendMode()==BLEND_Opaque) Part->SetMaterial(Slot,Material);
            }
        }
    } else if(!Material) {
        for(auto& Surface:Surfaces) if(auto* Part=Surface.Part.Get()) {
            for(int32 Slot=0;Slot<Surface.Materials.Num();++Slot) Part->SetMaterial(Slot,Surface.Materials[Slot].Get());
        }
        Surfaces.Reset();
    }
}
