#include "Garment.h"
#include "FighterPose.h"
#include "Contact.hpp"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"

struct FGarmentPattern {
    struct FWeight {
        int32 Bone;
        float Value;
    };
    struct FNode {
        FVector3f Rest;
        int32 First,Count,Side;
        float Free;
    };
    struct FStitch {
        int32 A,B;
        float Length,Share;
    };
    TArray<FNode> Nodes;
    TArray<FWeight> Weights;
    TArray<FStitch> Edges;
    TArray<int32> Vertex,Node;
};

void FGarmentPose::FSupport::Project(FVector3f& Point,float Weight) const {
    const float Along=FMath::Clamp(((Point-A)|Line)*Inverse,0.f,1.f);
    const FVector3f Delta=Point-(A+Line*Along);
    const float Size=Delta.SizeSquared(),Limit=Radius+Taper*Along;
    if(Size<Limit*Limit&&Size>1.e-8f) Point+=Delta*((Limit*FMath::InvSqrt(Size)-1)*Weight);
}

void FGarmentPose::Solve(const TArray<FMatrix44f>& Bones,TArray<FVector3f>& Positions) const {
    const auto& Cut=*Pattern;
    Positions.SetNumUninitialized(Cut.Nodes.Num());
    for(int32 I=0;I<Cut.Nodes.Num();++I) {
        const auto& V=Cut.Nodes[I];
        FVector3f P=FVector3f::ZeroVector;
        for(int32 K=V.First;K<V.First+V.Count;++K) {
            const auto& W=Cut.Weights[K];
            P+=FVector3f(Bones[W.Bone].TransformPosition(V.Rest))*W.Value;
        }
        Positions[I]=P;
    }
    const TArray<FVector3f> Anchor=Positions;
    for(int32 I=0;I<Positions.Num();++I) Positions[I].Z-=.65f*Cut.Nodes[I].Free;
    for(int32 Pass=0;Pass<6;++Pass) {
        for(const auto& Edge:Cut.Edges) {
            auto& A=Positions[Edge.A];
            auto& B=Positions[Edge.B];
            const FVector3f Delta=B-A;
            const float Distance=Delta.SizeSquared();
            const float Rest=Edge.Length;
            if(Distance<1.e-9f||(Distance<1.10f*Rest*Rest&&Distance>.81f*Rest*Rest)) continue;
            const bool Stretch=Distance>Rest*Rest;
            const float Ratio=Stretch?1.048f:.90f;
            const FVector3f Offset=Delta*((1-Rest*Ratio*FMath::InvSqrt(Distance))*(Stretch?.89f:.48f));
            A+=Offset*Edge.Share;
            B-=Offset*(1-Edge.Share);
        }
        for(int32 I=0;I<Cut.Nodes.Num();++I) {
            const auto& Node=Cut.Nodes[I];
            if(Node.Free<=0) continue;
            auto& P=Positions[I];
            if(Pass==1||Pass==4) for(const auto& Pad:Touch) Pad.Project(P,Node.Free*.8f);
            if(Pass%2) for(const auto& Part:Arms[Node.Side]) Part.Project(P,Node.Free);
            const FVector3f Offset=P-Anchor[I];
            const float Span=Offset.SizeSquared();
            const float Tether=Node.Free*4.2f;
            if(Span>Tether*Tether) P=Anchor[I]+Offset*(Tether*FMath::InvSqrt(Span));
        }
    }
}

void FGarmentPose::Apply(const TArray<FMatrix44f>& Bones,const FTransform3f& Stage,int32 Start,std::vector<fl::Vec>& Points) const {
    TArray<FVector3f> Sample;
    Solve(Bones,Sample);
    for(int32 I=0;I<Pattern->Vertex.Num();++I) {
        FVector3f P=Stage.TransformPosition(Sample[Pattern->Node[I]]);
        Points[Start+Pattern->Vertex[I]]={P.Y*.01f,P.Z*.01f,-P.X*.01f};
    }
}

