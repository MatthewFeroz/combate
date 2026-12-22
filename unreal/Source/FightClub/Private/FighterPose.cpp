#include "FighterPose.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "BoneContainer.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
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
void Drive(USkeletalMeshComponent& Component,const TArray<FTransform>& Locals,const fl::Fight* Fight=nullptr,int32 Slot=0) {
    CastChecked<UFighterPose>(Component.GetAnimInstance())->Submit(Locals,Fight,Slot);
    Component.TickAnimation(1.f/fl::ticksPerSecond,false);
    Component.RefreshBoneTransforms();
}
}
FAnimInstanceProxy* UFighterPose::CreateAnimInstanceProxy() {return new FFighterProxy(this);}
void UFighterPose::Submit(const TArray<FTransform>& Locals,const fl::Fight* Fight,int32 Slot) {
    auto& State=GetProxyOnGameThread<FFighterProxy>();
    State.Locals=Locals;
    if(!Fight) return;
    const auto& Player=Fight->player[Slot];
    const auto& Other=Fight->player[1-Slot];
    const auto& Head=Player.pose.rotation[fl::Head];
    const fl::Vec Eyes=Player.pose.at[fl::Head]+Head*Fight->rigs[Player.id].eyeLine;
    const fl::Vec Target=Other.pose.at[fl::Head]+Other.pose.rotation[fl::Head]*Fight->rigs[Other.id].eyeLine;
    const fl::Vec Gaze=Head.inverse()*fl::unit(Target-Eyes,Head.z);
    const float Relax=Player.vitality<=0?fl::ramp(0,12,Fight->finishAge):0;
    const float Blink=1-fl::ramp(0,4,FMath::Abs(float(Fight->frame%(211+Player.id*28))-(Player.id?74:153)));
    const float Fatigue=fl::sat(1-Player.balance*.01f+.4f*Player.body.felt());
    const float Breath=.5f+.5f*FMath::Sin(Player.breathPhase);
    const float Strike=Player.move==fl::Idle?0:fl::ramp(0,Player.start(Player.move),Player.stateAge)*fl::ramp(0,10,Player.remaining());
    const float Age=Player.vitality<=0?Fight->finishAge:Player.reactionAge;
    const float Response=Player.vitality<=0?1.f:fl::sat(Player.recoil+Player.reaction.release);
    const float Flinch=Response*fl::ramp(0,2,Age)*(1-fl::ramp(4,17,Age));
    const auto& Hit=Fight->trade.damage>0&&Fight->trade.attacker!=Slot?Fight->trade:Fight->lastContact;
    const bool Received=Hit.attacker!=Slot&&Hit.damage>0&&Fight->frame-Hit.frame<20;
    const float Winded=Received&&Hit.region==fl::Torso?Flinch:0;
    const float ContactSide=Hit.site==fl::LeftEye?1.f:Hit.site==fl::RightEye?-1.f:-fl::dot(Hit.travel,Player.interrupted.rotation[fl::Head].x);
    const float Side=Received&&Hit.region==fl::Skull?ContactSide:0;
    const float Effort=fl::sat(.18f+.43f*Strike+.24f*Player.body.felt()+.5f*Flinch);
    const float Focus=(1-Flinch)*fl::ramp(0,.5f,Gaze.z);
    State.Curves.Reset();
    auto Pair=[&](FName Left,FName Right,float Value,float Bias=0.f) {
        State.Curves.Emplace(Left,fl::sat(Value+Bias)*(1-Relax));
        State.Curves.Emplace(Right,fl::sat(Value-Bias)*(1-Relax));
    };
    const float Shut=Player.vitality<=0?fl::ramp(0,3,Age):FMath::Max(Blink,Flinch);
    auto Injury=[&](fl::Site Eye) { return fl::ramp(20,100,Player.body.trauma[Eye]); };
    static const FName EyeBlinkL(TEXT("CTRL_expressions_eyeBlinkL")),EyeBlinkR(TEXT("CTRL_expressions_eyeBlinkR"));
    static const FName EyeLookLeftL(TEXT("CTRL_expressions_eyeLookLeftL")),EyeLookLeftR(TEXT("CTRL_expressions_eyeLookLeftR"));
    static const FName EyeLookRightL(TEXT("CTRL_expressions_eyeLookRightL")),EyeLookRightR(TEXT("CTRL_expressions_eyeLookRightR"));
    static const FName EyeLookUpL(TEXT("CTRL_expressions_eyeLookUpL")),EyeLookUpR(TEXT("CTRL_expressions_eyeLookUpR"));
    static const FName EyeLookDownL(TEXT("CTRL_expressions_eyeLookDownL")),EyeLookDownR(TEXT("CTRL_expressions_eyeLookDownR"));
    static const FName BrowDownL(TEXT("CTRL_expressions_browDownL")),BrowDownR(TEXT("CTRL_expressions_browDownR"));
    static const FName EyeSquintL(TEXT("CTRL_expressions_eyeSquintInnerL")),EyeSquintR(TEXT("CTRL_expressions_eyeSquintInnerR"));
    static const FName EyeCheekL(TEXT("CTRL_expressions_eyeCheekRaiseL")),EyeCheekR(TEXT("CTRL_expressions_eyeCheekRaiseR"));
    static const FName NoseWrinkleL(TEXT("CTRL_expressions_noseWrinkleL")),NoseWrinkleR(TEXT("CTRL_expressions_noseWrinkleR"));
    static const FName NoseDilateL(TEXT("CTRL_expressions_noseNostrilDilateL")),NoseDilateR(TEXT("CTRL_expressions_noseNostrilDilateR"));
    static const FName LipRaiseL(TEXT("CTRL_expressions_mouthUpperLipRaiseL")),LipRaiseR(TEXT("CTRL_expressions_mouthUpperLipRaiseR"));
    static const FName CornerDepL(TEXT("CTRL_expressions_mouthCornerDepressL")),CornerDepR(TEXT("CTRL_expressions_mouthCornerDepressR"));
    static const FName PressUL(TEXT("CTRL_expressions_mouthPressUL")),PressUR(TEXT("CTRL_expressions_mouthPressUR"));
    static const FName PressDL(TEXT("CTRL_expressions_mouthPressDL")),PressDR(TEXT("CTRL_expressions_mouthPressDR"));
    static const FName JawOpen(TEXT("CTRL_expressions_jawOpen"));
    State.Curves.Emplace(EyeBlinkL,FMath::Max(Shut,Injury(fl::LeftEye)));
    State.Curves.Emplace(EyeBlinkR,FMath::Max(Shut,Injury(fl::RightEye)));
    Pair(EyeLookLeftL,EyeLookLeftR,Gaze.x*Focus*1.5f);
    Pair(EyeLookRightL,EyeLookRightR,-Gaze.x*Focus*1.5f);
    Pair(EyeLookUpL,EyeLookUpR,Gaze.y*Focus*1.7f);
    Pair(EyeLookDownL,EyeLookDownR,-Gaze.y*Focus*1.7f);
    Pair(BrowDownL,BrowDownR,Effort);
    Pair(EyeSquintL,EyeSquintR,Effort*.55f);
    auto Cheek=[&](fl::Site Eye,float Bias) {
        return fl::sat((.14f*Strike+(.56f+.32f*Bias)*Flinch)*(1-Relax)+.28f*Injury(Eye));
    };
    State.Curves.Emplace(EyeCheekL,Cheek(fl::LeftEye,Side));
    State.Curves.Emplace(EyeCheekR,Cheek(fl::RightEye,-Side));
    Pair(NoseWrinkleL,NoseWrinkleR,.32f*Flinch,.24f*Side*Flinch);
    Pair(NoseDilateL,NoseDilateR,Breath*(.08f+.38f*Fatigue));
    Pair(LipRaiseL,LipRaiseR,.26f*Flinch,.2f*Side*Flinch);
    Pair(CornerDepL,CornerDepR,.16f*Effort+.24f*Winded);
    Pair(PressUL,PressUR,.46f*Strike);
    Pair(PressDL,PressDR,.46f*Strike);
    const float Jaw=(.025f+(.025f+.16f*Fatigue)*Breath)*(1-Strike)+.23f*Flinch+.21f*Winded;
    State.Curves.Emplace(JawOpen,FMath::Lerp(Jaw,.24f,Relax));
}

