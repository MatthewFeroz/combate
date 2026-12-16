#include "Ringside.h"
#include "CombatDrill.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "RingsideState.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"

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
    auto Surface=[this](const TCHAR* Name) {
        auto* Mesh=CreateDefaultSubobject<UProceduralMeshComponent>(FName(Name));
        Mesh->SetupAttachment(RootComponent);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCanEverAffectNavigation(false);
        return Mesh;
    };
    Harbor=Surface(TEXT("Harbor"));
    Marks=Surface(TEXT("ContactMarks"));
    Harbor->SetCastShadow(false);
    Marks->SetCastShadow(false);
    Mat=Surface(TEXT("TrainingMat"));
    auto Light=[this](const TCHAR* Name,FRotator Rotation,FLinearColor Color,float Intensity,bool Shadows) {
        auto* Lamp=CreateDefaultSubobject<UDirectionalLightComponent>(FName(Name));
        Lamp->SetupAttachment(RootComponent);
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetRelativeRotation(Rotation);
        Lamp->SetLightColor(Color);
        Lamp->SetIntensity(Intensity);
        Lamp->SetCastShadows(Shadows);
    };
    Light(TEXT("Key"),FRotator(-52,31,0),FLinearColor(1,.94f,.85f),3.65f,true);
    Light(TEXT("Fill"),FRotator(-18,-72,0),FLinearColor(.57f,.78f,1),2.52f,false);
    Light(TEXT("Bounce"),FRotator(22,-174,0),FLinearColor(.96f,.89f,.84f),.84f,false);
    Light(TEXT("Front"),FRotator(-9,2,0),FLinearColor(.89f,.94f,1),.93f,false);
    Light(TEXT("Rim"),FRotator(-22,149,0),FLinearColor(1,.65f,.43f),3.05f,false);
}

