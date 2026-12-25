#include "RingsideState.h"
#include "FighterExpression.h"
#include "Garment.h"
#include "FabricStrain.h"
#include "PinSurface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Async/Async.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#if WITH_EDITOR
#include "Distance/DistTriangle3Triangle3.h"
#endif

namespace {
fl::Vec ToFight(FVector3f Point) {return {Point.Y*.01f,Point.Z*.01f,-Point.X*.01f};}

struct FInfluence {
    int32 Bone;
    float Weight;
};

struct FSourcePoint {
    FVector3f Rest;
    int32 First,Count,Zone;
    bool Draped;
};

struct FSurfacePart {
    int32 First,End,RequiredBones;
    bool Cloth;
};

struct FSurfaceModel {
    TArray<FSourcePoint> Vertices;
    TArray<FInfluence> Weights;
    TArray<FSurfacePart> Parts;
    TArray<int32> Chest[2],Back[2];
    fl::surface::Tree Groups[fl::ZoneCount];
    fl::surface::Tree Arm[fl::ZoneCount],Sleeve[fl::ZoneCount];
    fl::surface::FabricPanel Panels[fl::ZoneCount];

    bool Add(USkeletalMeshComponent* Component,const FFighterSkeleton& Actor) {
        auto* Mesh=Component->GetSkeletalMeshAsset();
        auto* Render=Mesh->GetResourceForRendering();
        if(!Render||Render->LODRenderData.IsEmpty()) return false;
        const auto& Lod=Render->LODRenderData[0];
        const auto& Points=Lod.StaticVertexBuffers.PositionVertexBuffer;
        auto* Indices=Lod.MultiSizeIndexContainer.GetIndexBuffer();
        const auto* Skin=Component->GetSkinWeightBuffer(0);
        if(!Indices||!Skin||!Points.GetAllowCPUAccess()||!Skin->GetNeedsCPUAccess()||!Indices->GetNeedsCPUAccess()) {
            UE_LOG(LogTemp,Warning,TEXT("No CPU surface for %s"),*Mesh->GetName());
            return false;
        }
        const auto& Ref=Mesh->GetRefSkeleton();
        const auto& Main=Actor.Body->GetSkeletalMeshAsset()->GetRefSkeleton();
        bool Face=Component==Actor.Face.Get();
        bool Cloth=!Face&&Component!=Actor.Body.Get();
        const auto* Jacket=Actor.Garment&&Actor.Garment->Source.Get()==Component?&Actor.Garment->Pose:nullptr;
        TArray<int32> Group;
        for(int32 B=0;B<Ref.GetNum();++B) {
            int32 Index=&Ref==&Main?B:Main.FindBoneIndex(Ref.GetBoneName(B));
            int32 Parent=Ref.GetParentIndex(B);
            int32 Zone=Parent>=0?Group[Parent]:int32(fl::Trunk);
            if(Index==Actor.Trunk[6]||Index==Actor.Trunk[8]) Zone=fl::Face;
            for(int32 Side:{0,1}) {
                const auto& L=Actor.Limbs[Side];
                const int32 Line[]={L.Shoulder,L.Elbow,L.Wrist,L.Hip,L.Knee,L.Ankle};
                for(int32 J=0;J<fl::zoneStride;J++) if(Index==Line[J]) Zone=fl::LeftArm+Side*fl::zoneStride+J;
            }
            Group.Add(Zone);
        }
        const int32 Base=Vertices.Num();
        Vertices.AddZeroed(Lod.GetNumVertices());
        uint32 MainSection=0;
        for(auto& Section:Lod.RenderSections) MainSection=FMath::Max(MainSection,Section.NumTriangles);
        int32 LastBone=-1;
        for(auto& Section:Lod.RenderSections) {
            if(Section.bDisabled||(Face&&Section.NumTriangles!=MainSection)) continue;
            for(uint32 I=Section.BaseVertexIndex;I<Section.BaseVertexIndex+Section.NumVertices;I++) {
                auto& Vertex=Vertices[Base+I];
                Vertex.Draped=Jacket&&Jacket->Covers(I);
                Vertex.Rest=Points.VertexPosition(I);
                Vertex.First=Weights.Num();
                int32 Dominant=0;
                for(uint32 J=0;J<Skin->GetMaxBoneInfluences();J++) {
                    int32 W=Skin->GetBoneWeight(I,J);
                    if(!W) continue;
                    int32 MapIndex=Skin->GetBoneIndex(I,J);
                    if(!Section.BoneMap.IsValidIndex(MapIndex)) return false;
                    int32 Bone=Section.BoneMap[MapIndex];
                    if(!Group.IsValidIndex(Bone)) return false;
                    if(W>Dominant) {Vertex.Zone=Group[Bone];Dominant=W;}
                    LastBone=FMath::Max(LastBone,Bone);
                    Weights.Add({Bone,float(W)*(1.f/65535)});
                }
                Vertex.Count=Weights.Num()-Vertex.First;
                if(!Face&&Vertex.Count&&Vertex.Zone==fl::Trunk) {
                    int32 Surface=Actor.RibSide(Vertex.Rest);
                    if(Surface) (Surface>0?Chest[Cloth]:Back[Cloth]).Add(Base+I);
                }
                if(!Vertex.Count) return false;
            }
            for(uint32 I=Section.BaseIndex;I<Section.BaseIndex+3*Section.NumTriangles;I+=3) {
                int32 A=Base+Indices->Get(I),B=Base+Indices->Get(I+1),C=Base+Indices->Get(I+2);
                int32 Zone=Vertices[B].Zone==Vertices[C].Zone?Vertices[B].Zone:Vertices[A].Zone;
                fl::surface::Triangle Triangle{A,B,C,Cloth};
                Groups[Zone].faces.push_back(Triangle);
                if(Actor.Garment&&(Zone==fl::LeftArm||Zone==fl::RightArm||
                   Zone==fl::LeftForearmZone||Zone==fl::RightForearmZone)) {
                    if(!Cloth) Arm[Zone].faces.push_back(Triangle);
                    if(Vertices[A].Draped) Sleeve[Zone].faces.push_back(Triangle);
                }
            }
        }
        Parts.Add({Base,Vertices.Num(),LastBone+1,Cloth});
        return LastBone>=0;
    }
    void Build() {
        std::vector<fl::Vec> Rest;
        Rest.reserve(Vertices.Num());
        for(auto& V:Vertices) Rest.push_back(ToFight(V.Rest));
        for(auto& Tree:Groups) Tree.build(Rest);
        for(auto& Tree:Arm) Tree.build(Rest);
        for(auto& Tree:Sleeve) Tree.build(Rest);
        FString DaemonDir;
        if(FParse::Param(FCommandLine::Get(),TEXT("StudyCloth"))||FParse::Value(FCommandLine::Get(),TEXT("InspectDaemon="),DaemonDir))
            for(int32 I=0;I<fl::ZoneCount;I++) Panels[I].bind(Groups[I],Rest);
    }
};

struct FSurfacePose {
    struct FPalette {
        TArray<FMatrix44f> Bones;
        FTransform3f Stage;
        FGarmentPose Garment;
    };
    TSharedPtr<const FSurfaceModel> Model;
    TArray<FPalette> Palettes;
    void Skin(int32 Slot,std::vector<fl::Vec>& Points,fl::surface::Sheet (&Sheets)[fl::ZoneCount],
              fl::SurfaceCheck& Results) const {
        Points.resize(Model->Vertices.Num());
        fl::Vec Lowest[fl::ZoneCount]{};
        bool Fabric[fl::ZoneCount]{};
        for(int32 K=0;K<Palettes.Num();++K) {
            const auto& Palette=Palettes[K];
            const auto& Part=Model->Parts[K];
            if(Palette.Garment.Pattern) Palette.Garment.Apply(Palette.Bones,Palette.Stage,Part.First,Points);
            for(int32 I=Part.First;I<Part.End;I++) {
                auto& V=Model->Vertices[I];
                if(!V.Count) continue;
                auto& World=Points[I];
                if(!V.Draped) {
                    FVector3f P=FVector3f::ZeroVector;
                    for(int32 J=V.First;J<V.First+V.Count;J++) {
                        const auto& Influence=Model->Weights[J];
                        P+=FVector3f(Palette.Bones[Influence.Bone].TransformPosition(V.Rest))*Influence.Weight;
                    }
                    World=ToFight(Palette.Stage.TransformPosition(P));
                }
                if(!Part.Cloth&&(V.Zone==fl::LeftSole||V.Zone==fl::RightSole)) {
                    auto& Foot=Results.feet[Slot][V.Zone==fl::RightSole];
                    Foot.height=FMath::Min(Foot.height,1000*World.y);
                    if(World.y<=.003f) Foot.patch.push_back({I,World});
                }
                if(World.y<Lowest[V.Zone].y) {
                    Lowest[V.Zone]=World;
                    Fabric[V.Zone]=Part.Cloth;
                }
            }
        }
        auto Center=[&](const TArray<int32>& Patch) {
            fl::Vec Point{};
            for(int32 I:Patch) Point+=Points[I];
            return Point/float(FMath::Max(1,Patch.Num()));
        };
        for(int32 Kit:{0,1}) {
            const auto& Front=Model->Chest[Kit];
            const auto& Back=Model->Back[Kit];
            Results.torso[Slot][Kit]={Center(Front),Center(Back),Front.Num(),Back.Num()};
        }
        for(int32 I=0;I<fl::ZoneCount;I++) {
            if(!Model->Arm[I].faces.empty()&&!Model->Sleeve[I].faces.empty()) {
                fl::surface::Sheet Skin,Cloth;
                Skin.fit(Model->Arm[I],Points);
                Cloth.fit(Model->Sleeve[I],Points);
                fl::surface::Crossing Cut;
                Cut.compare(Skin,0,Cloth,0);
                Cut.record(fl::zone(Slot,I),fl::zone(Slot,I),Results.marks);
            }
            Sheets[I].fit(Model->Groups[I],Points);
            Model->Panels[I].measure(fl::zone(Slot,I),Points,Results.fabric);
            if(Lowest[I].y>=-.005f) continue;
            fl::FindingMark Mark;
            Mark.type=fl::Finding::Floor;
            Mark.first=fl::zone(Slot,I);
            Mark.point=Lowest[I];
            Mark.measure=-1000*Mark.point.y;
            Mark.gear=Fabric[I];Mark.skin=!Mark.gear;
            Results.marks.push_back(MoveTemp(Mark));
        }
    }
};

struct FSurfaceRig {
    TArray<TWeakObjectPtr<USkeletalMeshComponent>> Components;
    TSharedPtr<const FSurfaceModel> Model;
    bool Bind(const FFighterSkeleton& Actor) {
        auto Shape=MakeShared<FSurfaceModel>();
        Components.Reset();
        TInlineComponentArray<USkeletalMeshComponent*> Parts(Actor.Body->GetOwner());
        for(auto* Part:Parts) {
            if(!Part->GetSkeletalMeshAsset()) continue;
            if(!Shape->Add(Part,Actor)) return false;
            Components.Add(Part);
        }
        if(Components.Num()<3) return false;
        Shape->Build();
        Model=Shape;
        return true;
    }

