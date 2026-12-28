#include "Ringside.h"
#include "CombatDrill.h"
#include "FighterExpression.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "ImageUtils.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "RingsideState.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "UnrealClient.h"
#if PLATFORM_MAC
#include <CoreFoundation/CoreFoundation.h>
#endif

ARingsideMode::ARingsideMode() {
    DefaultPawnClass=ARingsideArena::StaticClass();
    HUDClass=ARingsideHUD::StaticClass();
}

ARingsideArena::ARingsideArena() {
    PrimaryActorTick.bCanEverTick=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Arena")));
    Audio=CreateDefaultSubobject<UFightAudio>(TEXT("FightAudio"));
    Camera=CreateDefaultSubobject<UCameraComponent>(TEXT("RingsideCamera"));
    Camera->SetupAttachment(RootComponent);
    Camera->bConstrainAspectRatio=false;
    Camera->SetFieldOfView(66.f);
    auto& Grade=Camera->PostProcessSettings;
    Grade.bOverride_VignetteIntensity=true;
    Grade.VignetteIntensity=.34f;
    Grade.bOverride_AmbientOcclusionIntensity=true;
    Grade.AmbientOcclusionIntensity=.88f;
    Grade.bOverride_AmbientOcclusionRadiusInWS=true;
    Grade.AmbientOcclusionRadiusInWS=true;
    Grade.bOverride_AmbientOcclusionRadius=true;
    Grade.AmbientOcclusionRadius=26.f;
    Grade.bOverride_BloomIntensity=true;
    Grade.BloomIntensity=.14f;
    Grade.bOverride_BloomThreshold=true;
    Grade.BloomThreshold=1.35f;
    auto Surface=[this](const TCHAR* Name) {
        auto* Mesh=CreateDefaultSubobject<UProceduralMeshComponent>(FName(Name));
        Mesh->SetupAttachment(RootComponent);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCanEverAffectNavigation(false);
        return Mesh;
    };
    Backdrop=Surface(TEXT("Backdrop"));
    Marks=Surface(TEXT("ContactMarks"));
    Backdrop->SetCastShadow(false);
    Marks->SetCastShadow(false);
    Mat=Surface(TEXT("TrainingMat"));
    auto* Key=CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Key"));
    Key->SetupAttachment(RootComponent);
    Key->SetMobility(EComponentMobility::Movable);
    Key->SetRelativeRotation(FRotator(-28,59,0));
    Key->SetLightColor(FLinearColor(1,.82f,.63f));
    Key->SetIntensity(4.6f);
    Key->SetLightSourceAngle(2.2f);
    Key->SetDynamicShadowDistanceMovableLight(1540.f);
    Key->SetDynamicShadowCascades(3);
    Key->SetShadowBias(.32f);
    Key->SetCastDeepShadow(true);
    Key->SetLightingChannels(true,true,false);
    Key->ContactShadowLengthInWS=true;
    Key->ContactShadowLength=6.f;
    auto* Sky=CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
    Sky->SetupAttachment(RootComponent);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->SetRelativeLocation(FVector(0,0,200));
    Sky->SkyDistanceThreshold=350.f;
    Sky->SetIntensity(.28f);
    auto Panel=[this](const TCHAR* Name,FVector Position,FLinearColor Color,float Lux) {
        auto* Lamp=CreateDefaultSubobject<URectLightComponent>(FName(Name));
        Lamp->SetupAttachment(RootComponent);
        Lamp->SetMobility(EComponentMobility::Movable);
        const FVector Aim=FVector(0,0,145)-Position;
        Lamp->SetRelativeLocationAndRotation(Position,Aim.Rotation());
        Lamp->SetSourceWidth(480);
        Lamp->SetSourceHeight(230);
        Lamp->SetAttenuationRadius(1800);
        Lamp->SetLightColor(Color);
        Lamp->SetIntensityUnits(ELightUnits::Candelas);
        Lamp->SetIntensity(Lux*Aim.SizeSquared()*.0001);
        Lamp->SetSpecularScale(.30f);
        Lamp->SetCastShadows(false);
    };
    Panel(TEXT("WindowLeft"),FVector(-380,-510,285),FLinearColor(.88f,.94f,1),.85f);
    Panel(TEXT("WindowRight"),FVector(-375,520,260),FLinearColor(.69f,.84f,1),2.05f);
    Panel(TEXT("Rim"),FVector(425,120,310),FLinearColor(1,.79f,.57f),3.15f);
    Panel(TEXT("MatBounce"),FVector(-240,0,-190),FLinearColor(.78f,.9f,1),.48f);

    auto* DojoStageLights=CreateDefaultSubobject<USceneComponent>(TEXT("DojoStageLights"));
    DojoStageLights->SetupAttachment(RootComponent);
    auto LanternLight=[this,DojoStageLights](const TCHAR* Name,FVector Position,FLinearColor Color,float Candelas,float Radius) {
        auto* Light=CreateDefaultSubobject<UPointLightComponent>(FName(Name));
        Light->SetupAttachment(DojoStageLights);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetRelativeLocation(Position);
        Light->SetLightColor(Color);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetIntensity(Candelas);
        Light->SetAttenuationRadius(Radius);
        Light->SetSourceRadius(16.f);
        Light->SetSpecularScale(.45f);
        Light->SetCastShadows(false);
    };
    const FLinearColor WarmAmber(1.f,.64f,.28f);
    const FLinearColor SoftGold(1.f,.76f,.44f);
    const FLinearColor CoolMoon(.48f,.68f,.96f);
    LanternLight(TEXT("AndonKamizaL"),FVector(945,-545,126),WarmAmber,24.f,980.f);
    LanternLight(TEXT("AndonKamizaR"),FVector(945, 545,126),WarmAmber,24.f,980.f);
    LanternLight(TEXT("KamizaAccent"),FVector(960,0,340),SoftGold,18.f,950.f);
    LanternLight(TEXT("HangBackL"),FVector(825,-720,415),WarmAmber,18.f,1050.f);
    LanternLight(TEXT("HangBackR"),FVector(825, 720,415),WarmAmber,18.f,1050.f);
    LanternLight(TEXT("AndonEntryL"),FVector(-945,-545,126),WarmAmber,18.f,900.f);
    LanternLight(TEXT("AndonEntryR"),FVector(-945, 545,126),WarmAmber,18.f,900.f);
    LanternLight(TEXT("MoonBayL"),FVector(0,-1220,260),CoolMoon,22.f,1200.f);
    LanternLight(TEXT("MoonBayR"),FVector(0, 1220,260),CoolMoon,22.f,1200.f);
    LanternLight(TEXT("ClerestoryFill"),FVector(0,0,655),CoolMoon,20.f,1450.f);

    auto* Fog=CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("DojoAtmosphere"));
    Fog->SetupAttachment(DojoStageLights);
    Fog->SetRelativeLocation(FVector(0,0,40));
    Fog->SetFogDensity(.00016f);
    Fog->SetFogHeightFalloff(.12f);
    Fog->SetFogInscatteringColor(FLinearColor(.065f,.095f,.145f));
    Fog->SetStartDistance(980.f);
    Fog->SetFogMaxOpacity(.48f);
}

