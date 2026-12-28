#include "SLainFunMenuWidget.h"

#include "HAL/PlatformTime.h"
#include "LainFunSimSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void SLainFunMenuWidget::Construct(const FArguments& InArgs)
{
    SimSubsystem = InArgs._SimSubsystem;
    OnMatchStarted = InArgs._OnMatchStarted;
    OnResumeRequested = InArgs._OnResumeRequested;

    if (SimSubsystem)
    {
        const auto& Teams = SimSubsystem->GetAvailableTeams();
        if (Teams.size() >= 2)
        {
            HomeTeamIdx = 0;
            AwayTeamIdx = 1;
            HomeFormIdx = static_cast<int32>(Teams[0].defaultFormation);
            HomeStyleIdx = static_cast<int32>(Teams[0].defaultStyle);
            AwayFormIdx = static_cast<int32>(Teams[1].defaultFormation);
            AwayStyleIdx = static_cast<int32>(Teams[1].defaultStyle);
        }
    }

    const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));

    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot()
        .HAlign(HAlign_Fill)
        .VAlign(VAlign_Fill)
        [
            SNew(SBorder)
            .BorderImage(WhiteBrush)
            .BorderBackgroundColor(FLinearColor(0.03f, 0.05f, 0.09f, 0.78f))
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)
            [
                SNew(SBox)
                .WidthOverride(680.0f)
                [
                    SNew(SBorder)
                    .BorderImage(WhiteBrush)
                    .BorderBackgroundColor(FLinearColor(0.07f, 0.10f, 0.16f, 0.96f))
                    .Padding(FMargin(28.0f, 22.0f))
                    [
                        SNew(SVerticalBox)

                        // Header
                        + SVerticalBox::Slot()
                        .AutoHeight()
                        .Padding(0.0f, 0.0f, 0.0f, 14.0f)
                        [
                            SNew(STextBlock)
                            .Text(this, &SLainFunMenuWidget::GetHeaderText)
                            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 22))
                            .ColorAndOpacity(FLinearColor(0.22f, 0.74f, 0.98f, 1.0f))
                        ]

                        + SVerticalBox::Slot().AutoHeight().Padding(0, 3)
                        [
                            MakeRow(TEXT("Match Mode"),
                                    TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SLainFunMenuWidget::GetModeText)),
                                    FOnClicked::CreateSP(this, &SLainFunMenuWidget::OnCycleMode))
                        ]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 3)
                        [
                            MakeRow(TEXT("2P Input Method"),
                                    TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SLainFunMenuWidget::Get2PInputText)),
                                    FOnClicked::CreateSP(this, &SLainFunMenuWidget::OnToggle2PInput))
                        ]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 3)
                        [
                            MakeRow(TEXT("AI Difficulty"),
                                    TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SLainFunMenuWidget::GetDifficultyText)),
                                    FOnClicked::CreateSP(this, &SLainFunMenuWidget::OnCycleDifficulty))
                        ]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 3)
                        [
                            MakeRow(TEXT("Half Length"),
                                    TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SLainFunMenuWidget::GetHalfLengthText)),
                                    FOnClicked::CreateSP(this, &SLainFunMenuWidget::OnCycleHalfLength))
                        ]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 3)
                        [
                            MakeRow(TEXT("Home Club (1P)"),
                                    TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SLainFunMenuWidget::GetHomeTeamText)),
                                    FOnClicked::CreateSP(this, &SLainFunMenuWidget::OnCycleHomeTeam))
                        ]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 3)
                        [
                            SNew(SHorizontalBox)
                            + SHorizontalBox::Slot().FillWidth(0.40f).VAlign(VAlign_Center)
                            [
                                SNew(STextBlock)
                                .Text(FText::FromString(TEXT("Home Formation / Style")))
                                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 13))
                                .ColorAndOpacity(FLinearColor(0.75f, 0.82f, 0.90f, 1.0f))
                            ]
                            + SHorizontalBox::Slot().FillWidth(0.30f).Padding(4, 0)
                            [
                                SNew(SButton)
                                .OnClicked(this, &SLainFunMenuWidget::OnCycleHomeForm)
                                [
                                    SNew(STextBlock)
                                    .Text_Lambda([this]() { return FText::FromString(UTF8_TO_TCHAR(lainfun::FormationToString(static_cast<lainfun::FormationId>(HomeFormIdx)))); })
                                    .Justification(ETextJustify::Center)
                                ]
                            ]
                            + SHorizontalBox::Slot().FillWidth(0.30f).Padding(4, 0)
                            [
                                SNew(SButton)
                                .OnClicked(this, &SLainFunMenuWidget::OnCycleHomeStyle)
                                [
                                    SNew(STextBlock)
                                    .Text_Lambda([this]() { return FText::FromString(UTF8_TO_TCHAR(lainfun::PlaystyleToString(static_cast<lainfun::TeamPlaystyle>(HomeStyleIdx)))); })
                                    .Justification(ETextJustify::Center)
                                ]
                            ]
                        ]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 3)
                        [
                            MakeRow(TEXT("Away Club (2P/AI)"),
                                    TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SLainFunMenuWidget::GetAwayTeamText)),
                                    FOnClicked::CreateSP(this, &SLainFunMenuWidget::OnCycleAwayTeam))
                        ]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 3)
                        [
                            SNew(SHorizontalBox)
                            + SHorizontalBox::Slot().FillWidth(0.40f).VAlign(VAlign_Center)
                            [
                                SNew(STextBlock)
                                .Text(FText::FromString(TEXT("Away Formation / Style")))
                                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 13))
                                .ColorAndOpacity(FLinearColor(0.75f, 0.82f, 0.90f, 1.0f))
                            ]
                            + SHorizontalBox::Slot().FillWidth(0.30f).Padding(4, 0)
                            [
                                SNew(SButton)
                                .OnClicked(this, &SLainFunMenuWidget::OnCycleAwayForm)
                                [
                                    SNew(STextBlock)
                                    .Text_Lambda([this]() { return FText::FromString(UTF8_TO_TCHAR(lainfun::FormationToString(static_cast<lainfun::FormationId>(AwayFormIdx)))); })
                                    .Justification(ETextJustify::Center)
                                ]
                            ]
                            + SHorizontalBox::Slot().FillWidth(0.30f).Padding(4, 0)
                            [
                                SNew(SButton)
                                .OnClicked(this, &SLainFunMenuWidget::OnCycleAwayStyle)
                                [
                                    SNew(STextBlock)
                                    .Text_Lambda([this]() { return FText::FromString(UTF8_TO_TCHAR(lainfun::PlaystyleToString(static_cast<lainfun::TeamPlaystyle>(AwayStyleIdx)))); })
                                    .Justification(ETextJustify::Center)
                                ]
                            ]
                        ]
                        + SVerticalBox::Slot().AutoHeight().Padding(0, 3)
                        [
                            MakeRow(TEXT("3D Debug Overlays (F1)"),
                                    TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SLainFunMenuWidget::GetOverlayText)),
                                    FOnClicked::CreateSP(this, &SLainFunMenuWidget::OnCycleOverlay))
                        ]

                        // Action Buttons
                        + SVerticalBox::Slot()
                        .AutoHeight()
                        .Padding(0.0f, 16.0f, 0.0f, 10.0f)
                        [
                            SNew(SHorizontalBox)
                            + SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 6, 0)
                            [
                                SNew(SButton)
                                .ButtonColorAndOpacity(FLinearColor(0.08f, 0.56f, 0.88f, 1.0f))
                                .ContentPadding(FMargin(12.0f, 10.0f))
                                .OnClicked(this, &SLainFunMenuWidget::OnPrimaryAction)
                                [
                                    SNew(STextBlock)
                                    .Text_Lambda([this]() { return FText::FromString(bPauseMode ? TEXT("RESUME MATCH (P / TAB)") : TEXT("KICK OFF")); })
                                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
                                    .Justification(ETextJustify::Center)
                                    .ColorAndOpacity(FLinearColor::White)
                                ]
                            ]
                            + SHorizontalBox::Slot().FillWidth(0.55f).Padding(6, 0, 0, 0)
                            [
                                SNew(SButton)
                                .ButtonColorAndOpacity(FLinearColor(0.24f, 0.30f, 0.40f, 1.0f))
                                .ContentPadding(FMargin(12.0f, 10.0f))
                                .OnClicked(this, &SLainFunMenuWidget::OnRestartAction)
                                [
                                    SNew(STextBlock)
                                    .Text(FText::FromString(TEXT("NEW MATCH")))
                                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
                                    .Justification(ETextJustify::Center)
                                    .ColorAndOpacity(FLinearColor::White)
                                ]
                            ]
                        ]

                        // PC Keyboard quick cheat-sheet
                        + SVerticalBox::Slot()
                        .AutoHeight()
                        .Padding(0.0f, 6.0f, 0.0f, 0.0f)
                        [
                            SNew(STextBlock)
                            .AutoWrapText(true)
                            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
                            .ColorAndOpacity(FLinearColor(0.60f, 0.68f, 0.78f, 1.0f))
                            .Text(FText::FromString(
                                TEXT("1P Keyboard: WASD Move | J Pass/Press | K Shoot/Volley | L Lofted/Slide | I Through/GK Rush | LShift Sprint/Stunning | Space Match-Up/Shield | E Finesse/2nd Press | Q Switch | Shift+E Super Cancel | T Offside Trap\n")
                                TEXT("2P Split-KB: Arrows Move | Num1/2/3/5 Pass/Shoot/Lofted/Through | RShift Sprint | RCtrl Match-Up | Num4 Finesse | Num6 Switch | Num8 Offside Trap  (or plug in Gamepad)")))
                        ]
                    ]
                ]
            ]
        ]
    ];
}