    bool Sample(const FFighterSkeleton& Actor,const FTransform& Stage,FSurfacePose& Pose) {
        if(!Model&&!Bind(Actor)) return false;
        Pose.Model=Model;
        for(int32 I=0;I<Components.Num();I++) {
            auto* Part=Components[I].Get();
            if(!Part) return false;
            auto& Palette=Pose.Palettes.AddDefaulted_GetRef();
            Part->GetCurrentRefToLocalMatrices(Palette.Bones,0);
            if(Palette.Bones.Num()<Model->Parts[I].RequiredBones) return false;
            Palette.Stage=FTransform3f(Part->GetComponentTransform().GetRelativeTransform(Stage));
            if(Actor.Garment&&Actor.Garment->Source.Get()==Part) Palette.Garment=Actor.Garment->Pose;
        }
        return true;
    }
};

float Angle(fl::Vec A,fl::Vec B) {
    return FMath::RadiansToDegrees(FMath::Atan2(fl::length(fl::cross(A,B)),fl::dot(A,B)));
}

void Joints(const FFighterSkeleton& Actor,int32 Slot,const FTransform& Stage,fl::FrameCheck& Frame) {
    const auto& Bones=Actor.Body->GetComponentSpaceTransforms();
    FTransform ToStage=Actor.Body->GetComponentTransform().GetRelativeTransform(Stage);
    auto Point=[&](int32 I) {return ToFight(FVector3f(ToStage.TransformPosition(Bones[I].GetLocation())));};
    auto Rest=[&](int32 I) {return ToFight(FVector3f(Actor.Rest[I].GetLocation()));};
    Frame.head[Slot]=Point(Actor.Trunk[8]);
    Frame.pelvis[Slot]=Point(Actor.Trunk[0]);
    for(int32 Side:{0,1}) {
        const auto& L=Actor.Limbs[Side];
        for(int Pad:{0,1}) Frame.soleLoad[Slot][Side][Pad]=float(Actor.SoleContact[Side][Pad].Load);
        auto Read=[&](fl::Hinge Kind,int32 A,int32 B,int32 C) {
            auto& Check=Frame.joints[Slot][Side][Kind];
            Check={Point(A),Point(B),Point(C)};
            Check.upperLength=fl::length(Rest(B)-Rest(A));
            Check.lowerLength=fl::length(Rest(C)-Rest(B));
            float Bend=Angle(Check.pivot-Check.origin,Check.end-Check.pivot);
            if(Kind==fl::FootBend) Bend=FMath::Abs(Bend-Angle(Rest(B)-Rest(A),Rest(C)-Rest(B)));
            Check.angle=Bend;
            const auto Local=(Bones[A].GetRotation().Inverse()*Bones[B].GetRotation()).GetNormalized();
            Check.orientation={float(Local.X),float(Local.Y),float(Local.Z),float(Local.W)};
            if(Kind==fl::ArmTwist||Kind==fl::ForearmTwist) {
                const auto Bind=Actor.Rest[A].GetRotation().Inverse()*Actor.Rest[B].GetRotation();
                const auto Delta=(Bind.Inverse()*Local).GetNormalized();
                const FVector Line=Kind==fl::ArmTwist?Actor.Rest[C].GetLocation()-Actor.Rest[B].GetLocation():
                    Actor.Rest[B].GetLocation()-Actor.Rest[A].GetLocation();
                const auto Axis=Actor.Rest[B].GetRotation().UnrotateVector(Line.GetSafeNormal());
                const double Spin=Delta.X*Axis.X+Delta.Y*Axis.Y+Delta.Z*Axis.Z;
                Check.angle=float(FMath::RadiansToDegrees(2.*FMath::Atan2(FMath::Abs(Spin),FMath::Abs(Delta.W))));
            }
        };
        Read(fl::ArmBend,L.Shoulder,L.Elbow,L.Wrist);
        Read(fl::LegBend,L.Hip,L.Knee,L.Ankle);
        Read(fl::HandBend,L.Elbow,L.Wrist,L.Finger[2][0]);
        Read(fl::FootBend,L.Knee,L.Ankle,L.Toe);
        Read(fl::ArmTwist,L.Collar,L.Shoulder,L.Elbow);
        Read(fl::ForearmTwist,L.Elbow,L.Wrist,L.Finger[2][0]);
    }
    Frame.sampled=true;
}

void FinishFrame(fl::Inspection& Audit,int32 Index) {
    if(Index<0||Index>=int32(Audit.frames.size())) return;
    auto& Frame=Audit.frames[Index];
    if(Frame.finished||!Frame.solved||(Index&&!Audit.frames[Index-1].solved)) return;
    if(Index) for(int32 Slot:{0,1}) for(int32 Side:{0,1})
        Frame.feet[Slot][Side].compare(Audit.frames[Index-1].feet[Slot][Side]);
    for(int32 Slot:{0,1}) for(int32 Side:{0,1}) for(int32 H=0;H<fl::HingeCount;H++) {
        const auto& Check=Frame.joints[Slot][Side][H];
        auto Add=[&](fl::Finding Kind,float Value) {
            fl::FindingMark Mark;
            Mark.type=Kind;
            Mark.first=Slot*2+Side;
            Mark.second=H;
            Mark.measure=Value;
            Mark.point=Check.pivot;
            Mark.traces={{Check.origin,Check.pivot},{Check.pivot,Check.end}};
            Frame.marks.push_back(MoveTemp(Mark));
        };
        if(Check.angle>fl::hingeLimit[H]) Add(fl::Finding::Bend,Check.angle);
        if(Index&&H!=fl::ForearmTwist) {
            const auto& Prior=Audit.frames[Index-1].joints[Slot][Side][H];
            float Delta=Check.change(Prior);
            if(Delta>45) Add(fl::Finding::Snap,Delta);
        }
    }
    std::stable_sort(Frame.marks.begin(),Frame.marks.end(),[](const auto& A,const auto& B) {
        if(A.clothFold()!=B.clothFold()) return !A.clothFold();
        if(A.severe()!=B.severe()) return A.severe();
        if(A.joint()!=B.joint()) return A.joint();
        return A.measure>B.measure;
    });
    Frame.finished=true;
    Audit.complete++;
}

#if WITH_EDITOR
double BoxGapSquared(const fl::surface::Bounds& A,const fl::surface::Bounds& B) {
    auto X=A.lo-B.hi,Y=B.lo-A.hi;
    return 1.e6*(fl::sq(FMath::Max3(X.x,Y.x,0.f))+fl::sq(FMath::Max3(X.y,Y.y,0.f))+fl::sq(FMath::Max3(X.z,Y.z,0.f)));
}

struct FFrameQuery {
    const fl::surface::Sheet& Hand;
    const fl::surface::Sheet& Target;
    int32 Zone;
    fl::PinGap& Result;
    double Best;

