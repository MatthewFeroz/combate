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
        float Free,Along,Forearm;
    };
    struct FStitch {
        int32 A,B;
        float Length,Share;
    };
    TArray<FNode> Nodes;
    TArray<FWeight> Weights;
    TArray<FStitch> Edges;
    TArray<int32> Vertex,Node;
    TBitArray<> Draped;
};

namespace {
struct FSleeveBend {
    FVector3f Elbow,Axis,Normal;
    float Amount;

    FSleeveBend(FVector3f Shoulder,FVector3f Center,FVector3f Wrist):Elbow(Center) {
        const auto Upper=(Center-Shoulder).GetSafeNormal();
        const auto Lower=(Wrist-Center).GetSafeNormal();
        Axis=(Upper+Lower).GetSafeNormal();
        Normal=Axis^(Lower-Upper).GetSafeNormal();
        Amount=FMath::SmoothStep(.35f,1.3f,1.f-(Upper|Lower));
    }

    void Separate(FVector3f& P,const FGarmentPattern::FNode& Node) const {
        const float Weight=Node.Forearm*Amount;
        if(Weight<=0) return;
        const float Across=FMath::Abs((P-Elbow)|Normal);
        const float Inside=1.f-FMath::SmoothStep(0.f,7.f,Across);
        const float Gap=Node.Along*.32f+Inside*FMath::Min(0.f,Node.Along);
        P+=Axis*(FMath::Max(0.f,Gap-((P-Elbow)|Axis))*Weight);
    }
};
}

bool FGarmentPose::Covers(int32 Index) const {
    return Pattern&&Pattern->Draped[Index];
}

void FGarmentPose::FSupport::Project(FVector3f& Point,float Weight) const {
    const float Along=FMath::Clamp(((Point-A)|Line)*Inverse,0.f,1.f);
    const FVector3f Delta=Point-(A+Line*Along);
    const float Size=Delta.SizeSquared(),Limit=Radius+Taper*Along;
    if(Size<Limit*Limit&&Size>1.e-8f) Point+=Delta*((Limit*FMath::InvSqrt(Size)-1)*Weight);
}

