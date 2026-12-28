#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "Components/SynthComponent.h"
#include "Engine/GameViewportClient.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Voice.hpp"
#include "Ringside.generated.h"

UCLASS()
class UFightViewport : public UGameViewportClient
{
    GENERATED_BODY()
public:
    virtual bool InputKey(const FInputKeyEventArgs& Args) override;
    virtual bool InputAxis(const FInputKeyEventArgs& Args) override;
    virtual void LostFocus(FViewport* Viewport) override;
};

UCLASS()
class UFightAudio : public USynthComponent
{
    GENERATED_BODY()
public:
    void PlayCue(fl::Cue Cue);
    void SetQuiet(bool Quiet);
private:
    virtual bool Init(int32& SampleRate) override;
    virtual int32 OnGenerateAudio(float* Output,int32 Samples) override;
    fl::RingsideMix Mixer;
    bool Silenced=false;
    float Interval=0;
};

class UCameraComponent;
class UProceduralMeshComponent;
struct FRingsideState;

UCLASS()
class ARingsideMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ARingsideMode();
};

UCLASS()
class ARingsideArena : public APawn
{
    GENERATED_BODY()
public:
    ARingsideArena();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    FRingsideState* GetMatch() const { return Match.Get(); }
    UMaterialInterface* GetOverlay() const { return Overlay; }
    UTexture2D* GetPortraits() const { return Portraits; }

private:
    void Present(float DeltaSeconds,bool Refresh,int32 Steps=1);
    void Film();
    void ConnectionChanged(EInputDeviceConnectionState State,FPlatformUserId User,FInputDeviceId Device);
    UPROPERTY() TObjectPtr<UFightAudio> Audio;
    UPROPERTY() TObjectPtr<UMaterialInterface> Overlay;
    UPROPERTY() TObjectPtr<UTexture2D> Portraits;
    UPROPERTY() TObjectPtr<UMaterialInterface> Clay;
    UPROPERTY() TObjectPtr<UCameraComponent> Camera;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Backdrop;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Marks;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Mat;
    UPROPERTY() TObjectPtr<AActor> Fighters[4];
    TSharedPtr<FRingsideState> Match;
};

UCLASS()
class ARingsideHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