TSharedRef<SWidget> SLainFunMenuWidget::MakeRow(const FString& Label,
                                                TAttribute<FText> ValueText,
                                                FOnClicked OnClick)
{
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(0.40f).VAlign(VAlign_Center)
        [
            SNew(STextBlock)
            .Text(FText::FromString(Label))
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 13))
            .ColorAndOpacity(FLinearColor(0.75f, 0.82f, 0.90f, 1.0f))
        ]
        + SHorizontalBox::Slot().FillWidth(0.60f).Padding(4, 0)
        [
            SNew(SButton)
            .OnClicked(OnClick)
            [
                SNew(STextBlock)
                .Text(ValueText)
                .Justification(ETextJustify::Center)
            ]
        ];
}

void SLainFunMenuWidget::SetPauseMode(bool bInPauseMode)
{
    bPauseMode = bInPauseMode;
}

FText SLainFunMenuWidget::GetHeaderText() const
{
    return FText::FromString(bPauseMode
        ? TEXT("LAINFUN — PAUSE & LIVE TACTICS")
        : TEXT("LAINFUN — eFOOTBALL 2027 VERTICAL SLICE"));
}

FText SLainFunMenuWidget::GetModeText() const
{
    static const TCHAR* Names[] = { TEXT("11v11 Player vs AI"), TEXT("Local 2P Same-Screen"), TEXT("AI vs AI Tactical Lab") };
    return FText::FromString(Names[ModeIdx % 3]);
}

