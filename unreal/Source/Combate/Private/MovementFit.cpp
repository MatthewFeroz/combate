#include "MovementSample.h"
#if WITH_EDITOR
#include "RingsideState.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "HAL/FileManager.h"
#include "MeshAdapter.h"
#include "Spatial/MeshAABBTree3.h"
#include "Misc/FileHelper.h"
#include "Rendering/SkeletalMeshRenderData.h"

namespace {
using namespace UE::Geometry;

struct FProbeSurface {
    TArray<FVector3f> Points;
    TArray<uint32> Indices;
    FBox3f Bounds{ForceInit};
    int32 BodyEnd=0,FaceEnd=0;
    float GearFloor=FLT_MAX,FaceFloor=FLT_MAX;

    void Add(const TArray<FVector3f>& Vertices,const TArray<uint32>& Triangles,const TArray<int8>& Groups,int32 Limb,const FBox3f& Box) {
        int32 Base=Points.Num();
        Points.Append(Vertices);
        for(int32 I=0;I<Triangles.Num();I+=3) {
            FBox3f Tri(ForceInit);
            bool Include=Limb<0;
            for(int32 J=0;J<3;J++) {
                int32 V=Triangles[I+J];
                if(Limb>=0) Include|=Groups[V]==Limb||(Limb<2&&Groups[V]==Limb+4);
                Tri+=Vertices[V];
            }
            if(!Include||(Limb<0&&!Tri.Intersect(Box))) continue;
            for(int32 J=0;J<3;J++) Indices.Add(Base+Triangles[I+J]);
            Bounds+=Tri;
        }
    }

    void Against(const FProbeSurface& Other,FVector Marker,FString& Csv) const {
        if(Indices.Num()&&Other.Indices.Num()) {
            using Mesh=TIndexMeshArrayAdapter<uint32,double,FVector3f>;
            Mesh A(&Points,&Indices),B(&Other.Points,&Other.Indices);
            TMeshAABBTree3<Mesh> From(&A),To(&B);
            double Gap;
            auto Pair=From.FindNearestTriangles(To,nullptr,Gap);
            if(Pair.A>=0&&Pair.B>=0&&Gap<=150) {
                int32 Crossings=0,BodyCrossings=0;
                if(Gap<.001) {
                    auto Hits=From.FindAllIntersections(To);
                    Crossings=Hits.Segments.Num()+Hits.Points.Num()+Hits.Polygons.Num();
                    for(auto& Hit:Hits.Segments) if(Hit.TriangleID[0]<BodyEnd&&Hit.TriangleID[1]<Other.BodyEnd) BodyCrossings++;
                }
                IMeshSpatial::FQueryOptions Source([this](int32 I){return I<BodyEnd;});
                IMeshSpatial::FQueryOptions Target([&Other](int32 I){return I<Other.FaceEnd;});
                double SkinGap;
                auto SkinPair=From.FindNearestTriangles(To,nullptr,SkinGap,Source,Target);
                if(SkinPair.A<0||SkinGap>150) SkinGap=-1;
                double FromMarker=-1,ToMarker=-1;
                if(!Marker.IsZero()) {
                    From.FindNearestTriangle(Marker,FromMarker);
                    To.FindNearestTriangle(Marker,ToMarker);
                    FromMarker=FMath::Sqrt(FromMarker);
                    ToMarker=FMath::Sqrt(ToMarker);
                }
                FTriangle3d First,Second;
                A.GetTriVertices(Pair.A,First.V[0],First.V[1],First.V[2]);
                B.GetTriVertices(Pair.B,Second.V[0],Second.V[1],Second.V[2]);
                FDistTriangle3Triangle3d Query(First,Second);
                Query.GetSquared();
                FVector V=Query.TriangleClosest[1];
                const TCHAR* Part=Pair.B<Other.BodyEnd?TEXT("body"):Pair.B<Other.FaceEnd?TEXT("face"):TEXT("gear");
                Csv+=FString::Printf(TEXT(",%.4f,%.4f,%.4f,%.4f,%d,%d,%s,%s,%.4f,%.4f,%.4f"),Gap,SkinGap,FromMarker,ToMarker,Crossings,BodyCrossings,
                    Pair.A<BodyEnd?TEXT("body"):TEXT("gear"),Part,V.Y,V.Z,-V.X);
                return;
            }
        }
        Csv+=TEXT(",>150,-1,-1,-1,0,0,,,,,");
    }
};

struct FProbeMesh {
    TArray<int8> Group;
    TArray<uint32> Triangles;
    TArray<int8> Pad;

