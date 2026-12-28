#include "LainFunPlayerController.h"

#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "LainFunSimSubsystem.h"
#include "SLainFunMenuWidget.h"
#include "Widgets/SWeakWidget.h"

ALainFunPlayerController::ALainFunPlayerController()
{
    bShowMouseCursor = true;
    bEnableClickEvents = true;
}

void ALainFunPlayerController::BeginPlay()
{
    Super::BeginPlay();
    BuildEnhancedInputMappings();
    ShowMenu(false);
}

void ALainFunPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    HideMenu();
    Super::EndPlay(EndPlayReason);
}

void ALainFunPlayerController::BuildEnhancedInputMappings()
{
    RuntimeMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_LainFunRuntime"));
    IA_ToggleOverlay = NewObject<UInputAction>(this, TEXT("IA_ToggleOverlay"));
    IA_ToggleOverlay->ValueType = EInputActionValueType::Boolean;

    IA_TogglePause = NewObject<UInputAction>(this, TEXT("IA_TogglePause"));
    IA_TogglePause->ValueType = EInputActionValueType::Boolean;

    RuntimeMappingContext->MapKey(IA_ToggleOverlay, EKeys::F1);
    RuntimeMappingContext->MapKey(IA_TogglePause, EKeys::P);
    RuntimeMappingContext->MapKey(IA_TogglePause, EKeys::Tab);
    RuntimeMappingContext->MapKey(IA_TogglePause, EKeys::Escape);
    RuntimeMappingContext->MapKey(IA_TogglePause, EKeys::Gamepad_Special_Right);

    if (ULocalPlayer* LP = GetLocalPlayer())
    {
        if (UEnhancedInputLocalPlayerSubsystem* InputSub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
        {
            InputSub->AddMappingContext(RuntimeMappingContext, 0);
        }
    }

    if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent))
    {
        EIC->BindAction(IA_ToggleOverlay, ETriggerEvent::Started, this, &ALainFunPlayerController::OnToggleOverlayTriggered);
        EIC->BindAction(IA_TogglePause, ETriggerEvent::Started, this, &ALainFunPlayerController::OnTogglePauseTriggered);
    }
}

void ALainFunPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
}

void ALainFunPlayerController::OnToggleOverlayTriggered()
{
    if (UWorld* W = GetWorld())
    {
        if (ULainFunSimSubsystem* Sub = W->GetSubsystem<ULainFunSimSubsystem>())
        {
            Sub->CycleOverlayMode();
        }
    }
}

void ALainFunPlayerController::OnTogglePauseTriggered()
{
    TogglePauseMenu();
}

void ALainFunPlayerController::ShowMenu(bool bPauseMode)
{
    UWorld* W = GetWorld();
    if (!W || !W->GetGameViewport()) return;

    ULainFunSimSubsystem* Sub = W->GetSubsystem<ULainFunSimSubsystem>();
    if (Sub)
    {
        Sub->SetMenuOpen(true);
        Sub->SetMatchPaused(true);
    }

    if (!MenuWidget.IsValid())
    {
        MenuWidget = SNew(SLainFunMenuWidget)
            .SimSubsystem(Sub)
            .OnMatchStarted_Lambda([this]() { HideMenu(); })
            .OnResumeRequested_Lambda([this]() { HideMenu(); });

        SAssignNew(MenuViewportContainer, SWeakWidget).PossiblyNullContent(MenuWidget.ToSharedRef());
        W->GetGameViewport()->AddViewportWidgetContent(MenuViewportContainer.ToSharedRef(), 100);
    }

    MenuWidget->SetPauseMode(bPauseMode);
    MenuWidget->SetVisibility(EVisibility::Visible);

    bShowMouseCursor = true;
    FInputModeGameAndUI Mode;
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(Mode);
}

void ALainFunPlayerController::HideMenu()
{
    if (MenuWidget.IsValid())
    {
        MenuWidget->SetVisibility(EVisibility::Collapsed);
    }
    if (UWorld* W = GetWorld())
    {
        if (ULainFunSimSubsystem* Sub = W->GetSubsystem<ULainFunSimSubsystem>())
        {
            Sub->SetMenuOpen(false);
            Sub->SetMatchPaused(false);
        }
    }
    bShowMouseCursor = false;
    FInputModeGameOnly GameMode;
    SetInputMode(GameMode);
}

void ALainFunPlayerController::TogglePauseMenu()
{
    UWorld* W = GetWorld();
    if (!W) return;
    ULainFunSimSubsystem* Sub = W->GetSubsystem<ULainFunSimSubsystem>();
    if (!Sub) return;

    if (Sub->IsMenuOpen())
    {
        HideMenu();
    }
    else
    {
        ShowMenu(true);
    }
}