void ARingsideArena::BeginPlay() {
    Super::BeginPlay();
    auto State=MakeShared<FRingsideState>();
    auto& Session=State->Session;
    auto* CanvasMat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Arena/M_Ring.M_Ring"));
    if(!CanvasMat) return;
    Mat->SetMaterial(0,CanvasMat);
    State->Hud.names[0]="Grappler";
    State->Hud.names[1]="Striker";
    for(int32 Index=0;Index<2;++Index) {
        const FString Name=FString::Printf(TEXT("Fighter%02d"),Index+1);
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
        FActorSpawnParameters Params;
        Params.Owner=this;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Fighters[Index]=Class?GetWorld()->SpawnActor<AActor>(Class,FTransform::Identity,Params):nullptr;
        if(Fighters[Index]) Fighters[Index]->AttachToComponent(RootComponent,FAttachmentTransformRules::SnapToTargetNotIncludingScale);
        if(!Fighters[Index]||!State->Skeleton[Index].Initialize(*Fighters[Index],Name)) {
            UE_LOG(LogTemp,Error,TEXT("Could not initialize MetaHuman %s"),*Blueprint);
            return;
        }
    }
    const FColor White(255,255,255,202);
    Mat->CreateMeshSection(0,{{-600,-600,0},{-600,600,0},{600,600,0},{600,-600,0}},{0,1,2,0,2,3},
        {FVector::UpVector,FVector::UpVector,FVector::UpVector,FVector::UpVector},{{0,1},{1,1},{1,0},{0,0}},
        {White,White,White,White},{},false);
    auto* Skyline=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Arena/M_Harbor.M_Harbor"));
    auto* Pigment=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Arena/M_Marks.M_Marks"));
    if(!Skyline||!Pigment) return;
    Harbor->SetMaterial(0,Skyline);
    Marks->SetMaterial(0,Pigment);
    BuildHarbor(*Harbor);
    Session.game.boot(Session.rigs);
    Overlay=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Arena/M_Overlay.M_Overlay"));
    Clay=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Arena/M_Clay.M_Clay"));
    TArray<uint8> Metrics;
    auto& Glyphs=State->Display.ui.glyphs;
    if(!Overlay||!Clay||!FFileHelper::LoadFileToArray(Metrics,*FPaths::Combine(FPaths::ProjectContentDir(),TEXT("CombatData/type.bin")))||Metrics.Num()!=sizeof(Glyphs)) {
        UE_LOG(LogTemp,Error,TEXT("Fight Club training materials or font metrics unavailable"));
        return;
    }
    FMemory::Memcpy(Glyphs,Metrics.GetData(),sizeof(Glyphs));
#if WITH_EDITOR
    if(!GIsEditor&&FParse::Param(FCommandLine::Get(),TEXT("FightMeasure"))) State->MeasureContacts(GetActorTransform());
#endif
    int32 Study=0;
    FString DrillName;
    if(FParse::Value(FCommandLine::Get(),TEXT("FightDrill="),DrillName)) {
        if(const auto* Drill=fl::findDrill(TCHAR_TO_UTF8(*DrillName))) {
            int32 Fighter=FParse::Param(FCommandLine::Get(),TEXT("FightSwap"))?1:0;
            int32 Slot=FParse::Param(FCommandLine::Get(),TEXT("FightP2"))?1:0;
            Session.rehearse(*Drill,Fighter,Slot);
            State->DrillWarmup=fl::ticksPerSecond;
            UE_LOG(LogTemp,Display,TEXT("Drill %s, Fighter %d in P%d, %.2f m, %d ticks"),
                *DrillName,Fighter+1,Slot+1,Drill->gap,Drill->duration);
        } else UE_LOG(LogTemp,Error,TEXT("Unknown FightDrill %s"),*DrillName);
    } else if(FParse::Value(FCommandLine::Get(),TEXT("FightStudy="),Study)&&Study>0&&Study<=fl::Clinch) {
        if(FParse::Param(FCommandLine::Get(),TEXT("FightSwap"))) Session.command(fl::Menu::Swap);
        if(FParse::Param(FCommandLine::Get(),TEXT("FightGuard"))) Session.command(fl::Menu::Dummy);
        Session.command(fl::studyCommands[Study]);
        float Gap=0;
        if(FParse::Value(FCommandLine::Get(),TEXT("FightGap="),Gap)&&Gap>=.61f&&Gap<=2.5f) {
            Session.game.studySpacing=Gap;
            Session.command(fl::Menu::Reset);
        }
    }
    if(Session.game.study!=fl::Idle||Session.rehearsing()) {
        float Degrees=0;
        if(FParse::Value(FCommandLine::Get(),TEXT("FightOrbit="),Degrees)) {
            Session.command(fl::Menu::Orbit);
            Session.game.view.azimuth=FMath::DegreesToRadians(Degrees);
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("FightStop"))) {
            Session.command(fl::Menu::Catch);
            State->Capture=FParse::Param(FCommandLine::Get(),TEXT("FightCapture"));
        }
    }
    Match=State;
    IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddUObject(this,&ARingsideArena::ConnectionChanged);
    Audio->Start();
    Present(0,true);
}

void ARingsideArena::EndPlay(const EEndPlayReason::Type Reason) {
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
    if(!State.Ready) {
        DeltaSeconds=0;
        Player->bShowMouseCursor=true;
        Player->SetInputMode(FInputModeGameAndUI().SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock).SetHideCursorDuringCapture(false));
        State.Ready=true;
    }
    auto& Session=State.Session;
    for(int Slot=0;Slot<2;++Slot) Session.game.pad[Slot]=State.Devices[Slot^int(Session.game.padSwap)]>=0;
    State.Pointer(GetWorld()->GetGameViewport());
    if(Session.rehearsing()&&State.DrillWarmup>0) {
        --State.DrillWarmup;
        Present(DeltaSeconds,State.Dirty);
        State.Dirty=false;
        return;
    }
    if(DeltaSeconds>.25f&&Session.game.training()&&!Session.game.recording&&Session.game.dummy==fl::Manual&&
       (Session.game.study!=fl::Idle||Session.game.fight.frame<3)) DeltaSeconds=0;
    int Steps=Session.advance(DeltaSeconds,State.Keys(0),State.Keys(1));
    if(Steps&&Session.rehearsing()&&Session.game.panel==fl::Stepping) {
        const auto& Fight=Session.game.fight;
        UE_LOG(LogTemp,Display,TEXT("Drill paused at tick %d, frame %d, events %d, health %.3f / %.3f"),
            Session.game.available,Fight.frame,Fight.serial,Fight.player[0].vitality,Fight.player[1].vitality);
    }
    for(auto Cue:Session.sounds) Audio->PlayCue(Cue);
    Session.sounds.clear();
    Present(DeltaSeconds,Steps||State.Dirty);
    State.Dirty=false;
    if(State.Capture&&Session.game.panel==fl::Stepping) {
        State.Capture=false;
        FScreenshotRequest::RequestScreenshot(TEXT("FightClub-Impact"),false,true);
    }
}