void ARingsideArena::BeginPlay() {
    Super::BeginPlay();
    auto State=MakeShared<FRingsideState>();
    auto& Session=State->Session;
    const bool Harbor=FParse::Param(FCommandLine::Get(),TEXT("FightHarbor"));
    auto* CanvasMat=LoadObject<UMaterialInterface>(nullptr,Harbor?
        TEXT("/Game/Arena/M_Ring.M_Ring"):TEXT("/Game/Arena/M_Tatami.M_Tatami"));
    if(!CanvasMat) return;
    Mat->SetMaterial(0,CanvasMat);
    State->Hud.names[0]="Grappler";
    State->Hud.names[1]="Striker";
#if PLATFORM_MAC
    char Release[64]{};
    CFTypeRef Stamp=CFBundleGetValueForInfoDictionaryKey(CFBundleGetMainBundle(),CFSTR("CombateBuild"));
    if(Stamp&&CFGetTypeID(Stamp)==CFStringGetTypeID()&&
       CFStringGetCString(static_cast<CFStringRef>(Stamp),Release,sizeof Release,kCFStringEncodingUTF8)) State->Hud.version=Release;
#endif
    for(int32 Index=0;Index<2;++Index) {
        const FString Name=UTF8_TO_TCHAR(fl::athletes[Index].name);
        const FString Path=FPaths::Combine(FPaths::ProjectContentDir(),TEXT("CombatData"),Name+TEXT(".rig"));
        TArray<uint8> Bytes;
        if(!FFileHelper::LoadFileToArray(Bytes,*Path)||Bytes.Num()!=sizeof(fl::Rig)) {
            UE_LOG(LogTemp,Error,TEXT("Missing combat measurements %s"),*Path);
            return;
        }
        FMemory::Memcpy(&Session.rigs[Index],Bytes.GetData(),sizeof(fl::Rig));
        auto& Soles=State->Skeleton[Index].Soles;
        const FString SolePath=FPaths::ChangeExtension(Path,TEXT("sole"));
        if(!FFileHelper::LoadFileToArray(Bytes,*SolePath)||Bytes.Num()!=sizeof(Soles)) {
            UE_LOG(LogTemp,Error,TEXT("Missing MetaHuman foot measurements %s"),*SolePath);
            return;
        }
        FMemory::Memcpy(Soles,Bytes.GetData(),sizeof(Soles));
        for(const auto& Foot:Soles) for(const auto& Point:Foot) {
            if(Point.ContainsNaN()||Point.SizeSquared()>1600) {
                UE_LOG(LogTemp,Error,TEXT("Invalid MetaHuman foot measurements %s"),*SolePath);
                return;
            }
        }
        const FString Blueprint=FString::Printf(TEXT("/Game/MetaHumans/%s/BP_%s.BP_%s_C"),*Name,*Name,*Name);
        UClass* Class=LoadClass<AActor>(nullptr,*Blueprint);
        for(int32 Body:{Index,Index+2}) {
            FActorSpawnParameters Params;
            Params.Owner=this;
            Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            auto& Actor=Fighters[Body];
            Actor=Class?GetWorld()->SpawnActor<AActor>(Class,FTransform::Identity,Params):nullptr;
            if(Actor) Actor->AttachToComponent(RootComponent,FAttachmentTransformRules::SnapToTargetNotIncludingScale);
            auto& Skeleton=State->Skeleton[Body];
            if(!Actor||!Skeleton.Initialize(*Actor,Name,Body==Index?0:Index+1)) {
                UE_LOG(LogTemp,Error,TEXT("Could not initialize MetaHuman %s"),*Blueprint);
                return;
            }
            if(Body!=Index) FMemory::Memcpy(Skeleton.Soles,Soles,sizeof(Soles));
        }
    }
    auto* Background=LoadObject<UMaterialInterface>(nullptr,Harbor?
        TEXT("/Game/Arena/M_Harbor.M_Harbor"):TEXT("/Game/Arena/M_Dojo.M_Dojo"));
    auto* Pigment=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Arena/M_Marks.M_Marks"));
    auto* Mist=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Arena/M_Spray.M_Spray"));
    if(!Background||!Pigment||!Mist) return;
    Marks->SetMaterial(0,Pigment);
    Marks->SetMaterial(1,Mist);
    if(Harbor) {
        if(auto* StageLights=Cast<USceneComponent>(GetDefaultSubobjectByName(TEXT("DojoStageLights"))))
            StageLights->SetVisibility(false,true);
        Backdrop->SetMaterial(0,Background);
        const FColor White(255,255,255,202);
        Mat->CreateMeshSection(0,{{-600,-600,0},{-600,600,0},{600,600,0},{600,-600,0}},{0,1,2,0,2,3},
            {FVector::UpVector,FVector::UpVector,FVector::UpVector,FVector::UpVector},{{0,1},{1,1},{1,0},{0,0}},
            {White,White,White,White},{},false);
        BuildHarbor(*Backdrop);
    } else {
        auto* Wood=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Arena/M_DojoWood.M_DojoWood"));
        auto* Glow=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Arena/M_DojoGlow.M_DojoGlow"));
        auto* Metal=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Arena/M_DojoMetal.M_DojoMetal"));
        auto* SkyMat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Arena/M_DojoSky.M_DojoSky"));
        auto* Rays=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Arena/M_DojoRays.M_DojoRays"));
        if(!Wood||!Glow||!Metal||!SkyMat||!Rays) {
            UE_LOG(LogTemp,Error,TEXT("Missing upgraded Dojo stage materials under /Game/Arena"));
            return;
        }
        Backdrop->SetMaterial(0,Wood);
        Backdrop->SetMaterial(1,Background);
        Backdrop->SetMaterial(2,Glow);
        Backdrop->SetMaterial(3,Metal);
        Backdrop->SetMaterial(4,SkyMat);
        Backdrop->SetMaterial(5,Rays);
        State->Floor.Build(*Mat);
        BuildDojo(*Backdrop);
    }
    Session.game.boot(Session.rigs);
    Overlay=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Arena/M_Overlay.M_Overlay"));
    Clay=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Arena/M_Clay.M_Clay"));
    TArray<uint8> Metrics,Faces;
    if(FFileHelper::LoadFileToArray(Faces,*FPaths::Combine(FPaths::ProjectContentDir(),TEXT("CombatData/portraits.bin")))) Portraits=FImageUtils::ImportBufferAsTexture2D(Faces);
    if(!Portraits) UE_LOG(LogTemp,Error,TEXT("Combate fighter portraits unavailable"));
    auto& Glyphs=State->Display.ui.glyphs;
    if(!Overlay||!Clay||!FFileHelper::LoadFileToArray(Metrics,*FPaths::Combine(FPaths::ProjectContentDir(),TEXT("CombatData/type.bin")))||Metrics.Num()!=sizeof(Glyphs)) {
        UE_LOG(LogTemp,Error,TEXT("Combate training materials or font metrics unavailable"));
        return;
    }
    FMemory::Memcpy(Glyphs,Metrics.GetData(),sizeof(Glyphs));
#if WITH_EDITOR
    if(!GIsEditor&&FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
        FParse::Value(FCommandLine::Get(),TEXT("FightFit="),State->FitFolder);
    if(!GIsEditor&&FParse::Param(FCommandLine::Get(),TEXT("FightMeasure"))) State->MeasureContacts(GetActorTransform());
#endif
    int32 Study=0;
    FString DrillName;
    if(FParse::Value(FCommandLine::Get(),TEXT("FightDrill="),DrillName)) {
        const auto* Drill=fl::findDrill(TCHAR_TO_UTF8(*DrillName));
        int32 Fighter=FParse::Param(FCommandLine::Get(),TEXT("FightSwap"))?1:0;
        if(!Drill||(Drill->grapplerOnly&&Fighter)) {
            UE_LOG(LogTemp,Error,TEXT("Cannot run FightDrill %s for fighter %d"),*DrillName,Fighter+1);
            FPlatformMisc::RequestExitWithStatus(false,1);
            return;
        }
        int32 Slot=FParse::Param(FCommandLine::Get(),TEXT("FightP2"))?1:0;
        Session.rehearse(*Drill,Fighter,Slot,FParse::Param(FCommandLine::Get(),TEXT("FightLoop")),
                         FParse::Param(FCommandLine::Get(),TEXT("FightMirror")));
        State->DrillWarmup=fl::ticksPerSecond;
        UE_LOG(LogTemp,Display,TEXT("Drill %s, Fighter %d in P%d, %.2f m, %d ticks"),
            *DrillName,Fighter+1,Slot+1,Drill->gap,Drill->duration);
    } else if(FParse::Value(FCommandLine::Get(),TEXT("FightStudy="),Study)&&Study>0&&Study<fl::MoveCount) {
        if(FParse::Param(FCommandLine::Get(),TEXT("FightSwap"))) Session.command(fl::Menu::Swap);
        if(FParse::Param(FCommandLine::Get(),TEXT("FightGuard"))) Session.command(fl::Menu::Dummy);
        Session.command(fl::studyCommands[Study]);
        float Gap=0;
        if(FParse::Value(FCommandLine::Get(),TEXT("FightGap="),Gap)&&Gap>=.61f&&Gap<=2.5f) {
            Session.game.studySpacing=Gap;
            Session.command(fl::Menu::Reset);
        }
    }
    FString Script;
    auto& Reel=State->Reel;
    bool Frames=FParse::Value(FCommandLine::Get(),TEXT("FightFrames="),Reel.Folder);
    if(Frames&&FParse::Value(FCommandLine::Get(),TEXT("FightClips="),Script)) {
        TArray<FString> Lines;
        FFileHelper::LoadFileToStringArray(Lines,*Script);
        for(const FString& Line:Lines) {
            TArray<FString> Part;
            if(Line.ParseIntoArrayWS(Part)<4||Part[3].Len()%8) continue;
            bool Valid=!Part[0].IsEmpty()&&!Part[3].IsEmpty();
            for(TCHAR C:Part[0]) if(!FChar::IsAlnum(C)&&C!='-'&&C!='_') Valid=false;
            for(TCHAR C:Part[3]) if(!FChar::IsHexDigit(C)) Valid=false;
            if(!Valid) continue;
            FClipTake Take;
            Take.Name=Part[0];
            if(Part[1]==TEXT("1")||Part[1]==TEXT("10")) Take.Lineup={1,0};
            else if(Part[1]==TEXT("00")) Take.Lineup={0,0};
            else if(Part[1]==TEXT("11")) Take.Lineup={1,1};
            else if(Part[1]!=TEXT("0")&&Part[1]!=TEXT("01")) continue;
            Take.Gap=FCString::Atof(*Part[2]);
            if(!(Take.Gap>=.61f&&Take.Gap<=3.02f)) continue;
            for(int32 Index=0;Index<Part[3].Len();Index+=4) Take.Keys.Add(uint16(FParse::HexNumber(*Part[3].Mid(Index,4))));
            Reel.Takes.Add(MoveTemp(Take));
        }
        if(Reel.Takes.Num()!=Lines.Num()||Reel.Takes.IsEmpty()) {
            UE_LOG(LogTemp,Error,TEXT("Invalid FightClips script %s"),*Script);
            FPlatformMisc::RequestExitWithStatus(false,1);
            return;
        }
        Reel.Frame=-FClipReel::Warm-FClipReel::Hold;
    }
    Session.game.frontEnd=true;
    if(!Session.rehearsing()&&Session.game.study==fl::Idle&&!State->Reel.Takes.Num()&&!FParse::Param(FCommandLine::Get(),TEXT("FightMeasure"))) {
        if(FParse::Param(FCommandLine::Get(),TEXT("FightStudio"))) {
            Session.command(fl::Menu::Studio);
            int32 Scene=1,Position=0;
            if(FParse::Value(FCommandLine::Get(),TEXT("StudioScene="),Scene)&&Scene>1&&Scene<int32(std::size(fl::StudioReplay::scenes)))
                Session.command(fl::Menu::Scene,Scene-1);
            if(FParse::Value(FCommandLine::Get(),TEXT("StudioTick="),Position))
                Session.command(fl::Menu::Timeline,Position);
        } else Session.command(fl::Menu::Title);
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ReviewExchange"))) {
        if(State->Captures.Load(Session,FPaths::ProjectSavedDir()/TEXT("Review.cmb"),"Combat Lab")) {
            int32 Tick=0;
            if(FParse::Value(FCommandLine::Get(),TEXT("ReviewTick="),Tick)) Session.command(fl::Menu::Timeline,Tick);
            if(FParse::Param(FCommandLine::Get(),TEXT("Resimulate"))) Session.command(fl::Menu::Compare);
            if(FParse::Param(FCommandLine::Get(),TEXT("FightLoop"))&&!Session.game.studio.running)
                Session.command(fl::Menu::Accept);
            const auto& Take=Session.game.studio;
            UE_LOG(LogTemp,Display,TEXT("Review exchange tick %d/%d, original %d"),Take.position,Take.length(),int(Take.original));
        }
    } else if(FParse::Param(FCommandLine::Get(),TEXT("ReviewCapture"))) State->Captures.Open(Session);
    State->LoadControls();
    FString Rival;
    FParse::Value(FCommandLine::Get(),TEXT("OnlinePort="),State->Link.Port);
    FParse::Value(FCommandLine::Get(),TEXT("OnlineFighter="),Session.game.online.fighter);
    Session.game.online.fighter=FMath::Clamp(Session.game.online.fighter,0,1);
    GConfig->GetString(TEXT("Online"),TEXT("Rooms"),State->Link.Rooms,GGameIni);
    FParse::Value(FCommandLine::Get(),TEXT("OnlineRooms="),State->Link.Rooms);
    Session.game.online.rooms=!State->Link.Rooms.IsEmpty();
    State->Link.Bot=FParse::Param(FCommandLine::Get(),TEXT("OnlineBot"));
    if(FParse::Param(FCommandLine::Get(),TEXT("OnlineHost"))) {
        State->Dispatch(fl::Menu::Online);
        State->Dispatch(fl::Menu::Host);
    } else if(FParse::Value(FCommandLine::Get(),TEXT("OnlineJoin="),Rival)) {
        State->Dispatch(fl::Menu::Online);
        Session.game.online.address=TCHAR_TO_UTF8(*Rival);
        State->Dispatch(fl::Menu::Join);
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("StudioInspect"))&&Session.game.panel==fl::Studio&&!Session.game.studio.inspecting)
        Session.command(fl::Menu::Inspect);
    if(Frames) {
        if(Reel.Takes.IsEmpty()) {
            bool Review=Session.game.panel==fl::Studio;
            const auto* Drill=fl::findDrill(TCHAR_TO_UTF8(*DrillName));
            int32 Duration=Review?Session.game.studio.length():Drill?Drill->duration:0;
            Reel.Last=Duration;
            bool HasFirst=FParse::Value(FCommandLine::Get(),TEXT("FirstTick="),Reel.First);
            bool HasLast=FParse::Value(FCommandLine::Get(),TEXT("LastTick="),Reel.Last);
            FString ListStr;
            if(FParse::Value(FCommandLine::Get(),TEXT("FrameList="),ListStr,false)) {
                ListStr.ReplaceInline(TEXT(","),TEXT("-"));
                TArray<FString> Parts;
                ListStr.ParseIntoArray(Parts,TEXT("-"),true);
                int32 MinTick=Duration,MaxTick=0;
                for(const FString& Tok:Parts) {
                    int32 Tick=FCString::Atoi(*Tok);
                    if(Tick<0||Tick>Duration) {
                        UE_LOG(LogTemp,Error,TEXT("Invalid FrameList tick %d for %d ticks"),Tick,Duration);
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                    Reel.Sparse.Add(Tick);
                    MinTick=FMath::Min(MinTick,Tick);
                    MaxTick=FMath::Max(MaxTick,Tick);
                }
                if(!Reel.Sparse.IsEmpty()) {
                    if(!HasFirst) Reel.First=MinTick;
                    if(!HasLast) Reel.Last=MaxTick;
                }
            }
            if(Duration<=0||Reel.First<0||Reel.Last<Reel.First||Reel.Last>Duration) {
                UE_LOG(LogTemp,Error,TEXT("Invalid frame range %d to %d for %d ticks"),Reel.First,Reel.Last,Duration);
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            Reel.Frame=-FClipReel::Warm;
            if(Review) {
                Session.game.studio.inspecting=false;
                Session.command(fl::Menu::Timeline,0);
            }
        }
        FApp::SetFixedDeltaTime(1./fl::ticksPerSecond);
        FApp::SetUseFixedTimeStep(true);
    }
    if(Session.game.study!=fl::Idle||Session.rehearsing()||Reel.Window()) {
        float Degrees=0;
        if(FParse::Value(FCommandLine::Get(),TEXT("FightOrbit="),Degrees)) {
            Session.game.view.focus=1;
            auto& View=Session.game.view;
            View.azimuth=FMath::DegreesToRadians(Degrees);
            float Value=0;
            if(FParse::Value(FCommandLine::Get(),TEXT("FightTilt="),Value))
                View.elevation=FMath::Clamp(FMath::DegreesToRadians(Value),-.82f,1.32f);
            if(FParse::Value(FCommandLine::Get(),TEXT("FightRange="),Value))
                View.range=FMath::Clamp(Value,.32f,2.6f);
            if(FParse::Value(FCommandLine::Get(),TEXT("FightLift="),Value))
                View.offset=FMath::Clamp(Value,-1.3f,.57f);
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("FightStop"))) {
            Session.command(fl::Menu::Catch);
            State->Capture=FParse::Param(FCommandLine::Get(),TEXT("FightCapture"));
        }
    }
    FParse::Value(FCommandLine::Get(),TEXT("InspectDaemon="),State->DaemonDir);
    FParse::Value(FCommandLine::Get(),TEXT("DaemonIdle="),State->DaemonIdleSeconds);
    Match=State;
    IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddUObject(this,&ARingsideArena::ConnectionChanged);
    Audio->Start();
    Present(0,true);
}

static constexpr float BackgroundLimit=8.f;

void FRingsideState::SuspendDisplay() {
    if(DrawingSuspended||!GEngine||!FViewport::IsGameRenderingEnabled()) return;
    Blur();
    ForegroundLimit=GEngine->GetMaxFPS();
    if(ForegroundLimit<=0||ForegroundLimit>BackgroundLimit) GEngine->SetMaxFPS(BackgroundLimit);
    FViewport::SetGameRenderingEnabled(false);
    DrawingSuspended=true;
}

void FRingsideState::ResumeDisplay() {
    if(!DrawingSuspended) return;
    if(GEngine&&GEngine->GetMaxFPS()==BackgroundLimit) GEngine->SetMaxFPS(ForegroundLimit);
    FViewport::SetGameRenderingEnabled(true);
    DrawingSuspended=false;
    PoseHistory={};
    Dirty=true;
}

void ARingsideArena::EndPlay(const EEndPlayReason::Type Reason) {
    if(Match) Match->ResumeDisplay();
    IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().RemoveAll(this);
    Audio->Stop();
    for(auto& Fighter:Fighters) if(IsValid(Fighter)) Fighter->Destroy();
    Match.Reset();
    Super::EndPlay(Reason);
}

void ARingsideArena::Tick(float DeltaSeconds) {
    Super::Tick(DeltaSeconds);
    auto* Player=Cast<APlayerController>(GetController());
    if(!Player||!Match) return;
    auto& State=*Match;
#if WITH_EDITOR
    if(!State.FitFolder.IsEmpty()) {
        State.MeasureMovement(GetActorTransform());
        return;
    }
#endif
    if(!State.Ready) {
        DeltaSeconds=0;
        Player->bShowMouseCursor=true;
        Player->SetInputMode(FInputModeGameAndUI().SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock).SetHideCursorDuringCapture(false));
        State.Ready=true;
        if(!State.DaemonDir.IsEmpty()&&FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))&&
           FParse::Param(FCommandLine::Get(),TEXT("IsolatedCaptures"))) {
            State.DaemonLastActive=FPlatformTime::Seconds();
            FString ReadyInfo=FString::Printf(TEXT("pid=%u\n"),FPlatformProcess::GetCurrentProcessId());
            FFileHelper::SaveStringToFile(ReadyInfo,*(State.DaemonDir/TEXT("ready")),
                                          FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
            UE_LOG(LogTemp,Display,TEXT("InspectDaemon ready at %s"),*State.DaemonDir);
            return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("InspectBatch"))&&
           FParse::Param(FCommandLine::Get(),TEXT("IsolatedCaptures"))&&
           (FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))||State.Reel.Window())) {
            bool Ok=State.InspectBatch(GetActorTransform());
            if(!Ok||!State.Reel.Window()) {
                FPlatformMisc::RequestExitWithStatus(false,Ok?0:1);
                return;
            }
            // Single-pass inspect + frames: restore Review.cmb so Film() renders the requested keyframes next.
            if(!State.Captures.Load(State.Session,FPaths::ProjectSavedDir()/TEXT("Review.cmb"),"Combat Lab")) {
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("Resimulate"))) State.Session.command(fl::Menu::Compare);
            State.Session.game.studio.inspecting=false;
            State.Session.command(fl::Menu::Timeline,0);
        }
    }
    if(!State.DaemonDir.IsEmpty()) {
        if(!State.PollInspectDaemon(GetActorTransform())) FPlatformMisc::RequestExit(false);
        return;
    }
    if(State.Reel.Takes.Num()||State.Reel.Window()) {
        Film();
        return;
    }
