#include "RingsideState.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace {
FString Zone(int32 Index) {
    return FString::Printf(TEXT("P%d %s"),Index/fl::ZoneCount+1,UTF8_TO_TCHAR(fl::zoneNames[Index%fl::ZoneCount]));
}

void ReportRig(FString& Data,int32 Tick,const fl::Fight& Fight,const fl::FrameCheck& Frame) {
    for(int32 Slot:{0,1}) {
        const auto Pose=Fight.displayPose(Slot);
        for(int32 Side:{0,1}) {
            const auto& Joints=Frame.joints[Slot][Side];
            const TCHAR* Suffix=Side?TEXT("r"):TEXT("l");
            auto Segment=[&](const TCHAR* Bone,const TCHAR* Child,int32 First,fl::Vec A,fl::Vec B,float Rest) {
                int32 Start=First+Side*fl::sideStride;
                Data+=FString::Printf(TEXT("%d,%d,%d,%s,%s_%s,%s_%s,%.4f,%.4f,%.4f,%.4f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n"),
                    Tick,Fight.frame,Slot+1,UTF8_TO_TCHAR(fl::athletes[Fight.player[Slot].id].name),Bone,Suffix,Child,Suffix,
                    1000*Rest,1000*fl::length(B-A),1000*fl::length(A-Pose.at[Start]),1000*fl::length(B-Pose.at[Start+1]),
                    A.x,A.y,A.z,B.x,B.y,B.z);
            };
            const auto& Arm=Joints[fl::ArmBend];
            const auto& Leg=Joints[fl::LegBend];
            Segment(TEXT("upperarm"),TEXT("lowerarm"),fl::Shoulder,Arm.origin,Arm.pivot,Arm.upperLength);
            Segment(TEXT("lowerarm"),TEXT("hand"),fl::Elbow,Arm.pivot,Arm.end,Arm.lowerLength);
            Segment(TEXT("thigh"),TEXT("calf"),fl::Hip,Leg.origin,Leg.pivot,Leg.upperLength);
            Segment(TEXT("calf"),TEXT("foot"),fl::Knee,Leg.pivot,Leg.end,Leg.lowerLength);
        }
    }
}

