#include "LainFunSimSubsystem.h"

#include "Misc/Paths.h"

void ULainFunSimSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    LoadExternalData();

    // Prepare sensible default setup immediately so viewport shows live 22 players behind pre-match menu
    ActiveSetup = lainfun::MatchSetupConfig{};
    ActiveSetup.controlMode = lainfun::MatchControlMode::PlayerVsAI;
    ActiveSetup.aiDifficulty = lainfun::AIDifficulty::Standard;
    ActiveSetup.halfDurationRealSec = PhysicsCfg.defaultHalfDurationRealSec;
    ActiveSetup.randomSeed = 20270001ULL;

    if (AvailableTeams.size() >= 2)
    {
        ActiveSetup.homeTeam = AvailableTeams[0];
        ActiveSetup.awayTeam = AvailableTeams[1];
        ActiveSetup.homeFormation = AvailableTeams[0].defaultFormation;
        ActiveSetup.homePlaystyle = AvailableTeams[0].defaultStyle;
        ActiveSetup.awayFormation = AvailableTeams[1].defaultFormation;
        ActiveSetup.awayPlaystyle = AvailableTeams[1].defaultStyle;
    }

    Sim = lainfun::MatchSimulation(PhysicsCfg);
    Sim.StartMatch(ActiveSetup);
    bMatchPaused = true;
    bMenuOpen = true;
}

void ULainFunSimSubsystem::Deinitialize()
{
    Super::Deinitialize();
}

void ULainFunSimSubsystem::LoadExternalData()
{
    PhysicsCfg = lainfun::PhysicsConfig::MakeDefault();
    const FString DataDir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")));
    const std::string PhysicsPath(TCHAR_TO_UTF8(*FPaths::Combine(DataDir, TEXT("physics_config.json"))));
    const std::string TeamsPath(TCHAR_TO_UTF8(*FPaths::Combine(DataDir, TEXT("teams.json"))));

    std::string Err;
    if (!lainfun::JsonConfigLoader::LoadPhysicsConfigFromFile(PhysicsPath, PhysicsCfg, &Err))
    {
        UE_LOG(LogTemp, Warning, TEXT("LainFun: Could not load %s (%s), using defaults."),
               *FPaths::Combine(DataDir, TEXT("physics_config.json")), UTF8_TO_TCHAR(Err.c_str()));
    }

    AvailableTeams.clear();
    if (!lainfun::JsonConfigLoader::LoadTeamsFromFile(TeamsPath, AvailableTeams, &Err))
    {
        UE_LOG(LogTemp, Warning, TEXT("LainFun: Could not load %s (%s), using built-in clubs."),
               *FPaths::Combine(DataDir, TEXT("teams.json")), UTF8_TO_TCHAR(Err.c_str()));
        AvailableTeams = lainfun::JsonConfigLoader::MakeBuiltInTeams();
    }
}

void ULainFunSimSubsystem::StartNewMatch(const lainfun::MatchSetupConfig& Setup)
{
    ActiveSetup = Setup;
    AccumulatorSec = 0.0f;
    Sim = lainfun::MatchSimulation(PhysicsCfg);
    Sim.StartMatch(ActiveSetup);
    bMatchPaused = false;
    bMenuOpen = false;
}

void ULainFunSimSubsystem::TickSimulation(float DeltaSeconds,
                                          const lainfun::PlayerInputFrame& P1Input,
                                          const lainfun::PlayerInputFrame& P2Input)
{
    if (bMatchPaused || bMenuOpen)
    {
        return;
    }

    // Clamp max frame spike to prevent spiral-of-death on editor stalls
    AccumulatorSec += FMath::Clamp(DeltaSeconds, 0.0f, 0.08f);

    int StepsThisFrame = 0;
    constexpr int MaxSubstepsPerRenderFrame = 4;
    while (AccumulatorSec >= lainfun::MatchSimulation::kControlDt && StepsThisFrame < MaxSubstepsPerRenderFrame)
    {
        Sim.StepFrame(P1Input, P2Input);
        AccumulatorSec -= lainfun::MatchSimulation::kControlDt;
        ++StepsThisFrame;
    }
}

void ULainFunSimSubsystem::CycleOverlayMode()
{
    const uint8 Next = (static_cast<uint8>(OverlayMode) + 1) % 3;
    OverlayMode = static_cast<ELainFunOverlayMode>(Next);
}

void ULainFunSimSubsystem::SetTeamTacticsLive(lainfun::TeamSide Side,
                                              lainfun::FormationId Form,
                                              lainfun::TeamPlaystyle Style)
{
    if (Side == lainfun::TeamSide::Home)
    {
        ActiveSetup.homeFormation = Form;
        ActiveSetup.homePlaystyle = Style;
    }
    else
    {
        ActiveSetup.awayFormation = Form;
        ActiveSetup.awayPlaystyle = Style;
    }
    Sim.SetTeamTactics(Side, Form, Style);
}