#if !WITH_EDITOR
    if(!FApp::IsUnattended()&&!State.Capture) {
        if(FApp::HasFocus()) {
            State.WasForeground=true;
            if(State.DrawingSuspended) {
                State.ResumeDisplay();
                DeltaSeconds=0;
            }
        } else if(State.WasForeground&&!State.Link.Active()) {
            State.SuspendDisplay();
            return;
        }
    }
#endif
    auto& Session=State.Session;
    auto& Game=Session.game;
    Game.seatPads();
    State.Pointer(GetWorld()->GetGameViewport());
    if(Session.rehearsing()&&State.DrillWarmup>0) {
        --State.DrillWarmup;
        Present(DeltaSeconds,State.Dirty);
        State.Dirty=false;
        return;
    }
    if(DeltaSeconds>.25f&&Session.game.training()&&!Session.game.recording&&Session.game.dummy==fl::Manual&&
       (Session.game.study!=fl::Idle||Session.game.fight.frame<3)) DeltaSeconds=0;
    int Steps=State.Link.Active()?State.Link.Tick(Session,DeltaSeconds,Game.input(0)):
        Session.advance(DeltaSeconds,Game.input(0),Game.input(1));
    if(Steps&&Session.rehearsing()&&Session.game.panel==fl::Stepping) {
        const auto& Fight=Session.game.fight;
        UE_LOG(LogTemp,Display,TEXT("Drill paused at tick %d, frame %d, events %d, health %.3f / %.3f"),
            Session.game.available,Fight.frame,Fight.serial,Fight.player[0].vitality,Fight.player[1].vitality);
    }
    Audio->SetQuiet(!fl::soundEnabled(Session.game));
    for(auto Cue:Session.sounds) Audio->PlayCue(Cue);
    Session.sounds.clear();
    Present(DeltaSeconds,Steps||State.Dirty,Steps);
    State.Dirty=false;
    if(State.Capture&&Session.game.panel==fl::Stepping) {
        State.Capture=false;
        FScreenshotRequest::RequestScreenshot(TEXT("FightClub-Impact"),false,true);
    }
}