bool WriteReport(const fl::StudioReplay& Studio,const FString& Stem,int32 First,int32 Offset,bool StudyCloth,bool StudyRig) {
    FString Fabric=TEXT("tick,frame,slot,fighter,region,triangles,rest_cm2,mean_extension_pct,mean_compression_pct,area_above_120_pct,area_below_70_pct,peak_ratio,peak_x_m,peak_y_m,peak_z_m\n");
    FString Rig=TEXT("tick,frame,slot,fighter,bone,child,rest_mm,fitted_mm,start_error_mm,end_error_mm,start_x_m,start_y_m,start_z_m,end_x_m,end_y_m,end_z_m\n");
    FString Torso=TEXT("tick,frame,slot,fighter,layer,front_samples,back_samples,front_y_mm,back_y_mm,depth_mm,head_y_mm,pelvis_y_mm,travel_mm,phase_rad,ground_s,pin_owner,pressure,pin_samples,pin_overlaps,min_gap_mm,median_gap_mm,frame_hand,frame_target,frame_material,frame_gap_mm\n");
    FString Frames=TEXT("tick,frame,freeze,slot,side,elbow_deg,knee_deg,wrist_deg,ankle_deg,sole_mm,patch_mm,shared_vertices,alerts,folds,heel_weight,forefoot_weight,upperarm_twist_deg,forearm_twist_deg\n");
    FString Issues=TEXT("tick,frame,kind,from,to,material,measure,unit,severe,fold,regions,segments,x_m,y_m,z_m\n");
    const TCHAR* Kinds[]={TEXT("bend"),TEXT("snap"),TEXT("crossing"),TEXT("mat")};
    for(int32 Index=First-Offset;Index<=Studio.length();Index++) {
        int32 Tick=Index+Offset;
        const auto& Frame=Studio.audit.frames[Index];
        const auto& Fight=Studio.frames()[Index];
        if(!Frame.finished) return false;
        if(StudyRig) ReportRig(Rig,Tick,Fight,Frame);
        if(StudyRig) for(int32 Slot:{0,1}) for(int32 Kit:{0,1}) {
            const auto& Body=Fight.player[Slot];
            const auto& Patch=Frame.torso[Slot][Kit];
            Torso+=FString::Printf(TEXT("%d,%d,%d,%s,%s,%d,%d,"),
                Tick,Fight.frame,Slot+1,UTF8_TO_TCHAR(fl::athletes[Body.id].name),Kit?TEXT("kit"):TEXT("skin"),
                Patch.frontCount,Patch.backCount);
            if(Patch.frontCount&&Patch.backCount)
                Torso+=FString::Printf(TEXT("%.4f,%.4f,%.4f,"),1000*Patch.front.y,1000*Patch.back.y,1000*fl::length(Patch.front-Patch.back));
            else Torso+=TEXT(",,,");
            Torso+=FString::Printf(TEXT("%.4f,%.4f,%.4f,%.6f,%.6f,%d,%.4f,"),1000*Frame.head[Slot].y,
                1000*Frame.pelvis[Slot].y,1000*Fight.ribTravel(Slot,Body.pose),Body.breathPhase,
                Body.doll.active?Body.doll.ground:-1.f,Fight.pin.owner+1,Fight.pin.pressure);
            const auto& Gap=Frame.pinGap;
            if(Kit&&Slot==Fight.pin.owner&&Gap.samples)
                Torso+=FString::Printf(TEXT("%d,%d,%.4f,%.4f,"),Gap.samples,Gap.overlaps,Gap.minimum,Gap.median);
            else Torso+=TEXT(",,,,");
            if(Kit&&Slot==Fight.pin.owner&&Gap.frameZone>=0)
                Torso+=FString::Printf(TEXT("%s,%s,%s,%.4f\n"),Gap.frameHand?TEXT("R"):TEXT("L"),
                    UTF8_TO_TCHAR(fl::zoneNames[Gap.frameZone]),Gap.frameKit?TEXT("kit"):TEXT("skin"),Gap.frameGap);
            else Torso+=TEXT(",,,\n");
        }
        if(StudyCloth) for(const auto& Sample:Frame.fabric) {
            int32 Slot=Sample.region/fl::ZoneCount;
            double Scale=100/Sample.area;
            Fabric+=FString::Printf(TEXT("%d,%d,%d,%s,%s,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.6f,%.6f,%.6f,%.6f\n"),
                Tick,Fight.frame,Slot+1,UTF8_TO_TCHAR(fl::athletes[Fight.player[Slot].id].name),
                UTF8_TO_TCHAR(fl::zoneNames[Sample.region%fl::ZoneCount]),Sample.triangles,10000*Sample.area,
                Scale*Sample.extension,Scale*Sample.contraction,Scale*Sample.extended,Scale*Sample.compressed,
                Sample.peak,Sample.point.x,Sample.point.y,Sample.point.z);
        }
        int32 Count=Frame.count(false);
        for(int32 Slot:{0,1}) for(int32 Side:{0,1}) {
            const auto& Joints=Frame.joints[Slot][Side];
            const auto& Foot=Frame.feet[Slot][Side];
            Frames+=FString::Printf(TEXT("%d,%d,%d,%d,%s,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%d,%d,%.4f,%.4f,%.4f,%.4f\n"),
                Tick,Fight.frame,Fight.freeze,Slot+1,Side?TEXT("R"):TEXT("L"),Joints[0].angle,Joints[1].angle,
                Joints[2].angle,Joints[3].angle,Foot.height,Foot.travel,Foot.shared,Count,Frame.count(true)-Count,
                Frame.soleLoad[Slot][Side][0],Frame.soleLoad[Slot][Side][1],
                Joints[fl::ArmTwist].angle,Joints[fl::ForearmTwist].angle);
        }
        for(const auto& Mark:Frame.marks) {
            FString From,To;
            if(Mark.joint()) From=FString::Printf(TEXT("P%d %s %s"),Mark.first/2+1,Mark.first%2?TEXT("R"):TEXT("L"),
                                                 UTF8_TO_TCHAR(fl::hingeNames[Mark.second]));
            else {
                From=Zone(Mark.first);
                To=Mark.type==fl::Finding::Floor?TEXT("floor"):Zone(Mark.second);
            }
            const TCHAR* Material=Mark.joint()?TEXT(""):Mark.gear?(Mark.skin?TEXT("skin+kit"):TEXT("kit")):TEXT("skin");
            const TCHAR* Unit=Mark.joint()?TEXT("deg"):Mark.type==fl::Finding::Floor?TEXT("mm below"):TEXT("mm span");
            Issues+=FString::Printf(TEXT("%d,%d,%s,%s,%s,%s,%.4f,%s,%d,%d,%d,%d,%.6f,%.6f,%.6f\n"),
                Tick,Fight.frame,Kinds[int32(Mark.type)],*From,*To,Material,Mark.measure,Unit,int32(Mark.severe()),
                int32(Mark.clothFold()),Mark.regions,Mark.lines,Mark.point.x,Mark.point.y,Mark.point.z);
        }
    }
    auto Save=[](const FString& Data,const FString& Name) {
        return FFileHelper::SaveStringToFile(Data,*Name,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
                                             &IFileManager::Get(),FILEWRITE_NoReplaceExisting);
    };
    return (!StudyCloth||Save(Fabric,Stem+TEXT(".fabric.csv")))&&
           (!StudyRig||(Save(Rig,Stem+TEXT(".rig.csv"))&&Save(Torso,Stem+TEXT(".torso.csv"))))&&
           Save(Issues,Stem+TEXT(".issues.csv"))&&Save(Frames,Stem+TEXT(".frames.csv"));
}
}