void FGarmentPose::Solve(const TArray<FMatrix44f>& Bones,TArray<FVector3f>& Positions) const {
    const auto& Cut=*Pattern;
    auto Bend=[&](int32 Side) {
        const auto& Arm=Arms[Side];
        return FSleeveBend(Arm[0].A,Arm[2].A,Arm[3].A+Arm[3].Line);
    };
    const FSleeveBend Folds[]={Bend(0),Bend(1)};
    Positions.SetNumUninitialized(Cut.Nodes.Num());
    for(int32 I=0;I<Cut.Nodes.Num();++I) {
        const auto& V=Cut.Nodes[I];
        FVector3f P=FVector3f::ZeroVector;
        for(int32 K=V.First;K<V.First+V.Count;++K) {
            const auto& W=Cut.Weights[K];
            P+=FVector3f(Bones[W.Bone].TransformPosition(V.Rest))*W.Value;
        }
        Folds[V.Side].Separate(P,V);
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
            if(Pass==1||Pass==4) for(const auto& Hand:Touch)
                if((P-Hand.Center).SizeSquared()<Hand.RangeSquared)
                    for(const auto& Pad:Hand.Pads) Pad.Project(P,Node.Free*.8f);
            const FVector3f Offset=P-Anchor[I];
            const float Span=Offset.SizeSquared();
            const float Tether=Node.Free*6.f;
            if(Span>Tether*Tether) P=Anchor[I]+Offset*(Tether*FMath::InvSqrt(Span));
            if(Pass%2) {
                Folds[Node.Side].Separate(P,Node);
                for(const auto& Part:Arms[Node.Side]) Part.Project(P,FMath::Min(1.f,Node.Free*2));
            }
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

bool FFightGarment::Bind(USkeletalMeshComponent& Part,int32 Material,const FFighterSkeleton& Actor) {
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
    auto RestBend=[&](int32 Side) {
        const auto& Arm=Actor.Limbs[Side];
        auto Joint=[&](int32 Bone){return FVector3f(Actor.Rest[Bone].GetLocation());};
        return FSleeveBend(Joint(Arm.Shoulder),Joint(Arm.Elbow),Joint(Arm.Wrist));
    };
    const FSleeveBend Rest[]={RestBend(0),RestBend(1)};
    const auto& Ref=Part.GetSkeletalMeshAsset()->GetRefSkeleton();
    const auto& Body=Actor.Body->GetSkeletalMeshAsset()->GetRefSkeleton();
    TArray<int8> Sleeve;
    Sleeve.Init(-1,Ref.GetNum());
    for(int32 Side:{0,1}) {
        const auto& Arm=Actor.Limbs[Side];
        const int32 Upper=Ref.FindBoneIndex(Body.GetBoneName(Arm.Shoulder));
        const int32 Hand=Ref.FindBoneIndex(Body.GetBoneName(Arm.Wrist));
        if(Upper==INDEX_NONE||Hand==INDEX_NONE) return false;
        for(int32 Bone=Upper;Bone<Ref.GetNum();++Bone)
            if((Bone==Upper||Ref.BoneIsChildOf(Bone,Upper))&&Bone!=Hand&&!Ref.BoneIsChildOf(Bone,Hand))
                Sleeve[Bone]=Side;
    }
    Pattern->Draped.Init(false,LOD.GetNumVertices());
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
                const int32 Side=P.X<0?1:0;
                float ArmWeight=0;
                for(int32 J=0;J<int32(Skin->GetMaxBoneInfluences());++J) {
                    uint32 W=Skin->GetBoneWeight(I,J);
                    if(!W) continue;
                    const int32 IndexInSection=Skin->GetBoneIndex(I,J);
                    if(!Section.BoneMap.IsValidIndex(IndexInSection)) return false;
                    const int32 Bone=Section.BoneMap[IndexInSection];
                    if(!Sleeve.IsValidIndex(Bone)) return false;
                    const float Weight=float(W)/65535.f;
                    Pattern->Weights.Add({Bone,Weight});
                    if(Sleeve[Bone]==Side) ArmWeight+=Weight;
                }
                if(Pattern->Weights.Num()==Start) return false;
                float Lateral=FMath::Abs(P.X);
                float Free=FMath::SmoothStep(11.f,21.f,Lateral)*FMath::SmoothStep(100.f,114.f,P.Z);
                const float Shoulder=FMath::SmoothStep(133.f,141.f,P.Z)*(1-FMath::SmoothStep(18.f,24.f,Lateral));
                Free*=1-Shoulder;
                if(Lateral>31) Free=1-.92f*FMath::SmoothStep(40.f,46.f,Lateral);
                const float Station=(P-Rest[Side].Elbow)|Rest[Side].Axis;
                const float Forearm=FMath::SmoothStep(-3.f,2.f,Station)*(1.f-FMath::SmoothStep(10.f,18.f,Station))*Free
                                   *FMath::SmoothStep(0.f,.5f,ArmWeight);
                Pattern->Nodes.Add({P,Start,Pattern->Weights.Num()-Start,Side,Free,Station,Forearm});
            }
            Pattern->Vertex.Add(I);
            Pattern->Draped[I]=true;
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
    TArray<float> Signs;
    Signs.AddZeroed(UV.Num());
    for(int32 T=0;T<Triangles.Num();T+=3) {
        int32 A=Triangles[T],B=Triangles[T+1],C=Triangles[T+2];
        const auto U=UV[B]-UV[A],V=UV[C]-UV[A];
        float Det=float(U.X*V.Y-U.Y*V.X);
        FVector2f D=FMath::Abs(Det)>1.e-9f?FVector2f(V.Y,-U.Y)/Det:FVector2f::ZeroVector;
        Gradients.Add(D);
        for(int32 I:{A,B,C}) Signs[I]+=Det;
    }
    for(int32 I=0;I<Signs.Num();++I) Tangents[I].bFlipTangentY=Signs[I]>0;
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
        auto Biceps=FMath::Lerp(Shoulder,Elbow,.52f);
        auto Forearm=FMath::Lerp(Elbow,Wrist,.39f);
        Pose.Arms[Side][0]=Pad(Shoulder,Biceps,6.75f,8.48f);
        Pose.Arms[Side][1]=Pad(Biceps,Elbow,8.48f,6.92f);
        Pose.Arms[Side][2]=Pad(Elbow,Forearm,6.92f,6.75f);
        Pose.Arms[Side][3]=Pad(Forearm,Wrist,6.75f,3.34f);
        int32 Offset=Side*fl::sideStride;
        FVector3f Palm=Local(Opponent.at[fl::Wrist+Offset]);
        if(Palm.SizeSquared2D()>185*185) continue;
        const auto Fingers=fl::handShape(Fight.rigs[Rival.id],Opponent,Side);
        auto& Hand=Pose.Touch.AddDefaulted_GetRef();
        Hand.Center=Palm;
        auto OtherElbow=Local(Opponent.at[fl::Elbow+Offset]);
        Hand.RangeSquared=FMath::Square((Palm-OtherElbow).Size()+5.f);
        Hand.Pads.Add(Pad(OtherElbow,Palm,4.8f,3.8f));
        Hand.Pads.Add(Pad(Palm,Local(Fingers[8].to),3.5f,3.1f));
        for(const auto& Link:Fingers) {
            float R=100*Link.radius+.22f;
            Hand.Pads.Add(Pad(Local(Link.from),Local(Link.to),R,R));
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
    Along.Reset();
    Along.AddZeroed(Nodes.Num());
    for(int32 I=0;I<Nodes.Num();++I) Points[I]=FVector(Sample[Nodes[I]]);
    for(int32 I=0;I<Triangles.Num();I+=3) {
        int32 A=Nodes[Triangles[I]],B=Nodes[Triangles[I+1]],C=Nodes[Triangles[I+2]];
        const auto Face=(Sample[C]-Sample[A])^(Sample[B]-Sample[A]);
        Axes[A]+=Face;
        Axes[B]+=Face;
        Axes[C]+=Face;
        const auto D=Gradients[I/3];
        const auto T=(Sample[B]-Sample[A])*D.X+(Sample[C]-Sample[A])*D.Y;
        for(int32 J=I;J<I+3;++J) Along[Triangles[J]]+=T;
    }
    for(int32 I=0;I<Nodes.Num();++I) {
        const FVector N=FVector(Axes[Nodes[I]].GetSafeNormal());
        Normals[I]=N;
        Tangents[I].TangentX=FVector::VectorPlaneProject(FVector(Along[I]),N).GetSafeNormal();
    }
    if(!Cloth->GetNumSections()) Cloth->CreateMeshSection(0,Points,Triangles,Normals,UV,Colors,Tangents,false);
    else Cloth->UpdateMeshSection(0,Points,Normals,{}, {},Tangents);
}