void ARingsideArena::Film() {
    auto& State=*Match;
    auto& Reel=State.Reel;
    auto& Fight=State.Session.game.fight;
    if(FScreenshotRequest::IsScreenshotRequested()) return;
    if(Reel.Window()) {
        if(Reel.Frame>Reel.Last) {
            if(Reel.Frame++==Reel.Last+6) FPlatformMisc::RequestExit(false);
            return;
        }
        auto& Session=State.Session;
        if(Reel.Frame>0) {
            if(Session.game.panel==fl::Studio) Session.command(fl::Menu::Timeline,Reel.Frame);
            else {
                Session.advance(1./fl::ticksPerSecond,0,0);
                Session.sounds.clear();
                if(Session.game.available!=Reel.Frame) {
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
            }
        }
        Present(1.f/fl::ticksPerSecond,true);
        const bool CaptureThis=Reel.Frame>=Reel.First&&(Reel.Sparse.IsEmpty()||Reel.Sparse.Contains(Reel.Frame));
        if(CaptureThis)
            FScreenshotRequest::RequestScreenshot(Reel.Folder/FString::Printf(TEXT("%04d.png"),Reel.Frame),false,false);
        if(Reel.Frame++==Reel.Last) {
            if(Reel.Sparse.IsEmpty()) {
                FFileHelper::SaveStringToFile(FString::Printf(TEXT("%d %d\n"),Reel.First,Reel.Last),*(Reel.Folder/TEXT("take.txt")));
            } else {
                TArray<int32> Sorted=Reel.Sparse.Array();
                Sorted.Sort();
                FString Summary=TEXT("list");
                for(int32 T:Sorted) Summary+=FString::Printf(TEXT(" %d"),T);
                Summary+=TEXT("\n");
                FFileHelper::SaveStringToFile(Summary,*(Reel.Folder/TEXT("take.txt")));
            }
        }
        return;
    }
    if(Reel.Take>=Reel.Takes.Num()) {
        if(++Reel.Frame==FClipReel::Drain) FPlatformMisc::RequestExit(false);
        return;
    }
    const auto& Take=Reel.Takes[Reel.Take];
    if(Reel.Frame==-FClipReel::Warm-FClipReel::Hold) {
        Fight.reset(State.Session.rigs,Take.Gap,Take.Lineup);
        State.Display.distance=Reel.Range=0;
        Reel.Serial=Fight.serial;
        Reel.Reports.Reset();
    }
    if(Reel.Frame>=0) {
        Fight.tick(Take.Keys[2*Reel.Frame],Take.Keys[2*Reel.Frame+1]);
        if(Fight.serial!=Reel.Serial) Reel.Reports+=FString::Printf(TEXT("%d:%d:%.1f,"),Reel.Frame+1,int32(Fight.last.result),Fight.last.damage);
        Reel.Serial=Fight.serial;
    }
    Present(1.f/fl::ticksPerSecond,true);
    const FString Folder=Reel.Folder/Take.Name;
    if(Reel.Frame>=-FClipReel::Hold)
        FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("%04d.png"),Reel.Frame+FClipReel::Hold+1),false,false);
    if(++Reel.Frame*2<Take.Keys.Num()) return;
    FFileHelper::SaveStringToFile(FString::Printf(TEXT("%d %s\n"),Reel.Frame+FClipReel::Hold,*Reel.Reports),*(Folder/TEXT("take.txt")));
    Reel.Take++;
    Reel.Frame=Reel.Take<Reel.Takes.Num()?-FClipReel::Warm-FClipReel::Hold:0;
}

