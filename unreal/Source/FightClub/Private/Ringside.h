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
private:
    virtual bool Init(int32& SampleRate) override;
    virtual int32 OnGenerateAudio(float* Output,int32 Samples) override;
    fl::Voice Voices[8]{};
    int32 NextVoice=0;
    uint32 Seed=5521;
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

private:
    void Present(float DeltaSeconds,bool Refresh);
    void ConnectionChanged(EInputDeviceConnectionState State,FPlatformUserId User,FInputDeviceId Device);
    UPROPERTY() TObjectPtr<UFightAudio> Audio;
    UPROPERTY() TObjectPtr<UMaterialInterface> Overlay;
    UPROPERTY() TObjectPtr<UMaterialInterface> Clay;
    UPROPERTY() TObjectPtr<UCameraComponent> Camera;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Backdrop;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Marks;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Mat;
    UPROPERTY() TObjectPtr<AActor> Fighters[2];
    TSharedPtr<FRingsideState> Match;
};

UCLASS()
class ARingsideHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
private:
    TArray<FCanvasUVTri> Triangles;
};