    void Bind(const FFighterSkeleton& Skeleton,USkeletalMeshComponent* Body) {
        const auto* Mesh=Body->GetSkeletalMeshAsset();
        const auto& Lod=Mesh->GetResourceForRendering()->LODRenderData[0];
        const auto& Ref=Mesh->GetRefSkeleton();
        const auto& Skin=*Body->GetSkinWeightBuffer(0);
        const auto& Main=Skeleton.Body->GetSkeletalMeshAsset()->GetRefSkeleton();
        TArray<int32> Mapped;
        for(int32 I=0;I<Ref.GetNum();I++) Mapped.Add(&Ref==&Main?I:Main.FindBoneIndex(Ref.GetBoneName(I)));
        Group.Init(-1,Lod.GetNumVertices());
        Pad.Init(-1,Group.Num());
        Lod.MultiSizeIndexContainer.GetIndexBuffer(Triangles);
        for(const auto& Section:Lod.RenderSections) {
            for(uint32 I=Section.BaseVertexIndex;I<Section.BaseVertexIndex+Section.NumVertices;I++) {
                int32 Weight=0,Bone=-1;
                for(uint32 J=0;J<Skin.GetMaxBoneInfluences();J++) {
                    int32 W=Skin.GetBoneWeight(I,J);
                    if(W<=Weight) continue;
                    Weight=W;
                    Bone=Section.BoneMap[Skin.GetBoneIndex(I,J)];
                }
                int32 SkinBone=Bone;
                for(;Bone>=0;Bone=Ref.GetParentIndex(Bone)) {
                    for(int32 Side:{0,1}) {
                        if(Mapped[Bone]==Skeleton.Limbs[Side].Toe) Pad[I]=Side;
                        if(Mapped[Bone]==Skeleton.Limbs[Side].Ankle) Group[I]=Side;
                        if(Mapped[Bone]==Skeleton.Limbs[Side].Knee&&Group[I]<0) Group[I]=Side+4;
                        if(Mapped[Bone]==Skeleton.Limbs[Side].Wrist) {
                            Group[I]=Side+2;
                            if(Bone==SkinBone||Ref.GetBoneName(SkinBone).ToString().Contains(TEXT("metacarpal"))) Pad[I]=Side+2;
                        }
                    }
                }
            }
        }
    }

    float Append(FProbeSurface& Surface,USkeletalMeshComponent* Part,const FTransform& Stage,int32 Limb,const FBox3f& Box) const {
        const auto& Lod=Part->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0];
        TArray<FMatrix44f> Matrices;
        TArray<FVector3f> Vertices;
        Part->GetCurrentRefToLocalMatrices(Matrices,0);
        USkinnedMeshComponent::ComputeSkinnedPositions(Part,Vertices,Matrices,Lod,*Part->GetSkinWeightBuffer(0));
        FTransform3f Transform(Part->GetComponentTransform().GetRelativeTransform(Stage));
        float Floor=FLT_MAX;
        for(auto& Point:Vertices) {
            Point=Transform.TransformPosition(Point)*10;
            Floor=FMath::Min(Floor,Point.Z);
        }
        Surface.Add(Vertices,Triangles,Group,Limb,Box);
        return Floor;
    }
};

struct FContactVertices : FProbeMesh {
    TArray<FVector3f> Last;
    int32 Series=-1,Tick=-1;
    TMap<USkeletalMeshComponent*,FProbeMesh> Clothing;