bool FFightGarment::Bind(USkeletalMeshComponent& Part,int32 Material) {
    auto* Render=Part.GetSkeletalMeshAsset()->GetResourceForRendering();
    if(!Render||Render->LODRenderData.IsEmpty()) return false;
    const auto& LOD=Render->LODRenderData[0];
    const auto& Buffers=LOD.StaticVertexBuffers;
    const auto* Indices=LOD.MultiSizeIndexContainer.GetIndexBuffer();
    const auto* Skin=Part.GetSkinWeightBuffer(0);
    if(!Indices||!Skin||!Skin->GetNeedsCPUAccess()||!Indices->GetNeedsCPUAccess()||
       !Buffers.PositionVertexBuffer.GetAllowCPUAccess()||!Buffers.StaticMeshVertexBuffer.GetNumTexCoords()||
       Buffers.ColorVertexBuffer.GetNumVertices()!=LOD.GetNumVertices()) return false;
    auto Pattern=MakeShared<FGarmentPattern>();
    TMap<FIntVector,int32> Weld;
    TSet<FIntPoint> Seen;
    for(int32 SectionIndex=0;SectionIndex<LOD.RenderSections.Num();++SectionIndex) {
        const auto& Section=LOD.RenderSections[SectionIndex];
        if(Section.bDisabled||Section.MaterialIndex!=Material) continue;
        const int32 First=Pattern->Node.Num();
        for(uint32 I=Section.BaseVertexIndex;I<Section.BaseVertexIndex+Section.NumVertices;++I) {
            FVector3f P=Buffers.PositionVertexBuffer.VertexPosition(I);
            const FIntVector Key=FIntVector(FMath::RoundToInt(P.X*1000),FMath::RoundToInt(P.Y*1000),FMath::RoundToInt(P.Z*1000));
            int32* Found=Weld.Find(Key);
            int32 Index=Found?*Found:Pattern->Nodes.Num();
            if(!Found) {
                Weld.Add(Key,Index);
                const int32 Start=Pattern->Weights.Num();
                for(int32 J=0;J<int32(Skin->GetMaxBoneInfluences());++J) {
                    uint32 W=Skin->GetBoneWeight(I,J);
                    if(!W) continue;
                    int32 Bone=Skin->GetBoneIndex(I,J);
                    if(!Section.BoneMap.IsValidIndex(Bone)) return false;
                    Pattern->Weights.Add({Section.BoneMap[Bone],float(W)/65535.f});
                }
                if(Pattern->Weights.Num()==Start) return false;
                float Lateral=FMath::Abs(P.X);
                float Free=FMath::SmoothStep(11.f,21.f,Lateral)*FMath::SmoothStep(100.f,114.f,P.Z);
                if(Lateral>31) Free=1-.92f*FMath::SmoothStep(40.f,46.f,Lateral);
                Pattern->Nodes.Add({P,Start,Pattern->Weights.Num()-Start,P.X<0?1:0,Free});
            }
            Pattern->Vertex.Add(I);
            Pattern->Node.Add(Index);
            UV.Add(FVector2D(Buffers.StaticMeshVertexBuffer.GetVertexUV(I,0)));
            Colors.Add(Buffers.ColorVertexBuffer.VertexColor(I));
        }
        for(uint32 I=Section.BaseIndex;I<Section.BaseIndex+3*Section.NumTriangles;++I) {
            const int32 Index=First+int32(Indices->Get(I))-int32(Section.BaseVertexIndex);
            if(Index<First||Index>=Pattern->Node.Num()) return false;
            Triangles.Add(Index);
        }
        Part.ShowMaterialSection(Material,SectionIndex,false,0);
    }
    if(Triangles.IsEmpty()) return false;
    for(int32 I=0;I<Triangles.Num();I+=3) for(int32 J=0;J<3;++J) {
        int32 A=Pattern->Node[Triangles[I+J]],B=Pattern->Node[Triangles[I+(J+1)%3]];
        if(A>B) Swap(A,B);
        const auto& V=Pattern->Nodes[A];
        const auto& W=Pattern->Nodes[B];
        if(A==B||V.Free+W.Free<=0||Seen.Contains({A,B})) continue;
        Seen.Add({A,B});
        Pattern->Edges.Add({A,B,(V.Rest-W.Rest).Size(),V.Free/(V.Free+W.Free)});
    }
    Source=&Part;
    Pose.Pattern=Pattern;
    auto* Sheet=NewObject<UProceduralMeshComponent>(Part.GetOwner());
    Sheet->SetupAttachment(&Part);
    Sheet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sheet->SetCanEverAffectNavigation(false);
    Sheet->SetMaterial(0,Part.GetMaterial(0));
    Sheet->RegisterComponent();
    Cloth=Sheet;
    Points.SetNumUninitialized(UV.Num());
    Normals.SetNumUninitialized(UV.Num());
    Tangents.SetNum(UV.Num());
    UE_LOG(LogTemp,Display,TEXT("Combate garment %d welded points, %d links"),Pattern->Nodes.Num(),Pattern->Edges.Num());
    return true;
}