bool FRingsideState::InspectOne(const FTransform& Stage,const FString& Path,const FString& Stem,
                                int32 First,int32 Last,bool Resimulate,bool StudyCloth,bool StudyRig,bool GarmentPoses) {
    if(!Captures.Load(Session,Path,"Batch")) return false;
    if(Resimulate) Session.command(fl::Menu::Compare);
    auto& Studio=Session.game.studio;
    if(First<0) First=0;
    if(Last<0) Last=Studio.length();
    if(First<0||Last<First||Last>Studio.length()) return false;
    const int32 Offset=FMath::Max(0,First-1);
    if(Offset||Last<Studio.length()) {
        auto& Poses=Studio.original?Studio.recorded:Studio.preview;
        Poses.resize(Last+1);
        Poses.erase(Poses.begin(),Poses.begin()+Offset);
        Studio.inputs.resize(Last-Offset);
        Studio.position=0;
        Studio.refresh();
    }
    TUniquePtr<FArchive> Garment;
    if(GarmentPoses) {
        Garment.Reset(IFileManager::Get().CreateFileWriter(*(Stem+TEXT(".garment")),FILEWRITE_NoReplaceExisting));
        if(!Garment) return false;
        uint32 Version=1;
        *Garment<<Version;
    }
    double Start=FPlatformTime::Seconds();
    while(Studio.audit.complete<=Studio.length()) {
        if(FPlatformTime::Seconds()-Start>90||Studio.audit.unavailable) return false;
        if(!Inspect(Stage,Garment.Get(),First,StudyRig)) FPlatformProcess::SleepNoStats(.0005f);
    }
    if(Garment&&!Garment->Close()) return false;
    if(Studio.audit.unavailable||!WriteReport(Studio,Stem,First,Offset,StudyCloth,StudyRig)) return false;
    UE_LOG(LogTemp,Display,TEXT("Inspected %s, %d ticks in %.3f s"),*FPaths::GetCleanFilename(Path),Studio.audit.complete,FPlatformTime::Seconds()-Start);
    return true;
}