FText SLainFunMenuWidget::Get2PInputText() const
{
    return FText::FromString(bSplitKeyboard2P ? TEXT("Split Keyboard (Arrows + Numpad)") : TEXT("Gamepad #2 (eFootball 2027 Layout)"));
}

FText SLainFunMenuWidget::GetDifficultyText() const
{
    return FText::FromString(UTF8_TO_TCHAR(lainfun::DifficultyToString(static_cast<lainfun::AIDifficulty>(DifficultyIdx % 3))));
}

FText SLainFunMenuWidget::GetHalfLengthText() const
{
    static const TCHAR* Labels[] = { TEXT("3 min / half (Fast)"), TEXT("5 min / half (Standard)"), TEXT("10 min / half (Full)") };
    return FText::FromString(Labels[HalfMinIdx % 3]);
}

FText SLainFunMenuWidget::GetHomeTeamText() const
{
    if (!SimSubsystem || SimSubsystem->GetAvailableTeams().empty()) return FText::FromString(TEXT("Home FC"));
    const auto& Teams = SimSubsystem->GetAvailableTeams();
    return FText::FromString(UTF8_TO_TCHAR(Teams[HomeTeamIdx % Teams.size()].name.c_str()));
}

FText SLainFunMenuWidget::GetAwayTeamText() const
{
    if (!SimSubsystem || SimSubsystem->GetAvailableTeams().empty()) return FText::FromString(TEXT("Away FC"));
    const auto& Teams = SimSubsystem->GetAvailableTeams();
    return FText::FromString(UTF8_TO_TCHAR(Teams[AwayTeamIdx % Teams.size()].name.c_str()));
}

