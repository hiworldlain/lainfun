#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "LainFunSimCore/MatchSimulation.h"

class ULainFunSimSubsystem;

class LAINFUN_API SLainFunMenuWidget : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SLainFunMenuWidget) {}
        SLATE_ARGUMENT(ULainFunSimSubsystem*, SimSubsystem)
        SLATE_EVENT(FSimpleDelegate, OnMatchStarted)
        SLATE_EVENT(FSimpleDelegate, OnResumeRequested)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    void SetPauseMode(bool bInPauseMode);

private:
    ULainFunSimSubsystem* SimSubsystem = nullptr;
    FSimpleDelegate OnMatchStarted;
    FSimpleDelegate OnResumeRequested;

    bool bPauseMode = false;
    int32 ModeIdx = 0;         // 0=1P vs AI, 1=Local 2P, 2=AI vs AI
    int32 DifficultyIdx = 1;   // 0=Beginner, 1=Standard, 2=Superstar
    int32 HalfMinIdx = 1;      // 0=3m, 1=5m, 2=10m
    int32 HomeTeamIdx = 0;
    int32 AwayTeamIdx = 1;
    int32 HomeFormIdx = 0;
    int32 HomeStyleIdx = 0;
    int32 AwayFormIdx = 1;
    int32 AwayStyleIdx = 2;
    bool bSplitKeyboard2P = true;

    FText GetHeaderText() const;
    FText GetModeText() const;
    FText Get2PInputText() const;
    FText GetDifficultyText() const;
    FText GetHalfLengthText() const;
    FText GetHomeTeamText() const;
    FText GetAwayTeamText() const;
    FText GetHomeTacticsText() const;
    FText GetAwayTacticsText() const;
    FText GetOverlayText() const;

    FReply OnCycleMode();
    FReply OnToggle2PInput();
    FReply OnCycleDifficulty();
    FReply OnCycleHalfLength();
    FReply OnCycleHomeTeam();
    FReply OnCycleAwayTeam();
    FReply OnCycleHomeForm();
    FReply OnCycleHomeStyle();
    FReply OnCycleAwayForm();
    FReply OnCycleAwayStyle();
    FReply OnCycleOverlay();
    FReply OnPrimaryAction();
    FReply OnRestartAction();

    TSharedRef<SWidget> MakeRow(const FString& Label,
                                TAttribute<FText> ValueText,
                                FOnClicked OnClick);
};