void FClipReel::Follow(fl::Camera& Lens,const fl::Fight& Fight,float DeltaSeconds) {
    using namespace fl;
    float Rotate=0,Elevation=0;
    FParse::Value(FCommandLine::Get(),TEXT("GaitOrbit="),Rotate);
    FParse::Value(FCommandLine::Get(),TEXT("GaitTilt="),Elevation);
    Lens.axis=yaw(FMath::DegreesToRadians(Rotate))*Lens.axis;
    Vec Back=cross(Lens.axis,up);
    float Near=FLT_MAX,Far=-FLT_MAX,Top=0,Depth=0;
    for(const auto& Fighter:Fight.player) {
        Depth+=.5f*dot(Fighter.pos,Back);
        for(Vec Point:Fighter.pose.at) {
            Near=FMath::Min(Near,dot(Point,Lens.axis));
            Far=FMath::Max(Far,dot(Point,Lens.axis));
            Top=FMath::Max(Top,Point.y);
        }
    }
    constexpr float Floor=-.1f,Side=.3f,Head=.42f;
    float Tilt=.09f+FMath::DegreesToRadians(Elevation);
    Top=FMath::Max(Top+Head,1.3f);
    Vec Center=Lens.axis*(.5f*(Near+Far))+up*(.5f*(Floor+Top))+Back*Depth;
    float Fit=.5f*FMath::Max((Top-Floor)*Lens.zoomY,(Far-Near+2*Side)*Lens.zoomX);
    float Ease=Range?1-FMath::Exp(-6*DeltaSeconds):1;
    Aim=mix(Aim,Center,Ease);
    Range=FMath::Lerp(Range,Fit,Ease);
    Lens.center=Aim;
    Lens.eye=Aim+(Back*FMath::Cos(Tilt)+up*FMath::Sin(Tilt))*Range;
    Lens.ray=unit(Aim-Lens.eye);
    Lens.vertical=unit(cross(Lens.axis,Lens.ray));
}