bool FFighterSkeleton::Bind(USkeletalMeshComponent& Skin,USkeletalMeshComponent& HeadMesh) {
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
    auto Bone=[&](FName Name) {
        int32 Index=Ref.FindBoneIndex(Name);
        if(Index==INDEX_NONE) {
            UE_LOG(LogTemp,Error,TEXT("No MetaHuman bone %s"),*Name.ToString());
            Ready=false;
        }
        return Index;
    };
    int32 Part=0;
    for(const auto* Name:{TEXT("pelvis"),TEXT("spine_01"),TEXT("spine_02"),TEXT("spine_03"),TEXT("spine_04"),
                          TEXT("spine_05"),TEXT("neck_01"),TEXT("neck_02"),TEXT("head")}) Trunk[Part++]=Bone(FName(Name));
    for(int32 Side:{0,1}) {
        FSide& L=Limbs[Side];
        auto Find=[&](FString Base){return Bone(FName(*(Base+(Side?TEXT("_r"):TEXT("_l")))));};
        L.Collar=Find(TEXT("clavicle")); L.Shoulder=Find(TEXT("upperarm")); L.Elbow=Find(TEXT("lowerarm")); L.Wrist=Find(TEXT("hand"));
        L.Hip=Find(TEXT("thigh")); L.Knee=Find(TEXT("calf")); L.Ankle=Find(TEXT("foot")); L.Toe=Find(TEXT("ball"));
        int32 Digit=0;
        for(const auto* Stem:{TEXT("thumb"),TEXT("index"),TEXT("middle"),TEXT("ring"),TEXT("pinky")}) {
            for(int32 I=0;I<3;++I) L.Finger[Digit][I]=Find(FString::Printf(TEXT("%s_0%d"),Stem,I+1));
            ++Digit;
        }
        if(Ready) {
            auto BP=[&](int32 I){return Rest[I].GetLocation();};
            L.ArmUpper=BP(L.Elbow)-BP(L.Shoulder);
            L.ArmLower=BP(L.Wrist)-BP(L.Elbow);
            L.ArmA=L.ArmUpper.Length();L.ArmB=L.ArmLower.Length();
            L.ArmUpperInv=Frame(L.ArmUpper,L.ArmLower).Inverse();
            L.ArmLowerInv=Frame(L.ArmLower,-L.ArmUpper).Inverse();
            L.LegUpper=BP(L.Knee)-BP(L.Hip);
            L.LegLower=BP(L.Ankle)-BP(L.Knee);
            L.LegA=L.LegUpper.Length();L.LegB=L.LegLower.Length();
            const FVector Along=(BP(L.Finger[2][0])-BP(L.Wrist)).GetSafeNormal();
            const FVector Across=(BP(L.Finger[1][0])-BP(L.Finger[4][0])).GetSafeNormal();
            const FVector Palm=(Along^Across).GetSafeNormal()*(Side?1.:-1.);
            L.HandInv=Frame(Along,Palm).Inverse();
            for(int32 D=0;D<5;++D) {
                const auto& Chain=L.Finger[D];
                const FVector First=(BP(Chain[1])-BP(Chain[0])).GetSafeNormal();
                const FVector Curl=(First^(D?Palm:-Across)).GetSafeNormal();
                for(int32 K=0;K<3;++K) L.FingerAxis[D][K]=Rest[Chain[K]].InverseTransformVectorNoScale(Curl);
            }
            const FVector Toe=BP(L.Toe)-BP(L.Ankle);
            L.ToeAlign=FQuat::FindBetweenVectors(FVector(Toe.X,Toe.Y,0),FVector::RightVector);
        }
    }
    if(Ready) BindHipsOffset=(Rest[Limbs[0].Hip].GetLocation()+Rest[Limbs[1].Hip].GetLocation())*.5-Rest[Trunk[0]].GetLocation();
    UE_LOG(LogTemp,Display,TEXT("Combate MetaHuman %s, %d bones, %s, %s, %d shared face joints"),
        *GetNameSafe(Skin.GetSkeletalMeshAsset()),Ref.GetNum(),*GetPathNameSafe(Data?Data->DNAAsset.Get():nullptr),
        *GetNameSafe(Skin.GetPostProcessInstance()),Shared.Num());
    return Ready&&!Shared.IsEmpty();
}