FText SLainFunMenuWidget::GetHomeTacticsText() const { return FText::GetEmpty(); }
FText SLainFunMenuWidget::GetAwayTacticsText() const { return FText::GetEmpty(); }

FText SLainFunMenuWidget::GetOverlayText() const
{
    if (!SimSubsystem) return FText::FromString(TEXT("Full"));
    switch (SimSubsystem->GetOverlayMode())
    {
        case ELainFunOverlayMode::Full: return FText::FromString(TEXT("Full (PA2 + Match-Up + Offside + Anchors/Runs)"));
        case ELainFunOverlayMode::Minimal: return FText::FromString(TEXT("Minimal (PA2 + Match-Up + Offside + Ball Arc)"));
        case ELainFunOverlayMode::Off: return FText::FromString(TEXT("Off (Clean Pitch)"));
    }
    return FText::FromString(TEXT("Full"));
}

FReply SLainFunMenuWidget::OnCycleMode() { ModeIdx = (ModeIdx + 1) % 3; return FReply::Handled(); }
FReply SLainFunMenuWidget::OnToggle2PInput()
{
    bSplitKeyboard2P = !bSplitKeyboard2P;
    if (SimSubsystem) SimSubsystem->SetUseSplitKeyboardFor2P(bSplitKeyboard2P);
    return FReply::Handled();
}
FReply SLainFunMenuWidget::OnCycleDifficulty() { DifficultyIdx = (DifficultyIdx + 1) % 3; return FReply::Handled(); }
FReply SLainFunMenuWidget::OnCycleHalfLength() { HalfMinIdx = (HalfMinIdx + 1) % 3; return FReply::Handled(); }

FReply SLainFunMenuWidget::OnCycleHomeTeam()
{
    if (SimSubsystem && !SimSubsystem->GetAvailableTeams().empty())
    {
        const int32 N = static_cast<int32>(SimSubsystem->GetAvailableTeams().size());
        HomeTeamIdx = (HomeTeamIdx + 1) % N;
        HomeFormIdx = static_cast<int32>(SimSubsystem->GetAvailableTeams()[HomeTeamIdx].defaultFormation);
        HomeStyleIdx = static_cast<int32>(SimSubsystem->GetAvailableTeams()[HomeTeamIdx].defaultStyle);
    }
    return FReply::Handled();
}

FReply SLainFunMenuWidget::OnCycleAwayTeam()
{
    if (SimSubsystem && !SimSubsystem->GetAvailableTeams().empty())
    {
        const int32 N = static_cast<int32>(SimSubsystem->GetAvailableTeams().size());
        AwayTeamIdx = (AwayTeamIdx + 1) % N;
        AwayFormIdx = static_cast<int32>(SimSubsystem->GetAvailableTeams()[AwayTeamIdx].defaultFormation);
        AwayStyleIdx = static_cast<int32>(SimSubsystem->GetAvailableTeams()[AwayTeamIdx].defaultStyle);
    }
    return FReply::Handled();
}

FReply SLainFunMenuWidget::OnCycleHomeForm()
{
    HomeFormIdx = (HomeFormIdx + 1) % 3;
    if (bPauseMode && SimSubsystem)
    {
        SimSubsystem->SetTeamTacticsLive(lainfun::TeamSide::Home,
                                         static_cast<lainfun::FormationId>(HomeFormIdx),
                                         static_cast<lainfun::TeamPlaystyle>(HomeStyleIdx));
    }
    return FReply::Handled();
}