    void Surface(const FFighterSkeleton& Skeleton,const FTransform& Stage,int32 Limb,fl::Vec Marker,FProbeSurface& Probe,FString& Csv) {
        FProbeSurface Other;
        if(Limb>=0) Probe={};
        auto& Current=Limb>=0?Probe:Other;
        const FBox3f Box=Probe.Bounds.ExpandBy(150.f);
        Current.Add(Last,Triangles,Group,Limb,Box);
        Current.BodyEnd=Current.Indices.Num()/3;
        auto* Body=Skeleton.Body.Get();
        auto* Face=Skeleton.Face.Get();
        auto MeasurePart=[&](USkeletalMeshComponent* Mesh) {
            auto& Part=Clothing.FindOrAdd(Mesh);
            if(!Part.Group.Num()) Part.Bind(Skeleton,Mesh);
            return Part.Append(Current,Mesh,Stage,Limb,Box);
        };
        Current.FaceFloor=MeasurePart(Face);
        Current.FaceEnd=Current.Indices.Num()/3;
        TInlineComponentArray<USkeletalMeshComponent*> Parts(Body->GetOwner());
        for(auto* Part:Parts) if(Part!=Body&&Part!=Face&&Part->GetSkeletalMeshAsset())
            Current.GearFloor=FMath::Min(Current.GearFloor,MeasurePart(Part));
        Csv+=FString::Printf(TEXT(",%.4f,%.4f"),Current.FaceFloor,Current.GearFloor);
        if(Limb<0) Probe.Against(Other,FVector(-Marker.z,Marker.x,Marker.y)*1000,Csv);
        else Csv+=TEXT(",,,,,,,,,,,");
    }
    void Measure(const FFighterSkeleton& Skeleton,const FTransform& Stage,const fl::MovementSample& Sample,FProbeSurface& Probe,FString& Csv) {
        auto* Body=Skeleton.Body.Get();
        const auto& Lod=Body->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0];
        TArray<FMatrix44f> Matrices;
        TArray<FVector3f> Points;
        Body->GetCurrentRefToLocalMatrices(Matrices,0);
        USkinnedMeshComponent::ComputeSkinnedPositions(Body,Points,Matrices,Lod,*Body->GetSkinWeightBuffer(0));
        FTransform3f Transform(Body->GetComponentTransform().GetRelativeTransform(Stage));
        bool Sequential=Series==Sample.series&&Sample.tick==Tick+1;
        float Height[4]={FLT_MAX,FLT_MAX,FLT_MAX,FLT_MAX},Drift[4]{};
        int32 Count[4]{};
        float Contact[4]={FLT_MAX,FLT_MAX,FLT_MAX,FLT_MAX};
        float Floor=FLT_MAX;
        for(int32 I=0;I<Points.Num();I++) {
            int32 Part=Group[I];
            auto& V=Points[I];
            V=Transform.TransformPosition(V)*10;
            Floor=FMath::Min(Floor,V.Z);
            if(Part<0||Part>=4) continue;
            if(Pad[I]>=0) Contact[Part]=FMath::Min(Contact[Part],V.Z);
            Height[Part]=FMath::Min(Height[Part],V.Z);
            if(Sequential&&V.Z<=3&&Last[I].Z<=3) {
                Drift[Part]=FMath::Max(Drift[Part],(V-Last[I]).Size2D());
                Count[Part]++;
            }
        }
        Last=MoveTemp(Points);
        Series=Sample.series;
        Tick=Sample.tick;
        Csv+=FString::Printf(TEXT("%d,%d,%d"),Series,Tick,Sample.slot);
        auto Joint=[&](int32 Bone) {
            FVector3f P=Transform.TransformPosition(FVector3f(Body->GetComponentSpaceTransforms()[Bone].GetLocation()))*10;
            Csv+=FString::Printf(TEXT(",%.4f,%.4f,%.4f"),P.Y,P.Z,-P.X);
        };
        for(int32 I:{0,5,8}) Joint(Skeleton.Trunk[I]);
        for(int32 Side:{Sample.id,1-Sample.id}) {
            const auto& L=Skeleton.Limbs[Side];
            for(int32 I:{L.Hip,L.Knee,L.Ankle,L.Toe,L.Shoulder,L.Elbow,L.Wrist,L.Finger[2][0]}) Joint(I);
            for(int32 Part:{Side,Side+2})
                Csv+=FString::Printf(TEXT(",%.4f,%.4f,%d,%.4f"),Height[Part],Drift[Part],Count[Part],Contact[Part]);
        }
        Csv+=FString::Printf(TEXT(",%.4f"),Floor);
        if(Sample.probe) Surface(Skeleton,Stage,Sample.probe>0?((Sample.probe-1)^Sample.id):-1,Sample.marker,Probe,Csv);
        else Csv+=TEXT(",,,,,,,,,,,,,");
        Csv+=TEXT("\n");
    }
};

