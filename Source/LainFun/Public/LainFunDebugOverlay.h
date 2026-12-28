#pragma once

#include "CoreMinimal.h"
#include "LainFunSimSubsystem.h"

class UWorld;

class LAINFUN_API FLainFunDebugOverlay
{
public:
    static void DrawOverlays(UWorld* World,
                             const lainfun::MatchSimulation& Sim,
                             ELainFunOverlayMode Mode);
};
