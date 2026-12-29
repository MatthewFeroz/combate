#include "FighterPose.h"
#include "FighterExpression.h"
#include "Garment.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "BoneContainer.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "TwoBoneIK.h"
#include "Motion.hpp"
#include "DNAAssetUserData.h"
#include "DNA.h"

namespace {
struct FFighterProxy final : FAnimInstanceProxy {
    using FAnimInstanceProxy::FAnimInstanceProxy;
    TArray<FTransform> Locals;
    TArray<TPair<FName,float>> Curves;
    void UpdateAnimationNode(const FAnimationUpdateContext&) override { UpdateCounter.Increment(); }
    bool Evaluate(FPoseContext& Output) override {
        Output.ResetToRefPose();
        const FBoneContainer& Bones=Output.Pose.GetBoneContainer();
        for(FCompactPoseBoneIndex Compact:Output.Pose.ForEachBoneIndex()) {
            int32 Index=Bones.MakeMeshPoseIndex(Compact).GetInt();
            if(Locals.IsValidIndex(Index)) Output.Pose[Compact]=Locals[Index];
        }
        for(const auto& Pair:Curves) Output.Curve.Set(Pair.Key,Pair.Value);
        return true;
    }
};
FVector World(fl::Vec V) {return FVector(-V.z,V.x,V.y);}
FQuat Frame(FVector First,FVector Second) {
    return FRotationMatrix::MakeFromXY(First,Second).ToQuat();
}
FQuat Orientation(const fl::Basis& Basis) {return Frame(World(Basis.x),World(Basis.z));}
void Drive(USkeletalMeshComponent& Component,const TArray<FTransform>& Locals,const fl::Fight* Fight=nullptr,int32 Slot=0,const fl::FaceResponse& Expression={}) {
    CastChecked<UFighterPose>(Component.GetAnimInstance())->Submit(Locals,Fight,Slot,Expression);
    Component.TickAnimation(1.f/fl::ticksPerSecond,false);
    Component.RefreshBoneTransforms();
}
}
FAnimInstanceProxy* UFighterPose::CreateAnimInstanceProxy() {return new FFighterProxy(this);}
void UFighterPose::Submit(const TArray<FTransform>& Locals,const fl::Fight* Fight,int32 Slot,const fl::FaceResponse& Expression) {
    auto& State=GetProxyOnGameThread<FFighterProxy>();
    State.Locals=Locals;
    if(!Fight) return;
    const auto& Player=Fight->player[Slot];
    const auto& Other=Fight->player[1-Slot];
    const auto& Head=Player.pose.rotation[fl::Head];
    const fl::Vec Eyes=Player.pose.at[fl::Head]+Head*Fight->rigs[Player.id].eyeLine;
    const fl::Vec Target=Other.pose.at[fl::Head]+Other.pose.rotation[fl::Head]*Fight->rigs[Other.id].eyeLine;
    const fl::Vec Gaze=Head.inverse()*fl::unit(Target-Eyes,Head.z);
    const auto& L=Expression.eye[0];
    const auto& R=Expression.eye[1];
    const float Focus=(1-Expression.flinch)*fl::ramp(0,.5f,Gaze.z);
    State.Curves.Reset();
    auto Pair=[&](FName Left,FName Right,float Value,float Bias=0.f) {
        State.Curves.Emplace(Left,fl::sat(Value+Bias)*(1-Expression.relax));
        State.Curves.Emplace(Right,fl::sat(Value-Bias)*(1-Expression.relax));
    };
    State.Curves.Emplace(TEXT("CTRL_expressions_eyeBlinkL"),L.shut);
    State.Curves.Emplace(TEXT("CTRL_expressions_eyeBlinkR"),R.shut);
    Pair(TEXT("CTRL_expressions_eyeLookLeftL"),TEXT("CTRL_expressions_eyeLookLeftR"),Gaze.x*Focus*1.5f);
    Pair(TEXT("CTRL_expressions_eyeLookRightL"),TEXT("CTRL_expressions_eyeLookRightR"),-Gaze.x*Focus*1.5f);
    Pair(TEXT("CTRL_expressions_eyeLookUpL"),TEXT("CTRL_expressions_eyeLookUpR"),Gaze.y*Focus*1.7f);
    Pair(TEXT("CTRL_expressions_eyeLookDownL"),TEXT("CTRL_expressions_eyeLookDownR"),-Gaze.y*Focus*1.7f);
    Pair(TEXT("CTRL_expressions_browDownL"),TEXT("CTRL_expressions_browDownR"),Expression.brow);
    Pair(TEXT("CTRL_expressions_browRaiseInL"),TEXT("CTRL_expressions_browRaiseInR"),.75f*Expression.lift);
    Pair(TEXT("CTRL_expressions_browRaiseOuterL"),TEXT("CTRL_expressions_browRaiseOuterR"),.55f*Expression.lift);
    State.Curves.Emplace(TEXT("CTRL_expressions_eyeWidenL"),L.wide*(1-Expression.relax));
    State.Curves.Emplace(TEXT("CTRL_expressions_eyeWidenR"),R.wide*(1-Expression.relax));
    State.Curves.Emplace(TEXT("CTRL_expressions_eyeSquintInnerL"),L.tight*(1-Expression.relax));
    State.Curves.Emplace(TEXT("CTRL_expressions_eyeSquintInnerR"),R.tight*(1-Expression.relax));
    State.Curves.Emplace(TEXT("CTRL_expressions_eyeLidPressL"),.53f*L.tight*(1-Expression.relax));
    State.Curves.Emplace(TEXT("CTRL_expressions_eyeLidPressR"),.53f*R.tight*(1-Expression.relax));
    State.Curves.Emplace(TEXT("CTRL_expressions_eyeCheekRaiseL"),L.cheek);
    State.Curves.Emplace(TEXT("CTRL_expressions_eyeCheekRaiseR"),R.cheek);
    const float Bias=Expression.side*Expression.snarl;
    Pair(TEXT("CTRL_expressions_noseWrinkleL"),TEXT("CTRL_expressions_noseWrinkleR"),.74f*Expression.snarl,.25f*Bias);
    Pair(TEXT("CTRL_expressions_noseNostrilDilateL"),TEXT("CTRL_expressions_noseNostrilDilateR"),Expression.nostrils);
    Pair(TEXT("CTRL_expressions_mouthUpperLipRaiseL"),TEXT("CTRL_expressions_mouthUpperLipRaiseR"),Expression.snarl,.2f*Bias);
    Pair(TEXT("CTRL_expressions_mouthLowerLipDepressL"),TEXT("CTRL_expressions_mouthLowerLipDepressR"),.62f*Expression.snarl+.13f*Expression.jaw,.12f*Bias);
    Pair(TEXT("CTRL_expressions_mouthStretchL"),TEXT("CTRL_expressions_mouthStretchR"),Expression.stretch);
    Pair(TEXT("CTRL_expressions_mouthCornerDepressL"),TEXT("CTRL_expressions_mouthCornerDepressR"),Expression.corner);
    Pair(TEXT("CTRL_expressions_mouthPressUL"),TEXT("CTRL_expressions_mouthPressUR"),Expression.press);
    Pair(TEXT("CTRL_expressions_mouthPressDL"),TEXT("CTRL_expressions_mouthPressDR"),Expression.press);
    Pair(TEXT("CTRL_expressions_jawClenchL"),TEXT("CTRL_expressions_jawClenchR"),Expression.grit);
    State.Curves.Emplace(TEXT("CTRL_expressions_jawOpen"),Expression.jaw);
}