void ALainFunPlayerController::SampleSimInputs(lainfun::PlayerInputFrame& OutP1, lainfun::PlayerInputFrame& OutP2)
{
    const float Dt = GetWorld() ? GetWorld()->GetDeltaSeconds() : (1.0f / 60.0f);
    bool bSplitKB = true;
    if (UWorld* W = GetWorld())
    {
        if (ULainFunSimSubsystem* Sub = W->GetSubsystem<ULainFunSimSubsystem>())
        {
            bSplitKB = Sub->UsesSplitKeyboardFor2P();
        }
    }
    OutP1 = BuildP1Input(Dt);
    OutP2 = BuildP2Input(Dt, bSplitKB);
}

lainfun::PlayerInputFrame ALainFunPlayerController::BuildP1Input(float Dt)
{
    lainfun::PlayerInputFrame In;
    P1Edge.TimeSinceSprintPress += Dt;

    // 1) PC Keyboard (First-Class: WASD + J/K/L/I + LeftShift + Space + E + Q + T)
    float KbX = 0.0f;
    float KbY = 0.0f;
    if (IsInputKeyDown(EKeys::D)) KbX += 1.0f;
    if (IsInputKeyDown(EKeys::A)) KbX -= 1.0f;
    if (IsInputKeyDown(EKeys::S)) KbY += 1.0f;  // +Y = Down (Near touchline)
    if (IsInputKeyDown(EKeys::W)) KbY -= 1.0f;  // -Y = Up (Far touchline)

    // 2) Modern eFootball 2027 Gamepad hot-plug support (analog stick + linear R2 trigger)
    const float PadX = GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
    const float PadY = -GetInputAnalogKeyState(EKeys::Gamepad_LeftY);  // Flip UE stick +Y(Up) -> SimCore -Y(Up)
    const float PadR2 = GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis);
    const float PadL2 = GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis);
    const bool bUsingPadMove = (PadX * PadX + PadY * PadY) > 0.04f;

    if (bUsingPadMove)
    {
        In.moveX = PadX;
        In.moveY = PadY;
        In.isDigitalInput = false;
    }
    else
    {
        In.moveX = KbX;
        In.moveY = KbY;
        In.isDigitalInput = true;
    }

    const bool bKbSprint = IsInputKeyDown(EKeys::LeftShift);
    In.sprintValue = FMath::Max(bKbSprint ? 1.0f : 0.0f, PadR2);
    const bool bSprintNow = (In.sprintValue > 0.45f);
    if (bSprintNow && !P1Edge.bPrevSprint)
    {
        if (P1Edge.TimeSinceSprintPress <= 0.28f)
        {
            In.sprintDoubleTap = true;
        }
        P1Edge.TimeSinceSprintPress = 0.0f;
    }
    P1Edge.bPrevSprint = bSprintNow;

    In.finesseHeld = IsInputKeyDown(EKeys::E) || IsInputKeyDown(EKeys::Gamepad_RightShoulder);
    In.matchUpShieldHeld = IsInputKeyDown(EKeys::SpaceBar) || (PadL2 > 0.35f);
    In.superCancelHeld = (bSprintNow && In.finesseHeld);

    const bool bPass = IsInputKeyDown(EKeys::J) || IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
    const bool bShoot = IsInputKeyDown(EKeys::K) || IsInputKeyDown(EKeys::Gamepad_FaceButton_Left);
    const bool bLofted = IsInputKeyDown(EKeys::L) || IsInputKeyDown(EKeys::Gamepad_FaceButton_Right);
    const bool bThrough = IsInputKeyDown(EKeys::I) || IsInputKeyDown(EKeys::Gamepad_FaceButton_Top);
    const bool bSwitch = IsInputKeyDown(EKeys::Q) || IsInputKeyDown(EKeys::Gamepad_LeftShoulder);
    const bool bOffside = IsInputKeyDown(EKeys::T) || IsInputKeyDown(EKeys::Gamepad_DPad_Right);

    In.passShortHeld = bPass;
    In.passShortReleased = (!bPass && P1Edge.bPrevPass);
    In.shootHeld = bShoot;
    In.shootReleased = (!bShoot && P1Edge.bPrevShoot);
    In.loftedHeld = bLofted;
    In.loftedReleased = (!bLofted && P1Edge.bPrevLofted);
    In.throughHeld = bThrough;
    In.throughReleased = (!bThrough && P1Edge.bPrevThrough);
    In.switchCursorPressed = (bSwitch && !P1Edge.bPrevSwitch);
    In.offsideTrapPressed = (bOffside && !P1Edge.bPrevOffside);

    P1Edge.bPrevPass = bPass;
    P1Edge.bPrevShoot = bShoot;
    P1Edge.bPrevLofted = bLofted;
    P1Edge.bPrevThrough = bThrough;
    P1Edge.bPrevSwitch = bSwitch;
    P1Edge.bPrevOffside = bOffside;

    return In;
}