void FFightGarment::Fit(const FFighterSkeleton& Actor,const fl::Fight& Fight,int32 Slot,bool Render) {
    if(!Source.IsValid()||!Cloth.IsValid()) return;
    const auto& Transforms=Actor.Body->GetComponentSpaceTransforms();
    auto Position=[&](int32 Bone) {return FVector3f(Transforms[Bone].GetLocation());};
    auto Pad=[](FVector3f A,FVector3f B,float R,float End) {
        return FGarmentPose::FSupport{A,B-A,1.f/FMath::Max(1.e-6f,(B-A).SizeSquared()),R,End-R};
    };
    const auto& Rival=Fight.player[1-Slot];
    auto Opponent=Fight.displayPose(1-Slot);
    auto Local=[&](fl::Vec P) {
        P-=Fight.player[Slot].pos;
        return FVector3f(-P.z,P.x,P.y)*100.f;
    };
    Pose.Touch.Reset();
    for(int32 Side:{0,1}) {
        const auto& Arm=Actor.Limbs[Side];
        FVector3f Shoulder=Position(Arm.Shoulder),Elbow=Position(Arm.Elbow),Wrist=Position(Arm.Wrist);
        Pose.Arms[Side][0]=Pad(Shoulder,Elbow,6.6f,5.2f);
        Pose.Arms[Side][1]=Pad(Elbow,Wrist,5.2f,3.6f);
        int32 Offset=Side*fl::sideStride;
        FVector3f Palm=Local(Opponent.at[fl::Wrist+Offset]);
        if(Palm.SizeSquared2D()>75*75||Palm.Z<65||Palm.Z>184) continue;
        const auto Fingers=fl::handShape(Fight.rigs[Rival.id],Opponent,Side);
        Pose.Touch.Add(Pad(Local(Opponent.at[fl::Elbow+Offset]),Palm,4.8f,3.8f));
        Pose.Touch.Add(Pad(Palm,Local(Fingers[8].to),4.f,4.2f));
        for(int32 Digit:{0,1,2,3,4}) {
            const auto* Link=&Fingers[4*Digit];
            Pose.Touch.Add(Pad(Local(Link[1].from),Local(Link[3].to),100*Link[1].radius+.4f,1.05f));
        }
    }
    if(!Render) return;
    TArray<FMatrix44f> Bones;
    Source->GetCurrentRefToLocalMatrices(Bones,0);
    TArray<FVector3f> Sample;
    Pose.Solve(Bones,Sample);
    const auto& Nodes=Pose.Pattern->Node;
    Axes.Reset();
    Axes.AddZeroed(Sample.Num());
    for(int32 I=0;I<Nodes.Num();++I) Points[I]=FVector(Sample[Nodes[I]]);
    for(int32 I=0;I<Triangles.Num();I+=3) {
        int32 A=Nodes[Triangles[I]],B=Nodes[Triangles[I+1]],C=Nodes[Triangles[I+2]];
        const auto Face=(Sample[C]-Sample[A])^(Sample[B]-Sample[A]);
        Axes[A]+=Face;
        Axes[B]+=Face;
        Axes[C]+=Face;
    }
    for(int32 I=0;I<Nodes.Num();++I) {
        const FVector N=FVector(Axes[Nodes[I]].GetSafeNormal());
        Normals[I]=N;
        Tangents[I].TangentX=((FMath::Abs(N.Z)<.98?FVector::UpVector:FVector::ForwardVector)^N).GetSafeNormal();
    }
    if(!Cloth->GetNumSections()) Cloth->CreateMeshSection(0,Points,Triangles,Normals,UV,Colors,Tangents,false);
    else Cloth->UpdateMeshSection(0,Points,Normals,{}, {},Tangents);
}