int32 FFighterSkeleton::RibSide(FVector3f Position) const {
    FVector3f Delta=Position-FVector3f(Rest[Trunk[4]].GetLocation());
    if(FMath::Abs(Delta.X)>6.5f||FMath::Abs(Delta.Z)>4.f||FMath::Abs(Delta.Y)<=2.5f) return 0;
    return Delta.Y>0?1:-1;
}

bool FFighterSkeleton::Bind(USkeletalMeshComponent& Skin,USkeletalMeshComponent& HeadMesh,USkeletalMesh& Gear) {
    for(auto* Component:{&Skin,&HeadMesh}) {
        Component->SetComponentTickEnabled(false);
        Component->bEnableUpdateRateOptimizations=false;
        Component->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        Component->SetForcedLOD(1);
        Component->SetDisablePostProcessBlueprint(false);
        Component->SetAnimInstanceClass(UFighterPose::StaticClass());
        Component->UpdateLODStatus();
        if(!Cast<UFighterPose>(Component->GetAnimInstance())) return false;
    }
    const auto* Data=Skin.GetSkeletalMeshAsset()->GetAssetUserData<UDNAAssetUserData>();
    if(!Skin.GetPostProcessInstance()||!HeadMesh.GetPostProcessInstance()) return false;
    const auto& Ref=Skin.GetSkeletalMeshAsset()->GetRefSkeleton();
    const auto& Head=HeadMesh.GetSkeletalMeshAsset()->GetRefSkeleton();
    Local=Ref.GetRefBonePose();
    Rest=Local;
    for(int32 I=1;I<Rest.Num();++I) Rest[I]*=Rest[Ref.GetParentIndex(I)];
    Global=Rest;
    FaceLocal=Head.GetRefBonePose();
    for(int32 I=0;I<Head.GetNum();++I) {
        const int32 Other=Ref.FindBoneIndex(Head.GetBoneName(I));
        if(Other!=INDEX_NONE) Shared.Emplace(I,Other);
    }
    bool Ready=true;
    auto Bone=[&](FName Name,int32 Parent) {
        int32 Index=Ref.FindBoneIndex(Name);
        if(Index==INDEX_NONE) {
            UE_LOG(LogTemp,Error,TEXT("No MetaHuman bone %s"),*Name.ToString());
            Ready=false;
        } else if(Ref.GetParentIndex(Index)!=Parent) {
            UE_LOG(LogTemp,Error,TEXT("Unexpected parent for %s, expected index %d, got %d"),
                   *Name.ToString(),Parent,Ref.GetParentIndex(Index));
            Ready=false;
        }
        return Index;
    };
    int32 Part=0,Previous=Bone(TEXT("root"),INDEX_NONE);
    for(const auto* Name:{TEXT("pelvis"),TEXT("spine_01"),TEXT("spine_02"),TEXT("spine_03"),TEXT("spine_04"),
                          TEXT("spine_05"),TEXT("neck_01"),TEXT("neck_02"),TEXT("head")}) {
        Previous=Bone(FName(Name),Previous);
        Trunk[Part++]=Previous;
    }
    for(int32 Side:{0,1}) {
        FSide& L=Limbs[Side];
        auto Find=[&](FString Base,int32 Parent){return Bone(FName(*(Base+(Side?TEXT("_r"):TEXT("_l")))),Parent);};
        L.Collar=Find(TEXT("clavicle"),Trunk[5]);
        L.Shoulder=Find(TEXT("upperarm"),L.Collar);
        L.Elbow=Find(TEXT("lowerarm"),L.Shoulder);
        L.Wrist=Find(TEXT("hand"),L.Elbow);
        L.Hip=Find(TEXT("thigh"),Trunk[0]);
        L.Knee=Find(TEXT("calf"),L.Hip);
        L.Ankle=Find(TEXT("foot"),L.Knee);
        L.Toe=Find(TEXT("ball"),L.Ankle);
        int32 Digit=0;
        for(const auto* Stem:{TEXT("thumb"),TEXT("index"),TEXT("middle"),TEXT("ring"),TEXT("pinky")}) {
            int32 Parent=Digit?Find(FString(Stem)+TEXT("_metacarpal"),L.Wrist):L.Wrist;
            for(int32 I=0;I<3;++I) {
                Parent=Find(FString::Printf(TEXT("%s_0%d"),Stem,I+1),Parent);
                L.Finger[Digit][I]=Parent;
            }
            ++Digit;
        }
    }
    if(!Ready) return false;
    const auto* RenderData=Gear.GetResourceForRendering();
    if(!RenderData||RenderData->LODRenderData.IsEmpty()) return false;
    const auto& Vertices=RenderData->LODRenderData[0].StaticVertexBuffers.PositionVertexBuffer;
    double Front=0,Back=0;
    int32 FrontCount=0,BackCount=0;
    if(Vertices.GetAllowCPUAccess()) for(uint32 V=0;V<Vertices.GetNumVertices();V++) {
        const FVector3f Point=Vertices.VertexPosition(V);
        int32 Side=RibSide(Point);
        if(Side>0) {Front+=Point.Y;FrontCount++;}
        if(Side<0) {Back+=Point.Y;BackCount++;}
    }
    if(FrontCount) Front/=FrontCount;
    if(BackCount) Back/=BackCount;
    if(!FrontCount||!BackCount||Front-Back<12||Front-Back>45) {
        const double Depth=(Rest[Limbs[0].Shoulder].GetLocation()-Rest[Limbs[1].Shoulder].GetLocation()).Size()*.85;
        Back=Rest[Trunk[4]].GetLocation().Y-.55*Depth;
        Front=Back+Depth;
    }
    for(int32 Band=0;Band<3;Band++) {
        const auto& Segment=Rest[Trunk[Band+2]];
        const FVector Axis=Segment.InverseTransformVectorNoScale(FVector::RightVector);
        const FVector Diagonal=Axis*Axis;
        Ribs[Band].Stretch=Diagonal/(Diagonal.SizeSquared()*(Front-Back));
        Ribs[Band].Back=(Segment.GetLocation().Y-Back)/(Front-Back);
    }
    UE_LOG(LogTemp,Display,TEXT("Combate MetaHuman %s, %d bones, %s, %s, %d shared face joints"),
        *GetNameSafe(Skin.GetSkeletalMeshAsset()),Ref.GetNum(),*GetPathNameSafe(Data?Data->DNAAsset.Get():nullptr),
        *GetNameSafe(Skin.GetPostProcessInstance()),Shared.Num());
    return Ready&&!Shared.IsEmpty();
}