void ARingsideArena::Present(float DeltaSeconds,bool Refresh,int32 Steps) {
    auto& State=*Match;
    const auto& Game=State.Session.game;
    const auto& Fight=Game.displayed();
    const bool Scanned=State.Inspect(GetActorTransform());
    if(Game.resets!=State.Resets) {
        State.Display.distance=0;
        State.Resets=Game.resets;
        State.Floor.Frame=-1;
    }
    if(Refresh||Scanned) {
        const bool Cut=!State.PoseHistory.Advance(Game,Steps)||State.Display.distance==0;
        if(Cut) {
            auto* Player=Cast<APlayerController>(GetController());
            if(Player&&Player->PlayerCameraManager) Player->PlayerCameraManager->SetGameCameraCutThisFrame();
        }
        const auto Teleport=Cut||Scanned?ETeleportType::TeleportPhysics:ETeleportType::None;
        const int32 First=Fight.player[0].id,Second=Fight.player[1].id;
        const int32 Opponent=Second+(First==Second?2:0);
        for(int32 Index=0;Index<4;++Index) {
            bool Hidden=Index!=First&&Index!=Opponent;
            if(Fighters[Index]->IsHidden()!=Hidden) Fighters[Index]->SetActorHiddenInGame(Hidden);
        }
        State.Skeleton[First].Present(Fight,0,true,fl::liveExpression(Game,0),Teleport);
        State.Skeleton[Opponent].Present(Fight,1,true,fl::liveExpression(Game,1),Teleport);
        State.Floor.Update(*Mat,Fight,State.Skeleton[First],State.Skeleton[Opponent]);
    }
    Backdrop->SetVisibility(!Game.view.clay);
    if(State.Display.clay!=Game.view.clay)
        for(auto& Skeleton:State.Skeleton) Skeleton.SetClay(Game.view.clay?Clay.Get():nullptr);
    FVector2D Size(1280,720);
    if(auto* Client=GetWorld()->GetGameViewport()) Client->GetViewportSize(Size);
    if(Size.X<=0||Size.Y<=0) return;
    if(Game.panel==fl::Play) State.Elapsed+=DeltaSeconds;
    bool Studio=Game.panel==fl::Studio&&!State.Reel.Window();
    State.Display.prepare(Fight,State.Elapsed,DeltaSeconds,Game.panel==fl::Play?Game.shake:0,Size.X/Size.Y,Studio?fl::LabView{}:Game.view);
    if(Studio) State.Display.frameStudio(Game.studio);
    if(Game.panel==fl::Select) State.Display.frameSelect();
    if(State.Reel.Takes.Num()) State.Reel.Follow(State.Display.lens,Fight,DeltaSeconds);
    else if(!State.Reel.Window()) {
        State.Captures.Update();
        State.Hud.layout(State.Display,Game);
        if(State.Captures.Notice) State.Hud.notification(State.Display,Game,State.Captures.Notice,State.Captures.CanOpen);
        else if(Game.panel!=fl::Setup&&FPlatformTime::Seconds()<State.PadNoticeUntil) State.Hud.notification(State.Display,Game,State.PadNotice.c_str(),false);
    }
    const auto& Lens=State.Display.lens;
    UpdateMarks(*Marks,Fight,Lens,State.Floor,Game.view.clay);
    FString StageCam;
    if(FParse::Value(FCommandLine::Get(),TEXT("StageCam="),StageCam,false)) {
        TArray<FString> Parts;
        StageCam.ParseIntoArray(Parts,TEXT(","),true);
        if(Parts.Num()>=6) {
            const FVector Eye(FCString::Atod(*Parts[0]),FCString::Atod(*Parts[1]),FCString::Atod(*Parts[2]));
            const FVector Target(FCString::Atod(*Parts[3]),FCString::Atod(*Parts[4]),FCString::Atod(*Parts[5]));
            const float Fov=Parts.Num()>=7?FCString::Atof(*Parts[6]):65.f;
            Camera->SetFieldOfView(Fov);
            Camera->SetRelativeLocationAndRotation(Eye,(Target-Eye).Rotation());
            return;
        }
    }
    Camera->SetFieldOfView(FMath::RadiansToDegrees(2.f*FMath::Atan(1.f/Lens.zoomX)));
    Camera->SetRelativeLocationAndRotation(Vector(fl::toUnreal(Lens.eye))*100,Vector(fl::toUnreal(Lens.ray)).Rotation());
}

