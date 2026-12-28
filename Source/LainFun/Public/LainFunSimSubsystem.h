#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LainFunSimCore/JsonConfigLoader.h"
#include "LainFunSimCore/MatchSimulation.h"
#include "LainFunSimSubsystem.generated.h"

UENUM(BlueprintType)
enum class ELainFunOverlayMode : uint8
{
    Full = 0,
    Minimal = 1,
    Off = 2
};

UCLASS()
class LAINFUN_API ULainFunSimSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // Load Data/physics_config.json and Data/teams.json from project directory (with built-in fallback)
    void LoadExternalData();

    // Start / restart a match with the requested configuration
    void StartNewMatch(const lainfun::MatchSetupConfig& Setup);

    // Advance simulation using fixed-timestep accumulator (60Hz SimCore ticks, 120Hz physics substeps)
    void TickSimulation(float DeltaSeconds,
                        const lainfun::PlayerInputFrame& P1Input,
                        const lainfun::PlayerInputFrame& P2Input);

    void SetMatchPaused(bool bPaused) { bMatchPaused = bPaused; }
    bool IsMatchPaused() const { return bMatchPaused; }

    void SetMenuOpen(bool bOpen) { bMenuOpen = bOpen; }
    bool IsMenuOpen() const { return bMenuOpen; }

    void SetUseSplitKeyboardFor2P(bool bSplit) { bUseSplitKeyboardFor2P = bSplit; }
    bool UsesSplitKeyboardFor2P() const { return bUseSplitKeyboardFor2P; }

    void CycleOverlayMode();
    ELainFunOverlayMode GetOverlayMode() const { return OverlayMode; }

    void SetTeamTacticsLive(lainfun::TeamSide Side, lainfun::FormationId Form, lainfun::TeamPlaystyle Style);

    const lainfun::MatchSimulation& GetSim() const { return Sim; }
    lainfun::MatchSimulation& GetSimMutable() { return Sim; }
    const std::vector<lainfun::TeamProfile>& GetAvailableTeams() const { return AvailableTeams; }
    const lainfun::MatchSetupConfig& GetActiveSetup() const { return ActiveSetup; }

    // Coordinate conversion: LainFunSimCore SI meters -> Unreal Engine 5 centimeters
    static FVector SimToUnreal(const lainfun::Vec3& V)
    {
        return FVector(V.x * 100.0f, V.y * 100.0f, V.z * 100.0f);
    }

    static FVector Sim2DToUnreal(const lainfun::Vec2& V, float HeightMeters = 0.0f)
    {
        return FVector(V.x * 100.0f, V.y * 100.0f, HeightMeters * 100.0f);
    }

private:
    lainfun::PhysicsConfig PhysicsCfg;
    std::vector<lainfun::TeamProfile> AvailableTeams;
    lainfun::MatchSetupConfig ActiveSetup;
    lainfun::MatchSimulation Sim;

    float AccumulatorSec = 0.0f;
    bool bMatchPaused = true;
    bool bMenuOpen = true;
    bool bUseSplitKeyboardFor2P = true;
    ELainFunOverlayMode OverlayMode = ELainFunOverlayMode::Full;
};