void ARingsideArena::Present(float DeltaSeconds,bool Refresh) {
    auto& State=*Match;
    const auto& Game=State.Session.game;
    const auto& Fight=Game.fight;
    if(Refresh) {
        for(int32 Slot=0;Slot<2;++Slot) {
            int32 Index=Fight.player[Slot].id;
            State.Skeleton[Index].Present(Fight,Slot);
        }
    }
    if(Game.resets!=State.Resets) {
        State.Display.distance=0;
        State.Resets=Game.resets;
    }
    Harbor->SetVisibility(!Game.view.clay);
    if(State.Display.clay!=Game.view.clay)
        for(auto& Skeleton:State.Skeleton) Skeleton.SetClay(Game.view.clay?Clay.Get():nullptr);
    FVector2D Size(1280,720);
    if(auto* Client=GetWorld()->GetGameViewport()) Client->GetViewportSize(Size);
    if(Size.X<=0||Size.Y<=0) return;
    if(Game.panel==fl::Play) State.Elapsed+=DeltaSeconds;
    State.Display.prepare(Fight,State.Elapsed,DeltaSeconds,Game.panel==fl::Play?Game.shake:0,Size.X/Size.Y,Game.view);
    State.Hud.layout(State.Display,Game);
    const auto& Lens=State.Display.lens;
    UpdateMarks(*Marks,Fight,Lens,Game.view.clay);
    Camera->SetFieldOfView(FMath::RadiansToDegrees(2.f*FMath::Atan(1.f/Lens.zoomX)));
    Camera->SetRelativeLocationAndRotation(Vector(fl::toUnreal(Lens.eye))*100,Vector(fl::toUnreal(Lens.ray)).Rotation());
}

void ARingsideHUD::DrawHUD() {
    Super::DrawHUD();
    if(!Canvas||!PlayerOwner) return;
    auto* Arena=Cast<ARingsideArena>(PlayerOwner->GetPawn());
    if(!Arena||!Arena->GetMatch()) {
        DrawText(TEXT("Fight Club assets unavailable. Run unreal/launch.py."),FLinearColor::White,34,40);
        return;
    }
    const auto& Vertices=Arena->GetMatch()->Display.ui.vertices;
    if(Vertices.empty()) return;
    TArray<FCanvasUVTri> Triangles;
    Triangles.Reserve(Vertices.size()/3);
    auto Copy=[this](const fl::Stroke& Vertex,FVector2D& Position,FVector2D& UV,FLinearColor& Color) {
        Position={(1.+Vertex.point.x)*Canvas->SizeX*.5,(1.-Vertex.point.y)*Canvas->SizeY*.5};
        UV={Vertex.tex.x,Vertex.tex.y};
        uint32 Fill=Vertex.fill;
        Color=FLinearColor(FColor(uint8(Fill),uint8(Fill>>8),uint8(Fill>>16),uint8(Fill>>24)));
    };
    for(size_t Index=0;Index+2<Vertices.size();Index+=3) {
        auto& Tri=Triangles.AddDefaulted_GetRef();
        Copy(Vertices[Index],Tri.V0_Pos,Tri.V0_UV,Tri.V0_Color);
        Copy(Vertices[Index+1],Tri.V1_Pos,Tri.V1_UV,Tri.V1_Color);
        Copy(Vertices[Index+2],Tri.V2_Pos,Tri.V2_UV,Tri.V2_Color);
    }
    Canvas->K2_DrawMaterialTriangle(Arena->GetOverlay(),MoveTemp(Triangles));
}