FReply SLainFunMenuWidget::OnCycleHomeStyle()
{
    HomeStyleIdx = (HomeStyleIdx + 1) % 3;
    if (bPauseMode && SimSubsystem)
    {
        SimSubsystem->SetTeamTacticsLive(lainfun::TeamSide::Home,
                                         static_cast<lainfun::FormationId>(HomeFormIdx),
                                         static_cast<lainfun::TeamPlaystyle>(HomeStyleIdx));
    }
    return FReply::Handled();
}

FReply SLainFunMenuWidget::OnCycleAwayForm()
{
    AwayFormIdx = (AwayFormIdx + 1) % 3;
    if (bPauseMode && SimSubsystem)
    {
        SimSubsystem->SetTeamTacticsLive(lainfun::TeamSide::Away,
                                         static_cast<lainfun::FormationId>(AwayFormIdx),
                                         static_cast<lainfun::TeamPlaystyle>(AwayStyleIdx));
    }
    return FReply::Handled();
}

FReply SLainFunMenuWidget::OnCycleAwayStyle()
{
    AwayStyleIdx = (AwayStyleIdx + 1) % 3;
    if (bPauseMode && SimSubsystem)
    {
        SimSubsystem->SetTeamTacticsLive(lainfun::TeamSide::Away,
                                         static_cast<lainfun::FormationId>(AwayFormIdx),
                                         static_cast<lainfun::TeamPlaystyle>(AwayStyleIdx));
    }
    return FReply::Handled();
}

FReply SLainFunMenuWidget::OnCycleOverlay()
{
    if (SimSubsystem) SimSubsystem->CycleOverlayMode();
    return FReply::Handled();
}

FReply SLainFunMenuWidget::OnPrimaryAction()
{
    if (bPauseMode)
    {
        if (SimSubsystem)
        {
            SimSubsystem->SetTeamTacticsLive(lainfun::TeamSide::Home,
                                             static_cast<lainfun::FormationId>(HomeFormIdx),
                                             static_cast<lainfun::TeamPlaystyle>(HomeStyleIdx));
            SimSubsystem->SetTeamTacticsLive(lainfun::TeamSide::Away,
                                             static_cast<lainfun::FormationId>(AwayFormIdx),
                                             static_cast<lainfun::TeamPlaystyle>(AwayStyleIdx));
            SimSubsystem->SetMenuOpen(false);
            SimSubsystem->SetMatchPaused(false);
        }
        OnResumeRequested.ExecuteIfBound();
        return FReply::Handled();
    }
    return OnRestartAction();
}

FReply SLainFunMenuWidget::OnRestartAction()
{
    if (!SimSubsystem) return FReply::Handled();

    static constexpr float HalfDurations[] = { 180.0f, 300.0f, 600.0f };
    lainfun::MatchSetupConfig Setup;
    Setup.controlMode = static_cast<lainfun::MatchControlMode>(ModeIdx % 3);
    Setup.aiDifficulty = static_cast<lainfun::AIDifficulty>(DifficultyIdx % 3);
    Setup.halfDurationRealSec = HalfDurations[HalfMinIdx % 3];
    Setup.homeFormation = static_cast<lainfun::FormationId>(HomeFormIdx % 3);
    Setup.homePlaystyle = static_cast<lainfun::TeamPlaystyle>(HomeStyleIdx % 3);
    Setup.awayFormation = static_cast<lainfun::FormationId>(AwayFormIdx % 3);
    Setup.awayPlaystyle = static_cast<lainfun::TeamPlaystyle>(AwayStyleIdx % 3);
    Setup.randomSeed = static_cast<uint64>(FPlatformTime::Cycles64() ^ 0x2027BEEFULL);

    const auto& Teams = SimSubsystem->GetAvailableTeams();
    if (!Teams.empty())
    {
        Setup.homeTeam = Teams[HomeTeamIdx % Teams.size()];
        Setup.awayTeam = Teams[AwayTeamIdx % Teams.size()];
    }

    SimSubsystem->SetUseSplitKeyboardFor2P(bSplitKeyboard2P);
    SimSubsystem->StartNewMatch(Setup);
    bPauseMode = true;
    OnMatchStarted.ExecuteIfBound();
    return FReply::Handled();
}
