#include "LainFunHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "LainFunSimSubsystem.h"

void ALainFunHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || !GetWorld()) return;

    const ULainFunSimSubsystem* Sub = GetWorld()->GetSubsystem<ULainFunSimSubsystem>();
    if (!Sub || Sub->IsMenuOpen()) return;

    DrawScoreboard(Sub);
    DrawRadarMinimap(Sub);
    DrawEventBanner(Sub);

    const float W = Canvas->SizeX;
    const float H = Canvas->SizeY;
    DrawPlayerCard(Sub, 0, 26.0f, H - 102.0f);
    if (Sub->GetActiveSetup().controlMode == lainfun::MatchControlMode::Local2P)
    {
        DrawPlayerCard(Sub, 1, W - 266.0f, H - 102.0f);
    }
}

void ALainFunHUD::DrawScoreboard(const ULainFunSimSubsystem* Sub)
{
    const auto& Sim = Sub->GetSim();
    const auto& Rules = Sim.Rules();
    const auto& Setup = Sim.Setup();

    const float X = 26.0f;
    const float Y = 22.0f;
    const float BoxW = 390.0f;
    const float BoxH = 56.0f;

    DrawRect(FLinearColor(0.04f, 0.06f, 0.11f, 0.86f), X, Y, BoxW, BoxH);
    DrawRect(FLinearColor(Setup.homeTeam.primaryColor[0], Setup.homeTeam.primaryColor[1], Setup.homeTeam.primaryColor[2], 1.0f), X, Y, 7.0f, BoxH);
    DrawRect(FLinearColor(Setup.awayTeam.primaryColor[0], Setup.awayTeam.primaryColor[1], Setup.awayTeam.primaryColor[2], 1.0f), X + BoxW - 7.0f, Y, 7.0f, BoxH);

    UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
    UFont* SmallFont = GEngine ? GEngine->GetSmallFont() : nullptr;

    const FString ScoreLine = FString::Printf(
        TEXT("%s   %d - %d   %s    %02d'"),
        UTF8_TO_TCHAR(Setup.homeTeam.shortName.c_str()),
        Rules.homeScore,
        Rules.awayScore,
        UTF8_TO_TCHAR(Setup.awayTeam.shortName.c_str()),
        FMath::FloorToInt(Rules.DisplayMatchMinute()));

    DrawText(ScoreLine, FLinearColor::White, X + 18.0f, Y + 8.0f, Font, 1.15f);

    const TCHAR* OvStr = (Sub->GetOverlayMode() == ELainFunOverlayMode::Full) ? TEXT("FULL")
                       : (Sub->GetOverlayMode() == ELainFunOverlayMode::Minimal) ? TEXT("MIN") : TEXT("OFF");
    const FString SubLine = FString::Printf(
        TEXT("%s/%s vs %s/%s  |  F1 Overlay: %s  |  P/TAB Menu"),
        UTF8_TO_TCHAR(lainfun::FormationToString(Sim.HomeTactics().formation)),
        UTF8_TO_TCHAR(lainfun::PlaystyleToString(Sim.HomeTactics().playstyle)),
        UTF8_TO_TCHAR(lainfun::FormationToString(Sim.AwayTactics().formation)),
        UTF8_TO_TCHAR(lainfun::PlaystyleToString(Sim.AwayTactics().playstyle)),
        OvStr);
    DrawText(SubLine, FLinearColor(0.68f, 0.78f, 0.90f, 1.0f), X + 18.0f, Y + 34.0f, SmallFont, 0.92f);
}

void ALainFunHUD::DrawRadarMinimap(const ULainFunSimSubsystem* Sub)
{
    const auto& Sim = Sub->GetSim();
    const auto& Cfg = Sim.Config();
    const auto& Setup = Sim.Setup();

    const float MapW = 240.0f;
    const float MapH = 155.0f;
    const float X0 = (Canvas->SizeX - MapW) * 0.5f;
    const float Y0 = Canvas->SizeY - MapH - 18.0f;

    DrawRect(FLinearColor(0.05f, 0.18f, 0.09f, 0.78f), X0, Y0, MapW, MapH);
    DrawLine(X0, Y0, X0 + MapW, Y0, FLinearColor(1, 1, 1, 0.45f));
    DrawLine(X0, Y0 + MapH, X0 + MapW, Y0 + MapH, FLinearColor(1, 1, 1, 0.45f));
    DrawLine(X0, Y0, X0, Y0 + MapH, FLinearColor(1, 1, 1, 0.45f));
    DrawLine(X0 + MapW, Y0, X0 + MapW, Y0 + MapH, FLinearColor(1, 1, 1, 0.45f));
    DrawLine(X0 + MapW * 0.5f, Y0, X0 + MapW * 0.5f, Y0 + MapH, FLinearColor(1, 1, 1, 0.35f));

    auto ToRadar = [&](float Wx, float Wy) -> FVector2D
    {
        const float U = (Wx + Cfg.HalfLength()) / Cfg.pitchLength;
        const float V = (Wy + Cfg.HalfWidth()) / Cfg.pitchWidth;
        return FVector2D(X0 + FMath::Clamp(U, 0.0f, 1.0f) * MapW, Y0 + FMath::Clamp(V, 0.0f, 1.0f) * MapH);
    };

    const FLinearColor HomeCol(Setup.homeTeam.primaryColor[0], Setup.homeTeam.primaryColor[1], Setup.homeTeam.primaryColor[2], 1.0f);
    const FLinearColor AwayCol(Setup.awayTeam.primaryColor[0], Setup.awayTeam.primaryColor[1], Setup.awayTeam.primaryColor[2], 1.0f);

    for (const auto& P : Sim.Players())
    {
        if (!P.IsActiveOnPitch()) continue;
        const FVector2D Pt = ToRadar(P.pos.x, P.pos.y);
        const FLinearColor Col = (P.team == lainfun::TeamSide::Home) ? HomeCol : AwayCol;
        DrawRect(Col, Pt.X - 3.0f, Pt.Y - 3.0f, 6.0f, 6.0f);
    }

    const FVector2D BallPt = ToRadar(Sim.Ball().pos.x, Sim.Ball().pos.y);
    DrawRect(FLinearColor::White, BallPt.X - 2.5f, BallPt.Y - 2.5f, 5.0f, 5.0f);
}