bool FitSamples(FRingsideState& State,const FTransform& Stage,const FString& Input,const FString& Output) {
    TArray<uint8> Data;
    if(!FFileHelper::LoadFileToArray(Data,*Input)||Data.IsEmpty()||Data.Num()%sizeof(fl::MovementSample)) return false;
    FString Csv=TEXT("series,tick,player");
    auto Header=[&](const FString& Name) {
        for(const TCHAR* Axis:{TEXT("x"),TEXT("y"),TEXT("z")}) Csv+=TEXT(",")+Name+TEXT("_")+Axis+TEXT("_mm");
    };
    for(const TCHAR* Name:{TEXT("pelvis"),TEXT("chest"),TEXT("head")}) Header(Name);
    for(FString Side:{TEXT("lead_"),TEXT("rear_")}) {
        for(const TCHAR* Joint:{TEXT("hip"),TEXT("knee"),TEXT("ankle"),TEXT("toe"),TEXT("shoulder"),TEXT("elbow"),TEXT("wrist"),TEXT("knuckle")}) Header(Side+Joint);
        for(const TCHAR* Part:{TEXT("sole"),TEXT("hand")})
            Csv+=TEXT(",")+Side+Part+TEXT("_mm,")+Side+Part+TEXT("_drift_mm,")+Side+Part+TEXT("_vertices,")+Side+(Part==FString(TEXT("sole"))?TEXT("toes_mm"):TEXT("palm_mm"));
    }
    Csv+=TEXT(",body_floor_mm,face_floor_mm,gear_floor_mm,surface_gap_mm,skin_gap_mm,source_marker_mm,target_marker_mm,intersections,skin_crossings,striking_surface,surface,near_x_mm,near_y_mm,near_z_mm\n");
    FProbeSurface Probe;
    fl::Fight Fight;
    Fight.reset(State.Session.rigs);
    FContactVertices Vertices[2];
    for(int32 Offset=0;Offset<Data.Num();Offset+=sizeof(fl::MovementSample)) {
        fl::MovementSample Sample;
        FMemory::Memcpy(&Sample,Data.GetData()+Offset,sizeof(Sample));
        if(Sample.size!=sizeof(Sample)||unsigned(Sample.id)>1||unsigned(Sample.slot)>1) return false;
        auto& Fighter=Fight.player[Sample.slot];
        Fight.frame=Sample.frame;
        Fighter.id=Sample.id;
        Fighter.pos=Sample.origin;
        Fighter.pose=Sample.pose;
        auto& Skeleton=State.Skeleton[Sample.id];
        auto& Surface=Vertices[Sample.id];
        if(Surface.Group.IsEmpty()) Surface.Bind(Skeleton,Skeleton.Body.Get());
        auto Face=fl::expression(Fight,Sample.slot,0,[&](int)->const fl::Fight& {return Fight;});
        Skeleton.Present(Fight,Sample.slot,true,Face);
        Surface.Measure(Skeleton,Stage,Sample,Probe,Csv);
    }
    return FFileHelper::SaveStringToFile(Csv,*Output,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
}

void FRingsideState::MeasureMovement(const FTransform& Stage) {
    auto& Files=IFileManager::Get();
    static uint32 Owner=0;
    if(!Owner) FParse::Value(FCommandLine::Get(),TEXT("FitOwner="),Owner);
    if((Owner&&!FPlatformProcess::IsApplicationRunning(Owner))||!Files.DirectoryExists(*FitFolder)||Files.FileExists(*(FitFolder/TEXT("stop")))) {
        FPlatformMisc::RequestExit(false);
        return;
    }
    FString Input=FitFolder/TEXT("poses.bin"),Output=FitFolder/TEXT("result.tmp");
    if(!Files.FileExists(*Input)) return;
    if(!FitSamples(*this,Stage,Input,Output)||!Files.Delete(*Input)||!Files.Move(*(FitFolder/TEXT("fit.csv")),*Output)) {
        UE_LOG(LogTemp,Error,TEXT("Movement fit failed in %s"),*FitFolder);
        FPlatformMisc::RequestExit(false);
    }
}
#endif