    void Visit(int32 I,int32 J) {
        if(BoxGapSquared(Hand.boxes[I],Target.boxes[J])>=Best) return;
        const auto& A=Hand.tree->nodes[I];
        const auto& B=Target.tree->nodes[J];
        if(A.left>=0&&(B.left<0||A.count>=B.count)) {
            bool Left=BoxGapSquared(Hand.boxes[A.left],Target.boxes[J])<BoxGapSquared(Hand.boxes[A.right],Target.boxes[J]);
            Visit(Left?A.left:A.right,J);
            Visit(Left?A.right:A.left,J);
        } else if(B.left>=0) {
            bool Left=BoxGapSquared(Hand.boxes[I],Target.boxes[B.left])<BoxGapSquared(Hand.boxes[I],Target.boxes[B.right]);
            Visit(I,Left?B.left:B.right);
            Visit(I,Left?B.right:B.left);
        } else {
            auto Triangle=[](const fl::surface::Sheet& S,const fl::surface::Triangle& T) {
                const auto& P=*S.points;
                return UE::Geometry::FTriangle3d(Vector(P[T.a])*1000.,Vector(P[T.b])*1000.,Vector(P[T.c])*1000.);
            };
            for(int32 K=A.start;K<A.start+A.count&&Best>0;K++) {
                const auto& Source=Hand.tree->faces[K];
                if(Source.cloth) continue;
                auto Box=Source.bounds(*Hand.points);
                if(BoxGapSquared(Box,Target.boxes[J])>=Best) continue;
                auto Palm=Triangle(Hand,Source);
                for(int32 M=B.start;M<B.start+B.count&&Best>0;M++) {
                    const auto& Face=Target.tree->faces[M];
                    if(BoxGapSquared(Box,Face.bounds(*Target.points))>=Best) continue;
                    UE::Geometry::FDistTriangle3Triangle3d Distance(Palm,Triangle(Target,Face));
                    double Gap=Distance.GetSquared();
                    if(Gap>=0&&Gap<Best) {
                        Best=Gap;
                        Result.frameGap=FMath::Sqrt(Gap);
                        Result.frameZone=Zone;
                        Result.frameKit=Face.cloth;
                    }
                }
            }
        }
    }
};
#endif

struct FSurfacePair {
    FSurfacePose Poses[2];
    int32 PinOwner=-1,FrameHand=-1;
    fl::SurfaceCheck Crossings() const {
        fl::SurfaceCheck Results;
        std::vector<fl::Vec> Points[2];
        fl::surface::Sheet Sheets[2][fl::ZoneCount];
        for(int32 I:{0,1}) Poses[I].Skin(I,Points[I],Sheets[I],Results);
        if(PinOwner>=0&&Results.torso[0][1].frontCount&&Results.torso[1][1].frontCount) {
            auto Center=(Results.torso[0][1].front+Results.torso[1][1].front)*.5f;
            Results.pinGap=fl::surface::verticalGap(Sheets[1-PinOwner][fl::Trunk],Sheets[PinOwner][fl::Trunk],Center);
#if WITH_EDITOR
            auto& Gap=Results.pinGap;
            Gap.frameHand=FrameHand;
            const auto& Hand=Sheets[1-PinOwner][FrameHand?fl::RightPalm:fl::LeftPalm];
            double Best=DBL_MAX;
            for(int32 Zone:{fl::Trunk,fl::LeftArm,fl::RightArm}) {
                const auto& Target=Sheets[PinOwner][Zone];
                if(Hand.boxes.empty()||Target.boxes.empty()||Best==0) continue;
                FFrameQuery Query{Hand,Target,Zone,Gap,Best};
                Query.Visit(0,0);
                Best=Query.Best;
            }
#endif
        }
        fl::surface::examine(Sheets,Results.marks);
        return Results;
    }
};
}