lainfun::PlayerInputFrame ALainFunPlayerController::BuildP2Input(float Dt, bool bSplitKeyboard)
{
    lainfun::PlayerInputFrame In;
    P2Edge.TimeSinceSprintPress += Dt;

    if (!bSplitKeyboard)
    {
        // When 2P uses a dedicated Gamepad (eFootball 2027 layout), route Gamepad axes/buttons here
        In.moveX = GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
        In.moveY = -GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
        In.isDigitalInput = false;
        In.sprintValue = GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis);
        In.finesseHeld = IsInputKeyDown(EKeys::Gamepad_RightShoulder);
        In.matchUpShieldHeld = (GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis) > 0.35f);
        In.superCancelHeld = (In.sprintValue > 0.45f && In.finesseHeld);

        const bool bPass = IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
        const bool bShoot = IsInputKeyDown(EKeys::Gamepad_FaceButton_Left);
        const bool bLofted = IsInputKeyDown(EKeys::Gamepad_FaceButton_Right);
        const bool bThrough = IsInputKeyDown(EKeys::Gamepad_FaceButton_Top);
        const bool bSwitch = IsInputKeyDown(EKeys::Gamepad_LeftShoulder);
        const bool bOffside = IsInputKeyDown(EKeys::Gamepad_DPad_Right);

        In.passShortHeld = bPass;       In.passShortReleased = (!bPass && P2Edge.bPrevPass);
        In.shootHeld = bShoot;          In.shootReleased = (!bShoot && P2Edge.bPrevShoot);
        In.loftedHeld = bLofted;        In.loftedReleased = (!bLofted && P2Edge.bPrevLofted);
        In.throughHeld = bThrough;      In.throughReleased = (!bThrough && P2Edge.bPrevThrough);
        In.switchCursorPressed = (bSwitch && !P2Edge.bPrevSwitch);
        In.offsideTrapPressed = (bOffside && !P2Edge.bPrevOffside);

        P2Edge.bPrevPass = bPass; P2Edge.bPrevShoot = bShoot; P2Edge.bPrevLofted = bLofted;
        P2Edge.bPrevThrough = bThrough; P2Edge.bPrevSwitch = bSwitch; P2Edge.bPrevOffside = bOffside;
        return In;
    }

    // 2P Split-Keyboard: Arrow Keys + Numpad (zero overlap with 1P WASD+JKLI!)
    In.isDigitalInput = true;
    if (IsInputKeyDown(EKeys::Right)) In.moveX += 1.0f;
    if (IsInputKeyDown(EKeys::Left))  In.moveX -= 1.0f;
    if (IsInputKeyDown(EKeys::Down))  In.moveY += 1.0f;
    if (IsInputKeyDown(EKeys::Up))    In.moveY -= 1.0f;

    const bool bSprint = IsInputKeyDown(EKeys::RightShift) || IsInputKeyDown(EKeys::NumPadZero);
    In.sprintValue = bSprint ? 1.0f : 0.0f;
    if (bSprint && !P2Edge.bPrevSprint)
    {
        if (P2Edge.TimeSinceSprintPress <= 0.28f) In.sprintDoubleTap = true;
        P2Edge.TimeSinceSprintPress = 0.0f;
    }
    P2Edge.bPrevSprint = bSprint;

    In.finesseHeld = IsInputKeyDown(EKeys::NumPadFour);
    In.matchUpShieldHeld = IsInputKeyDown(EKeys::RightControl);
    In.superCancelHeld = (bSprint && In.finesseHeld);

    const bool bPass = IsInputKeyDown(EKeys::NumPadOne);
    const bool bShoot = IsInputKeyDown(EKeys::NumPadTwo);
    const bool bLofted = IsInputKeyDown(EKeys::NumPadThree);
    const bool bThrough = IsInputKeyDown(EKeys::NumPadFive);
    const bool bSwitch = IsInputKeyDown(EKeys::NumPadSix);
    const bool bOffside = IsInputKeyDown(EKeys::NumPadEight);

    In.passShortHeld = bPass;       In.passShortReleased = (!bPass && P2Edge.bPrevPass);
    In.shootHeld = bShoot;          In.shootReleased = (!bShoot && P2Edge.bPrevShoot);
    In.loftedHeld = bLofted;        In.loftedReleased = (!bLofted && P2Edge.bPrevLofted);
    In.throughHeld = bThrough;      In.throughReleased = (!bThrough && P2Edge.bPrevThrough);
    In.switchCursorPressed = (bSwitch && !P2Edge.bPrevSwitch);
    In.offsideTrapPressed = (bOffside && !P2Edge.bPrevOffside);

    P2Edge.bPrevPass = bPass; P2Edge.bPrevShoot = bShoot; P2Edge.bPrevLofted = bLofted;
    P2Edge.bPrevThrough = bThrough; P2Edge.bPrevSwitch = bSwitch; P2Edge.bPrevOffside = bOffside;
    return In;
}
