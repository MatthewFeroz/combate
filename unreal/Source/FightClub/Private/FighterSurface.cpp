#include "FighterPose.h"
#include "Garment.h"
#include "Components/LODSyncComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GroomComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Rendering/SkeletalMeshRenderData.h"

namespace {
bool InShortsTrimRow(float X,float Z) {
    if(Z<76.3f||Z>81.f) return false;
    const float Rise=.8f+3.6f*FMath::SmoothStep(14.f,22.f,FMath::Abs(X)/1.065f);
    auto Height=[&](float Cut){return Cut+Rise*FMath::SmoothStep(0.f,10.f,83.f-Cut);};
    return Z>=Height(76.3f)&&Z<Height(76.4f);
}

void FinishShortsTrim(USkeletalMeshComponent& Part) {
    const auto* Render=Part.GetSkeletalMeshAsset()->GetResourceForRendering();
    if(!Render||Render->LODRenderData.IsEmpty()) return;
    const auto& Buffers=Render->LODRenderData[0].StaticVertexBuffers;
    const auto& Positions=Buffers.PositionVertexBuffer;
    const auto& Colors=Buffers.ColorVertexBuffer;
    if(!Positions.GetAllowCPUAccess()||!Colors.GetAllowCPUAccess()||!Colors.GetVertexData()||
       Colors.GetNumVertices()!=Positions.GetNumVertices()) return;
    const FColor Gold(145,41,4,135);
    TArray<FColor> Updated;
    int32 Changes=0;
    for(uint32 I=0;I<Colors.GetNumVertices();++I) {
        const auto& P=Positions.VertexPosition(I);
        if(!InShortsTrimRow(P.X,P.Z)||Colors.VertexColor(I)==Gold) continue;
        if(Updated.IsEmpty()) Updated.Append(static_cast<const FColor*>(Colors.GetVertexData()),Colors.GetNumVertices());
        Updated[I]=Gold;
        ++Changes;
    }
    if(Changes) {
        Part.SetVertexColorOverride(0,Updated);
        UE_LOG(LogTemp,Display,TEXT("Combate shorts trim %d colors"),Changes);
    }
}
}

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
    if(!Bind(*Body.Get(),*Face.Get(),*Gear)) return false;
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
        if(Name==TEXT("Fighter02")) FinishShortsTrim(*Part);
        UE_LOG(LogTemp,Display,TEXT("Combate outfit %s"),*GetNameSafe(Part->GetSkeletalMeshAsset()));
        Part->SetLeaderPoseComponent(Body.Get(),true);
        int32 Drape=Part->GetMaterialIndex(TEXT("Drape"));
        if(Name==TEXT("Fighter01")&&Drape==INDEX_NONE) {
            UE_LOG(LogTemp,Error,TEXT("Out-of-date jacket in %s. Regenerate the fight gear."),*OutfitPath);
            return false;
        }
        if(Drape!=INDEX_NONE) {
            Garment=MakeShared<FFightGarment>();
            if(!Garment->Bind(*Part,Drape,*this)) {
                UE_LOG(LogTemp,Error,TEXT("Could not bind the draped panels of %s"),*OutfitPath);
                return false;
            }
        }
        Dressed=true;
    }
    auto* Film=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Arena/M_Fluids.M_Fluids"));
    if(!Film) {
        UE_LOG(LogTemp,Error,TEXT("Missing the sweat and blood layer"));
        return false;
    }
    for(auto* Part:Parts) {
        if(!Part->GetSkeletalMeshAsset()) continue;
        auto* Layer=UMaterialInstanceDynamic::Create(Film,Part);
        Layer->SetScalarParameterValue(TEXT("Cloth"),Part!=Body.Get()&&Part!=Face.Get());
        if(Part==Face.Get()) {
            const auto Names=Part->GetMaterialSlotNames();
            for(int32 Slot=0;Slot<Names.Num();++Slot)
                if(Names[Slot].ToString().Contains(TEXT("head"))) Part->SetOverlayMaterial(Layer,true,Slot);
        } else Part->SetOverlayMaterial(Layer);
        if(Garment&&Garment->Source.Get()==Part) Garment->Cloth->SetOverlayMaterial(Layer);
        Fluids.Add(Layer);
    }
    return Dressed;
}

void FFighterSkeleton::Soak(const fl::Fight& Fight,int32 Slot) {
    static const TArray<FName> Names=[] {
        TArray<FName> Result;
        for(const TCHAR* Key:{TEXT("Stain"),TEXT("Smear"),TEXT("Side")})
            for(int32 Index=0;Index<12;++Index) Result.Emplace(*FString::Printf(TEXT("%s%d"),Key,Index));
        return Result;
    }();
    const auto& Player=Fight.player[Slot];
    const auto& Rig=Fight.rigs[Player.id];
    auto Axes=[](fl::Vec V){return FVector(V.x,V.z,V.y);};
    const FVector Origin=(Rest[Limbs[0].Hip].GetLocation()+Rest[Limbs[1].Hip].GetLocation())*.5
        -Axes((Rig.bind[fl::Hip]+Rig.bind[fl::RHip])*.5f)*100;
    const bool Clean=!Surfaces.IsEmpty();
    FLinearColor Values[36]{};
    int32 Spot=0;
    if(!Clean) for(const auto& Mark:Player.stains) {
        if(Mark.volume<=0) continue;
        const FVector Place=Axes(Mark.origin)*100+Origin,Trail=Axes(Mark.trail)*100,Normal=Axes(Mark.normal);
        Values[Spot]=FLinearColor(Place.X,Place.Y,Place.Z,FMath::Min(2.1f,.14f+.17f*FMath::Sqrt(Mark.volume)));
        Values[12+Spot]=FLinearColor(Trail.X,Trail.Y,Trail.Z,float(Fight.frame-Mark.frame)/fl::ticksPerSecond);
        Values[24+Spot]=FLinearColor(Normal.X,Normal.Y,Normal.Z,fl::sat(Mark.volume/6.f));
        ++Spot;
    }
    for(const auto& Entry:Fluids) if(auto* Layer=Entry.Get()) {
        Layer->SetScalarParameterValue(TEXT("Sweat"),Clean?0.f:Player.sweat);
        Layer->SetScalarParameterValue(TEXT("Height"),Player.stats().height*100);
        for(int32 Index=0;Index<36;++Index) Layer->SetVectorParameterValue(Names[Index],Values[Index]);
    }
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