void FFighterSkeleton::Present(const fl::Fight& Fight,int32 Slot,bool Render,const fl::FaceResponse& Expression,ETeleportType Teleport) {
    if(!Body.IsValid()||!Face.IsValid()) return;
    const auto& Player=Fight.player[Slot];
    const auto& Rig=Fight.rigs[Player.id];
    const fl::Pose Pose=Fight.displayPose(Slot);
    const auto& Ref=Body->GetSkeletalMeshAsset()->GetRefSkeleton();
    const auto& BindPose=Ref.GetRefBonePose();
    auto Joint=[&](int32 Bone){return World(Pose.at[Bone]-Player.pos)*100;};
    auto Rotation=[&](int32 Bone){return Orientation(Pose.rotation[Bone]);};
    auto BindPoint=[&](int32 I){return Rest[I].GetLocation();};
    auto Point=[&](int32 I){return Global[I].GetLocation();};
    auto Turn=[&](int32 I,FQuat Delta) {
        const int32 Parent=Ref.GetParentIndex(I);
        Local[I].SetRotation((Global[Parent].GetRotation().Inverse()*Delta*Rest[I].GetRotation()).GetNormalized());
        Global[I]=Local[I]*Global[Parent];
    };
    auto Child=[&](int32 I){return Global[Ref.GetParentIndex(I)].TransformPosition(BindPose[I].GetLocation());};
    const FQuat Pelvis=Rotation(fl::Root),Waist=Rotation(fl::Waist),Chest=Rotation(fl::Chest);
    const FQuat Neck=Rotation(fl::Neck),Head=Rotation(fl::Head);
    const FVector HipCenter=(Joint(fl::Hip)+Joint(fl::RHip))*.5;
    const FVector BindHips=(BindPoint(Limbs[0].Hip)+BindPoint(Limbs[1].Hip))*.5;
    const FVector Origin=HipCenter-Pelvis.RotateVector(BindHips-BindPoint(Trunk[0]));
    for(int32 K=2;K<=5;K++) Local[Trunk[K]]=BindPose[Trunk[K]];
    Local[Trunk[0]].SetTranslation(Global[Ref.GetParentIndex(Trunk[0])].InverseTransformPosition(Origin));
    Turn(Trunk[0],Pelvis);
    Turn(Trunk[1],FQuat::Slerp(Pelvis,Waist,.4));
    Turn(Trunk[2],FQuat::Slerp(Pelvis,Waist,.8));
    Turn(Trunk[3],Waist);
    Turn(Trunk[4],FQuat::Slerp(Waist,Chest,.65));
    Turn(Trunk[5],Chest);
    Turn(Trunk[6],Neck);
    Turn(Trunk[7],FQuat::Slerp(Neck,Head,.33));
    Turn(Trunk[8],Head);
    for(int32 Side:{0,1}) {
        const auto& L=Limbs[Side];
        const int32 S=fl::Shoulder+Side*fl::sideStride,H=fl::Hip+Side*fl::sideStride;
        FVector Base=Child(L.Collar);
        FVector CollarAxis=Chest.RotateVector(BindPoint(L.Shoulder)-BindPoint(L.Collar));
        Turn(L.Collar,FQuat::FindBetweenVectors(CollarAxis,Joint(S)-Base)*Chest);
        auto Limb=[&](int32 First,int32 Middle,int32 End,int32 Source,FVector Target,bool Arm) {
            const FVector Start=Child(First);
            const FVector Upper=BindPoint(Middle)-BindPoint(First);
            const FVector Lower=BindPoint(End)-BindPoint(Middle);
            const double A=Upper.Length(),B=Lower.Length();
            const FVector Axis=(Target-Start).GetSafeNormal();
            const double Requested=FMath::Max((Target-Start).Length(),FMath::Abs(A-B)+.1);
            const bool Jabbing=Arm&&Player.move==fl::Lead&&Player.leadSide()==Side*fl::sideStride;
            const double Distance=Jabbing?fl::jabReach(Requested*.01,(A+B-.005)*.01)*100.:FMath::Min(Requested,A+B-.005);
            const FVector Goal=Start+Axis*Distance;
            FVector Pole=Joint(Source+1);
            if(Arm) {
                const FVector BaseJoint=Joint(Source);
                const auto Aim=FQuat::FindBetweenNormals((Target-BaseJoint).GetSafeNormal(),Axis);
                Pole=Start+Aim.RotateVector(Pole-BaseJoint);
            }
            FVector Bend,Tip;
            AnimationCore::SolveTwoBoneIK(Start,Pole,Goal,Pole,Goal,Bend,Tip,A,B,false,1.,1.);
            const FVector Proximal=Bend-Start,Distal=Tip-Bend;
            if(Arm) {
                Turn(First,Frame(Proximal,Distal)*Frame(Upper,Lower).Inverse());
                Turn(Middle,Frame(Distal,-Proximal)*Frame(Lower,-Upper).Inverse());
            } else {
                const FQuat Thigh=Rotation(Source),Shin=Rotation(Source+1);
                Turn(First,FQuat::FindBetweenVectors(Thigh.RotateVector(Upper),Proximal)*Thigh);
                Turn(Middle,FQuat::FindBetweenVectors(Shin.RotateVector(Lower),Distal)*Shin);
            }
        };
        Limb(L.Shoulder,L.Elbow,L.Wrist,S,Joint(S+2),true);
        const FVector Along=(BindPoint(L.Finger[2][0])-BindPoint(L.Wrist)).GetSafeNormal();
        const FVector Across=(BindPoint(L.Finger[1][0])-BindPoint(L.Finger[4][0])).GetSafeNormal();
        const FVector Palm=(Along^Across).GetSafeNormal()*(Side?1.:-1.);
        const FVector Forward=World(Pose.rotation[S+2]*Rig.handAxis(Side));
        const FVector Inward=World(Pose.rotation[S+2]*Rig.palm[Side]);
        Turn(L.Wrist,Frame(Forward,Inward)*Frame(Along,Palm).Inverse());
        for(int32 Digit=0;Digit<5;++Digit) {
            const auto& Chain=L.Finger[Digit];
            const FVector First=(BindPoint(Chain[1])-BindPoint(Chain[0])).GetSafeNormal();
            const FVector Curl=(First^(Digit?Palm:-Across)).GetSafeNormal();
            const double Angles[]={Digit?1.03:.43,Digit?1.34:.67,Digit?.84:.62};
            FQuat Parent=FQuat::Identity;
            for(int32 K=0;K<3;++K) {
                const int32 I=Chain[K];
                const FVector Axis=Rest[I].InverseTransformVectorNoScale(Curl);
                FQuat Bend(Axis,Angles[K]*Pose.curl(Side,4-Digit));
                if(Pose.post[Side]>0) {
                    FVector Segment=BindPoint(Chain[FMath::Min(K+1,2)])-BindPoint(Chain[FMath::Min(K,1)]);
                    FVector Open=Along+Across*(Digit?(2.4-Digit)*.13:1.2)+Palm*(Digit?.17:.06);
                    FQuat Flat=FQuat::FindBetweenVectors(Segment,Open);
                    FQuat Bone=Rest[I].GetRotation();
                    Bend=FQuat::Slerp(Bend,Bone.Inverse()*Parent.Inverse()*Flat*Bone,Pose.post[Side]);
                    Parent=Flat;
                }
                Local[I].SetRotation(BindPose[I].GetRotation()*Bend);
            }
        }
        const FVector Toe=BindPoint(L.Toe)-BindPoint(L.Ankle);
        FQuat Align=FQuat::FindBetweenVectors(FVector(Toe.X,Toe.Y,0),FVector::RightVector);
        FQuat Foot=Rotation(H+2)*Align;
        FQuat Hinge(Align.UnrotateVector(FVector::ForwardVector),Pose.forefoot[Side]);
        FVector Ankle=Joint(H+2);
        const double Clearance=FMath::Max(0.,double(Pose.at[H+2].y-fl::soleHeight(Pose.rotation[H+2],Rig,Side,Pose.forefoot[Side]))*100.);
        FVector Patches[2]={FVector::ZeroVector,FVector::ZeroVector};
        double PatchWeight[2]{};
        float Lowest[2]={FLT_MAX,FLT_MAX};
        const double Compression=fl::forefootCompression(Player.id,Pose.forefoot[Side])*100.;
        if(Clearance<8) {
            const FVector3f Down(Foot.UnrotateVector(-FVector::UpVector));
            const double Midfoot=.52*Toe.SizeSquared2D();
            float Support=-FLT_MAX;
            for(FVector3f Vertex:Soles[Side]) {
                const int Pad=Vertex.X*Toe.X+Vertex.Y*Toe.Y>Midfoot;
                if(Pose.forefoot[Side]>0) {
                    FVector Offset=FVector(Vertex)-Toe;
                    double Weight=FMath::SmoothStep(-2.7,2.,Align.RotateVector(Offset).Y);
                    Vertex+=FVector3f((Hinge.RotateVector(Offset)-Offset)*Weight);
                }
                float Height=-(Vertex|Down);
                Support=FMath::Max(Support,-Height);
                Lowest[Pad]=FMath::Min(Lowest[Pad],Height);
                double Load=1.-FMath::SmoothStep(.2,1.8,Height+Ankle.Z+Player.pos.y*100.);
                Patches[Pad]+=FVector(Vertex)*Load;
                PatchWeight[Pad]+=Load;
            }
            const double Ground=Support+Compression+.03+Clearance-Player.pos.y*100.;
            Ankle.Z=FMath::Lerp(Ground,Ankle.Z,FMath::SmoothStep(0.,8.,Clearance));
        }
        Limb(L.Hip,L.Knee,L.Ankle,H,Ankle,false);
        Turn(L.Ankle,Foot);
        Turn(L.Toe,Foot*Hinge);
        const FVector OriginAtFoot=Point(L.Ankle)+World(Player.pos)*100;
        for(int Pad:{0,1}) {
            auto& Patch=SoleContact[Side][Pad];
            Patch.Load=0;
            if(PatchWeight[Pad]<=0) continue;
            Patch.Center=OriginAtFoot+Foot.RotateVector(Patches[Pad]/PatchWeight[Pad]);
            Patch.Load=1.-FMath::SmoothStep(.2,1.8,OriginAtFoot.Z+Lowest[Pad]-Compression);
        }
        double& Heel=SoleContact[Side][0].Load;
        double& Ball=SoleContact[Side][1].Load;
        double Share=FMath::Max(Heel,Ball)/FMath::Max(.0001,Heel+Ball);
        Heel*=Share;
        Ball*=Share;
    }
    const double Excursion=100.*Fight.ribTravel(Slot,Pose);
    if(Excursion!=0) {
        FTransform Parent=Global[Trunk[1]];
        for(int32 K=2;K<=5;K++) {
            const int32 I=Trunk[K];
            FTransform Target=Global[I];
            if(K<5) {
                const auto& Band=Ribs[K-2];
                const double Travel=Excursion*(K==2?.48:K==3?1.:.9);
                const double Anchor=Band.Back-(Fight.pin.owner==Slot?1.:0.);
                const FQuat Spin=Target.GetRotation()*Rest[I].GetRotation().Inverse();
                Target.AddToTranslation(Spin.RotateVector(FVector::RightVector)*(Travel*Anchor));
                Target.SetScale3D(Target.GetScale3D()*(FVector::OneVector+Band.Stretch*Travel));
            }
            Local[I]=Target.GetRelativeTransform(Parent);
            Parent=Target;
        }
    }
    Body->GetOwner()->SetActorRelativeLocation(World(Player.pos)*100,false,nullptr,Teleport);
    Drive(*Body.Get(),Local);
    if(Garment) Garment->Fit(*this,Fight,Slot,Render);
    const auto Posed=Body->GetBoneSpaceTransformsView();
    for(const auto& Pair:Shared) FaceLocal[Pair.Key]=Posed[Pair.Value];
    Drive(*Face.Get(),FaceLocal,&Fight,Slot,Expression);
    if(Render&&Teleport==ETeleportType::TeleportPhysics) {
        Body->ClearMotionVector();
        Face->ClearMotionVector();
    }
    Soak(Fight,Slot);
}
