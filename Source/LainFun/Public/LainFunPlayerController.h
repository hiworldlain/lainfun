#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "LainFunSimCore/InputState.h"
#include "LainFunPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class SLainFunMenuWidget;
class SWidget;

UCLASS()
class LAINFUN_API ALainFunPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    ALainFunPlayerController();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void SetupInputComponent() override;

    // Sample 1P PC Keyboard (+ Gamepad fallback) and 2P Split-Keyboard / Gamepad into deterministic SimCore frames
    void SampleSimInputs(lainfun::PlayerInputFrame& OutP1, lainfun::PlayerInputFrame& OutP2);

    void ShowMenu(bool bPauseMode);
    void HideMenu();
    void TogglePauseMenu();

private:
    // Programmatically constructed UE 5.7 Enhanced Input assets (zero .uasset dependency!)
    UPROPERTY()
    TObjectPtr<UInputMappingContext> RuntimeMappingContext;

    UPROPERTY()
    TObjectPtr<UInputAction> IA_ToggleOverlay;

    UPROPERTY()
    TObjectPtr<UInputAction> IA_TogglePause;

    TSharedPtr<SLainFunMenuWidget> MenuWidget;
    TSharedPtr<SWidget> MenuViewportContainer;

    // Previous-frame edge detection for clean release & one-shot events
    struct FEdgeState
    {
        bool bPrevPass = false;
        bool bPrevShoot = false;
        bool bPrevLofted = false;
        bool bPrevThrough = false;
        bool bPrevSwitch = false;
        bool bPrevOffside = false;
        bool bPrevSprint = false;
        float TimeSinceSprintPress = 10.0f;
    };

    FEdgeState P1Edge;
    FEdgeState P2Edge;

    void BuildEnhancedInputMappings();
    void OnToggleOverlayTriggered();
    void OnTogglePauseTriggered();

    lainfun::PlayerInputFrame BuildP1Input(float Dt);
    lainfun::PlayerInputFrame BuildP2Input(float Dt, bool bSplitKeyboard);
};