void ARingsideHUD::DrawHUD() {
    Super::DrawHUD();
    if(!Canvas||!PlayerOwner) return;
    auto* Arena=Cast<ARingsideArena>(PlayerOwner->GetPawn());
    if(!Arena||!Arena->GetMatch()) {
        DrawText(TEXT("Combate assets unavailable. Run unreal/launch.py."),FLinearColor::White,34,40);
        return;
    }
    const auto& Vertices=Arena->GetMatch()->Display.ui.vertices;
    if(Vertices.empty()) return;
    auto Copy=[this](const fl::Stroke& Vertex,FVector2D& Position,FVector2D& UV,FLinearColor& Color) {
        Position={(1.+Vertex.point.x)*Canvas->SizeX*.5,(1.-Vertex.point.y)*Canvas->SizeY*.5};
        UV={Vertex.tex.x,Vertex.tex.y};
        uint32 Fill=Vertex.fill;
        Color=FLinearColor(FColor(uint8(Fill),uint8(Fill>>8),uint8(Fill>>16),uint8(Fill>>24)));
    };
    size_t Index=0;
    auto Draw=[&](size_t End) {
        TArray<FCanvasUVTri> Triangles;
        Triangles.Reserve((End-Index)/3);
        for(;Index+2<End;Index+=3) {
            auto& Tri=Triangles.AddDefaulted_GetRef();
            Copy(Vertices[Index],Tri.V0_Pos,Tri.V0_UV,Tri.V0_Color);
            Copy(Vertices[Index+1],Tri.V1_Pos,Tri.V1_UV,Tri.V1_Color);
            Copy(Vertices[Index+2],Tri.V2_Pos,Tri.V2_UV,Tri.V2_Color);
        }
        if(Triangles.Num()) Canvas->K2_DrawMaterialTriangle(Arena->GetOverlay(),MoveTemp(Triangles));
    };
    const FVector2D View(Canvas->SizeX,Canvas->SizeY);
    for(const auto& Picture:Arena->GetMatch()->Display.ui.pictures) {
        Draw(Picture.after);
        auto Pair=[](fl::Point Value){return FVector2D(Value.x,Value.y);};
        if(Arena->GetPortraits()) Canvas->K2_DrawTexture(Arena->GetPortraits(),Pair(Picture.corner)*View,Pair(Picture.size)*View,Pair(Picture.start),Pair(Picture.end)-Pair(Picture.start),FLinearColor::White,BLEND_Opaque);
    }
    Draw(Vertices.size());
}