void FFighterSkeleton::Present(const fl::Fight& Fight,int32 Slot) {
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
    const FVector Origin=HipCenter-Pelvis.RotateVector(BindHipsOffset);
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
        auto Limb=[&](int32 First,int32 Middle,int32 Source,FVector Target,bool Arm) {
            const FVector Start=Child(First);
            const FVector& Upper=Arm?L.ArmUpper:L.LegUpper;
            const FVector& Lower=Arm?L.ArmLower:L.LegLower;
            const double A=Arm?L.ArmA:L.LegA,B=Arm?L.ArmB:L.LegB;
            const FVector Diff=Target-Start;
            const double RawLen=Diff.Length();
            const FVector Axis=RawLen>UE_SMALL_NUMBER?Diff/RawLen:FVector::ZeroVector;
            const double Distance=FMath::Clamp(RawLen,FMath::Abs(A-B)+.1,A+B-.005);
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
                Turn(First,Frame(Proximal,Distal)*L.ArmUpperInv);
                Turn(Middle,Frame(Distal,-Proximal)*L.ArmLowerInv);
            } else {
                const FQuat Thigh=Rotation(Source),Shin=Rotation(Source+1);
                Turn(First,FQuat::FindBetweenVectors(Thigh.RotateVector(Upper),Proximal)*Thigh);
                Turn(Middle,FQuat::FindBetweenVectors(Shin.RotateVector(Lower),Distal)*Shin);
            }
        };
        Limb(L.Shoulder,L.Elbow,S,Joint(S+2),true);
        const FVector Forward=World(Pose.rotation[S+2]*Rig.handAxis(Side));
        const FVector Inward=World(Pose.rotation[S+2]*Rig.palm[Side]);
        Turn(L.Wrist,Frame(Forward,Inward)*L.HandInv);
        for(int32 Digit=0;Digit<5;++Digit) {
            const auto& Chain=L.Finger[Digit];
            const double Angles[]={Digit?1.03:.43,Digit?1.34:.67,Digit?.84:.62};
            for(int32 K=0;K<3;++K) {
                const int32 I=Chain[K];
                Local[I].SetRotation(BindPose[I].GetRotation()*FQuat(L.FingerAxis[Digit][K],Angles[K]*Pose.grip[Side]));
            }
        }
        FQuat Foot=Rotation(H+2)*L.ToeAlign;
        FVector Ankle=Joint(H+2);
        const double Clearance=FMath::Max(0.,double(Pose.at[H+2].y-fl::soleHeight(Pose.rotation[H+2],Rig,Side))*100.);
        if(Clearance<8) {
            const FVector3f Down(Foot.UnrotateVector(-FVector::UpVector));
            float Support=-FLT_MAX;
            for(const FVector3f& Vertex:Soles[Side]) Support=FMath::Max(Support,Vertex|Down);
            const double Ground=Support+.03+Clearance-Player.pos.y*100.;
            Ankle.Z=FMath::Lerp(Ground,Ankle.Z,FMath::SmoothStep(0.,8.,Clearance));
        }
        Limb(L.Hip,L.Knee,H,Ankle,false);
        Turn(L.Ankle,Foot);
    }
    Body->GetOwner()->SetActorRelativeLocation(World(Player.pos)*100);
    Drive(*Body.Get(),Local);
    const auto Posed=Body->GetBoneSpaceTransformsView();
    for(const auto& Pair:Shared) FaceLocal[Pair.Key]=Posed[Pair.Value];
    Drive(*Face.Get(),FaceLocal,&Fight,Slot);
}
