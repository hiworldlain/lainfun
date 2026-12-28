#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "LainFunHUD.generated.h"

class ULainFunSimSubsystem;

UCLASS()
class LAINFUN_API ALainFunHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

private:
    void DrawScoreboard(const ULainFunSimSubsystem* Sub);
    void DrawRadarMinimap(const ULainFunSimSubsystem* Sub);
    void DrawPlayerCard(const ULainFunSimSubsystem* Sub, int32 ControllerIdx, float X, float Y);
    void DrawEventBanner(const ULainFunSimSubsystem* Sub);
};