struct FStudioInspector {
    struct FScan {
        uint32 Revision;
        int32 Tick;
        TFuture<fl::SurfaceCheck> Task;
    };
    FSurfaceRig Models[4];
    TArray<FScan> Pending;
    ~FStudioInspector() {
        for(auto& Job:Pending) Job.Task.Wait();
    }
    void Collect(fl::StudioReplay& Studio) {
        auto& Audit=Studio.audit;
        for(int32 I=Pending.Num()-1;I>=0;I--) {
            auto& Job=Pending[I];
            if(!Job.Task.IsReady()) continue;
            if(Job.Revision==Studio.revision&&Audit.at(Job.Tick)) {
                auto& Frame=Audit.frames[Job.Tick];
                static_cast<fl::SurfaceCheck&>(Frame)=Job.Task.Consume();
                Frame.solved=true;
                FinishFrame(Audit,Job.Tick);
                FinishFrame(Audit,Job.Tick+1);
            }
            Pending.RemoveAtSwap(I);
        }
    }

    bool Scan(FFighterSkeleton* Actors,const FTransform& Stage,fl::StudioReplay& Studio,FArchive* Garment,int32 First,bool StudyRig) {
        Collect(Studio);
        auto& Audit=Studio.audit;
        const int32 Count=Studio.length()+1;
        if(Audit.frames.empty()) Audit.frames.resize(Count);
        if(Audit.complete==Count) return false;
        double Start=FPlatformTime::Seconds();
        bool Changed=false;
        int32 Limit=Studio.running?2:5,Queued=0;
        for(int32 Step=0;Step<Count&&Pending.Num()<8&&Queued<Limit;Step++) {
            int32 Offset=Step%2?-(Step+1)/2:Step/2;
            int32 Tick=(Studio.position+Offset+Count)%Count;
            auto& Frame=Audit.frames[Tick];
            if(Frame.sampled) continue;
            const auto& Fight=Studio.frames()[Tick];
            FSurfacePair Pair;
            if(StudyRig&&Fight.pin.owner>=0&&Fight.pin.age>=fl::Pin::entry) {
                Pair.PinOwner=Fight.pin.owner;
                const auto& Bottom=Fight.player[1-Pair.PinOwner];
                Pair.FrameHand=fl::dot(fl::cross(fl::up,Bottom.forward),Fight.pin.destination-Bottom.pos)>0?1:0;
            }
            for(int32 Slot:{0,1}) {
                const int32 Index=Fight.player[Slot].id+(Slot&&Fight.player[0].id==Fight.player[1].id?2:0);
                auto& Actor=Actors[Index];
                Actor.Present(Fight,Slot,false,fl::recordedExpression(Studio.frames(),Tick,Slot));
                Joints(Actor,Slot,Stage,Frame);
                if(!Audit.unavailable&&!Models[Index].Sample(Actor,Stage,Pair.Poses[Slot])) Audit.unavailable=true;
                if(Garment&&!Audit.unavailable&&(!First||Tick>0)) {
                    static_assert(sizeof(FMatrix44f)==16*sizeof(float));
                    auto& Pose=Pair.Poses[Slot];
                    for(int32 K=0;K<Pose.Palettes.Num();++K) if(Pose.Model->Parts[K].Cloth) {
                        auto& Bones=Pose.Palettes[K].Bones;
                        int32 Header[]={Tick+FMath::Max(0,First-1),Slot+1,Fight.player[Slot].id+1,Bones.Num()};
                        Garment->Serialize(Header,sizeof(Header));
                        Garment->Serialize(Bones.GetData(),Bones.Num()*sizeof(FMatrix44f));
                    }
                }
            }
            if(Audit.unavailable) {
                Frame.solved=true;
                FinishFrame(Audit,Tick);
            } else {
                auto& Job=Pending.AddDefaulted_GetRef();
                Job.Tick=Tick;
                Job.Revision=Studio.revision;
                Job.Task=Async(EAsyncExecution::ThreadPool,[Pair=MoveTemp(Pair)] {return Pair.Crossings();});
            }
            FinishFrame(Audit,Tick+1);
            Changed=true;
            Queued++;
            if(FPlatformTime::Seconds()-Start>(Studio.running?.001:.004)) break;
        }
        return Changed;
    }
};

bool FRingsideState::Inspect(const FTransform& Stage,FArchive* Garment,int32 First,bool StudyRig) {
    auto& Game=Session.game;
    if(Game.panel!=fl::Studio||!Game.studio.inspecting) return false;
    if(!Inspector) Inspector=MakeShared<FStudioInspector>();
    return Inspector->Scan(Skeleton,Stage,Game.studio,Garment,First,StudyRig);
}