void ALainFunHUD::DrawPlayerCard(const ULainFunSimSubsystem* Sub, int32 ControllerIdx, float X, float Y)
{
    const auto& Sim = Sub->GetSim();
    const int32 Pid = Sim.HumanPlayerId(ControllerIdx);
    if (Pid < 0 || Pid >= 22) return;

    const auto& P = Sim.Players()[Pid];
    const float W = 240.0f;
    const float H = 78.0f;

    DrawRect(FLinearColor(0.04f, 0.06f, 0.11f, 0.85f), X, Y, W, H);
    UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;

    const FString Header = FString::Printf(
        TEXT("[%dP] #%d %s (%s · %s)"),
        ControllerIdx + 1,
        P.profile.number,
        UTF8_TO_TCHAR(P.profile.name.c_str()),
        UTF8_TO_TCHAR(lainfun::RoleToString(P.profile.role)),
        (P.profile.foot == lainfun::PreferredFoot::Right) ? TEXT("R") : TEXT("L"));
    DrawText(Header, FLinearColor::White, X + 10.0f, Y + 8.0f, Font, 1.0f);

    // Stamina gauge
    DrawRect(FLinearColor(0.15f, 0.18f, 0.24f, 1.0f), X + 10.0f, Y + 32.0f, W - 20.0f, 10.0f);
    const FLinearColor StamCol = (P.stamina > 0.45f)
        ? FLinearColor(0.16f, 0.84f, 0.36f, 1.0f)
        : FLinearColor(0.95f, 0.24f, 0.20f, 1.0f);
    DrawRect(StamCol, X + 10.0f, Y + 32.0f, (W - 20.0f) * FMath::Clamp(P.stamina, 0.0f, 1.0f), 10.0f);

    // Kick charge bar (Blue-Violet for Stunning Pass/Shot!)
    DrawRect(FLinearColor(0.12f, 0.14f, 0.20f, 1.0f), X + 10.0f, Y + 48.0f, W - 20.0f, 12.0f);
    if (P.chargePower > 0.04f)
    {
        const FLinearColor BarCol = P.chargeIsStunning
            ? FLinearColor(0.62f, 0.24f, 0.98f, 1.0f)
            : (P.chargeIsFinesse ? FLinearColor(0.16f, 0.88f, 0.65f, 1.0f) : FLinearColor(0.98f, 0.82f, 0.14f, 1.0f));
        DrawRect(BarCol, X + 10.0f, Y + 48.0f, (W - 20.0f) * FMath::Clamp(P.chargePower, 0.0f, 1.0f), 12.0f);
    }

    // Live micro-control status tags
    FString Tag;
    if (P.superCancelActive) Tag = TEXT("SUPER CANCEL");
    else if (P.chargeIsStunning) Tag = TEXT("STUNNING KICK");
    else if (P.isMatchUp) Tag = TEXT("MATCH-UP");
    else if (P.isShielding) Tag = TEXT("SHIELDING");
    else if (P.isFinesseDribble) Tag = TEXT("FINESSE DRIBBLE");
    else if (P.isSprinting) Tag = TEXT("SPRINT");

    if (!Tag.IsEmpty())
    {
        DrawText(Tag, FLinearColor(0.24f, 0.80f, 0.98f, 1.0f), X + 10.0f, Y + 62.0f, Font, 0.92f);
    }
}

void ALainFunHUD::DrawEventBanner(const ULainFunSimSubsystem* Sub)
{
    const auto& Rules = Sub->GetSim().Rules();
    if (Rules.bannerTimer <= 0.0f || Rules.lastBannerText.empty()) return;

    UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;
    const FString Msg = UTF8_TO_TCHAR(Rules.lastBannerText.c_str());
    const float W = 380.0f;
    const float H = 48.0f;
    const float X = (Canvas->SizeX - W) * 0.5f;
    const float Y = 88.0f;

    DrawRect(FLinearColor(0.04f, 0.07f, 0.12f, 0.88f), X, Y, W, H);
    DrawRect(FLinearColor(0.98f, 0.80f, 0.14f, 1.0f), X, Y, W, 4.0f);
    DrawText(Msg, FLinearColor::White, X + 24.0f, Y + 12.0f, Font, 1.15f);
}
