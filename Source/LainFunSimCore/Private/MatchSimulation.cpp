#include "LainFunSimCore/MatchSimulation.h"

#include <cmath>

namespace lainfun {

MatchSimulation::MatchSimulation(const PhysicsConfig& cfg) : cfg_(cfg) {}

void MatchSimulation::StartMatch(const MatchSetupConfig& setup) {
    setup_ = setup;
    rng_.Reseed(setup.randomSeed);

    rules_ = MatchRuleState{};
    rules_.halfDurationRealSec = std::max(setup.halfDurationRealSec, 10.0f);
    rules_.stoppageRealSec = std::max(rules_.halfDurationRealSec * 0.03f, 3.0f);
    rules_.phase = MatchPhase::KickOff;
    rules_.halfNumber = 1;
    rules_.restartTeam = TeamSide::Home;
    rules_.restartSpot = {0.0f, 0.0f};
    rules_.lastBannerText = "KICK OFF";
    rules_.bannerTimer = 2.0f;

    homeTactics_ = TeamTacticalState{};
    homeTactics_.formation = setup.homeFormation;
    homeTactics_.playstyle = setup.homePlaystyle;

    awayTactics_ = TeamTacticalState{};
    awayTactics_.formation = setup.awayFormation;
    awayTactics_.playstyle = setup.awayPlaystyle;

    stats_ = MatchStats{};
    simTimeSec_ = 0.0f;
    lastPasserId_ = -1;
    pendingPassCounted_ = false;
    lastShotWasCloseRange_ = false;
    gkHoldTimer_[0] = 0.0f;
    gkHoldTimer_[1] = 0.0f;
    lastPA2Overlay_ = PA2TargetResult{};
    predictedArc_.clear();

    // Populate all 22 players from TeamProfile (11 Home + 11 Away)
    for (int side = 0; side < 2; ++side) {
        const TeamProfile& tProf = (side == 0) ? setup.homeTeam : setup.awayTeam;
        for (int slot = 0; slot < 11; ++slot) {
            const int pid = side * 11 + slot;
            auto& p = players_[pid];
            p = PlayerRuntimeState{};
            p.playerId = pid;
            p.team = (side == 0) ? TeamSide::Home : TeamSide::Away;
            p.slotIndex = slot;
            if (static_cast<size_t>(slot) < tProf.players.size()) {
                p.profile = tProf.players[slot];
            } else {
                p.profile.name = "Player_" + std::to_string(pid);
                p.profile.number = slot + 1;
                p.profile.role = (slot == 0) ? PlayerRole::GK : PlayerRole::CMF;
            }
            p.stamina = 1.0f;
        }
    }

    p1ControlledId_ = (setup.controlMode != MatchControlMode::AIvsAI) ? 9 : -1;
    p2ControlledId_ = (setup.controlMode == MatchControlMode::Local2P) ? 20 : -1;

    MatchRules::ArrangePlayersForRestart(rules_, players_, ball_, homeTactics_, awayTactics_, cfg_);

    recorder_.Clear();
    if (setup.recordReplay) {
        recorder_.SetMetadata(setup.homeTeam, setup.awayTeam,
                              setup.homeFormation, setup.homePlaystyle,
                              setup.awayFormation, setup.awayPlaystyle,
                              cfg_.pitchLength, cfg_.pitchWidth);
    }
}

void MatchSimulation::SetTeamTactics(TeamSide team, FormationId formation, TeamPlaystyle playstyle) {
    TeamTacticalState& tac = (team == TeamSide::Home) ? homeTactics_ : awayTactics_;
    tac.formation = formation;
    tac.playstyle = playstyle;
}

void MatchSimulation::TriggerOffsideTrap(TeamSide team) {
    TeamTacticalState& tac = (team == TeamSide::Home) ? homeTactics_ : awayTactics_;
    tac.offsideTrapTimer = cfg_.offsideTrapDurationSec;
}

void MatchSimulation::RecordKickTelemetry(const KickExecutionEvent& ev, TeamSide team) {
    if (!ev.kicked) return;
    TeamMatchStats& ts = (team == TeamSide::Home) ? stats_.home : stats_.away;
    if (ev.wasStunning) ++ts.stunningKicks;
    if (ev.wasDynamicVolley) ++ts.dynamicVolleys;

    if (ev.kind == BallKickKind::NormalShot || ev.kind == BallKickKind::FinesseShot ||
        ev.kind == BallKickKind::StunningShot || ev.kind == BallKickKind::DynamicVolley) {
        ++ts.shots;
        const float oppGoalX = rules_.AttackDirX(team) * cfg_.HalfLength();
        const float shotDist = Vec2::Distance(ball_.kickOrigin.XY(), Vec2{oppGoalX, 0.0f});
        lastShotWasCloseRange_ = (shotDist <= cfg_.gkCloseRangeDistance);
        lastShotTeam_ = team;
        if (lastShotWasCloseRange_) ++ts.closeRangeShots;

        // Estimate whether shot is aimed inside frame for shots-on-target stat
        const float dx = std::fabs(oppGoalX - ball_.kickOrigin.x);
        const float vx = std::fabs(ball_.vel.x);
        if (vx > 1.0f) {
            const float projY = ball_.kickOrigin.y + ball_.vel.y * (dx / vx);
            if (std::fabs(projY) <= cfg_.goalWidth * 0.5f + 0.4f) {
                ++ts.shotsOnTarget;
            }
        }
        pendingPassCounted_ = false;
    } else if (ev.kind == BallKickKind::GroundPass || ev.kind == BallKickKind::ThroughPass ||
               ev.kind == BallKickKind::LoftedPass || ev.kind == BallKickKind::StunningPass) {
        ++ts.passesAttempted;
        lastPasserId_ = ev.kickerPlayerId;
        lastPasserTeam_ = team;
        pendingPassCounted_ = true;
    }
}

void MatchSimulation::UpdateHumanCursorSelection(const PlayerInputFrame& p1Input, const PlayerInputFrame& p2Input) {
    for (auto& p : players_) {
        p.isControlledByHuman = false;
        p.humanControllerIndex = -1;
        p.isSecondManPress = false;
    }

    auto assignController = [&](int ctrlIdx, TeamSide side, const PlayerInputFrame& inp, int& controlledId) {
        // If our team owns the ball, always control the ball carrier (unless carrier is GK during quick auto)
        if (ball_.ownerPlayerId >= 0 && players_[ball_.ownerPlayerId].team == side) {
            controlledId = ball_.ownerPlayerId;
        } else if (ball_.ownerPlayerId < 0 && ball_.lastTouchTeam == side &&
                   ball_.intendedReceiverId >= 0 && players_[ball_.intendedReceiverId].IsActiveOnPitch() &&
                   !inp.switchCursorPressed && !inp.superCancelHeld) {
            controlledId = ball_.intendedReceiverId;
        } else {
            // Switch cursor on Q / L1 press OR if current controlled player is red-carded/invalid
            if (controlledId < 0 || !players_[controlledId].IsActiveOnPitch() || inp.switchCursorPressed) {
                const int nextId = TacticalAI::SelectBestDefender(side, ball_, players_, inp.switchCursorPressed ? controlledId : -1);
                if (nextId >= 0) controlledId = nextId;
            }
        }

        if (controlledId >= 0 && players_[controlledId].IsActiveOnPitch()) {
            players_[controlledId].isControlledByHuman = true;
            players_[controlledId].humanControllerIndex = ctrlIdx;

            // Manual Offside Trap trigger (T / D-Pad)
            if (inp.offsideTrapPressed) {
                TriggerOffsideTrap(side);
            }

            // 2nd-Man Press (E / R1 held off-ball!)
            const bool teamHasBall = (ball_.ownerPlayerId >= 0 && players_[ball_.ownerPlayerId].team == side);
            if (!teamHasBall && inp.finesseHeld && !inp.superCancelHeld) {
                const int helperId = TacticalAI::SelectBestDefender(side, ball_, players_, controlledId);
                if (helperId >= 0) {
                    players_[helperId].isSecondManPress = true;
                    TeamTacticalState& tac = (side == TeamSide::Home) ? homeTactics_ : awayTactics_;
                    tac.secondManPressPlayerId = helperId;
                }
            }
        }
    };

    homeTactics_.secondManPressPlayerId = -1;
    awayTactics_.secondManPressPlayerId = -1;

    if (setup_.controlMode == MatchControlMode::PlayerVsAI) {
        assignController(0, TeamSide::Home, p1Input, p1ControlledId_);
        p2ControlledId_ = -1;
    } else if (setup_.controlMode == MatchControlMode::Local2P) {
        assignController(0, TeamSide::Home, p1Input, p1ControlledId_);
        assignController(1, TeamSide::Away, p2Input, p2ControlledId_);
    } else {
        p1ControlledId_ = -1;
        p2ControlledId_ = -1;
    }
}

void MatchSimulation::HandleLooseBallPickup() {
    if (ball_.ownerPlayerId >= 0) return;

    int bestPicker = -1;
    float bestDist = 0.92f;
    for (auto& p : players_) {
        if (!p.IsActiveOnPitch() || p.IsGoalkeeper()) continue;
        if (p.dribbleTouchCooldown > 0.0f || p.imbalanceTimer > 0.0f || p.slideTackleTimer > 0.0f) continue;
        if (p.playerId == ball_.lastTouchPlayerId && ball_.timeSinceKick < 0.22f) continue;
        // Super Cancel allows player to intentionally let ball roll past / refuse magnetic lock!
        if (p.superCancelActive) continue;
        if (ball_.pos.z > 1.38f) continue;

        const float d = Vec2::Distance(p.pos.XY(), ball_.pos.XY());
        if (d < bestDist) {
            bestDist = d;
            bestPicker = p.playerId;
        }
    }

    if (bestPicker < 0) return;

    auto& picker = players_[bestPicker];

    // Check IFAB Law 11 Offside on pass reception!
    if (MatchRules::CheckOffsideInfringement(rules_, picker, ball_)) {
        TeamMatchStats& offStats = (picker.team == TeamSide::Home) ? stats_.home : stats_.away;
        ++offStats.offsides;
        ++stats_.restartCount;
        rules_.phase = MatchPhase::FreeKick;
        rules_.restartTeam = OppositeSide(picker.team);
        rules_.restartSpot = picker.pos.XY();
        rules_.phaseTimer = 0.0f;
        rules_.lastBannerText = "OFFSIDE";
        rules_.bannerTimer = 2.0f;
        MatchRules::ArrangePlayersForRestart(rules_, players_, ball_, homeTactics_, awayTactics_, cfg_);
        return;
    }

    // Track pass completion statistic
    if (pendingPassCounted_) {
        if (picker.team == lastPasserTeam_ && picker.playerId != lastPasserId_) {
            TeamMatchStats& ts = (picker.team == TeamSide::Home) ? stats_.home : stats_.away;
            ++ts.passesCompleted;
        }
        pendingPassCounted_ = false;
    }

    // Clear offside flag once an opponent plays the ball
    if (rules_.offside.active && picker.team != rules_.offside.kickingTeam) {
        rules_.offside.active = false;
    }

    // Trigger Quick Counter surge if team just won possession from opponent!
    if (picker.team != prevPossessionTeam_) {
        TeamTacticalState& tac = (picker.team == TeamSide::Home) ? homeTactics_ : awayTactics_;
        if (tac.playstyle == TeamPlaystyle::QuickCounter) {
            tac.counterSurgeTimer = 4.5f;
        }
        prevPossessionTeam_ = picker.team;
    }

    const Vec2 desiredExit = (picker.vel.XY().LengthSq() > 0.25f) ? picker.vel.XY().Normalized() : DirFromYaw(picker.facingYaw);
    PlayerKinematics::ApplyFirstTouchTrap(picker, ball_, cfg_, desiredExit);
}

void MatchSimulation::HandleRestartExecution(const PlayerInputFrame& p1Input, const PlayerInputFrame& p2Input) {
    rules_.phaseTimer += kControlDt;

    if (rules_.phase == MatchPhase::GoalCelebration) {
        if (rules_.phaseTimer >= 2.2f) {
            rules_.phase = MatchPhase::KickOff;
            rules_.phaseTimer = 0.0f;
            rules_.lastBannerText = "KICK OFF";
            rules_.bannerTimer = 1.2f;
            MatchRules::ArrangePlayersForRestart(rules_, players_, ball_, homeTactics_, awayTactics_, cfg_);
        }
        return;
    }

    if (rules_.phase == MatchPhase::HalfTime) {
        if (rules_.phaseTimer >= 2.5f) {
            rules_.halfNumber = 2;
            rules_.halfElapsedRealSec = 0.0f;
            rules_.phase = MatchPhase::KickOff;
            rules_.restartTeam = TeamSide::Away;
            rules_.restartSpot = {0.0f, 0.0f};
            rules_.phaseTimer = 0.0f;
            rules_.lastBannerText = "SECOND HALF";
            rules_.bannerTimer = 2.0f;
            MatchRules::ArrangePlayersForRestart(rules_, players_, ball_, homeTactics_, awayTactics_, cfg_);
        }
        return;
    }

    if (rules_.phase == MatchPhase::FullTime) {
        return;
    }

    // Brief staging settle before kick execution
    if (rules_.phaseTimer < 0.45f) return;

    auto& taker = players_[rules_.restartTakerId];
    const bool humanControlled =
        (setup_.controlMode == MatchControlMode::PlayerVsAI && taker.team == TeamSide::Home) ||
        (setup_.controlMode == MatchControlMode::Local2P);

    const PlayerInputFrame& activeInput = (taker.team == TeamSide::Home) ? p1Input : p2Input;
    const bool humanTriggered = humanControlled &&
        (activeInput.passShortHeld || activeInput.passShortReleased ||
         activeInput.throughHeld || activeInput.throughReleased ||
         activeInput.loftedHeld || activeInput.loftedReleased ||
         activeInput.shootHeld || activeInput.shootReleased);

    // AI executes cleanly at 0.75s; idle human auto-executes at 3.2s to guarantee zero deadlock!
    const bool autoTrigger = (!humanControlled && rules_.phaseTimer >= 0.75f) ||
                             (humanControlled && rules_.phaseTimer >= 3.2f);

    if (!humanTriggered && !autoTrigger) return;

    const float attDir = rules_.AttackDirX(taker.team);
    const bool offsideExempt = (rules_.phase == MatchPhase::GoalKick ||
                                rules_.phase == MatchPhase::CornerKick ||
                                rules_.phase == MatchPhase::ThrowIn ||
                                rules_.phase == MatchPhase::KickOff);

    KickExecutionEvent ev;
    if (rules_.phase == MatchPhase::PenaltyKick) {
        const Vec2 aim = (humanTriggered && activeInput.HasMoveInput())
            ? activeInput.MoveVec()
            : Vec2{attDir, rng_.NextUnit() < 0.5f ? -0.78f : 0.78f}.Normalized();
        ev = PassAndShot::ExecuteShot(taker, 0.72f, false, true, false, aim, attDir, ball_, cfg_, rng_);
    } else if (rules_.phase == MatchPhase::FreeKick &&
               Vec2::Distance(taker.pos.XY(), Vec2{attDir * cfg_.HalfLength(), 0.0f}) < 27.0f &&
               ((humanTriggered && (activeInput.shootHeld || activeInput.shootReleased)) || (!humanTriggered && rng_.NextUnit() < 0.65f))) {
        const Vec2 aim = (humanTriggered && activeInput.HasMoveInput())
            ? activeInput.MoveVec()
            : Vec2{attDir, rng_.NextRange(-0.75f, 0.75f)}.Normalized();
        ev = PassAndShot::ExecuteShot(taker, 0.66f, false, true, false, aim, attDir, ball_, cfg_, rng_);
    } else if (rules_.phase == MatchPhase::CornerKick) {
        // Whipped lofted cross into the penalty box!
        const Vec2 boxTarget{attDir * (cfg_.HalfLength() - 10.5f), rng_.NextRange(-6.0f, 6.0f)};
        const Vec2 aim = (boxTarget - taker.pos.XY()).Normalized();
        ev = PassAndShot::ExecutePass(taker, ActionChargeType::LoftedPass, 0.74f, false, aim, ball_, players_, cfg_, rng_);
    } else if (rules_.phase == MatchPhase::GoalKick) {
        const Vec2 aim = Vec2{attDir, rng_.NextRange(-0.55f, 0.55f)}.Normalized();
        const ActionChargeType pType = (rng_.NextUnit() < 0.55f) ? ActionChargeType::ShortPass : ActionChargeType::LoftedPass;
        ev = PassAndShot::ExecutePass(taker, pType, 0.60f, false, aim, ball_, players_, cfg_, rng_);
    } else {
        // KickOff / ThrowIn / Deep FreeKick -> clean pass to teammate
        Vec2 aim = (humanTriggered && activeInput.HasMoveInput()) ? activeInput.MoveVec() : Vec2{attDir, 0.0f};
        if (rules_.phase == MatchPhase::KickOff) {
            aim = Vec2{-attDir * 0.8f, 0.35f}.Normalized();  // Authentic backwards/sideways kickoff pass!
        } else if (rules_.phase == MatchPhase::ThrowIn) {
            aim = Vec2{attDir * 0.35f, (taker.pos.y >= 0.0f ? -0.94f : 0.94f)}.Normalized();
        }
        ev = PassAndShot::ExecutePass(taker, ActionChargeType::ShortPass, 0.42f, false, aim, ball_, players_, cfg_, rng_);
    }

    RecordKickTelemetry(ev, taker.team);
    MatchRules::CaptureOffsideSnapshot(rules_, taker, ball_, players_, cfg_, offsideExempt);
    rules_.phase = MatchPhase::InPlay;
    rules_.phaseTimer = 0.0f;
}

void MatchSimulation::HandleGoalkeeperDistribution(int gkIdx, float dt) {
    auto& gk = players_[gkIdx];
    const int teamIdx = (gk.team == TeamSide::Home) ? 0 : 1;
    if (!gk.hasBall || ball_.ownerPlayerId != gk.playerId) {
        gkHoldTimer_[teamIdx] = 0.0f;
        return;
    }

    gkHoldTimer_[teamIdx] += dt;
    if (gkHoldTimer_[teamIdx] < 0.65f) return;

    const float attDir = rules_.AttackDirX(gk.team);
    const Vec2 aim = Vec2{attDir, rng_.NextRange(-0.65f, 0.65f)}.Normalized();
    const TeamTacticalState& tac = (gk.team == TeamSide::Home) ? homeTactics_ : awayTactics_;
    const ActionChargeType pType = (tac.playstyle == TeamPlaystyle::Possession)
        ? ActionChargeType::ShortPass : ActionChargeType::LoftedPass;
    const KickExecutionEvent ev = PassAndShot::ExecutePass(gk, pType, 0.62f, false, aim, ball_, players_, cfg_, rng_);
    RecordKickTelemetry(ev, gk.team);
    MatchRules::CaptureOffsideSnapshot(rules_, gk, ball_, players_, cfg_, false);
    gkHoldTimer_[teamIdx] = 0.0f;
}

void MatchSimulation::CheckNaNSanity() {
    auto bad = [](float v) { return !std::isfinite(v); };
    if (bad(ball_.pos.x) || bad(ball_.pos.y) || bad(ball_.pos.z) ||
        bad(ball_.vel.x) || bad(ball_.vel.y) || bad(ball_.vel.z)) {
        ++stats_.nanCount;
        ball_.pos = {0.0f, 0.0f, cfg_.ballRadius};
        ball_.vel = {0.0f, 0.0f, 0.0f};
        ball_.spin = {0.0f, 0.0f, 0.0f};
    }
    for (auto& p : players_) {
        if (bad(p.pos.x) || bad(p.pos.y) || bad(p.vel.x) || bad(p.vel.y)) {
            ++stats_.nanCount;
            p.pos = Vec3{p.formationAnchor, 0.0f};
            p.vel = {0.0f, 0.0f, 0.0f};
        }
    }
}

void MatchSimulation::StepFrame(const PlayerInputFrame& p1Input, const PlayerInputFrame& p2Input) {
    if (rules_.phase == MatchPhase::FullTime) return;

    simTimeSec_ += kControlDt;
    ++stats_.totalFrames;
    if (rules_.bannerTimer > 0.0f) rules_.bannerTimer = std::max(0.0f, rules_.bannerTimer - kControlDt);
    if (homeTactics_.offsideTrapTimer > 0.0f) homeTactics_.offsideTrapTimer = std::max(0.0f, homeTactics_.offsideTrapTimer - kControlDt);
    if (awayTactics_.offsideTrapTimer > 0.0f) awayTactics_.offsideTrapTimer = std::max(0.0f, awayTactics_.offsideTrapTimer - kControlDt);
    if (homeTactics_.counterSurgeTimer > 0.0f) homeTactics_.counterSurgeTimer = std::max(0.0f, homeTactics_.counterSurgeTimer - kControlDt);
    if (awayTactics_.counterSurgeTimer > 0.0f) awayTactics_.counterSurgeTimer = std::max(0.0f, awayTactics_.counterSurgeTimer - kControlDt);

    // Update live offside lines every frame (also rendered by UE5 & 2D replay overlays!)
    homeTactics_.offsideLineX = TacticalAI::ComputeOffsideLineX(TeamSide::Home, rules_.HomeAttackDirX(), players_, cfg_);
    awayTactics_.offsideLineX = TacticalAI::ComputeOffsideLineX(TeamSide::Away, rules_.AwayAttackDirX(), players_, cfg_);

    // Handle dead-ball / celebration / half-time phases
    if (rules_.phase != MatchPhase::InPlay) {
        HandleRestartExecution(p1Input, p2Input);
        if (setup_.recordReplay) {
            recorder_.CaptureFrame(simTimeSec_, rules_, ball_, players_, homeTactics_, awayTactics_, lastPA2Overlay_);
        }
        return;
    }

    // Advance match clock during live play
    rules_.halfElapsedRealSec += kControlDt;
    if (rules_.halfElapsedRealSec >= rules_.halfDurationRealSec + rules_.stoppageRealSec) {
        if (rules_.halfNumber == 1) {
            rules_.phase = MatchPhase::HalfTime;
            rules_.phaseTimer = 0.0f;
            rules_.lastBannerText = "HALF TIME";
            rules_.bannerTimer = 2.5f;
        } else {
            rules_.phase = MatchPhase::FullTime;
            rules_.phaseTimer = 0.0f;
            rules_.lastBannerText = "FULL TIME";
            rules_.bannerTimer = 10.0f;
        }
        if (setup_.recordReplay) {
            recorder_.CaptureFrame(simTimeSec_, rules_, ball_, players_, homeTactics_, awayTactics_, lastPA2Overlay_);
        }
        return;
    }

    // Possession & defensive line telemetry
    if (ball_.ownerPlayerId >= 0) {
        if (players_[ball_.ownerPlayerId].team == TeamSide::Home) {
            stats_.home.possessionTicks += 1.0f;
        } else {
            stats_.away.possessionTicks += 1.0f;
        }
    }
    stats_.home.avgDefLineXSum += homeTactics_.offsideLineX * rules_.HomeAttackDirX();
    ++stats_.home.avgDefLineSamples;
    stats_.away.avgDefLineXSum += awayTactics_.offsideLineX * rules_.AwayAttackDirX();
    ++stats_.away.avgDefLineSamples;

    UpdateHumanCursorSelection(p1Input, p2Input);

    // 1) Compute inputs and kick actions for all 20 outfield players
    std::array<bool, 22> pressRequested{};
    lastPA2Overlay_.valid = false;

    for (auto& p : players_) {
        if (!p.IsActiveOnPitch() || p.IsGoalkeeper()) continue;

        const float attDir = rules_.AttackDirX(p.team);
        const TeamTacticalState& ownTac = (p.team == TeamSide::Home) ? homeTactics_ : awayTactics_;
        const TeamTacticalState& oppTac = (p.team == TeamSide::Home) ? awayTactics_ : homeTactics_;

        if (p.isControlledByHuman) {
            const PlayerInputFrame& inp = (p.humanControllerIndex == 0) ? p1Input : p2Input;
            PlayerKinematics::StepPlayerMovement(p, inp, ball_, cfg_, kControlDt);

            // Off-ball defending actions for human player
            if (!p.hasBall) {
                if (inp.passShortHeld) pressRequested[p.playerId] = true;
                if (inp.loftedReleased || inp.loftedHeld) {
                    PhysicalDefense::TryStartSlideTackle(p, inp.HasMoveInput() ? inp.MoveVec() : DirFromYaw(p.facingYaw), cfg_);
                }
            }

            PA2TargetResult overlay;
            const KickExecutionEvent kev = PassAndShot::UpdatePlayerKickControls(
                p, inp, ball_, players_, cfg_, attDir, rng_, kControlDt, &overlay);
            if (overlay.valid) {
                lastPA2Overlay_ = overlay;
            }
            if (kev.kicked) {
                RecordKickTelemetry(kev, p.team);
                MatchRules::CaptureOffsideSnapshot(rules_, p, ball_, players_, cfg_, false);
            }
        } else {
            bool aiPress = false;
            bool aiSlide = false;
            KickExecutionEvent aiKick;
            const PlayerInputFrame aiInput = TacticalAI::ComputeAIInput(
                p, players_, ball_, ownTac, oppTac, attDir, setup_.aiDifficulty, cfg_, rng_, kControlDt,
                aiPress, aiSlide, aiKick);
            pressRequested[p.playerId] = aiPress;
            if (aiSlide) {
                PhysicalDefense::TryStartSlideTackle(p, DirFromYaw(p.facingYaw), cfg_);
            }
            if (aiKick.kicked) {
                RecordKickTelemetry(aiKick, p.team);
                MatchRules::CaptureOffsideSnapshot(rules_, p, ball_, players_, cfg_, false);
            }
            PlayerKinematics::StepPlayerMovement(p, aiInput, ball_, cfg_, kControlDt);
        }
    }

    // 2) Step Goalkeepers (v6.2 realism + manual GK rush via holding I / Triangle off-ball)
    const bool homeHumanRush = (setup_.controlMode != MatchControlMode::AIvsAI) &&
                               (ball_.ownerPlayerId < 0 || players_[ball_.ownerPlayerId].team != TeamSide::Home) &&
                               p1Input.throughHeld;
    const bool awayHumanRush = (setup_.controlMode == MatchControlMode::Local2P) &&
                               (ball_.ownerPlayerId < 0 || players_[ball_.ownerPlayerId].team != TeamSide::Away) &&
                               p2Input.throughHeld;

    const float homeGoalX = -rules_.HomeAttackDirX() * cfg_.HalfLength();
    const float awayGoalX = -rules_.AwayAttackDirX() * cfg_.HalfLength();

    const GkSaveEvent homeGkEv = GoalkeeperAI::StepGoalkeeper(
        players_[0], ball_, players_, cfg_, homeGoalX, homeHumanRush, rng_, kControlDt);
    const GkSaveEvent awayGkEv = GoalkeeperAI::StepGoalkeeper(
        players_[11], ball_, players_, cfg_, awayGoalX, awayHumanRush, rng_, kControlDt);

    if (homeGkEv.saved) {
        ++stats_.home.gkSaves;
        if (homeGkEv.parriedRebound) ++stats_.home.gkRebounds;
    }
    if (awayGkEv.saved) {
        ++stats_.away.gkSaves;
        if (awayGkEv.parriedRebound) ++stats_.away.gkRebounds;
    }

    HandleGoalkeeperDistribution(0, kControlDt);
    HandleGoalkeeperDistribution(11, kControlDt);

    // 3) Resolve Match-up interceptions, shoulder physical contests, shielding & slide tackles
    const DefenseEvent defEv = PhysicalDefense::ResolveDefensiveContests(
        players_, ball_, cfg_, rules_.HomeAttackDirX(), rng_, pressRequested);

    if (defEv.interceptedByMatchUp && defEv.defenderId >= 0) {
        TeamMatchStats& ts = (players_[defEv.defenderId].team == TeamSide::Home) ? stats_.home : stats_.away;
        ++ts.matchUpInterceptions;
        pendingPassCounted_ = false;
    } else if (defEv.tackledCleanly && defEv.defenderId >= 0) {
        TeamMatchStats& ts = (players_[defEv.defenderId].team == TeamSide::Home) ? stats_.home : stats_.away;
        ++ts.tacklesWon;
        if (players_[defEv.defenderId].team != prevPossessionTeam_) {
            TeamTacticalState& tac = (players_[defEv.defenderId].team == TeamSide::Home) ? homeTactics_ : awayTactics_;
            if (tac.playstyle == TeamPlaystyle::QuickCounter) tac.counterSurgeTimer = 4.5f;
            prevPossessionTeam_ = players_[defEv.defenderId].team;
        }
    } else if (defEv.foulCommitted && defEv.defenderId >= 0) {
        TeamMatchStats& ts = (players_[defEv.defenderId].team == TeamSide::Home) ? stats_.home : stats_.away;
        ++ts.foulsCommitted;
        if (defEv.yellowCard) ++ts.yellowCards;
        if (defEv.redCard) ++ts.redCards;
        ++stats_.restartCount;
        MatchRules::ApplyFoulAndCards(rules_, players_, defEv.defenderId, defEv.foulSpot,
                                      defEv.insidePenaltyBox, defEv.yellowCard, defEv.redCard, cfg_);
        MatchRules::ArrangePlayersForRestart(rules_, players_, ball_, homeTactics_, awayTactics_, cfg_);
        if (setup_.recordReplay) {
            recorder_.CaptureFrame(simTimeSec_, rules_, ball_, players_, homeTactics_, awayTactics_, lastPA2Overlay_);
        }
        return;
    }

    // 4) Step 120Hz ball dynamics (2 substeps per 60Hz tick)
    const float subDt = kControlDt / static_cast<float>(kPhysicsSubsteps);
    for (int sub = 0; sub < kPhysicsSubsteps; ++sub) {
        const BallStepEvent bev = BallPhysics::StepSubstep(ball_, cfg_, subDt);

        if (bev.enteredHomeGoal || bev.enteredAwayGoal) {
            // Which team attacks the goal the ball entered?
            // enteredHomeGoal means x < -HalfLength -> scored by team attacking -X!
            const TeamSide scoringTeam = bev.enteredHomeGoal
                ? ((rules_.HomeAttackDirX() < 0.0f) ? TeamSide::Home : TeamSide::Away)
                : ((rules_.HomeAttackDirX() > 0.0f) ? TeamSide::Home : TeamSide::Away);
            TeamMatchStats& scoreStats = (scoringTeam == TeamSide::Home) ? stats_.home : stats_.away;
            ++scoreStats.goals;
            if (lastShotWasCloseRange_ && lastShotTeam_ == scoringTeam) {
                ++scoreStats.closeRangeGoals;
            }
            const std::string scorerName = (ball_.lastTouchPlayerId >= 0 && ball_.lastTouchPlayerId < 22)
                ? players_[ball_.lastTouchPlayerId].profile.name : "Goal";
            MatchRules::AwardGoal(rules_, scoringTeam, scorerName);
            ++stats_.restartCount;
            break;
        }

        if (bev.crossedOutOfBounds) {
            MatchRules::ResolveOutOfBounds(rules_, bev.exitPoint, ball_, cfg_);
            if (rules_.phase == MatchPhase::CornerKick) {
                TeamMatchStats& cs = (rules_.restartTeam == TeamSide::Home) ? stats_.home : stats_.away;
                ++cs.corners;
            }
            ++stats_.restartCount;
            MatchRules::ArrangePlayersForRestart(rules_, players_, ball_, homeTactics_, awayTactics_, cfg_);
            break;
        }
    }

    // 5) Loose ball pickup & first-touch trap (only while still InPlay)
    if (rules_.phase == MatchPhase::InPlay) {
        HandleLooseBallPickup();
    }

    // Update trajectory arc prediction for 3D debug overlay when ball is loose
    if (ball_.ownerPlayerId < 0) {
        BallPhysics::PredictTrajectory(ball_, cfg_, 2.2f, ball_.predictedLandingPos, ball_.predictedFlightTime, &predictedArc_);
    } else {
        predictedArc_.clear();
        ball_.predictedLandingPos = ball_.pos;
    }

    CheckNaNSanity();

    if (setup_.recordReplay) {
        recorder_.CaptureFrame(simTimeSec_, rules_, ball_, players_, homeTactics_, awayTactics_, lastPA2Overlay_);
    }
}

}  // namespace lainfun