bool FRingsideState::InspectBatch(const FTransform& Stage) {
    FString Directory=FPaths::ProjectSavedDir()/TEXT("Captures");
    TArray<FString> Names;
    IFileManager::Get().FindFiles(Names,*(Directory/TEXT("*.cmb")),true,false);
    Names.Sort();
    const bool Resimulate=FParse::Param(FCommandLine::Get(),TEXT("Resimulate"));
    const bool StudyCloth=FParse::Param(FCommandLine::Get(),TEXT("StudyCloth"));
    const bool StudyRig=FParse::Param(FCommandLine::Get(),TEXT("StudyRig"));
    const bool GarmentPoses=FParse::Param(FCommandLine::Get(),TEXT("GarmentPoses"));
    int32 First=-1,Last=-1;
    FParse::Value(FCommandLine::Get(),TEXT("InspectFirst="),First);
    FParse::Value(FCommandLine::Get(),TEXT("InspectLast="),Last);
    for(const auto& Name:Names) {
        FString Path=Directory/Name;
        FString Stem=Directory/FPaths::GetBaseFilename(Name);
        if(!InspectOne(Stage,Path,Stem,First,Last,Resimulate,StudyCloth,StudyRig,GarmentPoses)) return false;
    }
    return !Names.IsEmpty();
}

bool FRingsideState::PollInspectDaemon(const FTransform& Stage) {
    if(IFileManager::Get().FileExists(*(DaemonDir/TEXT("stop")))) return false;
    if(DaemonIdleSeconds>0&&FPlatformTime::Seconds()-DaemonLastActive>DaemonIdleSeconds) {
        UE_LOG(LogTemp,Display,TEXT("InspectDaemon idle timeout reached (%.0fs), exiting."),DaemonIdleSeconds);
        return false;
    }
    FString ReqDir=DaemonDir/TEXT("requests");
    TArray<FString> Names;
    IFileManager::Get().FindFiles(Names,*(ReqDir/TEXT("*.req")),true,false);
    if(Names.IsEmpty()) {
        FPlatformProcess::SleepNoStats(.025f);
        return true;
    }
    Names.Sort();
    FString ReqPath=ReqDir/Names[0];
    TArray<FString> Lines;
    bool Loaded=FFileHelper::LoadFileToStringArray(Lines,*ReqPath);
    IFileManager::Get().Delete(*ReqPath,false,true,true);
    if(!Loaded) return true;

    FString JobId=FPaths::GetBaseFilename(Names[0]);
    bool Resimulate=false,StudyCloth=false,StudyRig=false,GarmentPoses=false;
    int32 First=-1,Last=-1;
    TArray<TPair<FString,FString>> Items;
    for(const FString& Line:Lines) {
        FString Key,Val;
        if(!Line.Split(TEXT("="),&Key,&Val)) continue;
        if(Key==TEXT("id")) JobId=Val;
        else if(Key==TEXT("resimulate")) Resimulate=FCString::Atoi(*Val)!=0;
        else if(Key==TEXT("study_cloth")) StudyCloth=FCString::Atoi(*Val)!=0;
        else if(Key==TEXT("study_rig")) StudyRig=FCString::Atoi(*Val)!=0;
        else if(Key==TEXT("garment_poses")) GarmentPoses=FCString::Atoi(*Val)!=0;
        else if(Key==TEXT("first")) First=FCString::Atoi(*Val);
        else if(Key==TEXT("last")) Last=FCString::Atoi(*Val);
        else if(Key==TEXT("item")) {
            FString Cmb,Stem;
            if(Val.Split(TEXT("\t"),&Cmb,&Stem)) Items.Add({Cmb,Stem});
        }
    }
    double Start=FPlatformTime::Seconds();
    bool Ok=!Items.IsEmpty();
    for(const auto& Item:Items) {
        if(!InspectOne(Stage,Item.Key,Item.Value,First,Last,Resimulate,StudyCloth,StudyRig,GarmentPoses)) {
            Ok=false;
            break;
        }
    }
    double Duration=FPlatformTime::Seconds()-Start;
    FString ResDir=DaemonDir/TEXT("responses");
    FString TmpPath=ResDir/(JobId+TEXT(".tmp"));
    FString DonePath=ResDir/(JobId+TEXT(".done"));
    FString Reply=Ok?FString::Printf(TEXT("OK %d %.3f\n"),Items.Num(),Duration)
                    :FString::Printf(TEXT("ERR inspect failed after %.3f s\n"),Duration);
    FFileHelper::SaveStringToFile(Reply,*TmpPath,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    IFileManager::Get().Move(*DonePath,*TmpPath,true,true);
    DaemonLastActive=FPlatformTime::Seconds();
    return true;
}
