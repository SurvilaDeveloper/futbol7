//SoccerMatchManager.cpp

#include "SoccerMatchManager.h"
#include "SoccerPassShared.h"
#include "SoccerGoalkeeperPositioningShared6AA.h"
#include "SoccerMatchHistory5L.h"
#include "SoccerPenaltyKickRestart.h"
#include "SoccerFreeKickRestart.h"
#include "SoccerGoalLineRestart.h"
#include "SoccerPlayingState.h"
#include "SoccerBallOutOfPlayDelayState.h"
#include "SoccerPenaltyFoulDelayState.h"
#include "SoccerOffsideReviewFreezeState.h"
#include "SoccerPenaltyConfigurationState.h"
#include "SoccerPenaltyPreparationState.h"
#include "SoccerPenaltyExecutionState.h"
#include "SoccerOffsideConfigurationState.h"
#include "SoccerOffsidePreparationState.h"
#include "SoccerOffsideExecutionState.h"
#include "SoccerFaultConfigurationState.h"
#include "SoccerFaultPreparationState.h"
#include "SoccerFaultExecutionState.h"
#include "SoccerCornerConfigurationState.h"
#include "SoccerCornerPreparationState.h"
#include "SoccerCornerExecutionState.h"
#include "SoccerGoalKickConfigurationState.h"
#include "SoccerGoalKickPreparationState.h"
#include "SoccerGoalKickExecutionState.h"
#include "SoccerThrowInConfigurationState.h"
#include "SoccerThrowInPreparationState.h"
#include "SoccerThrowInExecutionState.h"
#include "SoccerKickoffConfigurationState.h"
#include "SoccerKickoffPreparationState.h"
#include "SoccerKickoffExecutionState.h"

#include "SoccerField.h"
#include "SoccerFieldDimensions.h"
#include "SoccerFormationLibrary.h"
#include "SoccerAICharacter.h"
#include "SoccerAIController.h"
#include "SoccerCollectiveShared.h"
#include "SoccerTeamTypes.h"
#include "SoccerBall.h"
#include "SoccerCharacterBase.h"
#include "SoccerDebugManager.h"
#include "SoccerOffsideLineActor.h"
#include "SoccerRestartRadiusActor.h"
#include "SoccerInstantReplayManager.h"
#include "ThirdPersonCppCharacter.h"
#include "SoccerGameInstance.h"
#include "SoccerPlayerProfile.h"
#include "SoccerPlayerAppearanceCatalog.h"
#include "SoccerClubProfile.h"
#include "SoccerSquadCatalog.h"
#include "SoccerLineupEvaluationLibrary.h"
#include "SoccerCoachProfile.h"
#include "SoccerCoachPlanningLibrary.h"

#include "Engine/CurveTable.h"
#include "Engine/Engine.h"
#include "Curves/RealCurve.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"

#include "EngineUtils.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

#include "TimerManager.h"

#include "NavigationSystem.h"

#include <algorithm>

void ASoccerMatchManager::PublishMatchAnnouncement(
    const FString& Title,
    const FString& Detail,
    const FLinearColor& Accent,
    float DurationSeconds
)
{
    ++LatestMatchAnnouncement.Revision;
    LatestMatchAnnouncement.Title = Title;
    LatestMatchAnnouncement.Detail = Detail;
    LatestMatchAnnouncement.Accent = Accent;
    LatestMatchAnnouncement.DurationSeconds = FMath::Clamp(DurationSeconds, 1.0f, 8.0f);
}

// The same match clock used by the HUD is sampled only on an actual event.
// Period is stored separately, so the break and full-time remain distinguishable.
void ASoccerMatchManager::AppendMatchTimeline5I(
    const FString& Title, const FString& Detail,
    bool bHasTeam, ESoccerTeam Team)
{
    MatchTimeline5I.AddDefaulted();
    FSoccerMatchTimelineEvent5I& Entry = MatchTimeline5I.Last();
    Entry.Sequence = MatchTimeline5I.Num();
    Entry.MatchSeconds = FMath::Max(0.0f, TotalMatchElapsedSeconds);
    Entry.Period = CurrentMatchPeriod;
    Entry.bHasTeam = bHasTeam;
    Entry.Team = Team;
    Entry.Title = Title;
    Entry.Detail = Detail;
}

// Stage 5D: counter updates belong to the confirmed referee decision, not to
// HUD text. Restart state transitions cannot duplicate these statistics.
void ASoccerMatchManager::RecordConfirmedDecision5D(
    ESoccerTeam BenefitingTeam, ESoccerConfirmedDecision5D DecisionType)
{
    FSoccerMatchTeamStatistics5D& Beneficiary =
        BenefitingTeam == ESoccerTeam::PlayerTeam
        ? MatchStatistics5D.PlayerTeam : MatchStatistics5D.OpponentTeam;
    FSoccerMatchTeamStatistics5D& Opponent =
        BenefitingTeam == ESoccerTeam::PlayerTeam
        ? MatchStatistics5D.OpponentTeam : MatchStatistics5D.PlayerTeam;

    switch (DecisionType)
    {
    case ESoccerConfirmedDecision5D::Offside:
        ++Opponent.OffsidesCommitted;
        ++Beneficiary.FreeKicksWon;
        break;
    case ESoccerConfirmedDecision5D::FreeKick:
        ++Beneficiary.FreeKicksWon;
        break;
    case ESoccerConfirmedDecision5D::Penalty:
        ++Beneficiary.PenaltiesWon;
        break;
    case ESoccerConfirmedDecision5D::Corner:
        ++Beneficiary.CornersWon;
        break;
    case ESoccerConfirmedDecision5D::ThrowIn:
        ++Beneficiary.ThrowInsWon;
        break;
    case ESoccerConfirmedDecision5D::GoalKick:
        ++Beneficiary.GoalKicksWon;
        break;
    }

    // Each referee call reaches this method exactly once, before the
    // preparation/animation states can repeat. Offside belongs to the
    // offending side, whereas the other decisions name the beneficiary.
    switch (DecisionType)
    {
    case ESoccerConfirmedDecision5D::Offside:
        AppendMatchTimeline5I(TEXT("FUERA DE JUEGO"),
            FString::Printf(TEXT("TIRO LIBRE PARA %s"),
                *GetAnnouncementClubName(BenefitingTeam)),
            true, GetOppositeTeam(BenefitingTeam));
        break;
    case ESoccerConfirmedDecision5D::FreeKick:
        AppendMatchTimeline5I(TEXT("TIRO LIBRE"), TEXT("FALTA SANCIONADA"),
            true, BenefitingTeam);
        break;
    case ESoccerConfirmedDecision5D::Penalty:
        AppendMatchTimeline5I(TEXT("PENAL"), TEXT("PENAL CONCEDIDO"),
            true, BenefitingTeam);
        break;
    case ESoccerConfirmedDecision5D::Corner:
        AppendMatchTimeline5I(TEXT("CÓRNER"), TEXT("SAQUE DE ESQUINA"),
            true, BenefitingTeam);
        break;
    case ESoccerConfirmedDecision5D::ThrowIn:
        AppendMatchTimeline5I(TEXT("SAQUE LATERAL"), TEXT("BALÓN FUERA"),
            true, BenefitingTeam);
        break;
    case ESoccerConfirmedDecision5D::GoalKick:
        AppendMatchTimeline5I(TEXT("SAQUE DE ARCO"), TEXT("BALÓN FUERA"),
            true, BenefitingTeam);
        break;
    }
}

// Stage 5E: a record is created at the *physical* shot impact rather than
// when input or an AI decision requests a shot. This prevents phantom shots
// when an animation misses the moving ball.
bool ASoccerMatchManager::IsPendingShotRecent5E() const
{
    return bPendingShot5E && GetWorld() != nullptr &&
        GetWorld()->GetTimeSeconds() - PendingShotWorldTime5E <= 7.0f;
}

bool ASoccerMatchManager::IsBallHeadingIntoOpponentGoal5E(
    ESoccerTeam ShootingTeam) const
{
    if (!IsValid(SoccerBall) || !IsValid(SoccerField))
    {
        return false;
    }

    const ESoccerTeam DefendingTeamForStats = GetOppositeTeam(ShootingTeam);
    const float GoalSignForStats = GetOwnGoalLineSign(DefendingTeamForStats);
    const FVector GoalCenterForStats =
        SoccerField->GetGoalCenterWorldLocation(GoalSignForStats, 0.0f);
    // Prediction uses the launched ball's real velocity, gravity and damping.
    // The normal points from the pitch into the defending goal.
    const FVector OutwardNormalForStats =
        SoccerField->PitchLocalToWorld(FVector(GoalSignForStats, 0.0f, 0.0f)) -
        SoccerField->PitchLocalToWorld(FVector::ZeroVector);
    float CrossingTimeForStats = 0.0f;
    FVector CrossingWorldForStats = FVector::ZeroVector;
    if (!SoccerBall->PredictCrossingOfHorizontalPlane(
            GoalCenterForStats, 6.0f, CrossingTimeForStats,
            CrossingWorldForStats, OutwardNormalForStats.GetSafeNormal()))
    {
        return false;
    }

    const FVector CrossingLocalForStats =
        SoccerField->WorldToPitchLocal(CrossingWorldForStats);
    return FMath::Abs(CrossingLocalForStats.Y - SoccerFieldDimensions::CenterY)
            <= SoccerFieldDimensions::GoalHalfWidthCm &&
        CrossingLocalForStats.Z >= 0.0f &&
        CrossingLocalForStats.Z <= SoccerFieldDimensions::GoalHeightCm;
}

FSoccerPlayerMatchStatistics5G* ASoccerMatchManager::FindOrAddPlayerStatistics5G(
    ASoccerCharacterBase* Character)
{
    if (!IsValid(Character)) return nullptr;

    const ESoccerTeam Team = Character->GetTeam();
    const USoccerPlayerProfile* Profile = Character->GetPlayerProfile();
    const FName ProfileId = IsValid(Profile) ? Profile->Identity.PlayerId : NAME_None;
    // An ID identifies the person across substitutions. If no content profile
    // exists, this transient actor ID is only valid for the current match.
    const FString Identity = !ProfileId.IsNone()
        ? ProfileId.ToString()
        : FString::Printf(TEXT("ACTOR_%u"), Character->GetUniqueID());
    const FString Key = FString::Printf(TEXT("%d|%s"),
        static_cast<int32>(Team), *Identity);

    for (FSoccerPlayerMatchStatistics5G& Record : PlayerStatistics5G)
    {
        if (Record.PlayerKey == Key) return &Record;
    }

    FSoccerPlayerMatchStatistics5G Record;
    Record.PlayerKey = Key;
    Record.PlayerId = ProfileId;
    Record.Team = Team;
    if (IsValid(Profile))
    {
        Record.DisplayName = Profile->Identity.DisplayName.ToString();
        Record.ShirtNumber = Profile->Identity.ShirtNumber;
    }
    if (Record.DisplayName.IsEmpty())
    {
        Record.DisplayName = !ProfileId.IsNone()
            ? ProfileId.ToString() : Character->GetName();
    }
    const int32 NewRecordIndex5G = PlayerStatistics5G.Add(Record);
    return &PlayerStatistics5G[NewRecordIndex5G];
}

float ASoccerMatchManager::CalculatePlayerRating5J(
    const FSoccerPlayerMatchStatistics5G& Player)
{
    // 5J: event-based rating, not a physical ability score. The square root
    // reduces the advantage of farming one action repeatedly in a long match.
    // Goals, saves and defensive actions can each produce a high evaluation.
    const auto RootCount5J = [](int32 Count) -> float
    {
        return FMath::Sqrt(static_cast<float>(FMath::Max(0, Count)));
    };
    const int32 UnsuccessfulPasses5J = FMath::Max(0,
        Player.PassesAttempted - Player.PassesCompleted);
    const int32 OffTargetShots5J = FMath::Max(0,
        Player.Shots - Player.ShotsOnTarget);

    float Score5J = 6.0f;
    Score5J += 1.55f * RootCount5J(Player.Goals);
    Score5J += 1.05f * RootCount5J(Player.Assists);
    Score5J += 0.24f * RootCount5J(Player.ShotsOnTarget);
    Score5J += 0.88f * RootCount5J(Player.Saves);
    Score5J += 0.08f * RootCount5J(Player.PassesCompleted);
    Score5J += 0.24f * RootCount5J(Player.Recoveries);
    Score5J += 0.35f * RootCount5J(Player.Interceptions);
    Score5J += 0.44f * RootCount5J(Player.CleanTackles);
    Score5J -= 0.13f * RootCount5J(OffTargetShots5J);
    Score5J -= 0.07f * RootCount5J(UnsuccessfulPasses5J);
    Score5J -= 1.80f * FMath::Max(0, Player.OwnGoals);

    // With at least five registered attempts, reward efficient distribution
    // and penalize repeated errors. Tiny samples are too noisy to rate.
    if (Player.PassesAttempted >= 5)
    {
        const float PassAccuracy5J = FMath::Clamp(
            static_cast<float>(Player.PassesCompleted) /
                static_cast<float>(Player.PassesAttempted), 0.0f, 1.0f);
        Score5J += FMath::Clamp(
            (PassAccuracy5J - 0.65f) * 0.75f, -0.40f, 0.26f);
    }

    // Quantize to tenths so list sorting, highlights and the displayed note
    // all use the exact same value (rather than slightly different floats).
    return static_cast<float>(FMath::RoundToInt(
        FMath::Clamp(Score5J, 1.0f, 10.0f) * 10.0f)) / 10.0f;
}

bool ASoccerMatchManager::BuildFinalMatchReport5K(
    FSoccerFinalMatchReport5K& OutReport) const
{
    OutReport = FSoccerFinalMatchReport5K();
    if (CurrentMatchPeriod != ESoccerMatchPeriod::FullTime)
    {
        return false;
    }

    OutReport.LocalClubName = GetAnnouncementClubName(ESoccerTeam::PlayerTeam);
    OutReport.RivalClubName = GetAnnouncementClubName(ESoccerTeam::OpponentTeam);
    OutReport.LocalScore = PlayerTeamScore;
    OutReport.RivalScore = OpponentTeamScore;
    OutReport.PlayedSeconds = FMath::Max(0.0f, TotalMatchElapsedSeconds);
    OutReport.TeamStatistics = MatchStatistics5D;
    OutReport.Players = PlayerStatistics5G;
    OutReport.Events = MatchTimeline5I;

    int32 BestImpact5K = MIN_int32;
    FString BestPlayerKey5K;
    for (const FSoccerPlayerMatchStatistics5G& Player5K : OutReport.Players)
    {
        const float Rating5K = CalculatePlayerRating5J(Player5K);
        // Use the exact same tie break as the 5J FUTBOLISTAS screen.
        const int32 Impact5K = Player5K.Goals * 8 + Player5K.Assists * 5 +
            Player5K.Saves * 4 + Player5K.Interceptions * 3 +
            Player5K.CleanTackles * 3 + Player5K.Recoveries * 2 +
            Player5K.ShotsOnTarget + Player5K.PassesCompleted / 3 -
            Player5K.OwnGoals * 7;
        if (!OutReport.bHasBestPlayer || Rating5K > OutReport.BestPlayerRating ||
            (Rating5K == OutReport.BestPlayerRating && Impact5K > BestImpact5K) ||
            (Rating5K == OutReport.BestPlayerRating && Impact5K == BestImpact5K &&
                Player5K.PlayerKey < BestPlayerKey5K))
        {
            OutReport.bHasBestPlayer = true;
            OutReport.BestPlayerRating = Rating5K;
            OutReport.BestPlayerName = Player5K.DisplayName;
            OutReport.BestPlayerTeam = Player5K.Team;
            BestImpact5K = Impact5K;
            BestPlayerKey5K = Player5K.PlayerKey;
        }
    }
    return true;
}

void ASoccerMatchManager::TrackControlledPossession5H(
    ASoccerCharacterBase* NewController)
{
    if (!IsValid(NewController) || GetWorld() == nullptr ||
        MatchPlayState != ESoccerMatchPlayState::Playing ||
        IsRestartContextActive() || !IsMatchPeriodGameplayActive())
    {
        return;
    }

    const float Now = GetWorld()->GetTimeSeconds();
    const ESoccerTeam Team = NewController->GetTeam();
    // A new controlled possession after rival possession is a recovery.
    // Using an actual controller avoids counting rebounds and repeated ticks.
    if (bHasPreviousControllerTeam5H &&
        PreviousControllerTeam5H != Team &&
        Now - PreviousControllerTime5H <= 12.0f)
    {
        if (FSoccerPlayerMatchStatistics5G* Player =
            FindOrAddPlayerStatistics5G(NewController))
        {
            ++Player->Recoveries;
        }
    }
    bHasPreviousControllerTeam5H = true;
    PreviousControllerTeam5H = Team;
    PreviousController5H = NewController;
    PreviousControllerTime5H = Now;
}

void ASoccerMatchManager::RecordBallOnlyTackle5H(
    ASoccerCharacterBase* Tackler)
{
    if (!IsValid(Tackler) || !IsMatchPeriodGameplayActive() ||
        MatchPlayState != ESoccerMatchPlayState::Playing || IsRestartContextActive())
    {
        return;
    }
    if (FSoccerPlayerMatchStatistics5G* Player = FindOrAddPlayerStatistics5G(Tackler))
    {
        ++Player->CleanTackles;
    }
}

void ASoccerMatchManager::ClearAssistCandidate5G()
{
    AssistPasser5G.Reset();
    AssistReceiver5G.Reset();
    AssistPassWorldTime5G = -1000.0f;
}

void ASoccerMatchManager::RegisterShot5E(
    ASoccerCharacterBase* ShootingCharacter)
{
    if (!IsValid(ShootingCharacter) || !IsValid(SoccerBall) ||
        GetWorld() == nullptr ||
        SoccerBall->GetBallPhysicsVelocity().Size2D() < 55.0f ||
        CurrentMatchPeriod == ESoccerMatchPeriod::FullTime ||
        CurrentMatchPeriod == ESoccerMatchPeriod::HalfTime)
    {
        return;
    }

    const ESoccerTeam ShotTeamForStats = ShootingCharacter->GetTeam();
    FSoccerMatchTeamStatistics5D& TeamTotalsForStats =
        ShotTeamForStats == ESoccerTeam::PlayerTeam
            ? MatchStatistics5D.PlayerTeam : MatchStatistics5D.OpponentTeam;
    ++TeamTotalsForStats.Shots;
    if (FSoccerPlayerMatchStatistics5G* PlayerStats =
        FindOrAddPlayerStatistics5G(ShootingCharacter))
    {
        ++PlayerStats->Shots;
    }
    PendingShotShooter5G = ShootingCharacter;
    PendingShotAssister5G.Reset();
    const float ShotTime = GetWorld()->GetTimeSeconds();
    if (AssistReceiver5G.Get() == ShootingCharacter &&
        AssistPasser5G.IsValid() &&
        AssistPasser5G.Get() != ShootingCharacter &&
        AssistPasser5G->GetTeam() == ShotTeamForStats &&
        ShotTime - AssistPassWorldTime5G <= 12.0f)
    {
        PendingShotAssister5G = AssistPasser5G;
    }
    ClearAssistCandidate5G();
    bPendingShot5E = true;
    PendingShotTeam5E = ShotTeamForStats;
    PendingShotWorldTime5E = GetWorld()->GetTimeSeconds();
    bPendingShotProjectedOnGoal5E =
        IsBallHeadingIntoOpponentGoal5E(ShotTeamForStats);
    bPendingShotClassifiedOnTarget5E = false;
}

void ASoccerMatchManager::RegisterGoalkeeperSave5E(
    ASoccerAICharacter* SavingCharacter)
{
    if (!IsValid(SavingCharacter) ||
        SavingCharacter->GetPlayerRole() != ESoccerPlayerRole::Goalkeeper ||
        !IsPendingShotRecent5E() || !bPendingShotProjectedOnGoal5E ||
        bPendingShotClassifiedOnTarget5E ||
        SavingCharacter->GetTeam() == PendingShotTeam5E)
    {
        return;
    }

    FSoccerMatchTeamStatistics5D& ShootingTotalsForStats =
        PendingShotTeam5E == ESoccerTeam::PlayerTeam
            ? MatchStatistics5D.PlayerTeam : MatchStatistics5D.OpponentTeam;
    FSoccerMatchTeamStatistics5D& GoalkeeperTotalsForStats =
        SavingCharacter->GetTeam() == ESoccerTeam::PlayerTeam
            ? MatchStatistics5D.PlayerTeam : MatchStatistics5D.OpponentTeam;
    ++ShootingTotalsForStats.ShotsOnTarget;
    ++GoalkeeperTotalsForStats.GoalkeeperSaves;
    if (FSoccerPlayerMatchStatistics5G* ShooterStats =
        FindOrAddPlayerStatistics5G(PendingShotShooter5G.Get()))
    {
        ++ShooterStats->ShotsOnTarget;
    }
    if (FSoccerPlayerMatchStatistics5G* KeeperStats =
        FindOrAddPlayerStatistics5G(SavingCharacter))
    {
        ++KeeperStats->Saves;
    }
    bPendingShotClassifiedOnTarget5E = true;
}

void ASoccerMatchManager::UpdateControlledPossession5D(float DeltaTime)
{
    // Track only known ball control in live play. Exclude pauses, restarts,
    // half-time, replay and loose-ball time rather than guessing a team.
    if (DeltaTime <= 0.0f || !bCurrentHalfClockStarted ||
        !IsMatchPeriodGameplayActive() ||
        MatchPlayState != ESoccerMatchPlayState::Playing ||
        (GetWorld() != nullptr && UGameplayStatics::IsGamePaused(GetWorld())))
    {
        return;
    }
    const float SafeSeconds = FMath::Clamp(DeltaTime, 0.0f, 0.20f);
    if (PossessionTeam == ESoccerPossessionTeam::PlayerTeam)
    {
        MatchStatistics5D.PlayerTeam.ControlledPossessionSeconds += SafeSeconds;
    }
    else if (PossessionTeam == ESoccerPossessionTeam::OpponentTeam)
    {
        MatchStatistics5D.OpponentTeam.ControlledPossessionSeconds += SafeSeconds;
    }
}

FString ASoccerMatchManager::GetAnnouncementClubName(ESoccerTeam Team) const
{
    const USoccerClubProfile* Club = GetClubProfileForTeam(Team);
    if (IsValid(Club))
    {
        if (!Club->DisplayName.IsEmpty())
        {
            return Club->DisplayName.ToString();
        }
        if (!Club->ShortName.IsEmpty())
        {
            return Club->ShortName.ToString();
        }
        if (!Club->ClubId.IsNone())
        {
            return Club->ClubId.ToString();
        }
    }
    return Team == ESoccerTeam::PlayerTeam
        ? TEXT("CLUB LOCAL") : TEXT("CLUB RIVAL");
}

bool ASoccerMatchManager::ActivateMatchState(TUniquePtr<ISoccerMatchState> NewState)
{
	if (!NewState)
	{
		return false;
	}

	ClearActiveMatchState();
	PendingMatchStateTransition = ESoccerMatchStateTransition::None;
	ActiveMatchState = MoveTemp(NewState);

	if (!ActiveMatchState->Enter(*this))
	{
		ActiveMatchState.Reset();
		return false;
	}

	return true;
}

void ASoccerMatchManager::UpdateActiveMatchState(float DeltaTime)
{
	if (!ActiveMatchState)
	{
		return;
	}

	ActiveMatchState->Tick(*this, DeltaTime);
	ApplyPendingMatchStateTransition();
}

void ASoccerMatchManager::RequestMatchStateTransition(ESoccerMatchStateTransition Transition)
{
	if (Transition != ESoccerMatchStateTransition::None)
	{
		PendingMatchStateTransition = Transition;
	}
}

void ASoccerMatchManager::ApplyPendingMatchStateTransition()
{
	const ESoccerMatchStateTransition Transition = PendingMatchStateTransition;
	PendingMatchStateTransition = ESoccerMatchStateTransition::None;

	switch (Transition)
	{
	case ESoccerMatchStateTransition::PenaltyConfigurationAfterFoulDelay:
	{
		const ESoccerTeam RestartTeam = PendingPenaltyFoulRestartTeam;
		const FVector IncidentLocation = PendingPenaltyFoulIncidentLocation;
		PendingPenaltyFoulRestartTeam = ESoccerTeam::PlayerTeam;
		PendingPenaltyFoulIncidentLocation = FVector::ZeroVector;
		StartPenaltyKickRestart(RestartTeam, IncidentLocation);
		break;
	}

	case ESoccerMatchStateTransition::PenaltyPreparation:
		ActivateMatchState(MakeUnique<FSoccerPenaltyPreparationState>());
		break;

	case ESoccerMatchStateTransition::PenaltyExecution:
		// The execution state is only reached once the goalkeeper and other
		// players satisfy the penalty setup checks. Whistle after Enter succeeds.
		if (ActivateMatchState(MakeUnique<FSoccerPenaltyExecutionState>()) &&
			bWhistleForPenaltyAuthorization)
		{
			PlayRefereeWhistle(
				RefereeWhistlePenaltyAuthorizationSound != nullptr
					? RefereeWhistlePenaltyAuthorizationSound
					: RefereeWhistleStoppageSound
			);
		}
		break;

	case ESoccerMatchStateTransition::OffsidePreparation:
		ActivateMatchState(MakeUnique<FSoccerOffsidePreparationState>());
		break;

	case ESoccerMatchStateTransition::OffsideExecution:
		ActivateMatchState(MakeUnique<FSoccerOffsideExecutionState>());
		break;

	case ESoccerMatchStateTransition::FaultPreparation:
		ActivateMatchState(MakeUnique<FSoccerFaultPreparationState>());
		break;

	case ESoccerMatchStateTransition::FaultExecution:
		// This is a ceremonial direct free kick only when the restart actually
		// formed a wall. Other free kicks (including offside) stay silent here.
		if (ActivateMatchState(MakeUnique<FSoccerFaultExecutionState>()) &&
			bWhistleForFreeKickWallAuthorization &&
			FreeKickRestart.HasActiveDefensiveWall())
		{
			PlayRefereeWhistle(
				RefereeWhistleFreeKickWallAuthorizationSound != nullptr
					? RefereeWhistleFreeKickWallAuthorizationSound
					: RefereeWhistleKickoffSound
			);
		}
		break;

	case ESoccerMatchStateTransition::CornerPreparation:
		ActivateMatchState(MakeUnique<FSoccerCornerPreparationState>());
		break;

	case ESoccerMatchStateTransition::CornerExecution:
		ActivateMatchState(MakeUnique<FSoccerCornerExecutionState>());
		break;

	case ESoccerMatchStateTransition::GoalKickPreparation:
		ActivateMatchState(MakeUnique<FSoccerGoalKickPreparationState>());
		break;

	case ESoccerMatchStateTransition::GoalKickExecution:
		ActivateMatchState(MakeUnique<FSoccerGoalKickExecutionState>());
		break;

	case ESoccerMatchStateTransition::ThrowInPreparation:
		ActivateMatchState(MakeUnique<FSoccerThrowInPreparationState>());
		break;

	case ESoccerMatchStateTransition::ThrowInExecution:
		ActivateMatchState(MakeUnique<FSoccerThrowInExecutionState>());
		break;

	case ESoccerMatchStateTransition::KickoffPreparation:
		ActivateMatchState(MakeUnique<FSoccerKickoffPreparationState>());
		break;

	case ESoccerMatchStateTransition::KickoffExecution:
		if (ActivateMatchState(MakeUnique<FSoccerKickoffExecutionState>()) &&
			!bRefereeKickoffWhistlePlayedForCurrentKickoff)
		{
			bRefereeKickoffWhistlePlayedForCurrentKickoff = true;
			PlayRefereeWhistle(RefereeWhistleKickoffSound);
		}
		break;

	case ESoccerMatchStateTransition::BallOutOfPlayDelay:
		ActivateMatchState(MakeUnique<FSoccerBallOutOfPlayDelayState>(
			PendingBallOutOfPlayRestartType,
			PendingBallOutOfPlayRestartTeam,
			PendingBallOutOfPlayRestartReferenceLocation,
			PendingBallOutOfPlayThrowInInwardDirection,
			PendingBallOutOfPlayGoalLineSign
		));
		break;

	case ESoccerMatchStateTransition::CompleteBallOutOfPlayDelay:
		CompleteBallOutOfPlayDelay();
		break;

	case ESoccerMatchStateTransition::OffsideReviewFreeze:
		ActivateMatchState(MakeUnique<FSoccerOffsideReviewFreezeState>(
			PendingOffsideFreezeRestartTeam,
			PendingOffsideFreezeRestartLocation
		));
		break;

	case ESoccerMatchStateTransition::OffsideConfigurationAfterFreeze:
	{
		const ESoccerTeam RestartTeam = PendingOffsideFreezeRestartTeam;
		const FVector RestartLocation = PendingOffsideFreezeRestartLocation;
		ActivateMatchState(MakeUnique<FSoccerOffsideConfigurationState>(
			RestartTeam,
			RestartLocation
		));
		break;
	}

	case ESoccerMatchStateTransition::Playing:
	{
		const bool bWasPenaltyState = IsPenaltyMatchStateActive();
		const bool bWasOffsideState = IsOffsideMatchStateActive();
		const bool bWasFaultState = IsFaultMatchStateActive();
		const bool bWasCornerState = IsCornerMatchStateActive();
		const bool bWasGoalKickState = IsGoalKickMatchStateActive();
		const bool bWasThrowInState = IsThrowInMatchStateActive();
		const bool bWasKickoffState = IsKickoffMatchStateActive();
		const bool bThrowInWasSuccessfullyReleased =
			bWasThrowInState && bThrowInBallReleased;
		ClearActiveMatchState();
		if (bWasPenaltyState)
		{
			PenaltyKickRestart.Cancel(*this);
		}
		if (bWasOffsideState || bWasFaultState)
		{
			const bool bOwnedFreeKickContext =
				(bWasOffsideState && ActiveRestartType == ESoccerRestartType::OffsideFreeKick) ||
				(bWasFaultState && ActiveRestartType == ESoccerRestartType::DirectFreeKick);
			FreeKickRestart.ResetRuntime(*this);
			if (bOwnedFreeKickContext)
			{
				EndRestartContext();
			}
		}
		if (
			(bWasCornerState || bWasGoalKickState) &&
			(ActiveRestartType == ESoccerRestartType::CornerKick || ActiveRestartType == ESoccerRestartType::GoalKick) &&
			!IsGoalLineRestartActive()
		)
		{
			EndRestartContext();
		}
		if (bWasThrowInState && !bThrowInWasSuccessfullyReleased)
		{
			CancelThrowInRestart();
		}
		if (bWasKickoffState && ActiveRestartType == ESoccerRestartType::Kickoff)
		{
			EndRestartContext();
		}
		MatchPlayState = ESoccerMatchPlayState::Playing;
		ActivateMatchState(MakeUnique<FSoccerPlayingState>());

		if (bWasKickoffState)
		{
			StartCurrentHalfClockIfNeeded();
		}

		break;
	}


	case ESoccerMatchStateTransition::None:
	default:
		break;
	}
}

void ASoccerMatchManager::ClearActiveMatchState()
{
	if (ActiveMatchState)
	{
		ActiveMatchState->Exit(*this);
		ActiveMatchState.Reset();
	}

	PendingMatchStateTransition = ESoccerMatchStateTransition::None;
}

bool ASoccerMatchManager::IsPenaltyMatchStateActive() const
{
	if (!ActiveMatchState)
	{
		return false;
	}

	const ESoccerMatchStateId StateId = ActiveMatchState->GetStateId();
	return
		StateId == ESoccerMatchStateId::PenaltyFoulDelay ||
		StateId == ESoccerMatchStateId::PenaltyConfiguration ||
		StateId == ESoccerMatchStateId::PenaltyPreparation ||
		StateId == ESoccerMatchStateId::PenaltyExecution;
}

bool ASoccerMatchManager::IsOffsideMatchStateActive() const
{
	if (!ActiveMatchState)
	{
		return false;
	}

	const ESoccerMatchStateId StateId = ActiveMatchState->GetStateId();
	return
		StateId == ESoccerMatchStateId::OffsideConfiguration ||
		StateId == ESoccerMatchStateId::OffsidePreparation ||
		StateId == ESoccerMatchStateId::OffsideExecution;
}

bool ASoccerMatchManager::IsFaultMatchStateActive() const
{
	if (!ActiveMatchState)
	{
		return false;
	}

	const ESoccerMatchStateId StateId = ActiveMatchState->GetStateId();
	return
		StateId == ESoccerMatchStateId::FaultConfiguration ||
		StateId == ESoccerMatchStateId::FaultPreparation ||
		StateId == ESoccerMatchStateId::FaultExecution;
}

bool ASoccerMatchManager::IsCornerMatchStateActive() const
{
	if (!ActiveMatchState)
	{
		return false;
	}

	const ESoccerMatchStateId StateId = ActiveMatchState->GetStateId();
	return
		StateId == ESoccerMatchStateId::CornerConfiguration ||
		StateId == ESoccerMatchStateId::CornerPreparation ||
		StateId == ESoccerMatchStateId::CornerExecution;
}

bool ASoccerMatchManager::IsGoalKickMatchStateActive() const
{
	if (!ActiveMatchState)
	{
		return false;
	}

	const ESoccerMatchStateId StateId = ActiveMatchState->GetStateId();
	return
		StateId == ESoccerMatchStateId::GoalKickConfiguration ||
		StateId == ESoccerMatchStateId::GoalKickPreparation ||
		StateId == ESoccerMatchStateId::GoalKickExecution;
}

bool ASoccerMatchManager::IsThrowInMatchStateActive() const
{
	if (!ActiveMatchState)
	{
		return false;
	}

	const ESoccerMatchStateId StateId = ActiveMatchState->GetStateId();
	return
		StateId == ESoccerMatchStateId::ThrowInConfiguration ||
		StateId == ESoccerMatchStateId::ThrowInPreparation ||
		StateId == ESoccerMatchStateId::ThrowInExecution;
}

bool ASoccerMatchManager::IsKickoffMatchStateActive() const
{
	if (!ActiveMatchState)
	{
		return false;
	}

	const ESoccerMatchStateId StateId = ActiveMatchState->GetStateId();
	return
		StateId == ESoccerMatchStateId::KickoffConfiguration ||
		StateId == ESoccerMatchStateId::KickoffPreparation ||
		StateId == ESoccerMatchStateId::KickoffExecution;
}

ASoccerMatchManager::ASoccerMatchManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;

	OffsideLineActorClass = ASoccerOffsideLineActor::StaticClass();
	OffsideRestartHumanRadiusActorClass =
		ASoccerRestartRadiusActor::StaticClass();
	RestartHumanRestrictionIndicatorActorClass =
		ASoccerRestartRadiusActor::StaticClass();
}

void ASoccerMatchManager::BeginPlay()
{
	Super::BeginPlay();

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[ClubMatch] PlayerTeam=%s | OpponentTeam=%s."),
		*GetClubIdForTeam(ESoccerTeam::PlayerTeam).ToString(),
		*GetClubIdForTeam(ESoccerTeam::OpponentTeam).ToString()
	);

	FindSoccerBall();
	InitializeInstantReplayRecorder();
	FindSoccerField();
	InitializeTeamFieldSides();
	CaptureInitialHumanFieldReferences();

	// Stage 7 (Director Technical): the persistent user setup is loaded before
	// kickoff. If there is no valid persistent setup, legacy PlayerTeam defaults
	// remain untouched and the old formation assignment path is used.
	const bool bPersistentPlayerTeamSetupApplied =
		ApplyPersistentDirectorTechnicalSetupToPlayerTeam(true);

	if (!bPersistentPlayerTeamSetupApplied)
	{
		RebuildFormationAssignmentsForTeam(
			ESoccerTeam::PlayerTeam,
			PlayerTeamFormationSystem,
			false
		);
	}

	RebuildFormationAssignmentsForTeam(
		ESoccerTeam::OpponentTeam,
		OpponentTeamFormationSystem,
		false
	);

	EnsureSlotTacticalInstructionsForTeam(ESoccerTeam::PlayerTeam);
	EnsureSlotTacticalInstructionsForTeam(ESoccerTeam::OpponentTeam);

	InitializeOpponentCoachAI();
	InitializeMatchClock();
	StartKickoff(FirstHalfKickoffTeam);
}

void ASoccerMatchManager::EndPlay(
	const EEndPlayReason::Type EndPlayReason
)
{
    FlushCollectiveTriangleDiagnosticsIC31(TEXT("END_PLAY"), true);
    FlushCollectiveDefenseDiagnosticsIC5(TEXT("END_PLAY"), true);
    FinishBotPassTrace5(TEXT("END_PLAY"));
	FinishHumanRequestedPassTrace(TEXT("END_PLAY"));
	GetWorldTimerManager().ClearTimer(GoalReplayStartTimerHandle);
	ShutdownInstantReplayRecorder();

	DestroyOffsideFreezeLine();
	DestroyActiveRestartHumanRestrictionIndicator();
	CancelBallOutOfPlayDelay();
	CancelThrowInRestart();
	CancelGoalLineRestart();
	CancelPenaltyKickRestart();
	ResetVisualSubstitution(true);

	UWorld* World = GetWorld();

	if (
		bOffsideFreezeAppliedGamePause &&
		World != nullptr &&
		UGameplayStatics::IsGamePaused(World)
		)
	{
		UGameplayStatics::SetGamePaused(World, false);
	}

	bOffsideFreezeAppliedGamePause = false;
	SetMatchPeriodHumanMoveLock(false);

	Super::EndPlay(EndPlayReason);
}

void ASoccerMatchManager::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    // 5M: the controller intentionally freezes gameplay during session pause/abort.
    // Do NOT change the existing referee/formation pauses.
    if (bMatchAborted5M)
    {
        FinishBotPassTrace5(TEXT("MATCH_ABORTED"));
        FinishHumanRequestedPassTrace(TEXT("MATCH_ABORTED"));
        return;
    }
    if (bSessionPaused5M) return;
    UpdateCollectiveTriangleDiagnosticsIC31();
    UpdateCollectiveDefenseDiagnosticsIC5();

	// Human pass requests are independent from the tactical match-state cadence.
    UpdateBotPassTrace5();
	UpdateHumanRequestedPassTrace();
	UpdateHumanPassRequestState();

	// Formation and individual-marking debug are independent diagnostic layers.
	DrawFormationDebug();
	DrawIndividualMarkingDebug();

	UpdateMatchClock(DeltaTime);
    if (MatchPlayState != ESoccerMatchPlayState::Playing ||
        IsRestartContextActive() || !IsMatchPeriodGameplayActive())
    {
        bHasPreviousControllerTeam5H = false;
        PreviousController5H.Reset();
        PreviousControllerTime5H = -1000.0f;
    }
	UpdateControlledPossession5D(DeltaTime);
	UpdatePendingMatchSubstitutions();
	UpdateVisualSubstitution(DeltaTime);
	if (VisualSubstitutionPhase != ESoccerVisualSubstitutionPhase::None)
	{
		DestroyActiveRestartHumanRestrictionIndicator();
		return;
	}
	UpdateOpponentCoachAI(DeltaTime);
	UpdateOpponentCoachSubstitutionAI(DeltaTime);
	UpdateLiveTacticalShapeTransitions();

	// Half-time and full-time deliberately have no active football state.
	// The AI controller also checks the period and stays still during these breaks.
	if (!IsMatchPeriodGameplayActive())
	{
		DestroyActiveRestartHumanRestrictionIndicator();
		return;
	}

	// The explicit state machine is now the sole owner of match flow.
	// MatchPlayState remains only as a compatibility mirror for systems that
	// have not yet been migrated away from the legacy enum.
	if (!ActiveMatchState)
	{
		DestroyActiveRestartHumanRestrictionIndicator();
		return;
	}

	UpdateGroundBodyContests(DeltaTime);

	if (IsRestartContextActive())
	{
		UpdateActiveRestartRestrictionSystem(DeltaTime);
		UpdateActiveRestartLivePositioning(DeltaTime);
	}
	else
	{
		DestroyActiveRestartHumanRestrictionIndicator();
	}

	UpdateActiveMatchState(DeltaTime);

	// Decide the final whistle only after the state machine has processed this
	// frame (including an out-of-play detection or a completed restart).
	TryEndMatchPeriodIfTimeElapsed();
}

void ASoccerMatchManager::UpdateCollectiveTriangleDiagnosticsIC31()
{
    if (!bLogCollectiveAI3 || bCollectiveTriangleDiagnosticsFinalIC31 || !bCollectiveTriangleDiagnosticsDirtyIC31) return;
    const UWorld* World = GetWorld();
    if (!World || World->GetTimeSeconds() < NextCollectiveTriangleReportIC31) return;
    FlushCollectiveTriangleDiagnosticsIC31(TEXT("PERIODIC"), false);
    NextCollectiveTriangleReportIC31 = World->GetTimeSeconds() +
        FMath::Clamp(CollectiveTriangleReportIntervalIC31, 5.0f, 120.0f);
}

void ASoccerMatchManager::FlushCollectiveTriangleDiagnosticsIC31(const TCHAR* Reason, bool bFinal)
{
    if (bCollectiveTriangleDiagnosticsFinalIC31) return;
    if (bFinal) bCollectiveTriangleDiagnosticsFinalIC31 = true;
    if (!bLogCollectiveAI3 || CollectiveTriangleDiagnosticsIC31.Num() == 0 ||
        (!bFinal && !bCollectiveTriangleDiagnosticsDirtyIC31)) return;
    const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
    for (const auto& Entry : CollectiveTriangleDiagnosticsIC31)
    {
        const FCollectiveTriangleDiagnosticsIC31& Stats = Entry.Value;
        const double EvalDenom = static_cast<double>(FMath::Max(1, Stats.Evaluated));
        const double ChangeDenom = static_cast<double>(FMath::Max(1, Stats.Changed));
        const double SearchDenom = static_cast<double>(FMath::Max(1, Stats.Searches));
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI3.2] SUMMARY reason=%s time=%.2f team=%d player=%s searches=%d contextRejected=%d noControl=%d noMates=%d evaluated=%d changed=%d sameTarget=%d belowGain=%d positive=%d avgOldQuality=%.4f avgQuality=%.4f avgGain=%.2f avgShift=%.1f"),
            Reason, Now, Stats.TeamIndex, *Stats.PlayerName, Stats.Searches, Stats.ContextRejected, Stats.NoControl, Stats.NoMates,
            Stats.Evaluated, Stats.Changed, Stats.SameTarget, Stats.BelowGain, Stats.SelectedPositive,
            Stats.SumBaseQuality / EvalDenom, Stats.SumSelectedQuality / EvalDenom,
            Stats.SumGain / ChangeDenom, Stats.SumShift / ChangeDenom);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI3.2] REJECT time=%.2f team=%d player=%s noPossession=%d emergency=%d carrier=%d self=%d mateSlots=%d mateIdentity=%d mateIneligible=%d mateOffside=%d mateRange=%d mateAccepted=%d baseOffside=%d baseRange=%d baseValid=%d baseZero=%d"),
            Now, Stats.TeamIndex, *Stats.PlayerName, Stats.NoPossession, Stats.Emergency, Stats.CarrierRejected, Stats.SelfRejected,
            Stats.MateSlots, Stats.MateIdentity, Stats.MateIneligible, Stats.MateOffside, Stats.MateRange, Stats.MateAccepted,
            Stats.BaseOffside, Stats.BaseRange, Stats.BaseValid, Stats.BaseZeroQuality);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI3.2] PERF time=%.2f team=%d player=%s candidates=%d candOffside=%d candRange=%d candValid=%d candZero=%d candZeroAngle=%d candZeroLanes=%d geometryMs=%.3f geometryAvgMs=%.4f geometryMaxMs=%.4f spaceMs=%.3f spaceAvgMs=%.4f spaceMaxMs=%.4f"),
            Now, Stats.TeamIndex, *Stats.PlayerName, Stats.Candidates, Stats.CandidateOffside, Stats.CandidateRange,
            Stats.CandidateValid, Stats.CandidateZeroQuality, Stats.CandidateZeroAngle, Stats.CandidateZeroLanes,
            Stats.SumGeometryMs, Stats.SumGeometryMs / SearchDenom, Stats.MaxGeometryMs,
            Stats.SumSpaceMs, Stats.SumSpaceMs / SearchDenom, Stats.MaxSpaceMs);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI3.2] OFFSIDE time=%.2f team=%d player=%s enabled=%d rawOffside=%d projected=%d rescued=%d rescuedPositive=%d cacheHits=%d uniqueGeometry=%d baseRescued=%d selectedProjected=%d changedProjected=%d"),
            Now, Stats.TeamIndex, *Stats.PlayerName, bEnableCollectiveOffsideProjectionIC32 ? 1 : 0,
            Stats.RawCandidateOffsideIC32, Stats.ProjectedCandidatesIC32, Stats.RescuedCandidatesIC32,
            Stats.RescuedPositiveIC32, Stats.GeometryCacheHitsIC32, Stats.Candidates - Stats.GeometryCacheHitsIC32,
            Stats.RescuedBaseIC32, Stats.SelectedProjectedIC32, Stats.ChangedProjectedIC32);
        if (bLogCollectiveAI4 && bEnableCollectiveSpaceReleaseIC4)
        {
            const double ReleaseDenom = static_cast<double>(FMath::Max(1, Stats.ReleaseChangedIC4));
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] SUMMARY reason=%s time=%.2f team=%d player=%s searches=%d movingMates=%d signals=%d withSignal=%d candidates=%d positive=%d changed=%d belowGain=%d avgGain=%.2f avgShift=%.1f avgQuality=%.4f totalMs=%.3f maxMs=%.4f"),
                Reason, Now, Stats.TeamIndex, *Stats.PlayerName, Stats.ReleaseSearchesIC4,
                Stats.ReleaseMovingMatesIC4, Stats.ReleaseSignalsIC4, Stats.ReleaseSearchesWithSignalIC4,
                Stats.ReleaseCandidatesIC4, Stats.ReleasePositiveIC4, Stats.ReleaseChangedIC4,
                Stats.ReleaseBelowGainIC4, Stats.ReleaseSumGainIC4 / ReleaseDenom,
                Stats.ReleaseSumShiftIC4 / ReleaseDenom, Stats.ReleaseSumQualityIC4 / ReleaseDenom,
                Stats.ReleaseSumMsIC4, Stats.ReleaseMaxMsIC4);
            const double PositiveDenom = static_cast<double>(FMath::Max(1, Stats.ReleasePositiveIC4));
            const double ComparedDenom = static_cast<double>(FMath::Max(1, Stats.ReleaseComparedIC42));
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] DETAIL time=%.2f team=%d player=%s invalid=%d far=%d zero=%d credited=%d avgPositiveQuality=%.4f avgPositiveBonus=%.2f avgPositiveCredit=%.2f noBetter=%d compared=%d outscored=%d avgBestGain=%.2f avgBestBaseDelta=%.2f"),
                Now, Stats.TeamIndex, *Stats.PlayerName, Stats.ReleaseInvalidIC42, Stats.ReleaseFarIC42,
                Stats.ReleaseZeroIC42, Stats.ReleaseCreditedIC42, Stats.ReleasePositiveQualityIC42 / PositiveDenom,
                Stats.ReleasePositiveBonusIC42 / PositiveDenom, Stats.ReleasePositiveCreditIC42 / PositiveDenom,
                Stats.ReleaseNoBetterIC42, Stats.ReleaseComparedIC42, Stats.ReleaseOutscoredIC42,
                Stats.ReleaseBestGainIC42 / ComparedDenom, Stats.ReleaseBestBaseDeltaIC42 / ComparedDenom);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] GATES time=%.2f team=%d player=%s invalidOffside=%d invalidRange=%d signalNoClearance=%d signalNoRelief=%d signalOccupied=%d signalOtherZero=%d signalPositive=%d"),
                Now, Stats.TeamIndex, *Stats.PlayerName, Stats.ReleaseInvalidOffsideIC42, Stats.ReleaseInvalidRangeIC42,
                Stats.ReleaseSignalNoClearanceIC42, Stats.ReleaseSignalNoReliefIC42, Stats.ReleaseSignalOccupiedIC42,
                Stats.ReleaseSignalOtherZeroIC42, Stats.ReleaseSignalPositiveIC42);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] EXTRA time=%.2f team=%d player=%s enabled=%d tried=%d envelope=%d nav=%d duplicate=%d accepted=%d changed=%d"),
                Now, Stats.TeamIndex, *Stats.PlayerName, bEnableCollectiveFutureOccupancyIC42 && bEnableCollectiveReleaseExtraCandidatesIC42 ? 1 : 0,
                Stats.ReleaseExtraTriedIC42, Stats.ReleaseExtraEnvelopeIC42, Stats.ReleaseExtraNavIC42,
                Stats.ReleaseExtraDuplicateIC42, Stats.ReleaseExtraAcceptedIC42, Stats.ReleaseExtraChangedIC42);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] ADAPT time=%.2f team=%d player=%s enabled=%d seeds=%d seedEnvelope=%d seedArrival=%d seedQuality=%d ranked=%d lateCandidates=%d avgArrival=%.3f"),
                Now, Stats.TeamIndex, *Stats.PlayerName, bEnableCollectiveFutureOccupancyIC42 && bEnableCollectiveAdaptiveReleaseIC43 ? 1 : 0,
                Stats.ReleaseSeedProposalsIC43, Stats.ReleaseSeedEnvelopeIC43, Stats.ReleaseSeedArrivalIC43,
                Stats.ReleaseSeedQualityIC43, Stats.ReleaseSeedRankedIC43, Stats.ReleaseCandidateArrivalIC43,
                Stats.ReleaseSelectedArrivalIC43 / ReleaseDenom);
            if (bEnableCollectiveFutureOccupancyIC42 && bEnableCollectiveAdaptiveReleaseIC43 && bEnableCollectiveDynamicOccupancyIC45)
            {
                const double DC = static_cast<double>(FMath::Max(1, Stats.DynamicCandidatesIC45));
                const double DN = static_cast<double>(FMath::Max(1, Stats.DynamicComparedIC45));
                UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] DYNAMIC reason=%s time=%.2f team=%d player=%s candidates=%d relieved=%d threatened=%d avgRelief=%.3f avgRisk=%.3f avgLegacy=%.3f"),
                    Reason, Now, Stats.TeamIndex, *Stats.PlayerName, Stats.DynamicCandidatesIC45, Stats.DynamicRelievedIC45, Stats.DynamicThreatenedIC45,
                    Stats.DynamicReliefIC45/DC, Stats.DynamicRiskIC45/DC, Stats.DynamicLegacyCreditIC45/DC);
                UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] DYNCOMPARE time=%.2f team=%d player=%s compared=%d new=%d prevented=%d different=%d avgLegacyGain=%.3f avgGain=%.3f"),
                    Now, Stats.TeamIndex, *Stats.PlayerName, Stats.DynamicComparedIC45, Stats.DynamicNewIC45, Stats.DynamicPreventedIC45, Stats.DynamicDifferentIC45,
                    Stats.DynamicLegacyGainIC45/DN, Stats.DynamicGainIC45/DN);
            }
            if (bLogCollectiveCausalIC44)
            {
                const double N = static_cast<double>(FMath::Max(1, Stats.CausalCountIC44));
                UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] CAUSE reason=%s time=%.2f team=%d player=%s n=%d samples=%d mismatch=%d"), Reason, Now, Stats.TeamIndex, *Stats.PlayerName, Stats.CausalCountIC44, Stats.CausalSamplesIC44, Stats.CausalMismatchIC44);
                UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] DELTA time=%.2f team=%d player=%s anchor=%.2f mates=%.2f rivals=%.2f lane=%.2f role=%.2f spacing=%.2f tri=%.2f"), Now, Stats.TeamIndex, *Stats.PlayerName, Stats.CausalAnchorIC44/N, Stats.CausalMatesIC44/N, Stats.CausalRivalsIC44/N, Stats.CausalLaneIC44/N, Stats.CausalRoleIC44/N, Stats.CausalSpacingIC44/N, Stats.CausalTriangleIC44/N);
                UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] SHADOW time=%.2f team=%d player=%s actual=%.2f effective=%.2f rawFuture=%.2f effectiveFuture=%.2f"), Now, Stats.TeamIndex, *Stats.PlayerName, Stats.CausalActualIC44/N, Stats.CausalEffectiveIC44/N, Stats.CausalRawFutureIC44/N, Stats.CausalEffectiveFutureIC44/N);
                UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] OPEN time=%.2f team=%d player=%s laneLoss=%d rawOpen=%d effOpen=%d rawNew=%d effNew=%d effFutureNew=%d"), Now, Stats.TeamIndex, *Stats.PlayerName, Stats.CausalLaneLossIC44, Stats.CausalRawOpenIC44, Stats.CausalEffectiveOpenIC44, Stats.CausalRawNewIC44, Stats.CausalEffectiveNewIC44, Stats.CausalFutureNewIC44);
                UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] COST time=%.2f team=%d player=%s diagMs=%.3f diagMaxMs=%.4f"), Now, Stats.TeamIndex, *Stats.PlayerName, Stats.CausalMsIC44, Stats.CausalMaxMsIC44);
            }
        }
    }
    bCollectiveTriangleDiagnosticsDirtyIC31 = false;
}

void ASoccerMatchManager::UpdateCollectiveDefenseDiagnosticsIC5()
{
    if (!bLogCollectiveAI5 || bCollectiveDefenseFinalIC5 || !bCollectiveDefenseDirtyIC5) return;
    const UWorld* World = GetWorld();
    if (!World || World->GetTimeSeconds() < NextCollectiveDefenseReportIC5) return;
    FlushCollectiveDefenseDiagnosticsIC5(TEXT("PERIODIC"), false);
    NextCollectiveDefenseReportIC5 = World->GetTimeSeconds() + 30.0f;
}

void ASoccerMatchManager::FlushCollectiveDefenseDiagnosticsIC5(const TCHAR* Reason, bool bFinal)
{
    if (bCollectiveDefenseFinalIC5) return;
    if (bFinal) bCollectiveDefenseFinalIC5 = true;
    if (!bLogCollectiveAI5 || (!bFinal && !bCollectiveDefenseDirtyIC5)) return;
    const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
    const auto Report = [&](int32 TeamIndex, const FCollectiveDefenseDiagnosticsIC5& S)
    {
        if (S.Searches == 0 && S.SpatialSearches == 0 && S.MarkSearches == 0 &&
            S.MarkContextRejected == 0 && S.MarkMixed == 0 && S.MarkZonal == 0 && S.PassLaneSearches == 0 && S.VacancySearches == 0) return;
        const double N = static_cast<double>(FMath::Max(1, S.Changed));
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5] SUMMARY reason=%s time=%.2f team=%d part=1/6 searches=%d candidates=%d pairs=%d"),
            Reason, Now, TeamIndex, S.Searches, S.Candidates, S.Pairs);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5] SUMMARY reason=%s time=%.2f team=%d part=2/6 changed=%d swapped=%d belowGain=%d"),
            Reason, Now, TeamIndex, S.Changed, S.Swapped, S.BelowGain);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5] SUMMARY reason=%s time=%.2f team=%d part=3/6 noBetter=%d insufficient=%d"),
            Reason, Now, TeamIndex, S.NoBetter, S.Insufficient);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5] SUMMARY reason=%s time=%.2f team=%d part=4/6 avgLaneDelta=%.2f avgCenterDelta=%.2f"),
            Reason, Now, TeamIndex, S.LaneDelta/N, S.CenterDelta/N);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5] SUMMARY reason=%s time=%.2f team=%d part=5/6 avgReadingDelta=%.2f avgGain=%.2f"),
            Reason, Now, TeamIndex, S.ReadingDelta/N, S.Gain/N);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5] SUMMARY reason=%s time=%.2f team=%d part=6/6 totalMs=%.3f maxMs=%.4f"),
            Reason, Now, TeamIndex, S.TotalMs, S.MaxMs);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5] REJECT reason=%s time=%.2f team=%d part=1/2 protected=%d laneLoss=%d"),
            Reason, Now, TeamIndex, S.Protected, S.LaneLoss);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5] REJECT reason=%s time=%.2f team=%d part=2/2 wrongSide=%d legacyLoss=%d"),
            Reason, Now, TeamIndex, S.WrongSide, S.LegacyLoss);
        const double M = static_cast<double>(FMath::Max(1, S.SpatialChanged));
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.1] SPACING reason=%s time=%.2f team=%d part=1/4 searches=%d candidates=%d"),
            Reason, Now, TeamIndex, S.SpatialSearches, S.SpatialCandidates);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.1] SPACING reason=%s time=%.2f team=%d part=2/4 changed=%d noNeed=%d noGain=%d"),
            Reason, Now, TeamIndex, S.SpatialChanged, S.SpatialNoNeed, S.SpatialNoGain);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.1] SPACING reason=%s time=%.2f team=%d part=3/4 navRejected=%d crowded=%d"),
            Reason, Now, TeamIndex, S.SpatialNavRejected, S.SpatialCrowded);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.1] SPACING reason=%s time=%.2f team=%d part=4/4 humanClaim=%d unsafe=%d late=%d"),
            Reason, Now, TeamIndex, S.SpatialHumanClaim, S.SpatialUnsafe, S.SpatialLate);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.1] QUALITY reason=%s time=%.2f team=%d part=1/6 avgLaneGapDelta=%.2f"),
            Reason, Now, TeamIndex, S.SpatialLaneDelta/M);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.1] QUALITY reason=%s time=%.2f team=%d part=2/6 avgPressureGapDelta=%.2f"),
            Reason, Now, TeamIndex, S.SpatialPressureDelta/M);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.1] QUALITY reason=%s time=%.2f team=%d part=3/6 avgVacancyGain=%.4f"),
            Reason, Now, TeamIndex, S.SpatialVacancyGain/M);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.1] QUALITY reason=%s time=%.2f team=%d part=4/6 avgArrivalDelta=%.3f avgShift=%.2f"),
            Reason, Now, TeamIndex, S.SpatialArrivalDelta/M, S.SpatialShift/M);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.1] QUALITY reason=%s time=%.2f team=%d part=5/6 avgGain=%.4f totalMs=%.3f"),
            Reason, Now, TeamIndex, S.SpatialGain/M, S.SpatialMs);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.1] QUALITY reason=%s time=%.2f team=%d part=6/6 maxMs=%.4f"),
            Reason, Now, TeamIndex, S.SpatialMaxMs);
        const double K = static_cast<double>(FMath::Max(1, S.MarkChanged));
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] MARKS reason=%s time=%.2f team=%d part=1/5 searches=%d assigned=%d pairs=%d"),
            Reason, Now, TeamIndex, S.MarkSearches, S.MarkAssigned, S.MarkPairs);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] MARKS reason=%s time=%.2f team=%d part=2/5 changed=%d actualHandover=%d"),
            Reason, Now, TeamIndex, S.MarkChanged, S.MarkActualHandover);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] MARKS reason=%s time=%.2f team=%d part=3/5 insufficient=%d noBetter=%d"),
            Reason, Now, TeamIndex, S.MarkInsufficient, S.MarkNoBetter);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] MARKS reason=%s time=%.2f team=%d part=4/5 belowGain=%d mixed=%d zonal=%d"),
            Reason, Now, TeamIndex, S.MarkBelowGain, S.MarkMixed, S.MarkZonal);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] MARKS reason=%s time=%.2f team=%d part=5/5 contextRejected=%d"),
            Reason, Now, TeamIndex, S.MarkContextRejected);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] REJECT reason=%s time=%.2f team=%d part=1/2 protected=%d wrongSide=%d"),
            Reason, Now, TeamIndex, S.MarkProtected, S.MarkWrongSide);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] REJECT reason=%s time=%.2f team=%d part=2/2 legacyLoss=%d individualLoss=%d"),
            Reason, Now, TeamIndex, S.MarkLegacyLoss, S.MarkIndividualLoss);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] PROTECTION reason=%s time=%.2f team=%d part=1/6 explicitTarget=%d hold=%d"),
            Reason, Now, TeamIndex, S.MarkProtectExplicit, S.MarkProtectHold);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] PROTECTION reason=%s time=%.2f team=%d part=2/6 center=%d press=%d"),
            Reason, Now, TeamIndex, S.MarkProtectCenter, S.MarkProtectPress);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] PROTECTION reason=%s time=%.2f team=%d part=3/6 otherInstruction=%d markerSub=%d"),
            Reason, Now, TeamIndex, S.MarkProtectOtherInstruction, S.MarkProtectMarkerSub);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] PROTECTION reason=%s time=%.2f team=%d part=4/6 targetSub=%d invalid=%d"),
            Reason, Now, TeamIndex, S.MarkProtectTargetSub, S.MarkProtectInvalid);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] PROTECTION reason=%s time=%.2f team=%d part=5/6 coverSafety=%d admitted=%d"),
            Reason, Now, TeamIndex, S.MarkProtectCover, S.MarkPairs-S.MarkProtected);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] PROTECTION reason=%s time=%.2f team=%d part=6/6 scored=%d"),
            Reason, Now, TeamIndex, S.MarkPairs-S.MarkProtected-S.MarkWrongSide-S.MarkLegacyLoss-S.MarkIndividualLoss);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] QUALITY reason=%s time=%.2f team=%d part=1/5 avgLegacyDelta=%.2f"),
            Reason, Now, TeamIndex, S.MarkLegacyDelta/K);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] QUALITY reason=%s time=%.2f team=%d part=2/5 avgForecastDelta=%.2f avgGain=%.2f"),
            Reason, Now, TeamIndex, S.MarkForecastDelta/K, S.MarkGain/K);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] QUALITY reason=%s time=%.2f team=%d part=3/5 avgDistanceDelta=%.1f"),
            Reason, Now, TeamIndex, S.MarkDistanceDelta/K);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] QUALITY reason=%s time=%.2f team=%d part=4/5 avgFutureDistanceDelta=%.1f"),
            Reason, Now, TeamIndex, S.MarkFutureDistanceDelta/K);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] QUALITY reason=%s time=%.2f team=%d part=5/5 totalMs=%.3f maxMs=%.4f"),
            Reason, Now, TeamIndex, S.MarkMs, S.MarkMaxMs);
        const double L = static_cast<double>(FMath::Max(1, S.PassLaneChanged));
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.3] LANES reason=%s time=%.2f team=%d part=1/4 searches=%d noReceivers=%d"),
            Reason, Now, TeamIndex, S.PassLaneSearches, S.PassLaneNoReceivers);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.3] LANES reason=%s time=%.2f team=%d part=2/4 receivers=%d candidates=%d"),
            Reason, Now, TeamIndex, S.PassLaneReceivers, S.PassLaneCandidates);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.3] LANES reason=%s time=%.2f team=%d part=3/4 changed=%d noGain=%d navRejected=%d"),
            Reason, Now, TeamIndex, S.PassLaneChanged, S.PassLaneNoGain, S.PassLaneNavRejected);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.3] LANES reason=%s time=%.2f team=%d part=4/4 humanClaim=%d"),
            Reason, Now, TeamIndex, S.PassLaneHumanClaim);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.3] REJECT reason=%s time=%.2f team=%d unsafe=%d late=%d noBenefit=%d"),
            Reason, Now, TeamIndex, S.PassLaneUnsafe, S.PassLaneLate, S.PassLaneNoBenefit);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.3] QUALITY reason=%s time=%.2f team=%d part=1/4 avgDelta=%.4f avgCurrentDelta=%.4f"),
            Reason, Now, TeamIndex, S.PassLaneDelta/L, S.PassLaneCurrentDelta/L);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.3] QUALITY reason=%s time=%.2f team=%d part=2/4 avgFutureDelta=%.4f avgShift=%.1f"),
            Reason, Now, TeamIndex, S.PassLaneFutureDelta/L, S.PassLaneShift/L);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.3] QUALITY reason=%s time=%.2f team=%d part=3/4 avgArrivalDelta=%.3f avgGain=%.4f"),
            Reason, Now, TeamIndex, S.PassLaneArrivalDelta/L, S.PassLaneGain/L);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.3] QUALITY reason=%s time=%.2f team=%d part=4/4 totalMs=%.3f maxMs=%.4f"),
            Reason, Now, TeamIndex, S.PassLaneMs, S.PassLaneMaxMs);
        const double V = static_cast<double>(FMath::Max(1, S.VacancyChanged));
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4] VACANCY reason=%s time=%.2f team=%d part=1/5 searches=%d noDeparture=%d"),
            Reason, Now, TeamIndex, S.VacancySearches, S.VacancyNoDeparture);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4] VACANCY reason=%s time=%.2f team=%d part=2/5 otherPlayer=%d noNeed=%d"),
            Reason, Now, TeamIndex, S.VacancyOtherPlayer, S.VacancyNoNeed);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4] VACANCY reason=%s time=%.2f team=%d part=3/5 signals=%d candidates=%d"),
            Reason, Now, TeamIndex, S.VacancySignals, S.VacancyCandidates);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4] VACANCY reason=%s time=%.2f team=%d part=4/5 changed=%d noGain=%d"),
            Reason, Now, TeamIndex, S.VacancyChanged, S.VacancyNoGain);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4] VACANCY reason=%s time=%.2f team=%d part=5/5 navRejected=%d humanClaim=%d"),
            Reason, Now, TeamIndex, S.VacancyNavRejected, S.VacancyHumanClaim);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4] REJECT reason=%s time=%.2f team=%d unsafe=%d late=%d noBenefit=%d"),
            Reason, Now, TeamIndex, S.VacancyUnsafe, S.VacancyLate, S.VacancyNoBenefit);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4] QUALITY reason=%s time=%.2f team=%d part=1/5 avgDelta=%.4f avgHomeLoss=%.4f"),
            Reason, Now, TeamIndex, S.VacancyDelta/V, S.VacancyHomeLoss/V);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4] QUALITY reason=%s time=%.2f team=%d part=2/5 avgDeparture=%.4f avgThreat=%.4f"),
            Reason, Now, TeamIndex, S.VacancyDeparture/V, S.VacancyThreat/V);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4] QUALITY reason=%s time=%.2f team=%d part=3/5 avgShift=%.1f avgArrivalDelta=%.3f"),
            Reason, Now, TeamIndex, S.VacancyShift/V, S.VacancyArrivalDelta/V);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4] QUALITY reason=%s time=%.2f team=%d part=4/5 avgGain=%.4f totalMs=%.3f"),
            Reason, Now, TeamIndex, S.VacancyGain/V, S.VacancyMs);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4] QUALITY reason=%s time=%.2f team=%d part=5/5 maxMs=%.4f"),
            Reason, Now, TeamIndex, S.VacancyMaxMs);
        if (bEnableCollectiveReachableVacancyIC542 && S.VacancySearches > 0)
        {
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.2] RELATIVE reason=%s time=%.2f team=%d rescued=%d rejected=%d"),
                Reason, Now, TeamIndex, S.VacancyRelativeRescuedIC542, S.VacancyRelativeRejectedIC542);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.2] TACTICAL reason=%s time=%.2f team=%d part=1/2 elections=%d changed=%d"),
                Reason, Now, TeamIndex, S.VacancyTacticalElectionsIC542, S.VacancyTacticalChangedIC542);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.2] TACTICAL reason=%s time=%.2f team=%d part=2/2 noRaw=%d"),
                Reason, Now, TeamIndex, S.VacancyTacticalNoRawIC542);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.2] PARTIAL reason=%s time=%.2f team=%d part=1/2 used=%d avgCore=%.4f"),
                Reason, Now, TeamIndex, S.VacancyPartialChangedIC542, S.VacancyCoreDeltaIC542/V);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.2] PARTIAL reason=%s time=%.2f team=%d part=2/2 avgPartial=%.4f"),
                Reason, Now, TeamIndex, S.VacancyPartialDeltaIC542/V);
        }
        if (bEnableCollectiveReachableVacancyIC542 && bEnableCollectiveTemporalVacancyIC543 && S.VacancySearches > 0)
        {
            const double T = static_cast<double>(FMath::Max(1, S.VacancyTemporalChangedIC543));
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.3] TIME reason=%s time=%.2f team=%d part=1/3 rays=%d tests=%d"),
                Reason, Now, TeamIndex, S.VacancyTemporalRaysIC543, S.VacancyTemporalTestsIC543);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.3] TIME reason=%s time=%.2f team=%d part=2/3 triggered=%d added=%d"),
                Reason, Now, TeamIndex, S.VacancyTemporalTriggeredIC543, S.VacancyTemporalAddedIC543);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.3] TIME reason=%s time=%.2f team=%d part=3/3 scored=%d admitted=%d"),
                Reason, Now, TeamIndex, S.VacancyTemporalScoredIC543, S.VacancyTemporalAdmittedIC543);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.3] RESULT reason=%s time=%.2f team=%d part=1/2 changed=%d rescued=%d"),
                Reason, Now, TeamIndex, S.VacancyTemporalChangedIC543, S.VacancyTemporalRescuedIC543);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.3] RESULT reason=%s time=%.2f team=%d part=2/2 avgShift=%.1f dt=%.3f"),
                Reason, Now, TeamIndex, S.VacancyTemporalShiftIC543/T, S.VacancyTemporalArrivalIC543/T);
        }
        if (S.VacancyDiagSearches > 0)
        {
            const double D = static_cast<double>(FMath::Max(1, S.VacancyDiagValidDeparture));
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] DEPARTURE reason=%s time=%.2f team=%d part=1/6 searches=%d valid=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagSearches, S.VacancyDiagValidDeparture);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] DEPARTURE reason=%s time=%.2f team=%d part=2/6 invalidAnchor=%d radius=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagInvalidAnchor, S.VacancyDiagRadius);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] DEPARTURE reason=%s time=%.2f team=%d part=3/6 depth=%d gap=%d returning=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagDepth, S.VacancyDiagGap, S.VacancyDiagReturn);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] DEPARTURE reason=%s time=%.2f team=%d part=4/6 notCloser=%d away=%d weak=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagNotCloser, S.VacancyDiagAway, S.VacancyDiagWeak);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] DEPARTURE reason=%s time=%.2f team=%d part=5/6 avgGap=%.1f avgFutureGap=%.1f"),
                Reason, Now, TeamIndex, S.VacancyDiagGapSum/D, S.VacancyDiagFutureGapSum/D);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] DEPARTURE reason=%s time=%.2f team=%d part=6/6 avgDepthGap=%.1f samples=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagDepthSum/D, S.VacancyDiagDepartureSamples);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] ELECTION_SUM reason=%s time=%.2f team=%d part=1/6 elections=%d eligible=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagElections, S.VacancyDiagEligible);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] ELECTION_SUM reason=%s time=%.2f team=%d part=2/6 ranked=%d homeInvalid=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagRanked, S.VacancyDiagHomeInvalid);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] ELECTION_SUM reason=%s time=%.2f team=%d part=3/6 rankNear=%d rankFar=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagRankNear, S.VacancyDiagRankFar);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] ELECTION_SUM reason=%s time=%.2f team=%d part=4/6 noCompensator=%d otherChosen=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagNoCompensator, S.VacancyDiagOtherChosen);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] ELECTION_SUM reason=%s time=%.2f team=%d part=5/6 anchor=%d threat=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagAnchor, S.VacancyDiagThreat);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] ELECTION_SUM reason=%s time=%.2f team=%d part=6/6 covered=%d baseNear=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagCovered, S.VacancyDiagBaseNear);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] VALUE reason=%s time=%.2f team=%d part=1/3 valueInvalid=%d noDelta=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagValueInvalid, S.VacancyDiagNoDelta);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] VALUE reason=%s time=%.2f team=%d part=2/3 homeLoss=%d belowGain=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagHomeLoss, S.VacancyDiagBelowGain);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] VALUE reason=%s time=%.2f team=%d part=3/3 scored=%d samples=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagScored, S.VacancyDiagActualSamples);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] SHADOW reason=%s time=%.2f team=%d part=1/5 samples=%d players=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagElectionSamples, S.VacancyDiagShadowPlayers);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] SHADOW reason=%s time=%.2f team=%d part=2/5 comparable=%d nominalAccepted=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagShadowComparable, S.VacancyDiagShadowNominalAccepted);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] SHADOW reason=%s time=%.2f team=%d part=3/5 alternativeAccepted=%d rescued=%d"),
                Reason, Now, TeamIndex, S.VacancyDiagShadowAlternativeAccepted, S.VacancyDiagShadowRescued);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] SHADOW reason=%s time=%.2f team=%d part=4/5 better=%d shadowMs=%.3f"),
                Reason, Now, TeamIndex, S.VacancyDiagShadowBetter, S.VacancyDiagShadowMs);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] SHADOW reason=%s time=%.2f team=%d part=5/5 shadowMaxMs=%.4f"),
                Reason, Now, TeamIndex, S.VacancyDiagShadowMaxMs);
        }
    };
    Report(0, PlayerCollectiveDefenseIC5);
    Report(1, OpponentCollectiveDefenseIC5);
    bCollectiveDefenseDirtyIC5 = false;
}

void ASoccerMatchManager::UpdateGroundBodyContests(float DeltaTime)
{
	UWorld* World = GetWorld();
	const bool bOpenPlayGroundContacts =
		MatchPlayState == ESoccerMatchPlayState::Playing &&
		!IsRestartContextActive();
	const bool bRestartWaitingGroundContacts =
		IsRestartContextActive() &&
		ActiveMatchState &&
		(
			ActiveMatchState->GetStateId() ==
				ESoccerMatchStateId::BallOutOfPlayDelay ||
			ActiveMatchState->GetPhase() == ESoccerStatePhase::Preparation ||
			ActiveMatchState->GetPhase() == ESoccerStatePhase::Execution
		);
	const bool bCanResolveGroundContacts =
		bEnableGroundBodyContests &&
		World != nullptr &&
		GetNetMode() != NM_Client &&
		IsMatchPeriodGameplayActive() &&
		(bOpenPlayGroundContacts || bRestartWaitingGroundContacts) &&
		!UGameplayStatics::IsGamePaused(World);

	if (!bCanResolveGroundContacts)
	{
		GroundBodyContestUpdateAccumulator = 0.0f;
		return;
	}

	// Restart waiting still allows ordinary opponents to compete for position.
	// The active taker is excluded so contact cannot delay or invalidate the
	// restart itself. A penalty goalkeeper is likewise an official participant
	// whose exact legal position must remain authoritative.
	const auto IsProtectedRestartParticipant =
		[this, bRestartWaitingGroundContacts](ASoccerCharacterBase* Character)
		{
			if (
				!bRestartWaitingGroundContacts ||
				!IsValid(Character)
			)
			{
				return false;
			}

			ASoccerAICharacter* AICharacter =
				Cast<ASoccerAICharacter>(Character);
			AThirdPersonCppCharacter* HumanCharacter =
				Cast<AThirdPersonCppCharacter>(Character);

			switch (ActiveRestartType)
			{
			case ESoccerRestartType::Kickoff:
				return
					IsKickoffTaker(AICharacter) ||
					IsHumanFootRestartTaker(HumanCharacter);

			case ESoccerRestartType::OffsideFreeKick:
			case ESoccerRestartType::DirectFreeKick:
				return
					IsOffsideRestartTaker(AICharacter) ||
					IsHumanFreeKickTaker(HumanCharacter);

			case ESoccerRestartType::ThrowIn:
				return
					IsThrowInTaker(AICharacter) ||
					IsHumanThrowInTaker(HumanCharacter);

			case ESoccerRestartType::CornerKick:
			case ESoccerRestartType::GoalKick:
				return
					IsGoalLineRestartTaker(AICharacter) ||
					IsHumanFootRestartTaker(HumanCharacter);

			case ESoccerRestartType::PenaltyKick:
				return
					IsPenaltyKickTaker(Character) ||
					IsPenaltyKickDefendingGoalkeeper(AICharacter);

			case ESoccerRestartType::None:
			default:
				return false;
			}
		};

	GroundBodyContestUpdateAccumulator += FMath::Max(0.0f, DeltaTime);
	const float SafeUpdateInterval = FMath::Max(
		0.01f,
		GroundBodyContestUpdateInterval
	);

	if (GroundBodyContestUpdateAccumulator < SafeUpdateInterval)
	{
		return;
	}

	// A hitch must not turn one contact update into an explosive shove.
	const float ContactStepSeconds = FMath::Clamp(
		GroundBodyContestUpdateAccumulator,
		SafeUpdateInterval,
		0.10f
	);
	GroundBodyContestUpdateAccumulator = 0.0f;

	TArray<ASoccerCharacterBase*> Contestants;
	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		ASoccerCharacterBase* Candidate = *It;
		if (!IsValid(Candidate) || !Candidate->CanParticipateInGroundBodyContest())
		{
			continue;
		}

		if (IsProtectedRestartParticipant(Candidate))
		{
			// Remove any short response tail left from the frame in which this
			// character became the designated restart participant.
			Candidate->ResetGroundBodyContactResponse();
			continue;
		}

		// A goalkeeper holding the ball is protected by its dedicated possession
		// rules and must not be displaced by the ordinary shoulder system.
		const ASoccerAICharacter* CandidateAI =
			Cast<ASoccerAICharacter>(Candidate);
		if (IsValid(CandidateAI) && CandidateAI->IsGoalkeeperHoldingBall())
		{
			continue;
		}

		Contestants.Add(Candidate);
	}

	const float SafeContactExtraRadius = FMath::Max(
		0.0f,
		GroundBodyContestContactExtraRadius
	);
	const float SafeMaximumVerticalSeparation = FMath::Max(
		0.0f,
		GroundBodyContestMaximumVerticalSeparation
	);
	const float SafeMinimumDrive = FMath::Clamp(
		GroundBodyContestMinimumDrive,
		0.0f,
		1.0f
	);
	const float SafeMinimumWeightKg = FMath::Max(
		1.0f,
		GroundBodyContestMinimumWeightKg
	);
	const float SafeMaximumWeightKg = FMath::Max(
		SafeMinimumWeightKg,
		GroundBodyContestMaximumWeightKg
	);
	const float SafeReferenceWeightKg = FMath::Clamp(
		GroundBodyContestReferenceWeightKg,
		SafeMinimumWeightKg,
		SafeMaximumWeightKg
	);
	const float SafeWeightMomentumInfluence = FMath::Clamp(
		GroundBodyContestWeightMomentumInfluence,
		0.0f,
		1.0f
	);
	const float SafeWeightInertiaInfluence = FMath::Clamp(
		GroundBodyContestWeightInertiaInfluence,
		0.0f,
		1.0f
	);
	const float SafeNetDeadZone = FMath::Clamp(
		GroundBodyContestNetDriveDeadZone,
		0.0f,
		0.95f
	);
	const float SafeBraceRearDot = FMath::Clamp(
		GroundBodyBraceRearDotThreshold,
		-1.0f,
		0.0f
	);
	const float SafeBraceMaximumOwnMovement = FMath::Clamp(
		GroundBodyBraceMaximumOwnMovementAlpha,
		0.0f,
		1.0f
	);
	const float SafeBraceReactionScale = FMath::Clamp(
		GroundBodyBraceIncomingReactionScale,
		0.10f,
		1.0f
	);
	const float SafeRearSurpriseReactionDelay = FMath::Max(
		0.0f,
		GroundBodyRearSurpriseReactionDelay
	);
	const float SafeBraceHoldTime = FMath::Max(
		0.0f,
		GroundBodyBraceHoldTime
	);
	const float SafeRearAwarenessHoldTime = FMath::Max(
		SafeBraceHoldTime,
		GroundBodyRearAwarenessHoldTime
	);
	const float SafeRearSurpriseResponseMultiplier = FMath::Max(
		1.0f,
		GroundBodyRearSurpriseResponseMultiplier
	);
	const float SafePersistentPushHoldTime = FMath::Max(
		SafeUpdateInterval,
		GroundBodyContestPersistentPushHoldTime
	);
	const float SafeOpposingVelocitySuppression = FMath::Clamp(
		GroundBodyContestOpposingVelocitySuppression,
		0.0f,
		1.0f
	);
	const float SafeMaximumTranslationSpeed = FMath::Max(
		0.0f,
		GroundBodyContestMaximumTranslationSpeed
	);

	for (int32 FirstIndex = 0; FirstIndex < Contestants.Num(); ++FirstIndex)
	{
		ASoccerCharacterBase* FirstCharacter = Contestants[FirstIndex];
		const UCapsuleComponent* FirstCapsule =
			FirstCharacter->GetCapsuleComponent();
		if (FirstCapsule == nullptr)
		{
			continue;
		}

		for (
			int32 SecondIndex = FirstIndex + 1;
			SecondIndex < Contestants.Num();
			++SecondIndex
		)
		{
			ASoccerCharacterBase* SecondCharacter = Contestants[SecondIndex];
			if (
				!IsValid(SecondCharacter) ||
				FirstCharacter->GetTeam() == SecondCharacter->GetTeam()
			)
			{
				continue;
			}

			const UCapsuleComponent* SecondCapsule =
				SecondCharacter->GetCapsuleComponent();
			if (SecondCapsule == nullptr)
			{
				continue;
			}

			const FVector FirstLocation = FirstCharacter->GetActorLocation();
			const FVector SecondLocation = SecondCharacter->GetActorLocation();
			if (
				FMath::Abs(SecondLocation.Z - FirstLocation.Z) >
				SafeMaximumVerticalSeparation
			)
			{
				continue;
			}

			FVector FirstToSecond = SecondLocation - FirstLocation;
			FirstToSecond.Z = 0.0f;
			const float ContactDistance =
				FirstCapsule->GetScaledCapsuleRadius() +
				SecondCapsule->GetScaledCapsuleRadius() +
				SafeContactExtraRadius;

			if (FirstToSecond.SizeSquared() > FMath::Square(ContactDistance))
			{
				continue;
			}

			if (FirstToSecond.IsNearlyZero())
			{
				FirstToSecond =
					FirstCharacter->GetUniqueID() < SecondCharacter->GetUniqueID()
					? FirstCharacter->GetActorRightVector()
					: -FirstCharacter->GetActorRightVector();
				FirstToSecond.Z = 0.0f;
			}

			const FVector FirstToSecondDirection =
				FirstToSecond.GetSafeNormal();
			if (FirstToSecondDirection.IsNearlyZero())
			{
				continue;
			}

			float FirstDrive = FirstCharacter->GetGroundBodyContestDriveToward(
				FirstToSecondDirection,
				GroundBodyContestMomentumDriveWeight
			);
			float SecondDrive = SecondCharacter->GetGroundBodyContestDriveToward(
				-FirstToSecondDirection,
				GroundBodyContestMomentumDriveWeight
			);

			FirstDrive = FirstDrive >= SafeMinimumDrive ? FirstDrive : 0.0f;
			SecondDrive = SecondDrive >= SafeMinimumDrive ? SecondDrive : 0.0f;
			if (FirstDrive <= 0.0f && SecondDrive <= 0.0f)
			{
				continue;
			}

			const float FirstWeightKg = FMath::Clamp(
				FirstCharacter->GetPlayerProfileWeightKg(
					SafeReferenceWeightKg
				),
				SafeMinimumWeightKg,
				SafeMaximumWeightKg
			);
			const float SecondWeightKg = FMath::Clamp(
				SecondCharacter->GetPlayerProfileWeightKg(
					SafeReferenceWeightKg
				),
				SafeMinimumWeightKg,
				SafeMaximumWeightKg
			);
			const float FirstWeightMomentumMultiplier = FMath::Clamp(
				FMath::Lerp(
					1.0f,
					FirstWeightKg / SafeReferenceWeightKg,
					SafeWeightMomentumInfluence
				),
				0.75f,
				1.25f
			);
			const float SecondWeightMomentumMultiplier = FMath::Clamp(
				FMath::Lerp(
					1.0f,
					SecondWeightKg / SafeReferenceWeightKg,
					SafeWeightMomentumInfluence
				),
				0.75f,
				1.25f
			);

			FVector FirstForward = FirstCharacter->GetActorForwardVector();
			FirstForward.Z = 0.0f;
			FirstForward = FirstForward.GetSafeNormal();
			FVector SecondForward = SecondCharacter->GetActorForwardVector();
			SecondForward.Z = 0.0f;
			SecondForward = SecondForward.GetSafeNormal();

			const bool bFirstReceivesRearPressure =
				SecondDrive > 0.0f &&
				!FirstForward.IsNearlyZero() &&
				FVector::DotProduct(
					FirstForward,
					FirstToSecondDirection
				) <= SafeBraceRearDot;

			const bool bSecondReceivesRearPressure =
				FirstDrive > 0.0f &&
				!SecondForward.IsNearlyZero() &&
				FVector::DotProduct(
					SecondForward,
					-FirstToSecondDirection
				) <= SafeBraceRearDot;

			bool bFirstWasSurprisedByRearPressure = false;
			bool bSecondWasSurprisedByRearPressure = false;
			if (bFirstReceivesRearPressure)
			{
				bFirstWasSurprisedByRearPressure =
					FirstCharacter->RegisterGroundBodyRearPressure(
						SafeRearSurpriseReactionDelay,
						SafeBraceHoldTime,
						SafeRearAwarenessHoldTime,
						SafeBraceMaximumOwnMovement
					);
			}
			if (bSecondReceivesRearPressure)
			{
				bSecondWasSurprisedByRearPressure =
					SecondCharacter->RegisterGroundBodyRearPressure(
						SafeRearSurpriseReactionDelay,
						SafeBraceHoldTime,
						SafeRearAwarenessHoldTime,
						SafeBraceMaximumOwnMovement
					);
			}

			// Both players contribute opposing drive along the contact normal.
			// Strength remains primary; WeightKg adds only a moderate momentum term.
			const float EffectOnSecond =
				FirstDrive *
				FirstCharacter->GetPlayerProfileStrengthBodyForceMultiplier() *
				FirstWeightMomentumMultiplier *
				SecondCharacter->GetPlayerProfileStrengthBodyResistanceMultiplier();
			const float EffectOnFirst =
				SecondDrive *
				SecondCharacter->GetPlayerProfileStrengthBodyForceMultiplier() *
				SecondWeightMomentumMultiplier *
				FirstCharacter->GetPlayerProfileStrengthBodyResistanceMultiplier();
			const float NetDriveTowardSecond = EffectOnSecond - EffectOnFirst;

			if (FMath::Abs(NetDriveTowardSecond) <= SafeNetDeadZone)
			{
				continue;
			}

			float PushAlpha = FMath::Clamp(
				(FMath::Abs(NetDriveTowardSecond) - SafeNetDeadZone) /
					FMath::Max(0.05f, 1.0f - SafeNetDeadZone),
				0.0f,
				1.0f
			);

			ASoccerCharacterBase* DisplacedCharacter =
				NetDriveTowardSecond > 0.0f
				? SecondCharacter
				: FirstCharacter;
			const FVector DisplacementDirection =
				NetDriveTowardSecond > 0.0f
				? FirstToSecondDirection
				: -FirstToSecondDirection;
			const bool bDisplacedReceivesRearPressure =
				DisplacedCharacter == FirstCharacter
					? bFirstReceivesRearPressure
					: bSecondReceivesRearPressure;
			const bool bDisplacedWasSurprisedByRearPressure =
				DisplacedCharacter == FirstCharacter
					? bFirstWasSurprisedByRearPressure
					: bSecondWasSurprisedByRearPressure;
			const bool bDisplacedIsBracingRearPressure =
				bDisplacedReceivesRearPressure &&
				DisplacedCharacter->GetSoccerIsBracingPhysicalContact();

			const float DisplacedStrengthReaction = FMath::Lerp(
				GroundBodyStrengthReactionMultiplierAtZero,
				GroundBodyStrengthReactionMultiplierAtHundred,
				DisplacedCharacter->GetPlayerProfileStrengthAlpha()
			);
			const float DisplacedBalanceReaction =
				DisplacedCharacter->GetPlayerProfileBalanceBodyReactionMultiplier(
					GroundBodyBalanceReactionMultiplierAtZero,
					GroundBodyBalanceReactionMultiplierAtHundred
				);
			const float DisplacedWeightKg =
				DisplacedCharacter == FirstCharacter
					? FirstWeightKg
					: SecondWeightKg;
			const float DisplacedWeightReaction = FMath::Clamp(
				FMath::Lerp(
					1.0f,
					SafeReferenceWeightKg / DisplacedWeightKg,
					SafeWeightInertiaInfluence
				),
				0.65f,
				1.45f
			);

			// Balance, Strength resistance and body mass determine acceleration of
			// the loser, but never reverse the already resolved winner direction.
			PushAlpha *=
				FMath::Max(0.0f, DisplacedStrengthReaction) *
				FMath::Max(0.0f, DisplacedBalanceReaction) *
				FMath::Max(0.0f, DisplacedWeightReaction);
			if (bDisplacedIsBracingRearPressure)
			{
				PushAlpha *= SafeBraceReactionScale;
			}
			PushAlpha = FMath::Clamp(PushAlpha, 0.0f, 1.0f);
			const float RearSurpriseResponseMultiplier =
				bDisplacedWasSurprisedByRearPressure
					? SafeRearSurpriseResponseMultiplier
					: 1.0f;

			const float SpeedChange =
				FMath::Max(0.0f, GroundBodyContestPushAcceleration) *
				ContactStepSeconds *
				PushAlpha *
				RearSurpriseResponseMultiplier;
			const float PersistentTranslationSpeed =
				SafeMaximumTranslationSpeed *
				PushAlpha *
				RearSurpriseResponseMultiplier;
			const float MaximumPersistentTranslationSpeed =
				SafeMaximumTranslationSpeed *
				RearSurpriseResponseMultiplier;

			DisplacedCharacter->ApplyGroundBodyContestPush(
				DisplacementDirection,
				SpeedChange,
				FMath::Max(0.0f, GroundBodyContestMaximumPushSpeed),
				PersistentTranslationSpeed,
				MaximumPersistentTranslationSpeed,
				SafePersistentPushHoldTime,
				SafeOpposingVelocitySuppression
			);

			if (bDrawGroundBodyContestDebug)
			{
				const FVector DebugStart =
					DisplacedCharacter->GetActorLocation() +
					FVector(0.0f, 0.0f, 105.0f);
				DrawDebugDirectionalArrow(
					World,
					DebugStart,
					DebugStart + DisplacementDirection * 120.0f,
					22.0f,
					bDisplacedWasSurprisedByRearPressure
						? FColor::Yellow
						: bDisplacedIsBracingRearPressure
							? FColor::Cyan
							: FColor::Orange,
					false,
					SafeUpdateInterval * 1.5f,
					0,
					3.0f
				);
			}
		}
	}
}

void ASoccerMatchManager::InitializeMatchClock()
{
    PlayerCollectiveDefenseIC5 = FCollectiveDefenseDiagnosticsIC5();
    OpponentCollectiveDefenseIC5 = FCollectiveDefenseDiagnosticsIC5();
    bCollectiveDefenseDirtyIC5 = false;
    bCollectiveDefenseFinalIC5 = false;
    NextCollectiveDefenseReportIC5 = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f) + 30.0f;
    CollectiveTriangleDiagnosticsIC31.Empty();
    bCollectiveTriangleDiagnosticsDirtyIC31 = false;
    bCollectiveTriangleDiagnosticsFinalIC31 = false;
    NextCollectiveTriangleReportIC31 = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f) +
        FMath::Clamp(CollectiveTriangleReportIntervalIC31, 5.0f, 120.0f);
	MatchStatistics5D = FSoccerMatchStatistics5D();
    MatchTimeline5I.Empty();
    bFinalMatchArchived5L = false;
    PlayerStatistics5G.Empty();
    bHasPreviousControllerTeam5H = false;
    PreviousController5H.Reset();
    PreviousControllerTime5H = -1000.0f;
    ClearAssistCandidate5G();
    PendingShotShooter5G.Reset();
    PendingShotAssister5G.Reset();
    bPendingShot5E = false;
    bPendingShotProjectedOnGoal5E = false;
    bPendingShotClassifiedOnTarget5E = false;
    PendingShotWorldTime5E = -1000.0f;
	CurrentMatchPeriod = ESoccerMatchPeriod::FirstHalf;
	CurrentHalfElapsedSeconds = 0.0f;
	TotalMatchElapsedSeconds = 0.0f;
	CurrentHalfAddedTimeSeconds = 0.0f;
	ConsecutiveRestartDelaySeconds = 0.0f;
	LivePlayAfterLateRestartSeconds = 0.0f;
	FirstHalfActualElapsedSeconds = 0.0f;
	bLateRestartRequiresLivePlay = false;
	bCurrentHalfAddedTimeLocked = false;
	bHalfTimeContinueRequested5F = false;
	HalfTimeElapsedSeconds = 0.0f;
	bCurrentHalfClockStarted = false;
	SetMatchPeriodHumanMoveLock(false);
}

bool ASoccerMatchManager::IsBallLiveForPeriodEnd() const
{
	return
		IsValid(SoccerBall) &&
		ActiveMatchState &&
		ActiveMatchState->GetStateId() == ESoccerMatchStateId::Playing &&
		MatchPlayState == ESoccerMatchPlayState::Playing &&
		!IsRestartContextActive() &&
		PendingMatchStateTransition == ESoccerMatchStateTransition::None;
}

float ASoccerMatchManager::GetMaximumAllowedAddedTimeSeconds() const
{
	if (!bEnableAddedTimeForRestarts)
	{
		return 0.0f;
	}

	const float SafeHalfDuration = FMath::Max(1.0f, HalfDurationSeconds);
	return FMath::Min(
		FMath::Max(0.0f, MaximumAddedTimeSeconds),
		SafeHalfDuration * FMath::Clamp(MaximumAddedTimeFractionOfHalf, 0.0f, 1.0f)
	);
}

float ASoccerMatchManager::GetCurrentHalfEndTimeSeconds() const
{
	return FMath::Max(1.0f, HalfDurationSeconds) +
		GetCurrentHalfAddedTimeSeconds();
}

void ASoccerMatchManager::UpdateMatchClock(float DeltaTime)
{
	if (!bEnableMatchClock)
	{
		return;
	}

	const float SafeDeltaTime = FMath::Max(0.0f, DeltaTime);

	if (CurrentMatchPeriod == ESoccerMatchPeriod::HalfTime)
	{
		// If another system pauses the world (for example the tactics menu),
		// the half-time countdown pauses as well. This avoids competing pause owners.
		if (GetWorld() != nullptr && UGameplayStatics::IsGamePaused(GetWorld()))
		{
			return;
		}

		HalfTimeElapsedSeconds += SafeDeltaTime;
		UpdateHalfTimeFieldTransition();

		const float MinimumHalfTimeDuration =
			FMath::Max(0.0f, HalfTimeDurationSeconds);

		const bool bMinimumHalfTimeElapsed =
			HalfTimeElapsedSeconds >= MinimumHalfTimeDuration;

		const bool bTransitionComplete =
			!bEnableHalfTimeFieldTransition ||
			AreAllHalfTimeFieldTransitionBotsComplete();

		const float MaximumTransitionDuration = FMath::Max(
			MinimumHalfTimeDuration,
			FMath::Max(1.0f, HalfTimeFieldTransitionMaximumDurationSeconds)
		);

		const bool bTransitionTimedOut =
			HalfTimeElapsedSeconds >= MaximumTransitionDuration;

		if (
			bMinimumHalfTimeElapsed &&
			(bTransitionComplete || bTransitionTimedOut) &&
			(!bRequireHalfTimeContinue5F || bHalfTimeContinueRequested5F)
		)
		{
			CompleteHalfTime();
		}

		return;
	}

	if (CurrentMatchPeriod == ESoccerMatchPeriod::FullTime)
	{
		return;
	}

	if (!bCurrentHalfClockStarted)
	{
		return;
	}

	if (GetWorld() != nullptr && UGameplayStatics::IsGamePaused(GetWorld()))
	{
		return;
	}

	// Credit only the extra delay in preparation/execution of a real restart;
	// a goal celebration, replay, freeze or out-of-play announcement does not
	// artificially create added time. Game pauses were filtered above.
	const bool bTakerWaitingForRestart =
		bEnableAddedTimeForRestarts &&
		!bCurrentHalfAddedTimeLocked &&
		IsRestartContextActive() &&
		ActiveMatchState &&
		(
			ActiveMatchState->GetPhase() == ESoccerStatePhase::Preparation ||
			ActiveMatchState->GetPhase() == ESoccerStatePhase::Execution
		);

	if (bTakerWaitingForRestart)
	{
		const float PreviousDelay = ConsecutiveRestartDelaySeconds;
		ConsecutiveRestartDelaySeconds += SafeDeltaTime;
		const float GraceSeconds = FMath::Max(0.0f, RestartDelayFreeSeconds);
		const float NewRecoverableDelay =
			FMath::Max(0.0f, ConsecutiveRestartDelaySeconds - GraceSeconds);
		const float OldRecoverableDelay =
			FMath::Max(0.0f, PreviousDelay - GraceSeconds);
		const float CreditedSeconds =
			(NewRecoverableDelay - OldRecoverableDelay) *
			FMath::Clamp(RestartDelayRecoveryFraction, 0.0f, 1.0f);

		CurrentHalfAddedTimeSeconds = FMath::Min(
			GetMaximumAllowedAddedTimeSeconds(),
			CurrentHalfAddedTimeSeconds + CreditedSeconds
		);
	}
	else
	{
		ConsecutiveRestartDelaySeconds = 0.0f;
	}

	// Preserve the pre-transition ball state: a restart can turn into Playing
	// later in this same Tick, precisely as the regulation limit is crossed.
	const bool bBallWasLiveAtStartOfFrame = IsBallLiveForPeriodEnd();

	// Continuous real time, including additional time (no clamp at regulation).
	CurrentHalfElapsedSeconds += SafeDeltaTime;
	if (
		!bBallWasLiveAtStartOfFrame &&
		CurrentHalfElapsedSeconds >= FMath::Max(1.0f, HalfDurationSeconds)
	)
	{
		bLateRestartRequiresLivePlay = true;
		LivePlayAfterLateRestartSeconds = 0.0f;
	}

	TotalMatchElapsedSeconds =
		(CurrentMatchPeriod == ESoccerMatchPeriod::SecondHalf
			? FirstHalfActualElapsedSeconds : 0.0f) +
		CurrentHalfElapsedSeconds;

	// The 5-second protection counts only actual live-ball seconds. A second
	// stoppage resets the uninterrupted interval; pauses do not advance it.
	if (bLateRestartRequiresLivePlay)
	{
		if (IsBallLiveForPeriodEnd())
		{
			LivePlayAfterLateRestartSeconds += SafeDeltaTime;
		}
		else
		{
			LivePlayAfterLateRestartSeconds = 0.0f;
		}
	}

	// TryEndMatchPeriodIfTimeElapsed() runs AFTER the match state ticks, so
	// no whistle can precede an out-of-play transition in the same frame.
}

void ASoccerMatchManager::TryEndMatchPeriodIfTimeElapsed()
{
    if (bMatchAborted5M) return;
	if (!bEnableMatchClock || !bCurrentHalfClockStarted)
	{
		return;
	}

	if (
		CurrentMatchPeriod != ESoccerMatchPeriod::FirstHalf &&
		CurrentMatchPeriod != ESoccerMatchPeriod::SecondHalf
	)
	{
		return;
	}

	// Neither the official clock nor the referee advances during a pause.
	if (GetWorld() != nullptr && UGameplayStatics::IsGamePaused(GetWorld()))
	{
		return;
	}

	const float RegulationSeconds = FMath::Max(1.0f, HalfDurationSeconds);
	const bool bLiveBall = IsBallLiveForPeriodEnd();

	// A restart active at regulation can still earn time until play resumes.
	// Other interruptions after the allowance has been locked do not earn more.
	if (bLiveBall && CurrentHalfElapsedSeconds >= RegulationSeconds)
	{
		bCurrentHalfAddedTimeLocked = true;
	}

	// Even when added time was earned, passing regulation during a pending
	// restart guarantees live play after the ball is put back into motion.
	if (!bLiveBall && CurrentHalfElapsedSeconds >= RegulationSeconds)
	{
		bLateRestartRequiresLivePlay = true;
		LivePlayAfterLateRestartSeconds = 0.0f;
	}

	if (!bLiveBall || CurrentHalfElapsedSeconds < GetCurrentHalfEndTimeSeconds())
	{
		return;
	}

	if (
		bLateRestartRequiresLivePlay &&
		LivePlayAfterLateRestartSeconds <
			FMath::Max(0.0f, MinimumLivePlayAfterLateRestartSeconds)
	)
	{
		return;
	}

	if (CurrentMatchPeriod == ESoccerMatchPeriod::FirstHalf)
	{
		BeginHalfTime();
	}
	else
	{
		BeginFullTime();
	}
}

void ASoccerMatchManager::PlayRefereeWhistle(USoundBase* SoundToPlay) const
{
	if (!bEnableRefereeWhistle || SoundToPlay == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	// Until a physical referee exists, use a consistent non-spatial sound.
	// Audio is optional: unassigned assets do not affect match state.
	UGameplayStatics::PlaySound2D(
		this,
		SoundToPlay,
		FMath::Clamp(RefereeWhistleVolume, 0.0f, 2.0f)
	);
}

void ASoccerMatchManager::StartCurrentHalfClockIfNeeded()
{
	if (!bEnableMatchClock || bCurrentHalfClockStarted)
	{
		return;
	}

	if (
		CurrentMatchPeriod != ESoccerMatchPeriod::FirstHalf &&
		CurrentMatchPeriod != ESoccerMatchPeriod::SecondHalf
	)
	{
		return;
	}

	bCurrentHalfClockStarted = true;
}

void ASoccerMatchManager::RequestHalfTimeContinue5F()
{
	if (CurrentMatchPeriod == ESoccerMatchPeriod::HalfTime)
	{
		bHalfTimeContinueRequested5F = true;
	}
}

bool ASoccerMatchManager::IsHalfTimeContinueRequested5F() const
{
	return CurrentMatchPeriod == ESoccerMatchPeriod::HalfTime &&
		bHalfTimeContinueRequested5F;
}

void ASoccerMatchManager::BeginHalfTime()
{
	if (CurrentMatchPeriod != ESoccerMatchPeriod::FirstHalf)
	{
		return;
	}

	FirstHalfActualElapsedSeconds = CurrentHalfElapsedSeconds;
	TotalMatchElapsedSeconds = FirstHalfActualElapsedSeconds;
	bHalfTimeContinueRequested5F = false;
	HalfTimeElapsedSeconds = 0.0f;
	bCurrentHalfClockStarted = false;
    CurrentMatchPeriod = ESoccerMatchPeriod::HalfTime;
    AppendMatchTimeline5I(TEXT("ENTRETIEMPO"), TEXT("FINAL DEL PRIMER TIEMPO"));
    PublishMatchAnnouncement(TEXT("ENTRETIEMPO"), TEXT("FINAL DEL PRIMER TIEMPO"),
        FLinearColor(0.98f, 0.80f, 0.28f, 1.0f), 4.0f);

	PlayRefereeWhistle(RefereeWhistleHalfTimeSound);
	PrepareForMatchPeriodBreak();
	InitializeHalfTimeFieldTransition();
	SetMatchPeriodHumanMoveLock(true);

}

void ASoccerMatchManager::CompleteHalfTime()
{
	if (CurrentMatchPeriod != ESoccerMatchPeriod::HalfTime)
	{
		return;
	}

	bHalfTimeContinueRequested5F = false;
	CurrentMatchPeriod = ESoccerMatchPeriod::SecondHalf;
    AppendMatchTimeline5I(TEXT("SEGUNDO TIEMPO"), TEXT("SE REANUDA EL ENCUENTRO"));
	CurrentHalfElapsedSeconds = 0.0f;
	TotalMatchElapsedSeconds = FirstHalfActualElapsedSeconds;
	CurrentHalfAddedTimeSeconds = 0.0f;
	ConsecutiveRestartDelaySeconds = 0.0f;
	LivePlayAfterLateRestartSeconds = 0.0f;
	bLateRestartRequiresLivePlay = false;
	bCurrentHalfAddedTimeLocked = false;
	HalfTimeElapsedSeconds = 0.0f;
	bCurrentHalfClockStarted = false;

	// Stage 10D: change ends before the second-half kickoff is configured. The
	// staged halftime transition has already moved AI players into the opposite
	// half through separated corridors; now geometry-driven consumers may adopt
	// the new team-side signs and normal kickoff positioning can finish the job.
	ApplySecondHalfFieldSideSwap();
	ResetHalfTimeFieldTransition();

	// Keep the human locked while the side swap/reposition is applied. Once the
	// new references are coherent, normal kickoff preparation may take over.
	SetMatchPeriodHumanMoveLock(false);
	StartKickoff(GetOppositeTeam(FirstHalfKickoffTeam));
}

void ASoccerMatchManager::AbortMatch5M()
{
    if (bMatchAborted5M || CurrentMatchPeriod == ESoccerMatchPeriod::FullTime) return;
    FlushCollectiveTriangleDiagnosticsIC31(TEXT("ABORT"), true);
    FlushCollectiveDefenseDiagnosticsIC5(TEXT("ABORT"), true);
    bMatchAborted5M = true;
    bSessionPaused5M = true;
    bCurrentHalfClockStarted = false;
    SetMatchPeriodHumanMoveLock(true);
    UE_LOG(LogTemp, Display, TEXT("Soccer 5M: match aborted; no history or final report will be saved."));
}

bool ASoccerMatchManager::IsFullTimeSummaryDelayComplete5M() const
{
    return CurrentMatchPeriod == ESoccerMatchPeriod::FullTime &&
        (FullTimeSummaryRevealAtRealTime5M < 0.0 ||
         FPlatformTime::Seconds() >= FullTimeSummaryRevealAtRealTime5M);
}

void ASoccerMatchManager::BeginFullTime()
{
    if (bMatchAborted5M) return;
	if (CurrentMatchPeriod != ESoccerMatchPeriod::SecondHalf)
	{
		return;
	}

	TotalMatchElapsedSeconds = FirstHalfActualElapsedSeconds +
		CurrentHalfElapsedSeconds;
	bCurrentHalfClockStarted = false;
    CurrentMatchPeriod = ESoccerMatchPeriod::FullTime;
    FlushCollectiveTriangleDiagnosticsIC31(TEXT("FULL_TIME"), true);
    FlushCollectiveDefenseDiagnosticsIC5(TEXT("FULL_TIME"), true);
    AppendMatchTimeline5I(TEXT("FINAL DEL PARTIDO"),
        FString::Printf(TEXT("RESULTADO: %d - %d"),
            PlayerTeamScore, OpponentTeamScore));
    PublishMatchAnnouncement(
        TEXT("FINAL DEL PARTIDO"),
        FString::Printf(TEXT("%s %d  -  %d %s"),
            *GetAnnouncementClubName(ESoccerTeam::PlayerTeam), PlayerTeamScore,
            OpponentTeamScore, *GetAnnouncementClubName(ESoccerTeam::OpponentTeam)),
        FLinearColor(0.98f, 0.80f, 0.28f, 1.0f), 4.0f
    );

    // Save once at the genuine full-time transition, after appending the
    // final event. Never save on opening/closing the summary widget.
    if (!bFinalMatchArchived5L && !bMatchAborted5M)
    {
        FSoccerFinalMatchReport5K FinalReport5L;
        if (BuildFinalMatchReport5K(FinalReport5L))
        {
            bFinalMatchArchived5L = FSoccerMatchHistory5L::SaveCompletedMatch(FinalReport5L);
        }
    }

    // The full-time sound contains the three final whistles. Keep the view
    // of the pitch for 3 seconds AFTER the sound has finished, before opening
    // the statistics screen. If no usable sound is assigned, wait 3 seconds.
    float WhistleLength5M = 0.0f;
    if (bEnableRefereeWhistle && IsValid(RefereeWhistleFullTimeSound))
    {
        const float AudioDuration5M = RefereeWhistleFullTimeSound->GetDuration();
        if (AudioDuration5M > 0.0f && AudioDuration5M <= 15.0f)
        {
            WhistleLength5M = AudioDuration5M;
        }
    }
    FullTimeSummaryRevealAtRealTime5M =
        FPlatformTime::Seconds() + static_cast<double>(WhistleLength5M) + 3.0;
    PlayRefereeWhistle(RefereeWhistleFullTimeSound);
	PrepareForMatchPeriodBreak();
	SetMatchPeriodHumanMoveLock(true);

}

void ASoccerMatchManager::PrepareForMatchPeriodBreak()
{
	if (GetWorld() != nullptr)
	{
		GetWorldTimerManager().ClearTimer(GoalResetTimerHandle);
		GetWorldTimerManager().ClearTimer(GoalReplayStartTimerHandle);
	}

	ClearActiveMatchState();
	CancelBallOutOfPlayDelay();
	CancelThrowInRestart();
	CancelGoalLineRestart();
	CancelPenaltyKickRestart();

	if (IsRestartContextActive())
	{
		EndRestartContext();
	}

	DestroyOffsideFreezeLine();
	DestroyActiveRestartHumanRestrictionIndicator();

	PossessionTeam = ESoccerPossessionTeam::None;
	PossessingCharacter = nullptr;
	ClearAttackState();
	ClearAssignedAI();
	ClearNoRetouchRestriction();
	ClearAttackRunRelease();
	ReleaseAllAIBallPossessions();

	UWorld* World = GetWorld();
	if (World != nullptr)
	{
		for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
		{
			ASoccerAICharacter* SoccerAICharacter = *It;
			if (!IsValid(SoccerAICharacter))
			{
				continue;
			}

			if (ASoccerAIController* SoccerAIController =
				Cast<ASoccerAIController>(SoccerAICharacter->GetController()))
			{
				SoccerAIController->StopMovement();
			}

			SoccerAICharacter->ClearScriptedLocomotionVelocity();

			if (UCharacterMovementComponent* Movement =
				SoccerAICharacter->GetCharacterMovement())
			{
				Movement->StopMovementImmediately();
			}
		}

		for (TActorIterator<AThirdPersonCppCharacter> It(World); It; ++It)
		{
			AThirdPersonCppCharacter* HumanCharacter = *It;
			if (!IsValid(HumanCharacter))
			{
				continue;
			}

			// Also clears an assisted chase/autopass that could otherwise resume
			// automatically when the second-half kickoff is prepared.
			HumanCharacter->ReleaseBallForMatchRestart(false);

			if (UCharacterMovementComponent* Movement =
				HumanCharacter->GetCharacterMovement())
			{
				Movement->StopMovementImmediately();
			}
		}
	}

	if (IsValid(SoccerBall))
	{
		SoccerBall->SetPossessed(false);
		SoccerBall->StopBallKeepingPhysics();
	}

	MatchPlayState = ESoccerMatchPlayState::Resetting;
}

void ASoccerMatchManager::SetMatchPeriodHumanMoveLock(bool bLocked)
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		if (!bLocked)
		{
			bMatchPeriodAppliedMoveInputLock = false;
		}
		return;
	}

	APlayerController* PlayerController =
		UGameplayStatics::GetPlayerController(World, 0);

	if (PlayerController == nullptr)
	{
		return;
	}

	if (bLocked)
	{
		if (!bMatchPeriodAppliedMoveInputLock)
		{
			PlayerController->SetIgnoreMoveInput(true);
			bMatchPeriodAppliedMoveInputLock = true;
		}

		return;
	}

	if (bMatchPeriodAppliedMoveInputLock)
	{
		PlayerController->SetIgnoreMoveInput(false);
		bMatchPeriodAppliedMoveInputLock = false;
	}
}

ESoccerMatchPeriod ASoccerMatchManager::GetCurrentMatchPeriod() const
{
	return CurrentMatchPeriod;
}

float ASoccerMatchManager::GetCurrentHalfElapsedSeconds() const
{
	return CurrentHalfElapsedSeconds;
}

float ASoccerMatchManager::GetCurrentHalfAddedTimeSeconds() const
{
	const float MaximumAddedSeconds = GetMaximumAllowedAddedTimeSeconds();
	const float EarnedSeconds = FMath::Clamp(
		CurrentHalfAddedTimeSeconds, 0.0f, MaximumAddedSeconds
	);
	if (EarnedSeconds <= KINDA_SMALL_NUMBER)
	{
		return 0.0f;
	}

	const float RoundingSeconds = FMath::Max(1.0f, AddedTimeRoundingSeconds);
	const float RoundedSeconds =
		FMath::CeilToInt((EarnedSeconds - KINDA_SMALL_NUMBER) / RoundingSeconds) *
		RoundingSeconds;
	return FMath::Min(MaximumAddedSeconds, RoundedSeconds);
}

bool ASoccerMatchManager::IsCurrentHalfInAddedTime() const
{
	return
		IsMatchPeriodGameplayActive() &&
		bCurrentHalfClockStarted &&
		CurrentHalfElapsedSeconds >= FMath::Max(1.0f, HalfDurationSeconds);
}

float ASoccerMatchManager::GetTotalMatchElapsedSeconds() const
{
	return TotalMatchElapsedSeconds;
}

float ASoccerMatchManager::GetCurrentHalfProgress() const
{
	if (
		CurrentMatchPeriod == ESoccerMatchPeriod::FullTime ||
		CurrentMatchPeriod == ESoccerMatchPeriod::HalfTime
	)
	{
		return 1.0f;
	}

	return FMath::Clamp(
		CurrentHalfElapsedSeconds / GetCurrentHalfEndTimeSeconds(),
		0.0f,
		1.0f
	);
}

float ASoccerMatchManager::GetMatchProgress() const
{
	if (CurrentMatchPeriod == ESoccerMatchPeriod::FullTime)
	{
		return 1.0f;
	}
	if (CurrentMatchPeriod == ESoccerMatchPeriod::HalfTime)
	{
		return 0.5f;
	}

	const float HalfIndex =
		CurrentMatchPeriod == ESoccerMatchPeriod::SecondHalf ? 1.0f : 0.0f;
	return FMath::Clamp(
		(HalfIndex + GetCurrentHalfProgress()) * 0.5f,
		0.0f,
		1.0f
	);
}

float ASoccerMatchManager::GetHalfTimeRemainingSeconds() const
{
	if (CurrentMatchPeriod != ESoccerMatchPeriod::HalfTime)
	{
		return 0.0f;
	}

	return FMath::Max(
		0.0f,
		FMath::Max(0.0f, HalfTimeDurationSeconds) - HalfTimeElapsedSeconds
	);
}

bool ASoccerMatchManager::IsMatchPeriodGameplayActive() const
{
	return
		CurrentMatchPeriod == ESoccerMatchPeriod::FirstHalf ||
		CurrentMatchPeriod == ESoccerMatchPeriod::SecondHalf;
}

bool ASoccerMatchManager::IsHalfTimeFieldTransitionActive() const
{
	return
		CurrentMatchPeriod == ESoccerMatchPeriod::HalfTime &&
		bEnableHalfTimeFieldTransition &&
		bHalfTimeFieldTransitionRuntimeActive;
}

bool ASoccerMatchManager::GetHalfTimeFieldTransitionMoveTarget(
	const ASoccerAICharacter* SoccerAICharacter,
	FVector& OutMoveLocation,
	float& OutAcceptanceRadius
) const
{
	OutMoveLocation = FVector::ZeroVector;
	OutAcceptanceRadius = FMath::Max(
		20.0f,
		HalfTimeFieldTransitionAcceptanceRadiusCm
	);

	if (
		!IsHalfTimeFieldTransitionActive() ||
		!IsValid(SoccerAICharacter) ||
		HalfTimeFieldTransitionExitCompleted.Contains(
			const_cast<ASoccerAICharacter*>(SoccerAICharacter)
		)
	)
	{
		return false;
	}

	ASoccerAICharacter* MutableCharacter =
		const_cast<ASoccerAICharacter*>(SoccerAICharacter);

	if (!HalfTimeFieldTransitionEntryCompleted.Contains(MutableCharacter))
	{
		if (const FVector* EntryTarget =
			HalfTimeFieldTransitionEntryTargets.Find(MutableCharacter))
		{
			OutMoveLocation = *EntryTarget;
			return !OutMoveLocation.IsNearlyZero();
		}
	}

	if (const FVector* ExitTarget =
		HalfTimeFieldTransitionExitTargets.Find(MutableCharacter))
	{
		OutMoveLocation = *ExitTarget;
		return !OutMoveLocation.IsNearlyZero();
	}

	return false;
}

void ASoccerMatchManager::InitializeHalfTimeFieldTransition()
{
	ResetHalfTimeFieldTransition();

	if (!bEnableHalfTimeFieldTransition || !IsValid(SoccerField))
	{
		return;
	}

	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	TArray<ASoccerAICharacter*> PlayerTeamCharacters;
	TArray<ASoccerAICharacter*> OpponentTeamCharacters;

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* SoccerAICharacter = *It;
		if (!IsValid(SoccerAICharacter))
		{
			continue;
		}

		if (SoccerAICharacter->GetTeam() == ESoccerTeam::PlayerTeam)
		{
			PlayerTeamCharacters.Add(SoccerAICharacter);
		}
		else
		{
			OpponentTeamCharacters.Add(SoccerAICharacter);
		}
	}

	auto BuildTeamTargets = [this](
		ESoccerTeam Team,
		TArray<ASoccerAICharacter*>& TeamCharacters
	)
	{
		if (TeamCharacters.Num() <= 0 || !IsValid(SoccerField))
		{
			return;
		}

		// Preserve the players' lateral order at the whistle. This makes the fan-out
		// look like a group exchanging ends instead of randomly crossing lanes.
		TeamCharacters.Sort([this](
			const ASoccerAICharacter& A,
			const ASoccerAICharacter& B
		)
		{
			const float LocalYA = SoccerField->WorldToPitchLocal(
				A.GetActorLocation()
			).Y;
			const float LocalYB = SoccerField->WorldToPitchLocal(
				B.GetActorLocation()
			).Y;
			return LocalYA < LocalYB;
		});

		const float CorridorSideSign =
			Team == ESoccerTeam::PlayerTeam ? 1.0f : -1.0f;

		const float SafeCorridorAlpha = FMath::Clamp(
			HalfTimeFieldTransitionCorridorLateralAlpha,
			0.15f,
			0.90f
		);

		const float CorridorCenterY =
			CorridorSideSign *
			SoccerFieldDimensions::HalfPitchWidthCm *
			SafeCorridorAlpha;

		const float MaximumAllowedHalfSpread = FMath::Max(
			0.0f,
			SoccerFieldDimensions::HalfPitchWidthCm -
			FMath::Abs(CorridorCenterY) - 120.0f
		);

		const float SafeLaneHalfSpread = FMath::Clamp(
			HalfTimeFieldTransitionLaneHalfSpreadCm,
			0.0f,
			MaximumAllowedHalfSpread
		);

		const float DestinationHalfSign =
			-SoccerFieldDimensions::NormalizeGoalLineSign(
				GetOwnGoalLineSign(Team)
			);

		const float SafeEntryDepth = FMath::Clamp(
			HalfTimeFieldTransitionEntryDepthFromHalfwayCm,
			50.0f,
			SoccerFieldDimensions::HalfPitchLengthCm - 150.0f
		);

		const float SafeExitDepth = FMath::Clamp(
			FMath::Max(
				HalfTimeFieldTransitionExitDepthFromHalfwayCm,
				SafeEntryDepth + 100.0f
			),
			100.0f,
			SoccerFieldDimensions::HalfPitchLengthCm - 150.0f
		);

		for (int32 PlayerIndex = 0; PlayerIndex < TeamCharacters.Num(); ++PlayerIndex)
		{
			ASoccerAICharacter* SoccerAICharacter = TeamCharacters[PlayerIndex];
			if (!IsValid(SoccerAICharacter))
			{
				continue;
			}

			const float LaneAlpha = TeamCharacters.Num() > 1
				? static_cast<float>(PlayerIndex) /
					static_cast<float>(TeamCharacters.Num() - 1)
				: 0.5f;

			const float LaneY = FMath::Lerp(
				CorridorCenterY - SafeLaneHalfSpread,
				CorridorCenterY + SafeLaneHalfSpread,
				LaneAlpha
			);

			FVector EntryLocalLocation(
				-DestinationHalfSign * SafeEntryDepth,
				LaneY,
				0.0f
			);
			FVector ExitLocalLocation(
				DestinationHalfSign * SafeExitDepth,
				LaneY,
				0.0f
			);

			EntryLocalLocation = SoccerFieldDimensions::ClampLocationInsidePitch(
				EntryLocalLocation,
				100.0f
			);
			ExitLocalLocation = SoccerFieldDimensions::ClampLocationInsidePitch(
				ExitLocalLocation,
				100.0f
			);

			FVector EntryWorldLocation = SoccerField->PitchLocalToWorld(
				EntryLocalLocation
			);
			FVector ExitWorldLocation = SoccerField->PitchLocalToWorld(
				ExitLocalLocation
			);

			EntryWorldLocation.Z = SoccerAICharacter->GetActorLocation().Z;
			ExitWorldLocation.Z = SoccerAICharacter->GetActorLocation().Z;

			EntryWorldLocation = ProjectLocationToNavigation(
				EntryWorldLocation,
				SoccerAICharacter
			);
			ExitWorldLocation = ProjectLocationToNavigation(
				ExitWorldLocation,
				SoccerAICharacter
			);

			HalfTimeFieldTransitionEntryTargets.Add(
				SoccerAICharacter,
				EntryWorldLocation
			);
			HalfTimeFieldTransitionExitTargets.Add(
				SoccerAICharacter,
				ExitWorldLocation
			);

			const FVector CurrentLocalLocation =
				SoccerField->WorldToPitchLocal(
					SoccerAICharacter->GetActorLocation()
				);

			const float DestinationProgress =
				CurrentLocalLocation.X * DestinationHalfSign;

			// A player who happened to finish the half beyond midfield must never be
			// sent backwards merely to touch the entry waypoint.
			if (DestinationProgress >= 0.0f)
			{
				HalfTimeFieldTransitionEntryCompleted.Add(
					SoccerAICharacter
				);
			}

			if (DestinationProgress >= SafeExitDepth)
			{
				HalfTimeFieldTransitionEntryCompleted.Add(
					SoccerAICharacter
				);
				HalfTimeFieldTransitionExitCompleted.Add(
					SoccerAICharacter
				);
			}
		}
	};

	BuildTeamTargets(ESoccerTeam::PlayerTeam, PlayerTeamCharacters);
	BuildTeamTargets(ESoccerTeam::OpponentTeam, OpponentTeamCharacters);

	bHalfTimeFieldTransitionRuntimeActive =
		HalfTimeFieldTransitionExitTargets.Num() > 0;
}

void ASoccerMatchManager::UpdateHalfTimeFieldTransition()
{
	if (!IsHalfTimeFieldTransitionActive())
	{
		return;
	}

	const float AcceptanceRadius = FMath::Max(
		20.0f,
		HalfTimeFieldTransitionAcceptanceRadiusCm
	);

	for (const TPair<ASoccerAICharacter*, FVector>& Pair :
		HalfTimeFieldTransitionExitTargets)
	{
		ASoccerAICharacter* SoccerAICharacter = Pair.Key;
		if (!IsValid(SoccerAICharacter))
		{
			continue;
		}

		if (HalfTimeFieldTransitionExitCompleted.Contains(SoccerAICharacter))
		{
			continue;
		}

		if (!HalfTimeFieldTransitionEntryCompleted.Contains(SoccerAICharacter))
		{
			const FVector* EntryTarget =
				HalfTimeFieldTransitionEntryTargets.Find(SoccerAICharacter);

			if (
				EntryTarget != nullptr &&
				FVector::Dist2D(
					SoccerAICharacter->GetActorLocation(),
					*EntryTarget
				) <= AcceptanceRadius
			)
			{
				HalfTimeFieldTransitionEntryCompleted.Add(SoccerAICharacter);
			}
		}

		if (HalfTimeFieldTransitionEntryCompleted.Contains(SoccerAICharacter))
		{
			if (
				FVector::Dist2D(
					SoccerAICharacter->GetActorLocation(),
					Pair.Value
				) <= AcceptanceRadius
			)
			{
				HalfTimeFieldTransitionExitCompleted.Add(SoccerAICharacter);

				if (ASoccerAIController* SoccerAIController =
					Cast<ASoccerAIController>(SoccerAICharacter->GetController()))
				{
					SoccerAIController->StopMovement();
				}
			}
		}
	}
}

bool ASoccerMatchManager::AreAllHalfTimeFieldTransitionBotsComplete() const
{
	if (!bHalfTimeFieldTransitionRuntimeActive)
	{
		return true;
	}

	for (const TPair<ASoccerAICharacter*, FVector>& Pair :
		HalfTimeFieldTransitionExitTargets)
	{
		if (
			IsValid(Pair.Key) &&
			!HalfTimeFieldTransitionExitCompleted.Contains(Pair.Key)
		)
		{
			return false;
		}
	}

	return true;
}

void ASoccerMatchManager::ResetHalfTimeFieldTransition()
{
	bHalfTimeFieldTransitionRuntimeActive = false;
	HalfTimeFieldTransitionEntryTargets.Empty();
	HalfTimeFieldTransitionExitTargets.Empty();
	HalfTimeFieldTransitionEntryCompleted.Empty();
	HalfTimeFieldTransitionExitCompleted.Empty();
}

bool ASoccerMatchManager::ShouldShowMatchClockHUD() const
{
	return bEnableMatchClock && bShowMatchClockHUD;
}

bool ASoccerMatchManager::IsOpponentCoachAIEnabled() const
{
	return bEnableOpponentCoachAI;
}

ESoccerOpponentCoachMode ASoccerMatchManager::GetOpponentCoachMode() const
{
	return CurrentOpponentCoachMode;
}

FString ASoccerMatchManager::GetOpponentCoachModeDisplayName() const
{
	return GetOpponentCoachModeDisplayNameForMode(CurrentOpponentCoachMode);
}

FString ASoccerMatchManager::GetOpponentCoachModeDisplayNameForMode(
	ESoccerOpponentCoachMode Mode
) const
{
	switch (Mode)
	{
	case ESoccerOpponentCoachMode::ProtectLead:
		return TEXT("Proteger ventaja");
	case ESoccerOpponentCoachMode::LockDown:
		return TEXT("Cerrar partido");
	case ESoccerOpponentCoachMode::ChaseGame:
		return TEXT("Buscar resultado");
	case ESoccerOpponentCoachMode::AllOutAttack:
		return TEXT("Ataque total");
	case ESoccerOpponentCoachMode::Baseline:
	default:
		return TEXT("Plan base");
	}
}

void ASoccerMatchManager::InitializeOpponentCoachAI()
{
	OpponentCoachBaselineFormation = OpponentTeamFormationSystem;
	OpponentCoachBaselineTacticalPlan = OpponentTeamTacticalPlan;
	OpponentCoachBaselineSlotInstructions =
		GetSlotTacticalInstructionsForTeam(ESoccerTeam::OpponentTeam);

	CurrentOpponentCoachMode = ESoccerOpponentCoachMode::Baseline;
	OpponentCoachDecisionAccumulator = 0.0f;
	OpponentCoachLastModeChangeProgress = -1.0f;
	OpponentCoachLastObservedPlayerScore = PlayerTeamScore;
	OpponentCoachLastObservedOpponentScore = OpponentTeamScore;
	OpponentCoachSubstitutionEvaluationAccumulator = 0.0f;
	OpponentCoachLastSubstitutionDecisionProgress = -1.0f;
	OpponentCoachLastSubstitutionDiagnosticProgress = -1.0f;
	LastOpponentCoachRuntimeDecision = FSoccerCoachRuntimeDecision();
	bOpponentCoachInitialized = true;

	const USoccerCoachProfile* CoachProfile = ResolveOpponentCoachProfile();
	if (IsValid(CoachProfile))
	{
		UE_LOG(
			LogTemp,
			Display,
			TEXT("[CoachRuntime] initialized coach=%s baselineFormation=%d reading=%d flexibility=%d risk=%d attackingIntent=%d composure=%d interval=%.2fs minGap=%.3f."),
			*CoachProfile->Identity.CoachId.ToString(),
			static_cast<int32>(OpponentCoachBaselineFormation),
			CoachProfile->Abilities.MatchReading,
			CoachProfile->Abilities.TacticalFlexibility,
			CoachProfile->Philosophy.RiskTolerance,
			CoachProfile->Philosophy.AttackingIntent,
			CoachProfile->Abilities.Composure,
			GetOpponentCoachEffectiveDecisionInterval(),
			GetOpponentCoachEffectiveMinimumChangeGap()
		);
	}
}

bool ASoccerMatchManager::CanOpponentCoachChangePlanNow() const
{
	if (!bOpponentCoachInitialized || !bEnableOpponentCoachAI)
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (World != nullptr && UGameplayStatics::IsGamePaused(World))
	{
		return false;
	}

	if (CurrentMatchPeriod == ESoccerMatchPeriod::FullTime)
	{
		return false;
	}

	if (CurrentMatchPeriod == ESoccerMatchPeriod::HalfTime)
	{
		return true;
	}

	return
		IsMatchPeriodGameplayActive() &&
		MatchPlayState == ESoccerMatchPlayState::Playing &&
		!IsRestartContextActive();
}

USoccerCoachProfile* ASoccerMatchManager::ResolveOpponentCoachProfile() const
{
	if (IsValid(OpponentCoachProfile))
	{
		return OpponentCoachProfile;
	}

	UWorld* World = GetWorld();
	USoccerGameInstance* SoccerGameInstance = World != nullptr
		? Cast<USoccerGameInstance>(World->GetGameInstance())
		: nullptr;
	return IsValid(SoccerGameInstance)
		? SoccerGameInstance->GetCoachProfileForClubId(
			GetClubIdForTeam(ESoccerTeam::OpponentTeam)
		)
		: nullptr;
}

float ASoccerMatchManager::GetOpponentCoachEffectiveDecisionInterval() const
{
	const USoccerCoachProfile* CoachProfile = ResolveOpponentCoachProfile();
	const float MatchReadingAlpha = IsValid(CoachProfile)
		? FMath::Clamp(
			static_cast<float>(CoachProfile->Abilities.MatchReading) / 100.0f,
			0.0f,
			1.0f
		)
		: 0.5f;
	return FMath::Clamp(
		OpponentCoachDecisionIntervalSeconds *
			FMath::Lerp(1.60f, 0.55f, MatchReadingAlpha),
		0.10f,
		5.0f
	);
}

float ASoccerMatchManager::GetOpponentCoachEffectiveMinimumChangeGap() const
{
	const USoccerCoachProfile* CoachProfile = ResolveOpponentCoachProfile();
	const float FlexibilityAlpha = IsValid(CoachProfile)
		? FMath::Clamp(
			static_cast<float>(CoachProfile->Abilities.TacticalFlexibility) / 100.0f,
			0.0f,
			1.0f
		)
		: 0.5f;
	const float ComposureAlpha = IsValid(CoachProfile)
		? FMath::Clamp(
			static_cast<float>(CoachProfile->Abilities.Composure) / 100.0f,
			0.0f,
			1.0f
		)
		: 0.5f;
	return FMath::Clamp(
		OpponentCoachMinimumProgressBetweenChanges *
			FMath::Lerp(1.25f, 0.65f, FlexibilityAlpha) *
			FMath::Lerp(0.75f, 1.20f, ComposureAlpha),
		0.0f,
		0.5f
	);
}

float ASoccerMatchManager::GetOpponentCoachAdjustedModeThreshold(
	ESoccerOpponentCoachMode Mode,
	bool bLargeScoreDifference
) const
{
	float BaseThreshold = 1.0f;
	switch (Mode)
	{
	case ESoccerOpponentCoachMode::ProtectLead:
		BaseThreshold = bLargeScoreDifference
			? OpponentCoachProtectTwoGoalLeadProgress
			: OpponentCoachProtectLeadProgress;
		break;
	case ESoccerOpponentCoachMode::LockDown:
		BaseThreshold = bLargeScoreDifference
			? OpponentCoachLockDownTwoGoalLeadProgress
			: OpponentCoachLockDownProgress;
		break;
	case ESoccerOpponentCoachMode::ChaseGame:
		BaseThreshold = bLargeScoreDifference
			? OpponentCoachChaseTwoGoalDeficitProgress
			: OpponentCoachChaseGameProgress;
		break;
	case ESoccerOpponentCoachMode::AllOutAttack:
		BaseThreshold = bLargeScoreDifference
			? OpponentCoachAllOutAttackTwoGoalDeficitProgress
			: OpponentCoachAllOutAttackProgress;
		break;
	case ESoccerOpponentCoachMode::Baseline:
	default:
		return 1.0f;
	}

	const USoccerCoachProfile* CoachProfile = ResolveOpponentCoachProfile();
	if (!IsValid(CoachProfile))
	{
		return FMath::Clamp(BaseThreshold, 0.0f, 1.0f);
	}

	const float RiskAlpha = FMath::Clamp(
		static_cast<float>(CoachProfile->Philosophy.RiskTolerance) / 100.0f,
		0.0f,
		1.0f
	);
	const float AttackAlpha = FMath::Clamp(
		static_cast<float>(CoachProfile->Philosophy.AttackingIntent) / 100.0f,
		0.0f,
		1.0f
	);
	const float FlexibilityAlpha = FMath::Clamp(
		static_cast<float>(CoachProfile->Abilities.TacticalFlexibility) / 100.0f,
		0.0f,
		1.0f
	);
	const float ComposureAlpha = FMath::Clamp(
		static_cast<float>(CoachProfile->Abilities.Composure) / 100.0f,
		0.0f,
		1.0f
	);

	float Adjustment = 0.0f;
	if (
		Mode == ESoccerOpponentCoachMode::ProtectLead ||
		Mode == ESoccerOpponentCoachMode::LockDown
	)
	{
		const float ConservativeAlpha =
			((1.0f - RiskAlpha) + (1.0f - AttackAlpha)) * 0.5f;
		const float DefensiveSkillAlpha = FMath::Clamp(
			static_cast<float>(CoachProfile->Abilities.DefensiveCoaching) / 100.0f,
			0.0f,
			1.0f
		);
		Adjustment =
			-0.14f * ConservativeAlpha -
			0.05f * FlexibilityAlpha -
			0.03f * DefensiveSkillAlpha +
			0.06f * RiskAlpha;
	}
	else
	{
		const float AggressionAlpha = (RiskAlpha + AttackAlpha) * 0.5f;
		const float OffensiveSkillAlpha = FMath::Clamp(
			static_cast<float>(CoachProfile->Abilities.OffensiveCoaching) / 100.0f,
			0.0f,
			1.0f
		);
		Adjustment =
			-0.14f * AggressionAlpha -
			0.05f * FlexibilityAlpha -
			0.03f * OffensiveSkillAlpha -
			0.04f * (1.0f - ComposureAlpha) +
			0.04f * (1.0f - AggressionAlpha);
	}

	return FMath::Clamp(BaseThreshold + Adjustment, 0.05f, 0.95f);
}

ESoccerOpponentCoachMode ASoccerMatchManager::DetermineDesiredOpponentCoachMode(
	float& OutEffectiveThreshold,
	FString& OutReason
) const
{
	OutEffectiveThreshold = 1.0f;
	OutReason = TEXT("Marcador equilibrado: mantener plan base");
	const int32 ScoreDifference = OpponentTeamScore - PlayerTeamScore;
	const int32 AbsoluteDifference = FMath::Abs(ScoreDifference);
	const float MatchProgress = GetMatchProgress();

	if (ScoreDifference > 0)
	{
		const bool bLargeLead = AbsoluteDifference >= 2;
		const float LockDownThreshold = GetOpponentCoachAdjustedModeThreshold(
			ESoccerOpponentCoachMode::LockDown,
			bLargeLead
		);
		const float ProtectThreshold = GetOpponentCoachAdjustedModeThreshold(
			ESoccerOpponentCoachMode::ProtectLead,
			bLargeLead
		);

		if (MatchProgress >= LockDownThreshold)
		{
			OutEffectiveThreshold = LockDownThreshold;
			OutReason = FString::Printf(
				TEXT("Ventaja de %d: cerrar el partido"),
				AbsoluteDifference
			);
			return ESoccerOpponentCoachMode::LockDown;
		}

		if (MatchProgress >= ProtectThreshold)
		{
			OutEffectiveThreshold = ProtectThreshold;
			OutReason = FString::Printf(
				TEXT("Ventaja de %d: proteger el resultado"),
				AbsoluteDifference
			);
			return ESoccerOpponentCoachMode::ProtectLead;
		}
		OutEffectiveThreshold = ProtectThreshold;
		OutReason = TEXT("Ventaja todavia temprana: sostener plan base");
	}
	else if (ScoreDifference < 0)
	{
		const bool bLargeDeficit = AbsoluteDifference >= 2;
		const float AllOutThreshold = GetOpponentCoachAdjustedModeThreshold(
			ESoccerOpponentCoachMode::AllOutAttack,
			bLargeDeficit
		);
		const float ChaseThreshold = GetOpponentCoachAdjustedModeThreshold(
			ESoccerOpponentCoachMode::ChaseGame,
			bLargeDeficit
		);

		if (MatchProgress >= AllOutThreshold)
		{
			OutEffectiveThreshold = AllOutThreshold;
			OutReason = FString::Printf(
				TEXT("Desventaja de %d: asumir riesgo maximo"),
				AbsoluteDifference
			);
			return ESoccerOpponentCoachMode::AllOutAttack;
		}

		if (MatchProgress >= ChaseThreshold)
		{
			OutEffectiveThreshold = ChaseThreshold;
			OutReason = FString::Printf(
				TEXT("Desventaja de %d: buscar el resultado"),
				AbsoluteDifference
			);
			return ESoccerOpponentCoachMode::ChaseGame;
		}
		OutEffectiveThreshold = ChaseThreshold;
		OutReason = TEXT("Desventaja todavia temprana: sostener plan base");
	}

	return ESoccerOpponentCoachMode::Baseline;
}

void ASoccerMatchManager::UpdateOpponentCoachAI(float DeltaTime)
{
	if (!bOpponentCoachInitialized || !bEnableOpponentCoachAI)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (World != nullptr && UGameplayStatics::IsGamePaused(World))
	{
		return;
	}

	OpponentCoachDecisionAccumulator += FMath::Max(0.0f, DeltaTime);
	const float SafeInterval = GetOpponentCoachEffectiveDecisionInterval();

	if (OpponentCoachDecisionAccumulator < SafeInterval)
	{
		return;
	}

	OpponentCoachDecisionAccumulator = 0.0f;

	if (!CanOpponentCoachChangePlanNow())
	{
		return;
	}

	const bool bScoreChanged =
		PlayerTeamScore != OpponentCoachLastObservedPlayerScore ||
		OpponentTeamScore != OpponentCoachLastObservedOpponentScore;

	OpponentCoachLastObservedPlayerScore = PlayerTeamScore;
	OpponentCoachLastObservedOpponentScore = OpponentTeamScore;

	float EffectiveThreshold = 1.0f;
	FString DecisionReason;
	const ESoccerOpponentCoachMode DesiredMode =
		DetermineDesiredOpponentCoachMode(
			EffectiveThreshold,
			DecisionReason
		);

	if (DesiredMode == CurrentOpponentCoachMode)
	{
		return;
	}

	const float MatchProgress = GetMatchProgress();
	const float SafeMinimumGap =
		GetOpponentCoachEffectiveMinimumChangeGap();

	if (
		!bScoreChanged &&
		OpponentCoachLastModeChangeProgress >= 0.0f &&
		MatchProgress - OpponentCoachLastModeChangeProgress < SafeMinimumGap
		)
	{
		return;
	}

	const ESoccerOpponentCoachMode PreviousMode = CurrentOpponentCoachMode;
	ApplyOpponentCoachMode(DesiredMode);
	OpponentCoachLastModeChangeProgress = MatchProgress;

	const USoccerCoachProfile* CoachProfile = ResolveOpponentCoachProfile();
	LastOpponentCoachRuntimeDecision = FSoccerCoachRuntimeDecision();
	LastOpponentCoachRuntimeDecision.CoachId = IsValid(CoachProfile)
		? CoachProfile->Identity.CoachId
		: NAME_None;
	LastOpponentCoachRuntimeDecision.PreviousMode = PreviousMode;
	LastOpponentCoachRuntimeDecision.NewMode = DesiredMode;
	LastOpponentCoachRuntimeDecision.ScoreDifference =
		OpponentTeamScore - PlayerTeamScore;
	LastOpponentCoachRuntimeDecision.MatchProgress = MatchProgress;
	LastOpponentCoachRuntimeDecision.EffectiveDecisionIntervalSeconds =
		SafeInterval;
	LastOpponentCoachRuntimeDecision.EffectiveChangeThreshold =
		EffectiveThreshold;
	LastOpponentCoachRuntimeDecision.Reason = DecisionReason;
	LastOpponentCoachRuntimeDecision.bValid = true;

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[CoachRuntime] coach=%s mode=%s -> %s scoreDiff=%d progress=%.3f threshold=%.3f interval=%.2fs minGap=%.3f reason='%s'."),
		*LastOpponentCoachRuntimeDecision.CoachId.ToString(),
		*GetOpponentCoachModeDisplayNameForMode(PreviousMode),
		*GetOpponentCoachModeDisplayNameForMode(DesiredMode),
		LastOpponentCoachRuntimeDecision.ScoreDifference,
		MatchProgress,
		EffectiveThreshold,
		SafeInterval,
		SafeMinimumGap,
		*DecisionReason
	);
}

void ASoccerMatchManager::SynchronizeMatchSquadActiveSlotsFromActors(
	ESoccerTeam Team
)
{
	FSoccerMatchSquadState& State = GetMutableMatchSquadState(Team);
	if (!State.bInitialized)
	{
		return;
	}

	const FSoccerFormationDefinition& Formation =
		SoccerFormationLibrary::GetDefinition(GetFormationSystemForTeam(Team));
	// Keep each *resolved* runtime slot in sync. The old all-or-nothing
	// condition left every slot stale if even one of the seven characters
	// temporarily lacked a profile (or had not received an assignment).
	// Preserve the stored ID only for slots that cannot be resolved right now.
	int32 ResolvedSlotCount = 0;
	for (const FSoccerFormationSlot& FormationSlot : Formation.Slots)
	{
		ASoccerCharacterBase* Character =
			GetFormationSlotAssignedCharacter(Team, FormationSlot.SlotId);
		if (IsValid(Character))
		{
			const FName RuntimePlayerId = Character->GetPlayerProfileId();
			if (!RuntimePlayerId.IsNone())
			{
				State.ActivePlayerByFormationSlot.Add(
					FormationSlot.SlotId,
					RuntimePlayerId
				);
				++ResolvedSlotCount;
			}
		}
	}
	if (ResolvedSlotCount < Formation.Slots.Num())
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[MatchSquad] Partial actor synchronization team=%d resolved=%d/%d; unresolved slots keep their prior ID."),
			static_cast<int32>(Team),
			ResolvedSlotCount,
			Formation.Slots.Num()
		);
	}
}

void ASoccerMatchManager::DebugForceOpponentCoachSubstitutionDecision()
{
	bForceOpponentCoachSubstitutionEvaluation = true;
	UE_LOG(
		LogTemp,
		Display,
		TEXT("[CoachSubstitutionEvaluation] NumPad 0 requested an immediate real coach evaluation.")
	);
	UpdateOpponentCoachSubstitutionAI(0.0f);
}

void ASoccerMatchManager::UpdateOpponentCoachSubstitutionAI(float DeltaTime)
{
	const bool bForcedDebugEvaluation =
		bForceOpponentCoachSubstitutionEvaluation;
	bForceOpponentCoachSubstitutionEvaluation = false;

	if (
		(
			!bForcedDebugEvaluation &&
			(
				!bEnableOpponentCoachAI ||
				!bEnableOpponentCoachAutomaticSubstitutions
			)
		) ||
		!bOpponentCoachInitialized ||
		!OpponentTeamMatchSquadState.HasPendingEligibleSubstitutes() ||
		HasPendingMatchSubstitution(ESoccerTeam::OpponentTeam) ||
		CurrentMatchPeriod == ESoccerMatchPeriod::FullTime
	)
	{
		if (bForcedDebugEvaluation)
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("[CoachSubstitutionEvaluation] result=WAIT reason='coach/squad unavailable, no bench, limit reached, pending change or full time'.")
			);
		}
		return;
	}

	UWorld* World = GetWorld();
	if (
		!bForcedDebugEvaluation &&
		World != nullptr &&
		UGameplayStatics::IsGamePaused(World)
	)
	{
		return;
	}
	const bool bCanEvaluateNow =
		bForcedDebugEvaluation ||
		CurrentMatchPeriod == ESoccerMatchPeriod::HalfTime ||
		(
			IsMatchPeriodGameplayActive() &&
			MatchPlayState == ESoccerMatchPlayState::Playing &&
			!IsRestartContextActive()
		);
	if (!bCanEvaluateNow)
	{
		return;
	}

	const USoccerCoachProfile* CoachProfile = ResolveOpponentCoachProfile();
	if (!IsValid(CoachProfile))
	{
		if (bForcedDebugEvaluation)
		{
			UE_LOG(LogTemp, Warning, TEXT("[CoachSubstitutionEvaluation] result=WAIT reason='opponent coach profile unavailable'."));
		}
		return;
	}
	const float ReadingAlpha = FMath::Clamp(
		static_cast<float>(CoachProfile->Abilities.MatchReading) / 100.0f,
		0.0f,
		1.0f
	);
	const float EffectiveInterval = FMath::Clamp(
		OpponentCoachSubstitutionEvaluationIntervalSeconds *
			FMath::Lerp(1.40f, 0.70f, ReadingAlpha),
		0.25f,
		10.0f
	);
	OpponentCoachSubstitutionEvaluationAccumulator += FMath::Max(0.0f, DeltaTime);
	if (
		!bForcedDebugEvaluation &&
		OpponentCoachSubstitutionEvaluationAccumulator < EffectiveInterval
	)
	{
		return;
	}
	OpponentCoachSubstitutionEvaluationAccumulator = 0.0f;

	SynchronizeMatchSquadActiveSlotsFromActors(ESoccerTeam::OpponentTeam);
	const FSoccerMatchSquadState& State = OpponentTeamMatchSquadState;
	const float MatchProgress = GetMatchProgress();
	const float TimingAlpha = FMath::Clamp(
		static_cast<float>(CoachProfile->Abilities.SubstitutionTiming) / 100.0f,
		0.0f,
		1.0f
	);
	const float FatigueManagementAlpha = FMath::Clamp(
		static_cast<float>(CoachProfile->Abilities.FatigueManagement) / 100.0f,
		0.0f,
		1.0f
	);
	const float PlayerEvaluationAlpha = FMath::Clamp(
		static_cast<float>(CoachProfile->Abilities.PlayerEvaluation) / 100.0f,
		0.0f,
		1.0f
	);
	const float RiskAlpha = FMath::Clamp(
		static_cast<float>(CoachProfile->Philosophy.RiskTolerance) / 100.0f,
		0.0f,
		1.0f
	);
	const int32 ScoreDifference = OpponentTeamScore - PlayerTeamScore;
	const auto LogWait = [
		this,
		bForcedDebugEvaluation,
		MatchProgress,
		ScoreDifference
	](
		const TCHAR* Reason,
		FName OutgoingId,
		FName IncomingId,
		float EnergyPercent,
		int32 IncomingSuitability,
		float DecisionScore,
		float RequiredScore
	)
	{
		if (
			!bForcedDebugEvaluation &&
			(
				!bLogOpponentCoachSubstitutionEvaluations ||
				(
					OpponentCoachLastSubstitutionDiagnosticProgress >= 0.0f &&
					MatchProgress - OpponentCoachLastSubstitutionDiagnosticProgress < 0.10f
				)
			)
		)
		{
			return;
		}
		OpponentCoachLastSubstitutionDiagnosticProgress = MatchProgress;
		UE_LOG(
			LogTemp,
			Display,
			TEXT("[CoachSubstitutionEvaluation] result=WAIT forced=%s reason='%s' bestOUT=%s bestIN=%s energy=%.2f fit=%d decision=%.1f reference=%.1f progress=%.3f scoreDiff=%d."),
			bForcedDebugEvaluation ? TEXT("YES") : TEXT("NO"),
			Reason,
			*OutgoingId.ToString(),
			*IncomingId.ToString(),
			EnergyPercent,
			IncomingSuitability,
			DecisionScore,
			RequiredScore,
			MatchProgress,
			ScoreDifference
		);
	};

	float EarliestNormalProgress = FMath::Lerp(0.68f, 0.38f, TimingAlpha);
	if (ScoreDifference <= -2)
	{
		EarliestNormalProgress -= FMath::Lerp(0.04f, 0.12f, RiskAlpha);
	}
	EarliestNormalProgress = FMath::Clamp(EarliestNormalProgress, 0.20f, 0.75f);
	const float EffectiveMinimumGap =
		OpponentCoachMinimumProgressBetweenSubstitutions *
		FMath::Lerp(1.25f, 0.70f, TimingAlpha);
	if (
		!bForcedDebugEvaluation &&
		OpponentCoachLastSubstitutionDecisionProgress >= 0.0f &&
		MatchProgress - OpponentCoachLastSubstitutionDecisionProgress <
			EffectiveMinimumGap
	)
	{
		return;
	}

	const ESoccerFormationSystem FormationSystem =
		GetFormationSystemForTeam(ESoccerTeam::OpponentTeam);
	const FSoccerFormationDefinition& Formation =
		SoccerFormationLibrary::GetDefinition(FormationSystem);
	USoccerGameInstance* SoccerGameInstance = World != nullptr
		? Cast<USoccerGameInstance>(World->GetGameInstance())
		: nullptr;
	if (!IsValid(SoccerGameInstance))
	{
		if (bForcedDebugEvaluation)
		{
			UE_LOG(LogTemp, Warning, TEXT("[CoachSubstitutionEvaluation] result=WAIT reason='SoccerGameInstance unavailable'."));
		}
		return;
	}

	float BestDecisionScore = -BIG_NUMBER;
	float BestEnergyPercent = 1.0f;
	int32 BestIncomingSuitability = 0;
	FName BestOutgoingId = NAME_None;
	FName BestIncomingId = NAME_None;
	FName BestSlotId = NAME_None;

	for (const FSoccerFormationSlot& Slot : Formation.Slots)
	{
		if (Slot.PlayerRole == ESoccerPlayerRole::Goalkeeper)
		{
			continue;
		}
		const FName* OutgoingId = State.ActivePlayerByFormationSlot.Find(Slot.SlotId);
		ASoccerAICharacter* ActiveCharacter = Cast<ASoccerAICharacter>(
			GetFormationSlotAssignedCharacter(
				ESoccerTeam::OpponentTeam,
				Slot.SlotId
			)
		);
		if (OutgoingId == nullptr || OutgoingId->IsNone() || !IsValid(ActiveCharacter))
		{
			continue;
		}
		USoccerPlayerProfile* OutgoingProfile =
			SoccerGameInstance->FindPlayerProfileById(*OutgoingId);
		if (!IsValid(OutgoingProfile))
		{
			continue;
		}

		const float EnergyPercent = ActiveCharacter->GetAIPlayerEnergyPercent();
		const FSoccerPlayerSlotSuitability OutgoingSuitability =
			USoccerLineupEvaluationLibrary::EvaluatePlayerForFormationSlot(
				OutgoingProfile,
				FormationSystem,
				Slot.SlotId
			);

		for (const FName IncomingId : State.AvailableBenchPlayerIds)
		{
			USoccerPlayerProfile* IncomingProfile =
				SoccerGameInstance->FindPlayerProfileById(IncomingId);
			if (!IsValid(IncomingProfile))
			{
				continue;
			}
			const FSoccerPlayerSlotSuitability IncomingSuitability =
				USoccerLineupEvaluationLibrary::EvaluatePlayerForFormationSlot(
					IncomingProfile,
					FormationSystem,
					Slot.SlotId
				);
			if (!IncomingSuitability.bValid)
			{
				continue;
			}

			const float PerceivedIncomingFit = FMath::Lerp(
				50.0f,
				static_cast<float>(IncomingSuitability.OverallScore),
				PlayerEvaluationAlpha
			);
			const float PerceivedOutgoingFit = FMath::Lerp(
				50.0f,
				static_cast<float>(OutgoingSuitability.OverallScore),
				PlayerEvaluationAlpha
			);
			const float FatigueNeed = (1.0f - EnergyPercent) * 100.0f;
			const float FatigueWeight =
				FMath::Lerp(0.45f, 0.70f, FatigueManagementAlpha);
			float TacticalUrgency = 0.0f;
			if (ScoreDifference < 0)
			{
				if (Slot.FormationLine == ESoccerFormationLine::Attack)
				{
					TacticalUrgency = 14.0f;
				}
				else if (
					Slot.FormationLine == ESoccerFormationLine::Midfield ||
					Slot.FormationLine == ESoccerFormationLine::AttackingMidfield
				)
				{
					TacticalUrgency = 8.0f;
				}
			}
			else if (
				ScoreDifference > 0 &&
				Slot.FormationLine == ESoccerFormationLine::Defense
			)
			{
				TacticalUrgency = 9.0f;
			}

			const float DecisionScore =
				FatigueNeed * FatigueWeight +
				PerceivedIncomingFit * 0.30f +
				FMath::Max(0.0f, PerceivedIncomingFit - PerceivedOutgoingFit) * 0.15f +
				TacticalUrgency;
			if (DecisionScore > BestDecisionScore)
			{
				BestDecisionScore = DecisionScore;
				BestEnergyPercent = EnergyPercent;
				BestIncomingSuitability = IncomingSuitability.OverallScore;
				BestOutgoingId = *OutgoingId;
				BestIncomingId = IncomingId;
				BestSlotId = Slot.SlotId;
			}
		}
	}

	if (BestOutgoingId.IsNone() || BestIncomingId.IsNone())
	{
		LogWait(
			TEXT("no valid starter/bench pairing"),
			NAME_None,
			NAME_None,
			1.0f,
			0,
			0.0f,
			0.0f
		);
		return;
	}
	const bool bEmergencyFatigue = BestEnergyPercent <= 0.15f;
	if (
		!bForcedDebugEvaluation &&
		!bEmergencyFatigue &&
		MatchProgress < EarliestNormalProgress
	)
	{
		LogWait(
			TEXT("too early for this coach"),
			BestOutgoingId,
			BestIncomingId,
			BestEnergyPercent,
			BestIncomingSuitability,
			BestDecisionScore,
			EarliestNormalProgress
		);
		return;
	}
	const float DecisionThreshold = FMath::Lerp(62.0f, 50.0f, TimingAlpha);
	const bool bDesperateMatchSituation =
		MatchProgress >= 0.75f && ScoreDifference <= -2;
	const int32 MinimumIncomingSuitability =
		(bEmergencyFatigue || bDesperateMatchSituation) ? 20 : 35;
	const float EffectiveDecisionThreshold = FMath::Max(
		35.0f,
		DecisionThreshold - (bDesperateMatchSituation ? 8.0f : 0.0f)
	);
	if (
		BestIncomingSuitability < MinimumIncomingSuitability ||
		(
			!bForcedDebugEvaluation &&
			!bEmergencyFatigue &&
			BestDecisionScore < EffectiveDecisionThreshold
		)
	)
	{
		LogWait(
			BestIncomingSuitability < MinimumIncomingSuitability
				? TEXT("best substitute is not suitable enough for the slot")
				: TEXT("decision score below coach threshold"),
			BestOutgoingId,
			BestIncomingId,
			BestEnergyPercent,
			BestIncomingSuitability,
			BestDecisionScore,
			EffectiveDecisionThreshold
		);
		return;
	}

	if (RequestMatchSubstitution(
		ESoccerTeam::OpponentTeam,
		BestOutgoingId,
		BestIncomingId
	))
	{
		OpponentCoachLastSubstitutionDecisionProgress = MatchProgress;
		UE_LOG(
			LogTemp,
			Display,
			TEXT("[CoachSubstitution] coach=%s slot=%s OUT=%s IN=%s energy=%.2f fit=%d minFit=%d decision=%.1f threshold=%.1f progress=%.3f scoreDiff=%d emergency=%s desperation=%s forced=%s."),
			*CoachProfile->Identity.CoachId.ToString(),
			*BestSlotId.ToString(),
			*BestOutgoingId.ToString(),
			*BestIncomingId.ToString(),
			BestEnergyPercent,
			BestIncomingSuitability,
			MinimumIncomingSuitability,
			BestDecisionScore,
			EffectiveDecisionThreshold,
			MatchProgress,
			ScoreDifference,
			bEmergencyFatigue ? TEXT("YES") : TEXT("NO"),
			bDesperateMatchSituation ? TEXT("YES") : TEXT("NO"),
			bForcedDebugEvaluation ? TEXT("YES") : TEXT("NO")
		);
	}
}

ESoccerFormationSystem ASoccerMatchManager::GetOpponentCoachFormationForMode(
	ESoccerOpponentCoachMode Mode
) const
{
	if (Mode == ESoccerOpponentCoachMode::Baseline)
	{
		return OpponentCoachBaselineFormation;
	}

	float TargetAttackBias = 50.0f;
	switch (Mode)
	{
	case ESoccerOpponentCoachMode::LockDown:
		TargetAttackBias = 5.0f;
		break;
	case ESoccerOpponentCoachMode::ProtectLead:
		TargetAttackBias = 22.0f;
		break;
	case ESoccerOpponentCoachMode::ChaseGame:
		TargetAttackBias = 72.0f;
		break;
	case ESoccerOpponentCoachMode::AllOutAttack:
		TargetAttackBias = 95.0f;
		break;
	case ESoccerOpponentCoachMode::Baseline:
	default:
		break;
	}

	const USoccerCoachProfile* CoachProfile = ResolveOpponentCoachProfile();
	const float FlexibilityAlpha = IsValid(CoachProfile)
		? FMath::Clamp(
			static_cast<float>(CoachProfile->Abilities.TacticalFlexibility) / 100.0f,
			0.0f,
			1.0f
		)
		: 0.5f;
	ESoccerFormationSystem BestFormation = OpponentCoachBaselineFormation;
	float BestScore = -BIG_NUMBER;

	for (const ESoccerFormationSystem CandidateFormation :
		SoccerFormationLibrary::GetAllSystems())
	{
		const float ShapeFit = 100.0f - FMath::Abs(
			CalculateFormationAttackBias(CandidateFormation) - TargetAttackBias
		);
		const float Preference = IsValid(CoachProfile)
			? static_cast<float>(CoachProfile->GetFormationPreference(CandidateFormation))
			: 50.0f;
		const float DeparturePenalty =
			CandidateFormation == OpponentCoachBaselineFormation
				? 0.0f
				: (1.0f - FlexibilityAlpha) * 35.0f;
		const float CandidateScore =
			ShapeFit * (0.70f + 0.20f * FlexibilityAlpha) +
			Preference * (0.30f - 0.20f * FlexibilityAlpha) -
			DeparturePenalty;
		if (
			CandidateScore > BestScore ||
			(
				FMath::IsNearlyEqual(CandidateScore, BestScore) &&
				static_cast<uint8>(CandidateFormation) <
					static_cast<uint8>(BestFormation)
			)
		)
		{
			BestScore = CandidateScore;
			BestFormation = CandidateFormation;
		}
	}

	return BestFormation;
}

float ASoccerMatchManager::CalculateFormationAttackBias(
	ESoccerFormationSystem FormationSystem
) const
{
	const FSoccerFormationDefinition& Formation =
		SoccerFormationLibrary::GetDefinition(FormationSystem);
	float TotalBias = 0.0f;
	int32 OutfieldSlotCount = 0;
	for (const FSoccerFormationSlot& Slot : Formation.Slots)
	{
		float SlotBias = 0.0f;
		switch (Slot.FormationLine)
		{
		case ESoccerFormationLine::Defense:
			SlotBias = 15.0f;
			break;
		case ESoccerFormationLine::DefensiveMidfield:
			SlotBias = 32.0f;
			break;
		case ESoccerFormationLine::Midfield:
			SlotBias = 50.0f;
			break;
		case ESoccerFormationLine::AttackingMidfield:
			SlotBias = 70.0f;
			break;
		case ESoccerFormationLine::Attack:
			SlotBias = 90.0f;
			break;
		case ESoccerFormationLine::Goalkeeper:
		default:
			continue;
		}
		TotalBias += SlotBias;
		++OutfieldSlotCount;
	}
	return OutfieldSlotCount > 0
		? TotalBias / static_cast<float>(OutfieldSlotCount)
		: 50.0f;
}

FSoccerTeamTacticalPlan ASoccerMatchManager::BuildOpponentCoachTacticalPlanForMode(
	ESoccerOpponentCoachMode Mode
) const
{
	if (Mode == ESoccerOpponentCoachMode::Baseline)
	{
		return OpponentCoachBaselineTacticalPlan;
	}

	FSoccerTeamTacticalPlan Plan = OpponentCoachBaselineTacticalPlan;
	const USoccerCoachProfile* CoachProfile = ResolveOpponentCoachProfile();
	const FSoccerCoachPhilosophy* Philosophy = IsValid(CoachProfile)
		? &CoachProfile->Philosophy
		: nullptr;
	const bool bStrongOffensiveAdjustment =
		!IsValid(CoachProfile) ||
		(
			CoachProfile->Abilities.OffensiveCoaching +
			CoachProfile->Abilities.TacticalFlexibility
		) >= 100;
	const bool bStrongDefensiveAdjustment =
		!IsValid(CoachProfile) ||
		(
			CoachProfile->Abilities.DefensiveCoaching +
			CoachProfile->Abilities.TacticalFlexibility
		) >= 100;

	switch (Mode)
	{
	case ESoccerOpponentCoachMode::ProtectLead:
		Plan.BuildUpStyle = Philosophy != nullptr && Philosophy->PossessionPreference >= 55
			? ESoccerBuildUpStyle::ShortPossession
			: Plan.BuildUpStyle;
		Plan.AttackingWidth = Philosophy != nullptr && Philosophy->Compactness >= 55
			? ESoccerAttackingWidth::Narrow
			: Plan.AttackingWidth;
		Plan.AttackingTempo = ESoccerAttackingTempo::Patient;
		Plan.AttackingTransition = Philosophy != nullptr && Philosophy->CounterAttackPreference >= 65
			? ESoccerAttackingTransition::CounterAttack
			: ESoccerAttackingTransition::RetainPossession;
		Plan.DefensiveBlock = bStrongDefensiveAdjustment
			? ESoccerDefensiveBlock::Low
			: ESoccerDefensiveBlock::Medium;
		Plan.PressingIntensity = ESoccerPressingIntensity::Low;
		Plan.MarkingStyle = ESoccerMarkingStyle::Zonal;
		Plan.DefensiveTransition = ESoccerDefensiveTransition::Regroup;
		break;

	case ESoccerOpponentCoachMode::LockDown:
		Plan.BuildUpStyle = Philosophy != nullptr && Philosophy->Directness < 50
			? ESoccerBuildUpStyle::ShortPossession
			: ESoccerBuildUpStyle::Direct;
		Plan.AttackingWidth = ESoccerAttackingWidth::Narrow;
		Plan.AttackingTempo = ESoccerAttackingTempo::Balanced;
		Plan.AttackingTransition = ESoccerAttackingTransition::CounterAttack;
		Plan.DefensiveBlock = ESoccerDefensiveBlock::Low;
		Plan.PressingIntensity = ESoccerPressingIntensity::Low;
		Plan.MarkingStyle = ESoccerMarkingStyle::Zonal;
		Plan.DefensiveTransition = ESoccerDefensiveTransition::Regroup;
		break;

	case ESoccerOpponentCoachMode::ChaseGame:
		if (bStrongOffensiveAdjustment)
		{
			Plan.BuildUpStyle = Philosophy != nullptr && Philosophy->Directness < 45
				? Plan.BuildUpStyle
				: ESoccerBuildUpStyle::Direct;
		}
		Plan.AttackingWidth = Philosophy != nullptr && Philosophy->TeamWidth < 35
			? ESoccerAttackingWidth::Balanced
			: ESoccerAttackingWidth::Wide;
		Plan.AttackingTempo = ESoccerAttackingTempo::Fast;
		Plan.AttackingTransition = Philosophy != nullptr && Philosophy->CounterAttackPreference < 45
			? ESoccerAttackingTransition::Balanced
			: ESoccerAttackingTransition::CounterAttack;
		Plan.DefensiveBlock = Philosophy != nullptr && Philosophy->DefensiveLineHeight < 35
			? ESoccerDefensiveBlock::Medium
			: ESoccerDefensiveBlock::High;
		Plan.PressingIntensity = Philosophy != nullptr && Philosophy->PressingIntensity < 35
			? ESoccerPressingIntensity::Medium
			: ESoccerPressingIntensity::High;
		Plan.MarkingStyle = ESoccerMarkingStyle::Mixed;
		Plan.DefensiveTransition = Plan.PressingIntensity == ESoccerPressingIntensity::High
			? ESoccerDefensiveTransition::CounterPress
			: ESoccerDefensiveTransition::Balanced;
		break;

	case ESoccerOpponentCoachMode::AllOutAttack:
		Plan.BuildUpStyle = Philosophy != nullptr && Philosophy->Directness < 35
			? Plan.BuildUpStyle
			: ESoccerBuildUpStyle::Direct;
		Plan.AttackingWidth = ESoccerAttackingWidth::Wide;
		Plan.AttackingTempo = ESoccerAttackingTempo::Fast;
		Plan.AttackingTransition = ESoccerAttackingTransition::CounterAttack;
		Plan.DefensiveBlock = ESoccerDefensiveBlock::High;
		Plan.PressingIntensity = ESoccerPressingIntensity::High;
		Plan.MarkingStyle = ESoccerMarkingStyle::ManToMan;
		Plan.DefensiveTransition = ESoccerDefensiveTransition::CounterPress;
		break;

	case ESoccerOpponentCoachMode::Baseline:
	default:
		break;
	}

	return Plan;
}

TArray<FSoccerSlotTacticalInstruction>
ASoccerMatchManager::BuildOpponentCoachIndividualInstructionsForMode(
	ESoccerOpponentCoachMode Mode,
	ESoccerFormationSystem FormationSystem
) const
{
	if (Mode == ESoccerOpponentCoachMode::Baseline)
	{
		return OpponentCoachBaselineSlotInstructions;
	}

	TArray<FSoccerSlotTacticalInstruction> Instructions;
	const FSoccerFormationDefinition& Definition =
		SoccerFormationLibrary::GetDefinition(FormationSystem);
	Instructions.Reserve(Definition.Slots.Num());

	for (const FSoccerFormationSlot& FormationSlot : Definition.Slots)
	{
		FSoccerSlotTacticalInstruction Instruction;
		Instruction.SlotId = FormationSlot.SlotId;
		Instruction.MarkingTargetSlotId = NAME_None;

		if (FormationSlot.FormationLine == ESoccerFormationLine::Goalkeeper)
		{
			Instructions.Add(Instruction);
			continue;
		}

		const bool bDefensiveLine =
			FormationSlot.FormationLine == ESoccerFormationLine::Defense ||
			FormationSlot.FormationLine == ESoccerFormationLine::DefensiveMidfield;
		const bool bMidfieldLine =
			FormationSlot.FormationLine == ESoccerFormationLine::Midfield ||
			FormationSlot.FormationLine == ESoccerFormationLine::AttackingMidfield;
		const bool bAttackLine =
			FormationSlot.FormationLine == ESoccerFormationLine::Attack;
		const bool bCentralLane =
			FormationSlot.FormationLane == ESoccerFormationLane::Center ||
			FormationSlot.FormationLane == ESoccerFormationLane::LeftCenter ||
			FormationSlot.FormationLane == ESoccerFormationLane::RightCenter;

		switch (Mode)
		{
		case ESoccerOpponentCoachMode::ProtectLead:
			if (bDefensiveLine)
			{
				Instruction.AttackInstruction =
					ESoccerIndividualAttackInstruction::HoldPosition;
				Instruction.DefensiveInstruction =
					bCentralLane
					? ESoccerIndividualDefensiveInstruction::ProtectCenter
					: ESoccerIndividualDefensiveInstruction::Cover;
			}
			else if (bMidfieldLine)
			{
				Instruction.AttackInstruction =
					ESoccerIndividualAttackInstruction::LinkPlay;
				Instruction.DefensiveInstruction =
					ESoccerIndividualDefensiveInstruction::Cover;
			}
			else if (bAttackLine)
			{
				Instruction.AttackInstruction =
					ESoccerIndividualAttackInstruction::TargetPlayer;
			}
			break;

		case ESoccerOpponentCoachMode::LockDown:
			if (bDefensiveLine || bMidfieldLine)
			{
				Instruction.AttackInstruction =
					ESoccerIndividualAttackInstruction::HoldPosition;
				Instruction.DefensiveInstruction =
					ESoccerIndividualDefensiveInstruction::ProtectCenter;
			}
			else if (bAttackLine)
			{
				Instruction.AttackInstruction =
					ESoccerIndividualAttackInstruction::TargetPlayer;
			}
			break;

		case ESoccerOpponentCoachMode::ChaseGame:
			if (bDefensiveLine)
			{
				Instruction.DefensiveInstruction =
					ESoccerIndividualDefensiveInstruction::Cover;
			}
			else if (bMidfieldLine)
			{
				Instruction.AttackInstruction =
					ESoccerIndividualAttackInstruction::LinkPlay;
				Instruction.DefensiveInstruction =
					ESoccerIndividualDefensiveInstruction::PressBall;
			}
			else if (bAttackLine)
			{
				Instruction.AttackInstruction =
					ESoccerIndividualAttackInstruction::MakeForwardRuns;
			}
			break;

		case ESoccerOpponentCoachMode::AllOutAttack:
			if (bDefensiveLine)
			{
				Instruction.DefensiveInstruction =
					ESoccerIndividualDefensiveInstruction::Cover;
			}
			else if (bMidfieldLine)
			{
				Instruction.AttackInstruction =
					ESoccerIndividualAttackInstruction::LinkPlay;
				Instruction.DefensiveInstruction =
					ESoccerIndividualDefensiveInstruction::PressBall;
			}
			else if (bAttackLine)
			{
				Instruction.AttackInstruction =
					FormationSlot.FormationLane == ESoccerFormationLane::Center
					? ESoccerIndividualAttackInstruction::TargetPlayer
					: ESoccerIndividualAttackInstruction::StayWide;
				Instruction.DefensiveInstruction =
					ESoccerIndividualDefensiveInstruction::PressBall;
			}
			break;

		case ESoccerOpponentCoachMode::Baseline:
		default:
			break;
		}

		Instructions.Add(Instruction);
	}

	return Instructions;
}

void ASoccerMatchManager::ApplyOpponentCoachMode(
	ESoccerOpponentCoachMode NewMode
)
{
	if (!bOpponentCoachInitialized || NewMode == CurrentOpponentCoachMode)
	{
		return;
	}

	const ESoccerFormationSystem DesiredFormation =
		GetOpponentCoachFormationForMode(NewMode);

	if (
		bOpponentCoachControlsFormation &&
		GetFormationSystemForTeam(ESoccerTeam::OpponentTeam) != DesiredFormation
		)
	{
		SetFormationSystemForTeam(
			ESoccerTeam::OpponentTeam,
			DesiredFormation
		);
	}

	if (bOpponentCoachControlsCollectiveTactics)
	{
		SetTacticalPlanForTeam(
			ESoccerTeam::OpponentTeam,
			BuildOpponentCoachTacticalPlanForMode(NewMode)
		);
	}

	if (bOpponentCoachControlsIndividualInstructions)
	{
		const ESoccerFormationSystem ActiveFormation =
			GetFormationSystemForTeam(ESoccerTeam::OpponentTeam);
		const TArray<FSoccerSlotTacticalInstruction> Instructions =
			BuildOpponentCoachIndividualInstructionsForMode(
				NewMode,
				ActiveFormation
			);

		for (const FSoccerSlotTacticalInstruction& Instruction : Instructions)
		{
			SetSlotTacticalInstructionForTeam(
				ESoccerTeam::OpponentTeam,
				Instruction
			);
		}
	}

	CurrentOpponentCoachMode = NewMode;

	UE_LOG(
		LogTemp,
		Log,
		TEXT("Opponent coach -> %s | score %d-%d | progress %.2f"),
		*GetOpponentCoachModeDisplayNameForMode(NewMode),
		OpponentTeamScore,
		PlayerTeamScore,
		GetMatchProgress()
	);
}

ASoccerBall* ASoccerMatchManager::GetSoccerBall() const
{
	return SoccerBall;
}

USkeletalMesh* ASoccerMatchManager::ResolvePlayerBodyVariantMesh(
	FName BodyVariantId
) const
{
	if (BodyVariantId.IsNone())
	{
		return nullptr;
	}

	if (!IsValid(PlayerAppearanceCatalog))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[PlayerAppearance] MatchManager has no PlayerAppearanceCatalog; BodyVariantId '%s' cannot be resolved."),
			*BodyVariantId.ToString()
		);
		return nullptr;
	}

	return PlayerAppearanceCatalog->LoadBodyVariantMesh(BodyVariantId);
}

USoccerClubProfile* ASoccerMatchManager::GetClubProfileForTeam(
	ESoccerTeam Team
) const
{
	return
		Team == ESoccerTeam::PlayerTeam
			? PlayerTeamClubProfile
			: OpponentTeamClubProfile;
}

FName ASoccerMatchManager::GetClubIdForTeam(ESoccerTeam Team) const
{
	const USoccerClubProfile* ClubProfile = GetClubProfileForTeam(Team);
	return IsValid(ClubProfile) && ClubProfile->HasValidClubId()
		? ClubProfile->ClubId
		: NAME_None;
}

void ASoccerMatchManager::SetClubProfileForTeam(
	ESoccerTeam Team,
	USoccerClubProfile* ClubProfile
)
{
	if (Team == ESoccerTeam::PlayerTeam)
	{
		PlayerTeamClubProfile = ClubProfile;
	}
	else
	{
		OpponentTeamClubProfile = ClubProfile;
	}

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[ClubMatch] %s now represents club %s."),
		Team == ESoccerTeam::PlayerTeam ? TEXT("PlayerTeam") : TEXT("OpponentTeam"),
		*GetClubIdForTeam(Team).ToString()
	);
}

bool ASoccerMatchManager::ShouldShowClubSelectionAtMatchStart() const
{
	return bShowClubSelectionAtMatchStart;
}

FSoccerCoachMatchPlan ASoccerMatchManager::GetOpponentTeamCoachPlan() const
{
	return OpponentTeamCoachPlan;
}

FSoccerCoachRuntimeDecision
ASoccerMatchManager::GetLastOpponentCoachRuntimeDecision() const
{
	return LastOpponentCoachRuntimeDecision;
}

FSoccerMatchSquadState ASoccerMatchManager::GetMatchSquadState(
	ESoccerTeam Team
) const
{
	return GetMatchSquadStateRef(Team);
}

FSoccerMatchSquadState& ASoccerMatchManager::GetMutableMatchSquadState(
	ESoccerTeam Team
)
{
	return Team == ESoccerTeam::OpponentTeam
		? OpponentTeamMatchSquadState
		: PlayerTeamMatchSquadState;
}

const FSoccerMatchSquadState& ASoccerMatchManager::GetMatchSquadStateRef(
	ESoccerTeam Team
) const
{
	return Team == ESoccerTeam::OpponentTeam
		? OpponentTeamMatchSquadState
		: PlayerTeamMatchSquadState;
}

void ASoccerMatchManager::InitializeMatchSquadState(
	ESoccerTeam Team,
	FName ClubId,
	const TMap<FName, FName>& StartingLineupBySlot,
	const TArray<FName>& BenchPlayerIds
)
{
	FSoccerMatchSquadState& State = GetMutableMatchSquadState(Team);
	State = FSoccerMatchSquadState();
	State.ClubId = ClubId;
	State.ActivePlayerByFormationSlot = StartingLineupBySlot;
	State.AvailableBenchPlayerIds = BenchPlayerIds;
	State.MaximumSubstitutions = FMath::Max(0, MaximumSubstitutionsPerTeam);
	State.bInitialized = StartingLineupBySlot.Num() == 7;
	if (Team == ESoccerTeam::PlayerTeam)
	{
		DebugSelectedPlayerTeamOutgoingId = NAME_None;
		DebugSelectedPlayerTeamIncomingId = NAME_None;
	}

	PendingMatchSubstitutions.RemoveAll(
		[Team](const FSoccerMatchSubstitutionRequest& Request)
		{
			return Request.Team == Team;
		}
	);

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[MatchSquad] team=%d club=%s initialized=%s starters=%d bench=%d maxSubs=%d."),
		static_cast<int32>(Team),
		*ClubId.ToString(),
		State.bInitialized ? TEXT("YES") : TEXT("NO"),
		State.ActivePlayerByFormationSlot.Num(),
		State.AvailableBenchPlayerIds.Num(),
		State.MaximumSubstitutions
	);
}

bool ASoccerMatchManager::HasPendingMatchSubstitution(ESoccerTeam Team) const
{
	return PendingMatchSubstitutions.ContainsByPredicate(
		[Team](const FSoccerMatchSubstitutionRequest& Request)
		{
			return Request.Team == Team;
		}
	);
}

bool ASoccerMatchManager::GetPendingMatchSubstitution(
	ESoccerTeam Team,
	FSoccerMatchSubstitutionRequest& OutRequest
) const
{
	OutRequest = FSoccerMatchSubstitutionRequest();
	for (const FSoccerMatchSubstitutionRequest& Request : PendingMatchSubstitutions)
	{
		if (Request.Team == Team)
		{
			OutRequest = Request;
			return true;
		}
	}
	return false;
}

bool ASoccerMatchManager::RequestMatchSubstitution(
	ESoccerTeam Team,
	FName OutgoingPlayerId,
	FName IncomingPlayerId
)
{
	SynchronizeMatchSquadActiveSlotsFromActors(Team);
	FSoccerMatchSquadState& State = GetMutableMatchSquadState(Team);
	if (
		!State.bInitialized ||
		OutgoingPlayerId.IsNone() ||
		IncomingPlayerId.IsNone() ||
		OutgoingPlayerId == IncomingPlayerId ||
		State.SubstitutionHistory.Num() >= State.MaximumSubstitutions ||
		!State.AvailableBenchPlayerIds.Contains(IncomingPlayerId) ||
		State.WithdrawnPlayerIds.Contains(IncomingPlayerId) ||
		HasPendingMatchSubstitution(Team)
	)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Substitution] Rejected team=%d outgoing=%s incoming=%s | initialized=%s used=%d/%d benchContains=%s withdrawn=%s pending=%s activeSlots=%d."),
			static_cast<int32>(Team),
			*OutgoingPlayerId.ToString(),
			*IncomingPlayerId.ToString(),
			State.bInitialized ? TEXT("YES") : TEXT("NO"),
			State.SubstitutionHistory.Num(),
			State.MaximumSubstitutions,
			State.AvailableBenchPlayerIds.Contains(IncomingPlayerId) ? TEXT("YES") : TEXT("NO"),
			State.WithdrawnPlayerIds.Contains(IncomingPlayerId) ? TEXT("YES") : TEXT("NO"),
			HasPendingMatchSubstitution(Team) ? TEXT("YES") : TEXT("NO"),
			State.ActivePlayerByFormationSlot.Num()
		);
		return false;
	}

	FName FormationSlotId = NAME_None;
	for (const TPair<FName, FName>& Pair : State.ActivePlayerByFormationSlot)
	{
		if (Pair.Value == OutgoingPlayerId)
		{
			FormationSlotId = Pair.Key;
			break;
		}
	}
	if (FormationSlotId.IsNone())
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Substitution] Player %s is not active in match squad (team=%d, trackedSlots=%d). Check assigned actor profiles and persistent lineup."),
			*OutgoingPlayerId.ToString(),
			static_cast<int32>(Team),
			State.ActivePlayerByFormationSlot.Num()
		);
		return false;
	}

	FSoccerMatchSubstitutionRequest Request;
	Request.Team = Team;
	Request.OutgoingPlayerId = OutgoingPlayerId;
	Request.IncomingPlayerId = IncomingPlayerId;
	Request.FormationSlotId = FormationSlotId;
	Request.RequestedAtMatchSeconds = TotalMatchElapsedSeconds;
	PendingMatchSubstitutions.Add(Request);

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[Substitution] Queued team=%d slot=%s outgoing=%s incoming=%s."),
		static_cast<int32>(Team),
		*FormationSlotId.ToString(),
		*OutgoingPlayerId.ToString(),
		*IncomingPlayerId.ToString()
	);
	UpdatePendingMatchSubstitutions();
	return true;
}

bool ASoccerMatchManager::CancelPendingMatchSubstitution(ESoccerTeam Team)
{
	const int32 Removed = PendingMatchSubstitutions.RemoveAll(
		[Team](const FSoccerMatchSubstitutionRequest& Request)
		{
			return Request.Team == Team;
		}
	);
	return Removed > 0;
}

void ASoccerMatchManager::ShowDebugPlayerTeamSubstitutionSelection(
	const FString& Prefix
) const
{
	const UWorld* World = GetWorld();
	const USoccerGameInstance* SoccerGameInstance = World != nullptr
		? Cast<USoccerGameInstance>(World->GetGameInstance())
		: nullptr;
	const auto DescribePlayer = [SoccerGameInstance](FName PlayerId)
	{
		if (PlayerId.IsNone())
		{
			return FString(TEXT("sin seleccionar"));
		}
		const USoccerPlayerProfile* Profile = IsValid(SoccerGameInstance)
			? SoccerGameInstance->FindPlayerProfileById(PlayerId)
			: nullptr;
		if (IsValid(Profile) && !Profile->Identity.DisplayName.IsEmpty())
		{
			return FString::Printf(
				TEXT("%s [%s]"),
				*Profile->Identity.DisplayName.ToString(),
				*PlayerId.ToString()
			);
		}
		return PlayerId.ToString();
	};
	const FString OutgoingText =
		DescribePlayer(DebugSelectedPlayerTeamOutgoingId);
	const FString IncomingText =
		DescribePlayer(DebugSelectedPlayerTeamIncomingId);
	const FString Message = FString::Printf(
		TEXT("%s\nCAMBIO HUMANO  |  Sale: %s  |  Entra: %s\nNumPad 1: sale  2: entra  3: confirmar  4: cancelar"),
		*Prefix,
		*OutgoingText,
		*IncomingText
	);
	UE_LOG(LogTemp, Display, TEXT("[SubstitutionDebug] %s OUT=%s IN=%s."), *Prefix, *OutgoingText, *IncomingText);
	if (GEngine != nullptr)
	{
		GEngine->AddOnScreenDebugMessage(-9410, 8.0f, FColor::Cyan, Message);
	}
}

void ASoccerMatchManager::DebugCyclePlayerTeamOutgoingSubstitute()
{
	const FSoccerMatchSquadState& State = PlayerTeamMatchSquadState;
	if (!State.bInitialized)
	{
		ShowDebugPlayerTeamSubstitutionSelection(TEXT("Plantel de partido no inicializado"));
		return;
	}

	const FSoccerFormationDefinition& Formation =
		SoccerFormationLibrary::GetDefinition(PlayerTeamFormationSystem);
	TArray<FName> Candidates;
	for (const FSoccerFormationSlot& Slot : Formation.Slots)
	{
		const FName* PlayerId = State.ActivePlayerByFormationSlot.Find(Slot.SlotId);
		if (PlayerId != nullptr && !PlayerId->IsNone())
		{
			Candidates.Add(*PlayerId);
		}
	}
	if (Candidates.Num() == 0)
	{
		ShowDebugPlayerTeamSubstitutionSelection(TEXT("No hay titulares disponibles"));
		return;
	}

	const int32 CurrentIndex = Candidates.IndexOfByKey(DebugSelectedPlayerTeamOutgoingId);
	DebugSelectedPlayerTeamOutgoingId =
		Candidates[(CurrentIndex + 1) % Candidates.Num()];
	ShowDebugPlayerTeamSubstitutionSelection(TEXT("Titular seleccionado"));
}

void ASoccerMatchManager::DebugCyclePlayerTeamIncomingSubstitute()
{
	const TArray<FName>& Candidates =
		PlayerTeamMatchSquadState.AvailableBenchPlayerIds;
	if (Candidates.Num() == 0)
	{
		ShowDebugPlayerTeamSubstitutionSelection(TEXT("No hay suplentes disponibles"));
		return;
	}

	const int32 CurrentIndex = Candidates.IndexOfByKey(DebugSelectedPlayerTeamIncomingId);
	DebugSelectedPlayerTeamIncomingId =
		Candidates[(CurrentIndex + 1) % Candidates.Num()];
	ShowDebugPlayerTeamSubstitutionSelection(TEXT("Suplente seleccionado"));
}

void ASoccerMatchManager::DebugConfirmPlayerTeamSubstitution()
{
	if (
		DebugSelectedPlayerTeamOutgoingId.IsNone() ||
		DebugSelectedPlayerTeamIncomingId.IsNone()
	)
	{
		ShowDebugPlayerTeamSubstitutionSelection(TEXT("Falta elegir quien sale o quien entra"));
		return;
	}

	if (RequestMatchSubstitution(
		ESoccerTeam::PlayerTeam,
		DebugSelectedPlayerTeamOutgoingId,
		DebugSelectedPlayerTeamIncomingId
	))
	{
		ShowDebugPlayerTeamSubstitutionSelection(
			HasPendingMatchSubstitution(ESoccerTeam::PlayerTeam)
				? TEXT("Cambio confirmado; se ejecutara en una pausa segura")
				: TEXT("Cambio ejecutado")
		);
		DebugSelectedPlayerTeamOutgoingId = NAME_None;
		DebugSelectedPlayerTeamIncomingId = NAME_None;
	}
	else
	{
		ShowDebugPlayerTeamSubstitutionSelection(TEXT("No se pudo solicitar el cambio"));
	}
}

void ASoccerMatchManager::DebugCancelPlayerTeamSubstitution()
{
	const bool bCancelled =
		CancelPendingMatchSubstitution(ESoccerTeam::PlayerTeam);
	DebugSelectedPlayerTeamOutgoingId = NAME_None;
	DebugSelectedPlayerTeamIncomingId = NAME_None;
	ShowDebugPlayerTeamSubstitutionSelection(
		bCancelled
			? TEXT("Solicitud pendiente cancelada")
			: TEXT("Seleccion cancelada")
	);
}

void ASoccerMatchManager::DebugRequestAutomaticSubstitution(ESoccerTeam Team)
{
	const FSoccerMatchSquadState& State = GetMatchSquadStateRef(Team);
	if (!State.bInitialized)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SubstitutionDebug] team=%d has no initialized match squad."), static_cast<int32>(Team));
		return;
	}
	if (State.AvailableBenchPlayerIds.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SubstitutionDebug] team=%d has no available bench players."), static_cast<int32>(Team));
		return;
	}
	if (HasPendingMatchSubstitution(Team))
	{
		UE_LOG(LogTemp, Warning, TEXT("[SubstitutionDebug] team=%d already has a pending substitution."), static_cast<int32>(Team));
		return;
	}

	const ESoccerFormationSystem FormationSystem =
		Team == ESoccerTeam::OpponentTeam
			? OpponentTeamFormationSystem
			: PlayerTeamFormationSystem;
	const FSoccerFormationDefinition& Formation =
		SoccerFormationLibrary::GetDefinition(FormationSystem);

	FName OutgoingPlayerId = NAME_None;
	for (const FSoccerFormationSlot& Slot : Formation.Slots)
	{
		if (Slot.PlayerRole == ESoccerPlayerRole::Goalkeeper)
		{
			continue;
		}
		const FName* ActivePlayerId =
			State.ActivePlayerByFormationSlot.Find(Slot.SlotId);
		if (ActivePlayerId != nullptr && !ActivePlayerId->IsNone())
		{
			OutgoingPlayerId = *ActivePlayerId;
			break;
		}
	}

	if (OutgoingPlayerId.IsNone())
	{
		UE_LOG(LogTemp, Warning, TEXT("[SubstitutionDebug] team=%d has no active field player to replace."), static_cast<int32>(Team));
		return;
	}

	const FName IncomingPlayerId = State.AvailableBenchPlayerIds[0];
	UE_LOG(
		LogTemp,
		Display,
		TEXT("[SubstitutionDebug] key test team=%d selected OUT=%s IN=%s."),
		static_cast<int32>(Team),
		*OutgoingPlayerId.ToString(),
		*IncomingPlayerId.ToString()
	);
	RequestMatchSubstitution(Team, OutgoingPlayerId, IncomingPlayerId);
}

bool ASoccerMatchManager::IsSafeMomentForSubstitution() const
{
	if (CurrentMatchPeriod == ESoccerMatchPeriod::HalfTime)
	{
		return true;
	}

	if (!IsMatchPeriodGameplayActive() || !ActiveMatchState)
	{
		return false;
	}

	switch (ActiveMatchState->GetStateId())
	{
	case ESoccerMatchStateId::BallOutOfPlayDelay:
	case ESoccerMatchStateId::PenaltyFoulDelay:
	case ESoccerMatchStateId::PenaltyConfiguration:
	case ESoccerMatchStateId::PenaltyPreparation:
	case ESoccerMatchStateId::OffsideConfiguration:
	case ESoccerMatchStateId::OffsidePreparation:
	case ESoccerMatchStateId::FaultConfiguration:
	case ESoccerMatchStateId::FaultPreparation:
	case ESoccerMatchStateId::CornerConfiguration:
	case ESoccerMatchStateId::CornerPreparation:
	case ESoccerMatchStateId::GoalKickConfiguration:
	case ESoccerMatchStateId::GoalKickPreparation:
	case ESoccerMatchStateId::ThrowInConfiguration:
	case ESoccerMatchStateId::ThrowInPreparation:
	case ESoccerMatchStateId::KickoffConfiguration:
	case ESoccerMatchStateId::KickoffPreparation:
		return true;

	default:
		return false;
	}
}

void ASoccerMatchManager::UpdatePendingMatchSubstitutions()
{
	if (
		VisualSubstitutionPhase != ESoccerVisualSubstitutionPhase::None ||
		!IsSafeMomentForSubstitution()
	)
	{
		return;
	}

	bool bRebuildKickoff = false;
	for (int32 Index = PendingMatchSubstitutions.Num() - 1; Index >= 0; --Index)
	{
		const bool bExecuted =
			ExecuteMatchSubstitution(PendingMatchSubstitutions[Index]);
		PendingMatchSubstitutions.RemoveAt(Index);
		bRebuildKickoff =
			bRebuildKickoff || (bExecuted && IsKickoffMatchStateActive());

		if (VisualSubstitutionPhase != ESoccerVisualSubstitutionPhase::None)
		{
			break;
		}
	}

	if (
		bRebuildKickoff &&
		VisualSubstitutionPhase == ESoccerVisualSubstitutionPhase::None
	)
	{
		StartKickoff(PendingKickoffTeam);
	}
}

bool ASoccerMatchManager::ExecuteMatchSubstitution(
	const FSoccerMatchSubstitutionRequest& Request
)
{
	if (
		bEnableVisualBotSubstitutions &&
		CurrentMatchPeriod != ESoccerMatchPeriod::HalfTime &&
		TryStartVisualSubstitution(Request)
	)
	{
		return true;
	}

	return ExecuteMatchSubstitutionImmediate(Request);
}

bool ASoccerMatchManager::ExecuteMatchSubstitutionImmediate(
	const FSoccerMatchSubstitutionRequest& Request
)
{
	FSoccerMatchSquadState& State = GetMutableMatchSquadState(Request.Team);
	FName ExecutionSlotId = Request.FormationSlotId;
	const FName* RequestedSlotPlayerId =
		ExecutionSlotId.IsNone()
			? nullptr
			: State.ActivePlayerByFormationSlot.Find(ExecutionSlotId);
	if (
		RequestedSlotPlayerId == nullptr ||
		*RequestedSlotPlayerId != Request.OutgoingPlayerId
	)
	{
		SynchronizeMatchSquadActiveSlotsFromActors(Request.Team);
		ExecutionSlotId = NAME_None;
		for (const TPair<FName, FName>& ActivePair : State.ActivePlayerByFormationSlot)
		{
			if (ActivePair.Value == Request.OutgoingPlayerId)
			{
				ExecutionSlotId = ActivePair.Key;
				break;
			}
		}
	}
	if (
		ExecutionSlotId.IsNone() ||
		!State.AvailableBenchPlayerIds.Contains(Request.IncomingPlayerId)
	)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Substitution] Queued request became invalid and was cancelled."));
		return false;
	}

	ASoccerCharacterBase* MatchCharacter = GetFormationSlotAssignedCharacter(
		Request.Team,
		ExecutionSlotId
	);
	UWorld* World = GetWorld();
	USoccerGameInstance* SoccerGameInstance = World != nullptr
		? Cast<USoccerGameInstance>(World->GetGameInstance())
		: nullptr;
	USoccerPlayerProfile* IncomingProfile = IsValid(SoccerGameInstance)
		? SoccerGameInstance->FindPlayerProfileById(Request.IncomingPlayerId)
		: nullptr;
	if (!IsValid(MatchCharacter) || !IsValid(IncomingProfile))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Substitution] Cannot materialize incoming player=%s slot=%s."),
			*Request.IncomingPlayerId.ToString(),
			*ExecutionSlotId.ToString()
		);
		return false;
	}

	MatchCharacter->SetPlayerProfileForMatch(IncomingProfile);
	MatchCharacter->ResetRuntimeStateForIncomingSubstitute();
	ApplySelectedClubKitToCharacter(MatchCharacter);

	State.ActivePlayerByFormationSlot.Add(
		ExecutionSlotId,
		Request.IncomingPlayerId
	);
	State.AvailableBenchPlayerIds.RemoveSingle(Request.IncomingPlayerId);
	State.WithdrawnPlayerIds.AddUnique(Request.OutgoingPlayerId);

	FSoccerMatchSubstitutionRecord Record;
	Record.Team = Request.Team;
	Record.OutgoingPlayerId = Request.OutgoingPlayerId;
	Record.IncomingPlayerId = Request.IncomingPlayerId;
	Record.FormationSlotId = ExecutionSlotId;
	Record.ExecutedAtMatchSeconds = TotalMatchElapsedSeconds;
	State.SubstitutionHistory.Add(Record);

    // Display names are copied at execution time, before the actor identity
    // can be reused by another substitute. Fallback is the stable profile ID.
    const USoccerPlayerProfile* OutgoingTimelineProfile5I =
        IsValid(SoccerGameInstance)
            ? SoccerGameInstance->FindPlayerProfileById(Request.OutgoingPlayerId)
            : nullptr;
    const FString OutgoingTimelineName5I =
        IsValid(OutgoingTimelineProfile5I) &&
        !OutgoingTimelineProfile5I->Identity.DisplayName.IsEmpty()
            ? OutgoingTimelineProfile5I->Identity.DisplayName.ToString()
            : Request.OutgoingPlayerId.ToString();
    const FString IncomingTimelineName5I =
        !IncomingProfile->Identity.DisplayName.IsEmpty()
            ? IncomingProfile->Identity.DisplayName.ToString()
            : Request.IncomingPlayerId.ToString();
    AppendMatchTimeline5I(TEXT("SUSTITUCIÓN"),
        FString::Printf(TEXT("SALE: %s  |  ENTRA: %s"),
            *OutgoingTimelineName5I, *IncomingTimelineName5I),
        true, Request.Team);

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[Substitution] Executed team=%d slot=%s OUT=%s IN=%s used=%d/%d actor=%s."),
		static_cast<int32>(Request.Team),
		*ExecutionSlotId.ToString(),
		*Request.OutgoingPlayerId.ToString(),
		*Request.IncomingPlayerId.ToString(),
		State.SubstitutionHistory.Num(),
		State.MaximumSubstitutions,
		*MatchCharacter->GetName()
	);
	return true;
}

bool ASoccerMatchManager::IsCharacterInVisualSubstitution(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return
		VisualSubstitutionPhase != ESoccerVisualSubstitutionPhase::None &&
		IsValid(SoccerAICharacter) &&
		(
			SoccerAICharacter == VisualSubstitutionOutgoingCharacter ||
			SoccerAICharacter == VisualSubstitutionIncomingProxy
		);
}

FVector ASoccerMatchManager::BuildSubstitutionFieldLocation(
	float LocalLongitudinalOffset,
	float OutsideTouchlineDistance,
	float CharacterWorldZ
) const
{
	const float TouchlineSign = SubstitutionBenchTouchlineSign < 0.0f
		? -1.0f
		: 1.0f;
	const FVector LocalLocation(
		SoccerFieldDimensions::HalfwayLineX + LocalLongitudinalOffset,
		TouchlineSign *
			(SoccerFieldDimensions::HalfPitchWidthCm + OutsideTouchlineDistance),
		0.0f
	);

	FVector WorldLocation = IsValid(SoccerField)
		? SoccerField->PitchLocalToWorld(LocalLocation)
		: GetActorLocation() + LocalLocation;
	WorldLocation.Z = CharacterWorldZ;
	return WorldLocation;
}

bool ASoccerMatchManager::TryStartVisualSubstitution(
	const FSoccerMatchSubstitutionRequest& Request
)
{
	if (
		VisualSubstitutionPhase != ESoccerVisualSubstitutionPhase::None ||
		!IsValid(SoccerField)
	)
	{
		return false;
	}

	SynchronizeMatchSquadActiveSlotsFromActors(Request.Team);
	FSoccerMatchSquadState& State = GetMutableMatchSquadState(Request.Team);
	FName ExecutionSlotId = NAME_None;
	for (const TPair<FName, FName>& ActivePair : State.ActivePlayerByFormationSlot)
	{
		if (ActivePair.Value == Request.OutgoingPlayerId)
		{
			ExecutionSlotId = ActivePair.Key;
			break;
		}
	}

	ASoccerCharacterBase* OutgoingCharacter =
		GetFormationSlotAssignedCharacter(Request.Team, ExecutionSlotId);
	UWorld* World = GetWorld();
	USoccerGameInstance* SoccerGameInstance = World != nullptr
		? Cast<USoccerGameInstance>(World->GetGameInstance())
		: nullptr;
	USoccerPlayerProfile* IncomingProfile = IsValid(SoccerGameInstance)
		? SoccerGameInstance->FindPlayerProfileById(Request.IncomingPlayerId)
		: nullptr;

	const FSoccerFormationDefinition& Formation =
		SoccerFormationLibrary::GetDefinition(GetFormationSystemForTeam(Request.Team));
	const FSoccerFormationSlot* FormationSlot =
		FindFormationSlotById(Formation, ExecutionSlotId);

	if (
		ExecutionSlotId.IsNone() ||
		!State.AvailableBenchPlayerIds.Contains(Request.IncomingPlayerId) ||
		!IsValid(OutgoingCharacter) ||
		!IsValid(IncomingProfile) ||
		FormationSlot == nullptr ||
		World == nullptr
	)
	{
		return false;
	}

	ASoccerAICharacter* PresentationTemplate =
		Cast<ASoccerAICharacter>(OutgoingCharacter);
	if (!IsValid(PresentationTemplate))
	{
		for (const FSoccerFormationSlot& CandidateFormationSlot : Formation.Slots)
		{
			if (CandidateFormationSlot.SlotId == ExecutionSlotId)
			{
				continue;
			}

			PresentationTemplate = Cast<ASoccerAICharacter>(
				GetFormationSlotAssignedCharacter(
					Request.Team,
					CandidateFormationSlot.SlotId
				)
			);
			if (IsValid(PresentationTemplate))
			{
				break;
			}
		}
	}
	if (!IsValid(PresentationTemplate))
	{
		return false;
	}

	const float CharacterWorldZ = OutgoingCharacter->GetActorLocation().Z;
	const float TeamLongitudinalSign =
		Request.Team == ESoccerTeam::PlayerTeam ? -1.0f : 1.0f;
	const float IncomingLongitudinalOffsetCm =
		TeamLongitudinalSign *
		FMath::Max(0.0f, SubstitutionIncomingWaitingLongitudinalOffsetCm);
	const FVector IncomingWaitingLocation = BuildSubstitutionFieldLocation(
		IncomingLongitudinalOffsetCm,
		FMath::Max(50.0f, SubstitutionOutsideTouchlineDistanceCm),
		CharacterWorldZ
	);
	const FVector OutgoingTargetLocation = BuildSubstitutionFieldLocation(
		0.0f,
		FMath::Max(50.0f, SubstitutionOutsideTouchlineDistanceCm),
		CharacterWorldZ
	);

	FVector IncomingFacingDirection =
		GetFormationSlotWorldLocation(Request.Team, *FormationSlot) -
		IncomingWaitingLocation;
	IncomingFacingDirection.Z = 0.0f;
	const FRotator IncomingRotation = IncomingFacingDirection.IsNearlyZero()
		? OutgoingCharacter->GetActorRotation()
		: IncomingFacingDirection.Rotation();

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ASoccerAICharacter* IncomingProxy = World->SpawnActor<ASoccerAICharacter>(
		PresentationTemplate->GetClass(),
		IncomingWaitingLocation,
		IncomingRotation,
		SpawnParameters
	);
	if (!IsValid(IncomingProxy))
	{
		return false;
	}

	if (AController* PresentationController = IncomingProxy->GetController())
	{
		PresentationController->UnPossess();
		PresentationController->Destroy();
	}
	IncomingProxy->Tags.AddUnique(FName(TEXT("SubstitutionPresentation")));
	IncomingProxy->SetActorEnableCollision(false);
	IncomingProxy->SetPlayerProfileForMatch(IncomingProfile);
	IncomingProxy->ResetRuntimeStateForIncomingSubstitute();
	ApplySelectedClubKitToCharacter(
		IncomingProxy,
		Request.Team,
		FormationSlot->PlayerRole
	);
	IncomingProxy->SetAIChasingBall(false);

	ActiveVisualSubstitutionRequest = Request;
	ActiveVisualSubstitutionRequest.FormationSlotId = ExecutionSlotId;
	VisualSubstitutionOutgoingCharacter = OutgoingCharacter;
	VisualSubstitutionIncomingProxy = IncomingProxy;
	VisualSubstitutionOutgoingTarget = OutgoingTargetLocation;
	// Finish the presentation just inside the pitch, not at the slot's
	// static pre-match location. Once the actor is registered as the incoming
	// player, the normal AI can move directly from here to its current tactical
	// destination (which changes with the ball, team phase and coach plan).
	// Negative outside-touchline distance means INSIDE the touchline.
	constexpr float IncomingEntryInsideDistanceCm = 100.0f;
	VisualSubstitutionIncomingTarget = BuildSubstitutionFieldLocation(
		IncomingLongitudinalOffsetCm,
		-IncomingEntryInsideDistanceCm,
		CharacterWorldZ
	);
	VisualSubstitutionElapsedSeconds = 0.0f;
	VisualSubstitutionPhase = ESoccerVisualSubstitutionPhase::OutgoingLeaving;

	if (ASoccerAICharacter* OutgoingAI =
		Cast<ASoccerAICharacter>(OutgoingCharacter))
	{
		OutgoingAI->ReleaseAIBall(false);
		OutgoingAI->SetAIChasingBall(false);
	}
	else if (AThirdPersonCppCharacter* OutgoingHuman =
		Cast<AThirdPersonCppCharacter>(OutgoingCharacter))
	{
		OutgoingHuman->ReleaseBallForMatchRestart(false);
		OutgoingHuman->ClearBallActionsForMatchRestriction();
		if (APlayerController* PlayerController =
			Cast<APlayerController>(OutgoingHuman->GetController()))
		{
			PlayerController->SetIgnoreMoveInput(true);
			bVisualSubstitutionAppliedHumanMoveInputLock = true;
		}
	}
	ReleaseControlledBallPossession(OutgoingCharacter);

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[SubstitutionVisual] Started team=%d slot=%s OUT=%s IN=%s humanControlTransfer=%s."),
		static_cast<int32>(Request.Team),
		*ExecutionSlotId.ToString(),
		*Request.OutgoingPlayerId.ToString(),
		*Request.IncomingPlayerId.ToString(),
		Cast<AThirdPersonCppCharacter>(OutgoingCharacter) != nullptr
			? TEXT("YES")
			: TEXT("NO")
	);
	return true;
}

bool ASoccerMatchManager::MoveVisualSubstitutionCharacterTowards(
	ASoccerCharacterBase* SoccerCharacter,
	const FVector& TargetLocation,
	float MovementSpeed,
	float AcceptanceRadius,
	float DeltaTime
)
{
	if (!IsValid(SoccerCharacter))
	{
		return true;
	}

	const FVector CurrentLocation = SoccerCharacter->GetActorLocation();
	FVector ToTarget = TargetLocation - CurrentLocation;
	ToTarget.Z = 0.0f;
	const float DistanceToTarget = ToTarget.Size();
	const float SafeAcceptanceRadius = FMath::Max(5.0f, AcceptanceRadius);
	if (DistanceToTarget <= SafeAcceptanceRadius)
	{
		if (ASoccerAICharacter* SoccerAICharacter =
			Cast<ASoccerAICharacter>(SoccerCharacter))
		{
			SoccerAICharacter->ClearScriptedLocomotionVelocity();
		}
		else if (AThirdPersonCppCharacter* HumanCharacter =
			Cast<AThirdPersonCppCharacter>(SoccerCharacter))
		{
			HumanCharacter->ClearThrowInScriptedMovementVelocity();
		}
		return true;
	}

	const FVector MovementDirection = ToTarget.GetSafeNormal();
	const float SafeDeltaTime = FMath::Clamp(DeltaTime, 0.0f, 0.10f);
	const float SafeMovementSpeed = FMath::Max(50.0f, MovementSpeed);
	const float MovementStep = FMath::Min(
		DistanceToTarget,
		SafeMovementSpeed * SafeDeltaTime
	);
	const FVector PreviousLocation = CurrentLocation;
	SoccerCharacter->SetActorLocation(
		CurrentLocation + MovementDirection * MovementStep,
		true,
		nullptr,
		ETeleportType::None
	);

	FVector ActualVelocity = SafeDeltaTime > KINDA_SMALL_NUMBER
		? (SoccerCharacter->GetActorLocation() - PreviousLocation) / SafeDeltaTime
		: FVector::ZeroVector;
	ActualVelocity.Z = 0.0f;
	if (ASoccerAICharacter* SoccerAICharacter =
		Cast<ASoccerAICharacter>(SoccerCharacter))
	{
		SoccerAICharacter->SetScriptedLocomotionVelocity(
			ActualVelocity,
			ESoccerAIMovementMode::Jog,
			ESoccerAIMovementReason::NearbyReposition
		);
	}
	else if (AThirdPersonCppCharacter* HumanCharacter =
		Cast<AThirdPersonCppCharacter>(SoccerCharacter))
	{
		HumanCharacter->SetThrowInScriptedMovementVelocity(ActualVelocity);
	}
	if (!MovementDirection.IsNearlyZero())
	{
		SoccerCharacter->SetActorRotation(MovementDirection.Rotation());
	}

	return FVector::Dist2D(
		SoccerCharacter->GetActorLocation(),
		TargetLocation
	) <= SafeAcceptanceRadius;
}

void ASoccerMatchManager::BeginVisualSubstitutionIncomingEntry()
{
	if (!IsValid(VisualSubstitutionOutgoingCharacter))
	{
		CompleteVisualSubstitution();
		return;
	}

	if (ASoccerAICharacter* OutgoingAI =
		Cast<ASoccerAICharacter>(VisualSubstitutionOutgoingCharacter))
	{
		OutgoingAI->ClearScriptedLocomotionVelocity();
	}
	else if (AThirdPersonCppCharacter* OutgoingHuman =
		Cast<AThirdPersonCppCharacter>(VisualSubstitutionOutgoingCharacter))
	{
		OutgoingHuman->ClearThrowInScriptedMovementVelocity();

		if (IsValid(VisualSubstitutionIncomingProxy))
		{
			USoccerPlayerProfile* IncomingProfile =
				VisualSubstitutionIncomingProxy->GetPlayerProfile();
			const FVector IncomingStartLocation =
				VisualSubstitutionIncomingProxy->GetActorLocation();
			const FRotator IncomingStartRotation =
				VisualSubstitutionIncomingProxy->GetActorRotation();

			VisualSubstitutionIncomingProxy->Destroy();
			VisualSubstitutionIncomingProxy = nullptr;

			OutgoingHuman->SetActorLocationAndRotation(
				IncomingStartLocation,
				IncomingStartRotation,
				false,
				nullptr,
				ETeleportType::TeleportPhysics
			);
			OutgoingHuman->SetPlayerProfileForMatch(IncomingProfile);
			FSoccerFormationSlot HumanFormationSlot;
			const ESoccerPlayerRole IncomingPlayerRole =
				GetAssignedFormationSlotForCharacter(
					OutgoingHuman,
					HumanFormationSlot
				)
					? HumanFormationSlot.PlayerRole
					: OutgoingHuman->GetPlayerRole();
			ApplySelectedClubKitToCharacter(
				OutgoingHuman,
				ActiveVisualSubstitutionRequest.Team,
				IncomingPlayerRole
			);
			bVisualSubstitutionUsesHumanActorForEntry = true;
		}
	}

	VisualSubstitutionOutgoingCharacter->SetActorHiddenInGame(
		!bVisualSubstitutionUsesHumanActorForEntry
	);
	VisualSubstitutionOutgoingCharacter->SetActorEnableCollision(false);
	VisualSubstitutionPhase = ESoccerVisualSubstitutionPhase::IncomingEntering;
	VisualSubstitutionElapsedSeconds = 0.0f;

	UE_LOG(LogTemp, Display, TEXT("[SubstitutionVisual] Outgoing player crossed the touchline; incoming player entering."));
}

void ASoccerMatchManager::UpdateVisualSubstitution(float DeltaTime)
{
	if (VisualSubstitutionPhase == ESoccerVisualSubstitutionPhase::None)
	{
		return;
	}

	VisualSubstitutionElapsedSeconds += FMath::Max(0.0f, DeltaTime);
	const bool bTimedOut =
		VisualSubstitutionElapsedSeconds >=
		FMath::Max(1.0f, SubstitutionVisualSequenceTimeoutSeconds);

	if (VisualSubstitutionPhase == ESoccerVisualSubstitutionPhase::OutgoingLeaving)
	{
		const bool bOutgoingArrived = MoveVisualSubstitutionCharacterTowards(
			VisualSubstitutionOutgoingCharacter,
			VisualSubstitutionOutgoingTarget,
			SubstitutionOutgoingMovementSpeedCmPerSecond,
			SubstitutionMovementAcceptanceRadiusCm,
			DeltaTime
		);
		if (bOutgoingArrived || bTimedOut)
		{
			BeginVisualSubstitutionIncomingEntry();
		}
		return;
	}

	ASoccerCharacterBase* EnteringCharacter =
		bVisualSubstitutionUsesHumanActorForEntry
			? VisualSubstitutionOutgoingCharacter
			: VisualSubstitutionIncomingProxy;
	const bool bIncomingArrived = MoveVisualSubstitutionCharacterTowards(
		EnteringCharacter,
		VisualSubstitutionIncomingTarget,
		SubstitutionIncomingMovementSpeedCmPerSecond,
		SubstitutionMovementAcceptanceRadiusCm,
		DeltaTime
	);
	if (bIncomingArrived || bTimedOut)
	{
		CompleteVisualSubstitution();
	}
}

void ASoccerMatchManager::CompleteVisualSubstitution()
{
	ASoccerCharacterBase* OutgoingCharacter =
		VisualSubstitutionOutgoingCharacter;
	ASoccerAICharacter* IncomingProxy =
		VisualSubstitutionIncomingProxy;
	const FSoccerMatchSubstitutionRequest CompletedRequest =
		ActiveVisualSubstitutionRequest;

	if (IsValid(OutgoingCharacter))
	{
		const FRotator FinalRotation = IsValid(IncomingProxy)
			? IncomingProxy->GetActorRotation()
			: OutgoingCharacter->GetActorRotation();
		OutgoingCharacter->SetActorLocationAndRotation(
			VisualSubstitutionIncomingTarget,
			FinalRotation,
			false,
			nullptr,
			ETeleportType::TeleportPhysics
		);
		OutgoingCharacter->SetActorHiddenInGame(false);
		OutgoingCharacter->SetActorEnableCollision(true);
	}

	if (IsValid(IncomingProxy))
	{
		IncomingProxy->Destroy();
	}
	VisualSubstitutionIncomingProxy = nullptr;

	const bool bExecuted = ExecuteMatchSubstitutionImmediate(CompletedRequest);
	if (bExecuted)
	{
		UE_LOG(
			LogTemp,
			Display,
			TEXT("[SubstitutionVisual] Completed OUT=%s IN=%s."),
			*CompletedRequest.OutgoingPlayerId.ToString(),
			*CompletedRequest.IncomingPlayerId.ToString()
		);
	}
	else
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[SubstitutionVisual] Failed during final materialization OUT=%s IN=%s."),
			*CompletedRequest.OutgoingPlayerId.ToString(),
			*CompletedRequest.IncomingPlayerId.ToString()
		);
	}

	ResetVisualSubstitution(false);
	if (bExecuted && IsKickoffMatchStateActive())
	{
		StartKickoff(PendingKickoffTeam);
	}
}

void ASoccerMatchManager::ResetVisualSubstitution(
	bool bRestoreOutgoingCharacter
)
{
	if (IsValid(VisualSubstitutionIncomingProxy))
	{
		VisualSubstitutionIncomingProxy->Destroy();
	}
	if (IsValid(VisualSubstitutionOutgoingCharacter))
	{
		if (ASoccerAICharacter* OutgoingAI =
			Cast<ASoccerAICharacter>(VisualSubstitutionOutgoingCharacter))
		{
			OutgoingAI->ClearScriptedLocomotionVelocity();
		}
		else if (AThirdPersonCppCharacter* OutgoingHuman =
			Cast<AThirdPersonCppCharacter>(VisualSubstitutionOutgoingCharacter))
		{
			OutgoingHuman->ClearThrowInScriptedMovementVelocity();
		}
		if (bRestoreOutgoingCharacter)
		{
			VisualSubstitutionOutgoingCharacter->SetActorHiddenInGame(false);
			VisualSubstitutionOutgoingCharacter->SetActorEnableCollision(true);
		}
	}
	if (bVisualSubstitutionAppliedHumanMoveInputLock)
	{
		if (UWorld* World = GetWorld())
		{
			if (APlayerController* PlayerController =
				UGameplayStatics::GetPlayerController(World, 0))
			{
				PlayerController->SetIgnoreMoveInput(false);
			}
		}
		bVisualSubstitutionAppliedHumanMoveInputLock = false;
	}

	ActiveVisualSubstitutionRequest = FSoccerMatchSubstitutionRequest();
	VisualSubstitutionPhase = ESoccerVisualSubstitutionPhase::None;
	VisualSubstitutionOutgoingCharacter = nullptr;
	VisualSubstitutionIncomingProxy = nullptr;
	VisualSubstitutionOutgoingTarget = FVector::ZeroVector;
	VisualSubstitutionIncomingTarget = FVector::ZeroVector;
	VisualSubstitutionElapsedSeconds = 0.0f;
	bVisualSubstitutionUsesHumanActorForEntry = false;
}

bool ASoccerMatchManager::MaterializeConfiguredMatchTeams()
{
	UWorld* World = GetWorld();
	USoccerGameInstance* SoccerGameInstance =
		World != nullptr
			? Cast<USoccerGameInstance>(World->GetGameInstance())
			: nullptr;
	if (!IsValid(SoccerGameInstance))
	{
		return false;
	}

	const FSoccerMatchSetup MatchSetup =
		SoccerGameInstance->GetCurrentMatchSetup();
	if (!MatchSetup.HasTwoDifferentClubs())
	{
		UE_LOG(LogTemp, Warning, TEXT("[MatchMaterialization] Match setup has no two valid clubs."));
		return false;
	}

	USoccerSquadCatalog* PlayerSquad =
		SoccerGameInstance->FindSquadCatalogByClubId(
			MatchSetup.PlayerTeamClubId
		);
	USoccerSquadCatalog* OpponentSquad =
		SoccerGameInstance->FindSquadCatalogByClubId(
			MatchSetup.OpponentTeamClubId
		);
	if (!IsValid(PlayerSquad) || !IsValid(OpponentSquad))
	{
		UE_LOG(LogTemp, Warning, TEXT("[MatchMaterialization] Could not resolve both selected squad catalogs."));
		return false;
	}

	// The human team keeps the lineup chosen in Director Technical. The rival's
	// independent coach now chooses formation, starters, slots and bench.
	ApplyPersistentDirectorTechnicalSetupToPlayerTeam(true);
	OpponentTeamCoachPlan = FSoccerCoachMatchPlan();
	OpponentCoachProfile =
		SoccerGameInstance->GetCoachProfileForClubId(
			MatchSetup.OpponentTeamClubId
		);
	const bool bCoachPlanBuilt =
		USoccerCoachPlanningLibrary::BuildPreMatchPlan(
			OpponentCoachProfile,
			OpponentSquad,
			OpponentTeamCoachPlan
		);
	const int32 OpponentProfilesApplied = bCoachPlanBuilt
		? ApplyCoachMatchPlanToTeam(
			ESoccerTeam::OpponentTeam,
			OpponentTeamCoachPlan
		)
		: ApplySquadCatalogProfilesToTeam(
			ESoccerTeam::OpponentTeam,
			OpponentSquad
		);
	if (!bCoachPlanBuilt)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[CoachPlan] Rival club '%s' has no valid complete AI plan; legacy automatic selection used."),
			*MatchSetup.OpponentTeamClubId.ToString()
		);
	}

	const int32 PlayerKitsApplied =
		ApplySelectedClubKitsToTeam(ESoccerTeam::PlayerTeam);
	const int32 OpponentKitsApplied =
		ApplySelectedClubKitsToTeam(ESoccerTeam::OpponentTeam);

	if (bCoachPlanBuilt)
	{
		InitializeMatchSquadState(
			ESoccerTeam::OpponentTeam,
			MatchSetup.OpponentTeamClubId,
			OpponentTeamCoachPlan.StartingLineupBySlot,
			OpponentTeamCoachPlan.BenchPlayerIds
		);
	}

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[MatchMaterialization] %s vs %s ready: opponentProfiles=%d, playerKits=%d, opponentKits=%d."),
		*MatchSetup.PlayerTeamClubId.ToString(),
		*MatchSetup.OpponentTeamClubId.ToString(),
		OpponentProfilesApplied,
		PlayerKitsApplied,
		OpponentKitsApplied
	);
	return OpponentProfilesApplied > 0;
}

int32 ASoccerMatchManager::ApplyCoachMatchPlanToTeam(
	ESoccerTeam Team,
	const FSoccerCoachMatchPlan& CoachPlan
)
{
	if (!CoachPlan.bComplete || Team != ESoccerTeam::OpponentTeam)
	{
		return 0;
	}

	UWorld* World = GetWorld();
	USoccerGameInstance* SoccerGameInstance = World != nullptr
		? Cast<USoccerGameInstance>(World->GetGameInstance())
		: nullptr;
	if (!IsValid(SoccerGameInstance))
	{
		return 0;
	}

	const ESoccerFormationSystem PreviousFormation =
		OpponentTeamFormationSystem;
	OpponentTeamFormationSystem = CoachPlan.FormationSystem;
	OpponentTeamTacticalPlan = CoachPlan.TacticalPlan;
	RebuildFormationAssignmentsForTeam(
		Team,
		PreviousFormation,
		false
	);
	EnsureSlotTacticalInstructionsForTeam(Team);
	InitializeOpponentCoachAI();

	const FSoccerFormationDefinition& Formation =
		SoccerFormationLibrary::GetDefinition(CoachPlan.FormationSystem);
	int32 AppliedCount = 0;
	for (const FSoccerFormationSlot& FormationSlot : Formation.Slots)
	{
		const FName* PlayerId =
			CoachPlan.StartingLineupBySlot.Find(FormationSlot.SlotId);
		ASoccerCharacterBase* MatchCharacter =
			GetFormationSlotAssignedCharacter(Team, FormationSlot.SlotId);
		USoccerPlayerProfile* PlayerProfile = PlayerId != nullptr
			? SoccerGameInstance->FindPlayerProfileById(*PlayerId)
			: nullptr;
		if (!IsValid(MatchCharacter) || !IsValid(PlayerProfile))
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("[CoachPlan] Could not materialize team=%d slot=%s player=%s."),
				static_cast<int32>(Team),
				*FormationSlot.SlotId.ToString(),
				PlayerId != nullptr ? *PlayerId->ToString() : TEXT("None")
			);
			continue;
		}

		MatchCharacter->SetPlayerProfileForMatch(PlayerProfile);
		ApplySelectedClubKitToCharacter(MatchCharacter);
		++AppliedCount;
	}

	if (
		TotalMatchElapsedSeconds <= 0.01f &&
		IsKickoffMatchStateActive()
	)
	{
		StartKickoff(PendingKickoffTeam);
	}

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[CoachPlan] Materialized coach=%s club=%s formation=%d profiles=%d/7 bench=%d."),
		*CoachPlan.CoachId.ToString(),
		*CoachPlan.ClubId.ToString(),
		static_cast<int32>(CoachPlan.FormationSystem),
		AppliedCount,
		CoachPlan.BenchPlayerIds.Num()
	);
	return AppliedCount;
}

int32 ASoccerMatchManager::ApplySquadCatalogProfilesToTeam(
	ESoccerTeam Team,
	USoccerSquadCatalog* SquadCatalog
)
{
	if (!IsValid(SquadCatalog))
	{
		return 0;
	}

	const ESoccerFormationSystem FormationSystem =
		GetFormationSystemForTeam(Team);
	const FSoccerFormationDefinition& Formation =
		SoccerFormationLibrary::GetDefinition(FormationSystem);
	TSet<USoccerPlayerProfile*> UsedProfiles;
	int32 AppliedCount = 0;

	for (const FSoccerFormationSlot& FormationSlot : Formation.Slots)
	{
		USoccerPlayerProfile* BestProfile = nullptr;
		int32 BestScore = MIN_int32;

		for (USoccerPlayerProfile* CandidateProfile : SquadCatalog->PlayerProfiles)
		{
			if (
				!IsValid(CandidateProfile) ||
				UsedProfiles.Contains(CandidateProfile)
			)
			{
				continue;
			}

			const FSoccerPlayerSlotSuitability Suitability =
				USoccerLineupEvaluationLibrary::EvaluatePlayerForFormationSlot(
					CandidateProfile,
					FormationSystem,
					FormationSlot.SlotId
				);
			if (BestProfile == nullptr || Suitability.OverallScore > BestScore)
			{
				BestProfile = CandidateProfile;
				BestScore = Suitability.OverallScore;
			}
		}

		ASoccerCharacterBase* MatchCharacter =
			GetFormationSlotAssignedCharacter(Team, FormationSlot.SlotId);
		if (!IsValid(BestProfile) || !IsValid(MatchCharacter))
		{
			continue;
		}

		MatchCharacter->SetPlayerProfileForMatch(BestProfile);
		UsedProfiles.Add(BestProfile);
		ApplySelectedClubKitToCharacter(MatchCharacter);
		++AppliedCount;

		UE_LOG(
			LogTemp,
			Display,
			TEXT("[MatchRoster] team=%d slot=%s player=%s actor=%s suitability=%d."),
			static_cast<int32>(Team),
			*FormationSlot.SlotId.ToString(),
			*BestProfile->Identity.PlayerId.ToString(),
			*MatchCharacter->GetName(),
			BestScore
		);
	}

	return AppliedCount;
}

int32 ASoccerMatchManager::ApplySelectedClubKitsToTeam(ESoccerTeam Team)
{
	TArray<ASoccerCharacterBase*> TeamPlayers;
	CollectFormationPlayersForTeam(Team, TeamPlayers);
	int32 AppliedCount = 0;
	for (ASoccerCharacterBase* Character : TeamPlayers)
	{
		if (IsValid(Character))
		{
			ApplySelectedClubKitToCharacter(Character);
			++AppliedCount;
		}
	}
	return AppliedCount;
}

void ASoccerMatchManager::ApplySelectedClubKitToCharacter(
	ASoccerCharacterBase* Character
)
{
	if (!IsValid(Character))
	{
		return;
	}

	ApplySelectedClubKitToCharacter(
		Character,
		Character->GetTeam(),
		Character->GetPlayerRole()
	);
}

void ASoccerMatchManager::ApplySelectedClubKitToCharacter(
	ASoccerCharacterBase* Character,
	ESoccerTeam UniformTeam,
	ESoccerPlayerRole UniformPlayerRole
)
{
	if (!IsValid(Character))
	{
		return;
	}

	USoccerClubProfile* ClubProfile =
		GetClubProfileForTeam(UniformTeam);
	if (!IsValid(ClubProfile))
	{
		return;
	}

	ESoccerClubKitType KitType = ESoccerClubKitType::Home;
	if (UniformPlayerRole == ESoccerPlayerRole::Goalkeeper)
	{
		KitType = ESoccerClubKitType::Goalkeeper;
	}
	else
	{
		UWorld* World = GetWorld();
		USoccerGameInstance* SoccerGameInstance =
			World != nullptr
				? Cast<USoccerGameInstance>(World->GetGameInstance())
				: nullptr;
		const bool bPlayerTeamIsHome = IsValid(SoccerGameInstance)
			? SoccerGameInstance->GetCurrentMatchSetup().bPlayerTeamIsHome
			: true;
		const bool bCharacterTeamIsHome =
			UniformTeam == ESoccerTeam::PlayerTeam
				? bPlayerTeamIsHome
				: !bPlayerTeamIsHome;
		KitType = bCharacterTeamIsHome
			? ESoccerClubKitType::Home
			: ESoccerClubKitType::Away;
	}

	const FSoccerClubKitDefinition& Kit = ClubProfile->GetKit(KitType);
	Character->ApplyClubKitMaterials(
		Kit.SocksMaterial.IsNull() ? nullptr : Kit.SocksMaterial.LoadSynchronous(),
		Kit.ShirtMaterial.IsNull() ? nullptr : Kit.ShirtMaterial.LoadSynchronous(),
		Kit.ShortsMaterial.IsNull() ? nullptr : Kit.ShortsMaterial.LoadSynchronous()
	);
}

const ASoccerField* ASoccerMatchManager::GetSoccerField() const
{
	return SoccerField;
}

float ASoccerMatchManager::GetOwnGoalLineSign(ESoccerTeam Team) const
{
	return Team == ESoccerTeam::PlayerTeam
		? PlayerTeamOwnGoalLineSign
		: OpponentTeamOwnGoalLineSign;
}

float ASoccerMatchManager::GetOpponentGoalLineSign(ESoccerTeam Team) const
{
	return -GetOwnGoalLineSign(Team);
}


FVector ASoccerMatchManager::GetTeamRebasedFieldReferenceLocation(
	ESoccerTeam Team,
	const FVector& ReferenceWorldLocation
) const
{
	const float CurrentOwnGoalSign = GetOwnGoalLineSign(Team);
	const float InitialOwnGoalSign =
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamInitialOwnGoalLineSign
		: OpponentTeamInitialOwnGoalLineSign;

	if (IsValid(SoccerField))
	{
		FVector LocalReference =
			SoccerField->WorldToPitchLocal(ReferenceWorldLocation);

		// HomePositionActor and the other authored tactical references were
		// positioned when the reference pitch was 60x40. Re-express them in
		// current-pitch local coordinates before using them. This is essential
		// for goalkeepers: otherwise moving a goal line outward leaves the old
		// HomePositionActor deep inside the enlarged pitch.
		LocalReference.X *= SoccerFieldDimensions::GetAuthoredLengthScale();
		LocalReference.Y *= SoccerFieldDimensions::GetAuthoredWidthScale();

		if (!FMath::IsNearlyEqual(CurrentOwnGoalSign, InitialOwnGoalSign))
		{
			// A change of ends is a 180-degree rotation around the pitch center.
			// X changes end and Y changes side relative to the team's attack.
			LocalReference.X = -LocalReference.X;
			LocalReference.Y = -LocalReference.Y;
		}

		return SoccerField->PitchLocalToWorld(LocalReference);
	}

	// Without ASoccerField there is no authoritative center/rotation/scale
	// from which an authored field reference can be rebuilt safely.
	return ReferenceWorldLocation;
}

ESoccerPossessionTeam ASoccerMatchManager::GetPossessionTeam() const
{
	return PossessionTeam;
}

ASoccerCharacterBase* ASoccerMatchManager::GetPossessingCharacter() const
{
	return PossessingCharacter;
}

bool ASoccerMatchManager::IsBallSecuredByGoalkeeperHands() const
{
	const ASoccerAICharacter* Goalkeeper =
		Cast<ASoccerAICharacter>(PossessingCharacter);

	return
		IsValid(Goalkeeper) &&
		Goalkeeper->GetPlayerRole() ==
		ESoccerPlayerRole::Goalkeeper &&
		Goalkeeper->IsGoalkeeperHoldingBall();
}

bool ASoccerMatchManager::IsBallProtectedFromCharacter(
	const ASoccerCharacterBase* Character
) const
{
	if (!IsValid(Character))
	{
		return false;
	}

	const ASoccerAICharacter* Goalkeeper =
		Cast<ASoccerAICharacter>(PossessingCharacter);

	if (
		IsValid(Goalkeeper) &&
		IsBallSecuredByGoalkeeperHands()
		)
	{
		// Nobody except the goalkeeper that is physically holding the ball may
		// interact with it. The previous team-only check accidentally allowed a
		// human teammate to take the ball out of his own goalkeeper's hands.
		return Goalkeeper != Character;
	}

	// Durante el armado y la animación del lateral la pelota está
	// fuera de juego y, una vez adjunta, no puede ser disputada.
	if (
		bThrowInExecutionActive &&
		!bThrowInBallReleased &&
		IsValid(ThrowInTakerAI) &&
		PossessingCharacter == ThrowInTakerAI
		)
	{
		return ThrowInTakerAI->GetTeam() != Character->GetTeam();
	}

	return false;
}

bool ASoccerMatchManager::RegisterControlledBallPossession(
	ASoccerCharacterBase* NewPossessingCharacter
)
{
	if (!IsValid(NewPossessingCharacter))
	{
		return false;
	}

	if (!TryRegisterIntentionalBallTouch(NewPossessingCharacter))
	{
		return false;
	}

    // A controlled new possession ends the previous shot trajectory. In the
    // goalkeeper path the save is recorded first, at physical contact.
    bPendingShot5E = false;
    PendingShotShooter5G.Reset();
    PendingShotAssister5G.Reset();
	PossessingCharacter = NewPossessingCharacter;
	PossessionTeam = ConvertTeamToPossessionTeam(
		NewPossessingCharacter->GetTeam()
	);
    TrackControlledPossession5H(NewPossessingCharacter);
	if (HumanRequestedPassTrace.Id && HumanRequestedPassTrace.FirstTouchTime >= 0.0f &&
		HumanRequestedPassTrace.Human.Get() == NewPossessingCharacter)
	{
		FinishHumanRequestedPassTrace(TEXT("HUMAN_CONTROL"), true);
	}

	ClearFreeBallChaserMemory();

	// Las órdenes anteriores pueden incluir a un rival presionando
	// la pelota. Se limpian ahora para que deje de perseguir al arquero
	// en el mismo frame en que se confirma la captura.
	ClearAssignedAI();

	return true;
}


void ASoccerMatchManager::RegisterOpenPlayPassIntent(
	ASoccerCharacterBase* Passer,
	ASoccerCharacterBase* IntendedReceiver,
	const FVector& PassTargetLocation
)
{
	if (
		MatchPlayState != ESoccerMatchPlayState::Playing ||
		!IsValid(SoccerBall) ||
		!IsValid(Passer) ||
		!IsValid(IntendedReceiver) ||
		Passer == IntendedReceiver ||
		Passer->GetTeam() != IntendedReceiver->GetTeam() ||
		PassTargetLocation.IsNearlyZero()
		)
	{
		ClearOpenPlayPassIntent();
		return;
	}

    // One registered open-play pass intent represents one attempted pass.
    if (FSoccerPlayerMatchStatistics5G* PasserStats =
        FindOrAddPlayerStatistics5G(Passer))
    {
        ++PasserStats->PassesAttempted;
    }
    // A new pass replaces any previously completed assist opportunity.
    ClearAssistCandidate5G();
	bOpenPlayPassIntentActive = true;
    bOpenPlayPassAwaitingOffsideContact = false;
	OpenPlayPasser = Passer;
	OpenPlayIntendedReceiver = IntendedReceiver;
OpenPlayPassIntentStartTime =
		GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;

	// KickAIBallToTarget ya libero la posesion fisica. El MatchManager puede
	// conservarla hasta el siguiente ciclo tactico de Playing, asi que la soltamos
	// tambien aqui para que la nueva prioridad tactica rija en este frame.
	if (PossessingCharacter == Passer)
	{
		PossessingCharacter = nullptr;
		PossessionTeam = ESoccerPossessionTeam::None;
	}

    if (bRefreshDelayedPassOffsideAtContact && bEnableOffsideRule && !IsRestartContextActive() && LastTouchCharacter == Passer)
    {
        if (const ASoccerAICharacter* AI = Cast<ASoccerAICharacter>(Passer))
        {
            if (AI->IsAIKickMontageActive() && !AI->HasAIKickMontageImpactedBall())
            {
                bOpenPlayPassAwaitingOffsideContact = true;
                ClearPendingOffsideSnapshot();
                ClearAttackRunRelease();
                if (bLogAIPassOffside)
                {
                    UE_LOG(LogTemp, Log, TEXT("[BotPass41] DEFERRED passer=%s receiver=%s"),
                        *Passer->GetName(), *IntendedReceiver->GetName());
                }
            }
        }
    }
    if (bLogAIPassOffside && bEnableOffsideRule && !bOpenPlayPassAwaitingOffsideContact && LastTouchCharacter == Passer)
    {
        UE_LOG(LogTemp, Log, TEXT("[BotPass41] ORDER_SNAPSHOT passer=%s receiver=%s restricted=%d"),
            *Passer->GetName(), *IntendedReceiver->GetName(), PendingOffsideRestrictedPlayers.Contains(IntendedReceiver) ? 1 : 0);
    }
    if (bEnableOpenPlayPassContactPreparation52 && !IsRestartContextActive() && IsMatchPeriodGameplayActive())
    {
        if (ASoccerAICharacter* PasserAI = Cast<ASoccerAICharacter>(Passer))
        {
            const uint32 PreviousLaunch52 = SoccerBall->GetTargetKickLaunchSerial();
            const bool bDispatched52 = PasserAI->DispatchRegisteredImmediatePass52(SoccerBall, PassTargetLocation);
            if (bDispatched52)
            {
                const bool bImpacted52 = IsValid(SoccerBall) && SoccerBall->GetTargetKickLaunchSerial() != PreviousLaunch52;
                if (bLogBotPassDiagnostics51)
                {
                    UE_LOG(LogTemp, Log, TEXT("[BotPass52] SAME_FRAME_KICK passer=%s impacted=%d"), *PasserAI->GetName(), bImpacted52 ? 1 : 0);
                }
                if (!bImpacted52) ClearOpenPlayPassIntent();
            }
        }
    }
	ClearAssignedAI();

	if (HasActiveAttack())
	{
		AssignAttackDefenseRoles();
	}
	else
	{
		AssignFreeBallRoles();
	}
}

void ASoccerMatchManager::UpdateOpenPlayPassIntent()
{
	if (!bOpenPlayPassIntentActive)
	{
		return;
	}

	if (!IsOpenPlayPassIntentValid())
	{
		ClearOpenPlayPassIntent();
	}
}

void ASoccerMatchManager::ClearOpenPlayPassIntent()
{
    if (bOpenPlayPassAwaitingOffsideContact && bLogAIPassOffside)
    {
        UE_LOG(LogTemp, Log, TEXT("[BotPass41] CONTACT_NOT_OBSERVED passer=%s receiver=%s"),
            *GetNameSafe(OpenPlayPasser), *GetNameSafe(OpenPlayIntendedReceiver));
    }
    if (bRestrictAttackRunReleaseToPassReceiver && bEnableOffsideRule && bOpenPlayPassIntentActive &&
        IsValid(OpenPlayPasser) && AttackRunReleaseTeam == OpenPlayPasser->GetTeam())
    {
        ClearAttackRunRelease();
    }
	bOpenPlayPassIntentActive = false;
    bOpenPlayPassAwaitingOffsideContact = false;
	OpenPlayPasser = nullptr;
	OpenPlayIntendedReceiver = nullptr;
OpenPlayPassIntentStartTime = -1000.0f;
}

bool ASoccerMatchManager::IsOpenPlayPassIntentValid() const
{
	if (
		!bOpenPlayPassIntentActive ||
		MatchPlayState != ESoccerMatchPlayState::Playing ||
		IsRestartContextActive() ||
		!IsValid(SoccerBall) ||
		!IsValid(OpenPlayPasser) ||
		!IsValid(OpenPlayIntendedReceiver) ||
		OpenPlayPasser == OpenPlayIntendedReceiver ||
		OpenPlayPasser->GetTeam() != OpenPlayIntendedReceiver->GetTeam()
		)
	{
		return false;
	}

	// Una posesion confirmada, de cualquier equipo, termina la fase de pase.
	if (IsValid(PossessingCharacter))
	{
		return false;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

    // The ball may be slow during an authored montage; do not expire the
    // intent before the contact notification. A cancelled montage expires it.
    if (bOpenPlayPassAwaitingOffsideContact)
    {
        const ASoccerAICharacter* AI = Cast<ASoccerAICharacter>(OpenPlayPasser);
        return IsValid(AI) && LastTouchCharacter == OpenPlayPasser &&
            AI->IsAIKickMontageActive() && !AI->HasAIKickMontageImpactedBall();
    }

	const float ElapsedTime =
		World->GetTimeSeconds() - OpenPlayPassIntentStartTime;

    return SoccerPassShared::IsPassTravelActive(ElapsedTime, SoccerBall->GetVelocity().Size2D(),
        FVector::Dist2D(SoccerBall->GetActorLocation(), OpenPlayIntendedReceiver->GetActorLocation()),
        OpenPlayPassIntentMaxLifetime, OpenPlayPassIntentSlowBallGraceTime,
        OpenPlayPassIntentMinimumBallSpeed, OpenPlayPassIntentAbandonedDistance);
}

bool ASoccerMatchManager::HasOpenPlayPassIntentForTeam(
	ESoccerTeam Team
) const
{
	return
		bOpenPlayPassIntentActive &&
		IsValid(OpenPlayPasser) &&
		IsValid(OpenPlayIntendedReceiver) &&
		OpenPlayPasser->GetTeam() == Team &&
		OpenPlayIntendedReceiver->GetTeam() == Team;
}

FSoccerFoulDecision ASoccerMatchManager::SubmitFoulIncident(
    const FSoccerFoulIncident& Incident
)
{
    FSoccerFoulDecision Decision;
    Decision.BenefitedTeam = Incident.VictimTeam;

    if (
        !bEnableTackleFoulEvaluation ||
        Incident.PhysicalActionType != ESoccerPhysicalActionType::SlidingTackle ||
        Incident.InstigatorCharacter == nullptr ||
        Incident.VictimCharacter == nullptr ||
        Incident.InstigatorTeam == Incident.VictimTeam
    )
    {
        return Decision;
    }

    const float RelativeSpeed = FMath::Max(0.0f, Incident.RelativeSpeedCmPerSec);
    const float ContactHeight = FMath::Max(0.0f, Incident.ContactHeightCm);

    const bool bHighContact =
        ContactHeight >= FMath::Max(0.0f, TackleFoulHighContactHeight);
    const bool bVeryHighContact =
        ContactHeight >= FMath::Max(
            TackleFoulHighContactHeight,
            TackleFoulVeryHighContactHeight
        );

    const bool bRecklessSpeed =
        RelativeSpeed >= FMath::Max(0.0f, TackleFoulRecklessRelativeSpeed);
    const bool bExcessiveSpeed =
        RelativeSpeed >= FMath::Max(
            TackleFoulRecklessRelativeSpeed,
            TackleFoulExcessiveRelativeSpeed
        );
    const bool bCarelessSpeed =
        RelativeSpeed >= FMath::Max(0.0f, TackleFoulCarelessRelativeSpeed);

    const bool bValidBallTouch =
        Incident.bBallContactOccurred && Incident.bBallContactApplied;

    const float BallFirstLead =
        Incident.OpponentContactNormalizedTime -
        Incident.BallContactNormalizedTime;

    const bool bCleanBallFirstTiming =
        Incident.ContactOrder == ESoccerTackleContactOrder::BallFirst &&
        bValidBallTouch &&
        BallFirstLead >= FMath::Max(
            0.0f,
            TackleFoulCleanBallFirstLeadNormalized
        );

    bool bFoul = false;
    ESoccerFoulSeverity Severity = ESoccerFoulSeverity::None;
    ESoccerFoulType FoulType = ESoccerFoulType::None;
    FString Reason;

    switch (Incident.ContactOrder)
    {
    case ESoccerTackleContactOrder::OpponentOnly:
    case ESoccerTackleContactOrder::OpponentFirst:
        bFoul = true;
        Severity = ESoccerFoulSeverity::Careless;
        FoulType = ESoccerFoulType::SlidingChallenge;
        Reason = TEXT("rival primero / sin toque valido de pelota");
        break;

    case ESoccerTackleContactOrder::NearlySimultaneous:
        if (
            !bValidBallTouch ||
            Incident.bContactFromBehind ||
            bCarelessSpeed ||
            bHighContact
        )
        {
            bFoul = true;
            Severity = ESoccerFoulSeverity::Careless;
            FoulType = ESoccerFoulType::SlidingChallenge;
            Reason = TEXT("contacto casi simultaneo con riesgo");
        }
        break;

    case ESoccerTackleContactOrder::BallFirst:
        if (
            !bCleanBallFirstTiming ||
            Incident.bContactFromBehind ||
            bHighContact ||
            RelativeSpeed > FMath::Max(
                0.0f,
                TackleFoulBallFirstLegalMaxRelativeSpeed
            )
        )
        {
            bFoul = true;
            Severity = ESoccerFoulSeverity::Careless;
            FoulType = ESoccerFoulType::LateChallenge;
            Reason = TEXT("pelota primero pero contacto posterior peligroso/tardio");
        }
        break;

    default:
        break;
    }

    if (bFoul)
    {
        if (
            bVeryHighContact &&
            (bRecklessSpeed || Incident.bContactFromBehind)
        )
        {
            Severity = ESoccerFoulSeverity::ExcessiveForce;
            FoulType = ESoccerFoulType::DangerousChallenge;
            Reason = TEXT("contacto muy alto con fuerza/direccion peligrosa");
        }
        else if (
            bExcessiveSpeed &&
            (bHighContact || Incident.bContactFromBehind || !bValidBallTouch)
        )
        {
            Severity = ESoccerFoulSeverity::ExcessiveForce;
            FoulType = ESoccerFoulType::DangerousChallenge;
            Reason = TEXT("fuerza excesiva");
        }
        else if (
            bHighContact ||
            bRecklessSpeed ||
            (Incident.bContactFromBehind && bCarelessSpeed)
        )
        {
            Severity = ESoccerFoulSeverity::Reckless;
            FoulType = bHighContact
                ? ESoccerFoulType::DangerousChallenge
                : FoulType;
            Reason = bHighContact
                ? TEXT("pierna/pie alto")
                : Incident.bContactFromBehind
                    ? TEXT("entrada por detras con velocidad")
                    : TEXT("velocidad temeraria");
        }

        Decision.bIsFoul = true;
        Decision.FoulType = FoulType;
        Decision.Severity = Severity;
        Decision.RestartType =
            IsLocationInsidePenaltyAreaForTeam(
                Incident.IncidentLocation,
                Incident.InstigatorTeam
            )
            ? ESoccerFoulRestartType::PenaltyKick
            : ESoccerFoulRestartType::DirectFreeKick;
        Decision.Reason = Reason;
    }
    else
    {
        Decision.Reason = bCleanBallFirstTiming
            ? TEXT("pelota primero, contacto bajo/controlado")
            : TEXT("sin infraccion sancionable");
    }

    // Successful sliding entries need real applied ball contact, with no foul.
    // Ball-only entries are handled once at tackle completion (below).
    if (!Decision.bIsFoul && bValidBallTouch &&
        Incident.InstigatorCharacter != nullptr &&
        MatchPlayState == ESoccerMatchPlayState::Playing &&
        !IsRestartContextActive() && IsMatchPeriodGameplayActive())
    {
        if (FSoccerPlayerMatchStatistics5G* TacklerStats =
            FindOrAddPlayerStatistics5G(Incident.InstigatorCharacter))
        {
            ++TacklerStats->CleanTackles;
        }
    }

    const TCHAR* SeverityText = TEXT("NONE");
    switch (Decision.Severity)
    {
    case ESoccerFoulSeverity::Careless:
        SeverityText = TEXT("CARELESS");
        break;
    case ESoccerFoulSeverity::Reckless:
        SeverityText = TEXT("RECKLESS");
        break;
    case ESoccerFoulSeverity::ExcessiveForce:
        SeverityText = TEXT("EXCESSIVE");
        break;
    default:
        break;
    }

    const TCHAR* RestartText = TEXT("NONE");
    if (Decision.RestartType == ESoccerFoulRestartType::DirectFreeKick)
    {
        RestartText = TEXT("DIRECT FK");
    }
    else if (Decision.RestartType == ESoccerFoulRestartType::PenaltyKick)
    {
        RestartText = TEXT("PENALTY");
    }

    ASoccerDebugManager::Message(
        this,
        ESoccerDebugCategory::Tackle,
        FString::Printf(
            TEXT("ARBITRO TACKLE: %s | %s | %s | rel=%.0f h=%.1f behind=%s | %s"),
            Decision.bIsFoul ? TEXT("FALTA") : TEXT("LEGAL"),
            SeverityText,
            RestartText,
            RelativeSpeed,
            ContactHeight,
            Incident.bContactFromBehind ? TEXT("SI") : TEXT("NO"),
            *Decision.Reason
        ),
        Decision.bIsFoul
            ? (Decision.Severity == ESoccerFoulSeverity::ExcessiveForce
                ? FColor::Red
                : FColor::Orange)
            : FColor::Green);

    // A foul that occurred in live play has priority over a boundary restart
    // that may have been detected in the same frame (or a few milliseconds
    // later). Character and MatchManager tick order is not guaranteed, so
    // requiring MatchPlayState == Playing here can incorrectly discard a foul
    // if BallOutOfPlayDelay / throw-in / goal-line restart wins that race.
    const bool bCanFoulRestartTakePriority =
        MatchPlayState == ESoccerMatchPlayState::Playing ||
        MatchPlayState == ESoccerMatchPlayState::BallOutOfPlayDelay ||
        IsThrowInRestartActive() ||
        IsGoalLineRestartActive();

    if (
        Decision.bIsFoul &&
        bEnableFoulMatchStoppage &&
        bCanFoulRestartTakePriority
    )
    {
        if (
            Decision.RestartType == ESoccerFoulRestartType::DirectFreeKick &&
            bEnableDirectFreeKickRestartFromFouls
        )
        {
            StartDirectFreeKickRestart(
                Decision.BenefitedTeam,
                Incident.IncidentLocation
            );
        }
        else if (
            Decision.RestartType == ESoccerFoulRestartType::PenaltyKick
        )
        {
            // Once the referee has classified a live-play foul as a penalty,
            // there is no second per-restart switch that may silently discard it.
            // bEnableFoulMatchStoppage is the single master gameplay gate.
            BeginPenaltyFoulDelay(
                Decision.BenefitedTeam,
                Incident.IncidentLocation
            );
        }
    }
    else if (Decision.bIsFoul && bEnableFoulMatchStoppage)
    {
        // A classified foul must never fail silently. This is especially useful
        // for spotting a same-frame out-of-play/restart race during tackle tests.
        ASoccerDebugManager::Message(
            this,
            ESoccerDebugCategory::Restarts,
            FString::Printf(
                TEXT("FALTA CLASIFICADA SIN REINICIO: state=%d restartActive=%s preemptible=%s"),
                static_cast<int32>(MatchPlayState),
                IsRestartContextActive() ? TEXT("SI") : TEXT("NO"),
                bCanFoulRestartTakePriority ? TEXT("SI") : TEXT("NO")
            ),
            FColor::Red
        );
    }

    return Decision;
}

ESoccerTeamPhase ASoccerMatchManager::GetTeamPhase(ESoccerTeam Team) const
{
	if (!HasActiveAttack())
	{
		return ESoccerTeamPhase::Neutral;
	}

	if (IsTeamCurrentlyAttacking(Team))
	{
		return ESoccerTeamPhase::Attacking;
	}

	return ESoccerTeamPhase::Defending;
}

bool ASoccerMatchManager::ShouldUseCollectiveSupportRolesIC2(ESoccerTeam Team) const
{
    ESoccerTeam EmergencyTeam = Team;
    return bEnableCollectiveSupportRolesIC2 && ShouldApplyCollectiveTacticsToOpenPlay(Team) &&
        IsMatchPeriodGameplayActive() && !TryGetDangerousLooseBallEmergencyDefendingTeam(EmergencyTeam) &&
        IsTeamCurrentlyAttacking(Team);
}

bool ASoccerMatchManager::IsCollectiveSupportCandidateIC2(const ASoccerAICharacter* Candidate) const
{
    if (!IsValid(Candidate) || IsCharacterInVisualSubstitution(Candidate) ||
        Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
        Candidate->GetPlayerRole() == ESoccerPlayerRole::Defender)
    {
        return false;
    }
    FSoccerSlotTacticalInstruction Instruction;
    return !TryGetOpenPlayIndividualInstructionForCharacter(Candidate, Instruction) ||
        Instruction.AttackInstruction != ESoccerIndividualAttackInstruction::HoldPosition;
}

ESoccerAIOrder ASoccerMatchManager::GetAIOrderForCharacter(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (SoccerAICharacter == nullptr)
	{
		return ESoccerAIOrder::ReturnHome;
	}

	const ESoccerTeam Team =
		SoccerAICharacter->GetTeam();

	const ASoccerAICharacter* TeamPressureAI =
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamPressureAI
		: OpponentTeamPressureAI;

	const ASoccerAICharacter* TeamSupportAI =
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamSupportAI
		: OpponentTeamSupportAI;

	const ASoccerAICharacter* TeamCoverAI =
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamCoverAI
		: OpponentTeamCoverAI;

	const ASoccerAICharacter* TeamDefensiveMarkerAI =
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamDefensiveMarkerAI
		: OpponentTeamDefensiveMarkerAI;

	if (!HasActiveAttack())
	{
		if (SoccerAICharacter == TeamPressureAI)
		{
			return ESoccerAIOrder::ChaseBall;
		}

		return ESoccerAIOrder::MaintainTeamShape;
	}

	if (IsTeamCurrentlyAttacking(Team))
	{
		const bool bTeamCurrentlyHasPossession =
			PossessionTeam != ESoccerPossessionTeam::None &&
			DoesTeamHavePossession(Team);

		if (!bTeamCurrentlyHasPossession && SoccerAICharacter == TeamPressureAI)
		{
			return ESoccerAIOrder::AttackRecoverBall;
		}

		const ASoccerAICharacter* CompensationAI =
			FindBestAttackCompensationAI(Team);

		if (SoccerAICharacter == CompensationAI)
		{
			return ESoccerAIOrder::AttackCompensateCover;
		}

		const ESoccerPlayerRole PlayerRole =
			SoccerAICharacter->GetPlayerRole();

		ESoccerAIOrder BaseAttackOrder =
			ESoccerAIOrder::MaintainTeamShape;

		if (PlayerRole == ESoccerPlayerRole::Defender)
		{
			BaseAttackOrder = ESoccerAIOrder::AttackRestDefense;
		}
		else if (PlayerRole == ESoccerPlayerRole::Midfielder)
		{
			BaseAttackOrder =
				SoccerAICharacter == TeamSupportAI
				? ESoccerAIOrder::AttackSupportShort
				: ESoccerAIOrder::AttackSupportForward;
		}
		else if (PlayerRole == ESoccerPlayerRole::Forward)
		{
			BaseAttackOrder =
				SoccerAICharacter == TeamSupportAI
				? ESoccerAIOrder::AttackWideSupport
				: ESoccerAIOrder::AttackRunIntoSpace;
		}

        if (ShouldUseCollectiveSupportRolesIC2(Team) && IsCollectiveSupportCandidateIC2(SoccerAICharacter))
        {
            // Secondary is a real forward link, rather than simply the default
            // order of another forward. Remaining balanced midfielders may
            // provide width once short and forward support are both assigned.
            if (SoccerAICharacter == TeamCoverAI && SoccerAICharacter != TeamSupportAI)
            {
                BaseAttackOrder = ESoccerAIOrder::AttackSupportForward;
            }
            else if (PlayerRole == ESoccerPlayerRole::Midfielder &&
                SoccerAICharacter != TeamSupportAI && IsValid(TeamSupportAI) &&
                IsValid(TeamCoverAI) && TeamSupportAI != TeamCoverAI &&
                TeamSupportAI->GetPlayerRole() == ESoccerPlayerRole::Midfielder &&
                ApplyIndividualAttackInstructionToOrder(TeamSupportAI, ESoccerAIOrder::AttackSupportShort) == ESoccerAIOrder::AttackSupportShort &&
                ApplyIndividualAttackInstructionToOrder(TeamCoverAI, ESoccerAIOrder::AttackSupportForward) == ESoccerAIOrder::AttackSupportForward)
            {
                BaseAttackOrder = ESoccerAIOrder::AttackWideSupport;
            }
        }

		// Recovery and compensation were handled above and remain authoritative.
		// Only the normal attacking role is specialized by the slot instruction.
		return ApplyIndividualAttackInstructionToOrder(
			SoccerAICharacter,
			BaseAttackOrder
		);
	}

	if (IsTeamCurrentlyDefending(Team))
	{
		// Un rival no puede presionar ni disputar una pelota que el
		// arquero ya tiene asegurada con las manos. El presionador
		// vuelve a una posición defensiva y evita correr contra él.
		if (
			SoccerAICharacter == TeamPressureAI &&
			IsBallProtectedFromCharacter(SoccerAICharacter)
			)
		{
			return ESoccerAIOrder::DefendCompactShape;
		}

		if (
			SoccerAICharacter == TeamPressureAI &&
			!ShouldCollectivePressureEngageBall(Team, SoccerAICharacter)
			)
		{
			// Low pressing / regroup keeps the designated pressure player inside
			// the team block until the threat enters the configured engagement range.
			return ESoccerAIOrder::DefendCompactShape;
		}

		if (SoccerAICharacter == TeamPressureAI)
		{
			ASoccerAICharacter* Goalkeeper = nullptr;
			FVector ThreatLocation = FVector::ZeroVector;
			FVector OwnGoalLocation = FVector::ZeroVector;
			FVector AttackDirection = FVector::ZeroVector;
			FVector RightDirection = FVector::ZeroVector;

			// Inside the goal area the goalkeeper receives priority. The
			// normal pressure player stops attacking the ball through the
			// goalkeeper path and becomes an additional covering defender.
			if (
				TryBuildGoalAreaDefenderCoordinationContext(
					SoccerAICharacter,
					Goalkeeper,
					ThreatLocation,
					OwnGoalLocation,
					AttackDirection,
					RightDirection
				)
				)
			{
				return ESoccerAIOrder::DefendCompactShape;
			}

			return ESoccerAIOrder::PressBall;
		}

		if (SoccerAICharacter == TeamSupportAI)
		{
			return ESoccerAIOrder::DefendProtectGoalLane;
		}

		if (SoccerAICharacter == TeamCoverAI)
		{
			return ESoccerAIOrder::DefendCoverCenter;
		}

		// Stage 8: explicit slot-to-slot marking is coordinated only after the
		// pressure, goal-lane and central-cover duties have been reserved.
		if (IsValid(GetExplicitIndividualMarkingTarget(SoccerAICharacter)))
		{
			return ESoccerAIOrder::DefendMarkDangerousReceiver;
		}

		if (IsValid(GetCollectiveManMarkingTarget(SoccerAICharacter)))
		{
			return ESoccerAIOrder::DefendMarkDangerousReceiver;
		}

		if (SoccerAICharacter == TeamDefensiveMarkerAI)
		{
			return ESoccerAIOrder::DefendMarkDangerousReceiver;
		}

		FSoccerSlotTacticalInstruction IndividualInstruction;

		if (
			TryGetOpenPlayIndividualInstructionForCharacter(
				SoccerAICharacter,
				IndividualInstruction
			) &&
			IndividualInstruction.DefensiveInstruction ==
				ESoccerIndividualDefensiveInstruction::HoldPosition
			)
		{
			return ESoccerAIOrder::DefendCompactShape;
		}

		const ESoccerPlayerRole PlayerRole =
			SoccerAICharacter->GetPlayerRole();

		if (
			PlayerRole == ESoccerPlayerRole::Defender ||
			PlayerRole == ESoccerPlayerRole::Midfielder
			)
		{
			return ESoccerAIOrder::DefendCompactShape;
		}

		return ESoccerAIOrder::MaintainTeamShape;
	}

	return ESoccerAIOrder::MaintainTeamShape;
}

FVector ASoccerMatchManager::GetAttackShapeMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return FVector::ZeroVector;
	}

	const ESoccerAIOrder AttackOrder =
		GetAIOrderForCharacter(SoccerAICharacter);

	const FVector DesiredLocation =
		BuildAttackShapeLocation(
			SoccerAICharacter,
			AttackOrder,
            true
		);

	const FVector OffsideSafeLocation =
		ApplyOffsideSafetyToAttackMoveLocation(
			SoccerAICharacter,
			DesiredLocation,
			AttackOrder
		);

	const FVector GoalAreaRespectLocation =
		AdjustAttackMoveLocationForGoalAreaRespect(
			SoccerAICharacter,
			OffsideSafeLocation
		);

	// El ajuste lateral para respetar al arquero no puede crear una
	// posicion adelantada. Aplicamos nuevamente la seguridad de offside.
	return ApplyOffsideSafetyToAttackMoveLocation(
		SoccerAICharacter,
		GoalAreaRespectLocation,
		AttackOrder
	);
}

FVector ASoccerMatchManager::GetAttackReferenceLocation(
	ESoccerTeam AttackingTeam
) const
{
	if (
		IsRestartContextActive() &&
		ActiveRestartTeam == AttackingTeam
		)
	{
		return ActiveRestartLocation;
	}

	if (
		IsValid(PossessingCharacter) &&
		PossessingCharacter->GetTeam() == AttackingTeam
		)
	{
		return PossessingCharacter->GetActorLocation();
	}

	if (
		IsValid(LastTouchCharacter) &&
		LastTouchCharacter->GetTeam() == AttackingTeam
		)
	{
		return LastTouchCharacter->GetActorLocation();
	}

	if (!LastTouchLocation.IsNearlyZero())
	{
		return LastTouchLocation;
	}

	if (IsValid(SoccerBall))
	{
		return SoccerBall->GetActorLocation();
	}

	return FVector::ZeroVector;
}

FVector ASoccerMatchManager::BuildAttackShapeLocation(
	const ASoccerAICharacter* SoccerAICharacter,
	ESoccerAIOrder AttackOrder,
    bool bUseFutureDestinationsIC2
) const
{
	if (SoccerAICharacter == nullptr)
	{
		return FVector::ZeroVector;
	}

	const ESoccerTeam Team =
		SoccerAICharacter->GetTeam();

	if (!IsTeamCurrentlyAttacking(Team))
	{
		return BuildDynamicTeamShapeLocation(
			Team,
			SoccerAICharacter
		);
	}

	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(Team);

	const FVector OpponentGoalLocation =
		GetOpponentGoalReferenceLocation(Team);

	FVector AttackDirection =
		OpponentGoalLocation - OwnGoalLocation;

	AttackDirection.Z = 0.0f;

	const float FieldLength =
		AttackDirection.Size();

	if (FieldLength <= 1.0f)
	{
		return SoccerAICharacter->GetActorLocation();
	}

	AttackDirection =
		AttackDirection / FieldLength;

	const FVector RightDirection =
		GetFieldRightDirectionForTeam(Team);

	if (RightDirection.IsNearlyZero())
	{
		return SoccerAICharacter->GetActorLocation();
	}

	const float PitchLengthScale =
		SoccerFieldDimensions::GetAuthoredLengthScale();
	const float PitchWidthScale =
		SoccerFieldDimensions::GetAuthoredWidthScale();

	const FVector AttackReferenceLocation =
		GetAttackReferenceLocation(Team);

	if (AttackReferenceLocation.IsNearlyZero())
	{
		return SoccerAICharacter->GetActorLocation();
	}

	AActor* HomePositionActor =
		SoccerAICharacter->GetHomePositionActor();

	const FVector LegacyHomeLocation =
		HomePositionActor != nullptr
		? GetTeamRebasedFieldReferenceLocation(
			Team,
			HomePositionActor->GetActorLocation()
		)
		: SoccerAICharacter->GetActorLocation();

	FSoccerFormationSlot FormationSlot;
	FVector FormationSlotLocation = FVector::ZeroVector;

	const bool bHasFormationStructure =
		TryGetFormationStructuralReference(
			SoccerAICharacter,
			FormationSlot,
			FormationSlotLocation
		);

	const FVector HomeLocation =
		bHasFormationStructure
		? FormationSlotLocation
		: LegacyHomeLocation;

	const float HomeLateralOffset =
		GetFieldLateralOffsetForTeam(
			HomeLocation,
			Team
		);

	const float CurrentLateralOffset =
		GetFieldLateralOffsetForTeam(
			SoccerAICharacter->GetActorLocation(),
			Team
		);

	const float ReferenceLateralOffset =
		GetFieldLateralOffsetForTeam(
			AttackReferenceLocation,
			Team
		);

	const float ReferenceDepth =
		FVector::DotProduct(
			AttackReferenceLocation - OwnGoalLocation,
			AttackDirection
		);

	const float ReferenceDepthAlpha =
		FMath::Clamp(
			ReferenceDepth / FieldLength,
			0.0f,
			1.0f
		);

	float NaturalSideSign = 0.0f;

	if (HomeLateralOffset > 80.0f)
	{
		NaturalSideSign = 1.0f;
	}
	else if (HomeLateralOffset < -80.0f)
	{
		NaturalSideSign = -1.0f;
	}
	else if (CurrentLateralOffset > 80.0f)
	{
		NaturalSideSign = 1.0f;
	}
	else if (CurrentLateralOffset < -80.0f)
	{
		NaturalSideSign = -1.0f;
	}

	float ReferenceSideSign = 0.0f;

	if (ReferenceLateralOffset > 140.0f)
	{
		ReferenceSideSign = 1.0f;
	}
	else if (ReferenceLateralOffset < -140.0f)
	{
		ReferenceSideSign = -1.0f;
	}

	float LaneSign = NaturalSideSign;

	// Si el ataque viene por un costado, el apoyo corto suele servir más hacia adentro.
	if (AttackOrder == ESoccerAIOrder::AttackSupportShort)
	{
		if (ReferenceSideSign != 0.0f)
		{
			LaneSign = -ReferenceSideSign;
		}
		else if (LaneSign == 0.0f)
		{
			LaneSign = -1.0f;
		}
	}

	// El apoyo adelantado busca un carril distinto del apoyo corto.
	else if (AttackOrder == ESoccerAIOrder::AttackSupportForward)
	{
		if (ReferenceSideSign != 0.0f)
		{
			LaneSign = ReferenceSideSign;
		}
		else if (LaneSign == 0.0f)
		{
			LaneSign = 1.0f;
		}
	}

	// El delantero profundo intenta ocupar medio espacio, no tan abierto.
	else if (AttackOrder == ESoccerAIOrder::AttackRunIntoSpace)
	{
		if (LaneSign == 0.0f)
		{
			LaneSign =
				ReferenceSideSign != 0.0f
				? ReferenceSideSign
				: -1.0f;
		}
	}

	// El apoyo ancho busca estirar la defensa.
	// Si la pelota está en un lado, intenta abrirse al lado contrario.
	else if (AttackOrder == ESoccerAIOrder::AttackWideSupport)
	{
		if (ReferenceSideSign != 0.0f)
		{
			LaneSign = -ReferenceSideSign;
		}
		else if (LaneSign == 0.0f)
		{
			LaneSign = 1.0f;
		}
	}

	if (LaneSign == 0.0f)
	{
		LaneSign = 1.0f;
	}

	float DesiredDepth = ReferenceDepth;
	float DesiredLateral = ReferenceLateralOffset;

	if (AttackOrder == ESoccerAIOrder::AttackSupportShort)
	{
		DesiredDepth =
			ReferenceDepth - AttackShortSupportBackDistance * PitchLengthScale;

		DesiredLateral =
			ReferenceLateralOffset * 0.35f
			+ LaneSign * AttackShortSupportSideOffset * PitchWidthScale;
	}
	else if (AttackOrder == ESoccerAIOrder::AttackSupportForward)
	{
		DesiredDepth =
			ReferenceDepth + AttackForwardSupportDistance * PitchLengthScale;

		DesiredLateral =
			ReferenceLateralOffset * 0.20f
			+ LaneSign * AttackForwardSupportSideOffset * PitchWidthScale;
	}
	else if (AttackOrder == ESoccerAIOrder::AttackRunIntoSpace)
	{
		DesiredDepth =
			ReferenceDepth + AttackRunIntoSpaceDistance * PitchLengthScale;

		DesiredLateral =
			LaneSign * AttackRunIntoSpaceSideOffset * PitchWidthScale;
	}
	else if (AttackOrder == ESoccerAIOrder::AttackWideSupport)
	{
		DesiredDepth =
			ReferenceDepth + AttackWideSupportDistance * PitchLengthScale;

		DesiredLateral =
			LaneSign * AttackWideSupportSideOffset * PitchWidthScale;
	}
	else if (AttackOrder == ESoccerAIOrder::AttackRestDefense)
	{
		const float DesiredDepthAlpha =
			FMath::Clamp(
				ReferenceDepthAlpha - 0.22f,
				0.16f,
				AttackRestDefenseMaxDepthAlpha
			);

		DesiredDepth =
			DesiredDepthAlpha * FieldLength;

		DesiredLateral =
			HomeLateralOffset * AttackShapeHomeLateralKeepAlpha;
	}
	else
	{
		const float HomeDepth =
			FVector::DotProduct(
				HomeLocation - OwnGoalLocation,
				AttackDirection
			);

		DesiredDepth =
			FMath::Lerp(
				HomeDepth,
				ReferenceDepth,
				0.35f
			);

		DesiredLateral =
			HomeLateralOffset;
	}

	// Anti-coreografía ofensiva.
	// Evita que jugadores de distinto rol terminen recorriendo el mismo camino
	// porque todos calculan desde la misma referencia móvil.
	if (
		AttackOrder == ESoccerAIOrder::AttackSupportShort ||
		AttackOrder == ESoccerAIOrder::AttackSupportForward ||
		AttackOrder == ESoccerAIOrder::AttackRunIntoSpace ||
		AttackOrder == ESoccerAIOrder::AttackWideSupport ||
		AttackOrder == ESoccerAIOrder::AttackRestDefense
		)
	{
		float RoleLateralOffset = 0.0f;
		float RoleDepthOffset = 0.0f;

		const float SafeLaneSign =
			LaneSign != 0.0f
			? LaneSign
			: 1.0f;

		float HomeSideSign = 0.0f;

		if (HomeLateralOffset > 80.0f)
		{
			HomeSideSign = 1.0f;
		}
		else if (HomeLateralOffset < -80.0f)
		{
			HomeSideSign = -1.0f;
		}

		const float SafeHomeSideSign =
			HomeSideSign != 0.0f
			? HomeSideSign
			: SafeLaneSign;

		if (AttackOrder == ESoccerAIOrder::AttackRestDefense)
		{
			// Defensor: no debe ir en la misma diagonal que el mediocampista.
			// Queda un poco más atrás y conserva más su carril natural.
			RoleDepthOffset =
				-AttackShapeRoleDepthSeparation * PitchLengthScale;

			RoleLateralOffset =
				SafeHomeSideSign * AttackShapeRoleLateralSeparation * PitchWidthScale;
		}
		else if (AttackOrder == ESoccerAIOrder::AttackSupportShort)
		{
			// Apoyo corto: queda un poco más contenido,
			// no calcado al apoyo adelantado.
			RoleDepthOffset =
				-AttackShapeRoleDepthSeparation * PitchLengthScale * 0.35f;

			RoleLateralOffset =
				-SafeLaneSign * AttackShapeRoleLateralSeparation * PitchWidthScale * 0.35f;
		}
		else if (AttackOrder == ESoccerAIOrder::AttackSupportForward)
		{
			// Apoyo adelantado: se despega del defensor y del apoyo corto.
			RoleDepthOffset =
				AttackShapeRoleDepthSeparation * PitchLengthScale * 0.55f;

			RoleLateralOffset =
				SafeLaneSign * AttackShapeRoleLateralSeparation * PitchWidthScale * 0.45f;
		}
		else if (AttackOrder == ESoccerAIOrder::AttackRunIntoSpace)
		{
			// Delantero profundo: más agresivo en profundidad.
			RoleDepthOffset =
				AttackShapeRoleDepthSeparation * PitchLengthScale;

			RoleLateralOffset =
				SafeLaneSign * AttackShapeRoleLateralSeparation * PitchWidthScale * 0.25f;
		}
		else if (AttackOrder == ESoccerAIOrder::AttackWideSupport)
		{
			// Apoyo ancho: se abre más que el resto.
			RoleDepthOffset =
				AttackShapeRoleDepthSeparation * PitchLengthScale * 0.25f;

			RoleLateralOffset =
				SafeLaneSign * AttackShapeRoleLateralSeparation * PitchWidthScale * 0.75f;
		}

		// Desfase personal estable.
		// No es Random: depende del actor, así no cambia cada Tick.
		const uint32 StableId =
			SoccerAICharacter->GetUniqueID();

		const int32 LateralBucket =
			static_cast<int32>(StableId % 3) - 1;

		const int32 DepthBucket =
			static_cast<int32>((StableId / 3) % 3) - 1;

		float PersonalLateralOffset =
			static_cast<float>(LateralBucket) *
			AttackShapePersonalLateralSpacing * PitchWidthScale;

		float PersonalDepthOffset =
			static_cast<float>(DepthBucket) *
			AttackShapePersonalDepthSpacing * PitchLengthScale;

		// Si justo le tocó bucket 0, igual le damos un pequeño empujón
		// para evitar que quede calcado con otro jugador.
		if (FMath::IsNearlyZero(PersonalLateralOffset))
		{
			PersonalLateralOffset =
				SafeLaneSign *
				AttackShapePersonalLateralSpacing * PitchWidthScale *
				0.5f;
		}

		DesiredDepth +=
			RoleDepthOffset +
			PersonalDepthOffset;

		DesiredLateral +=
			RoleLateralOffset +
			PersonalLateralOffset;
	}
	// Disciplina ofensiva sin pelota.
	// El rol marca una profundidad recomendada.
	// Esto evita que defensores y mediocampistas sin pelota terminen todos
	// atacando como delanteros.
	{
		int32 AdvancedTeammatesCount = 0;

		UWorld* World = GetWorld();

		if (World != nullptr)
		{
			for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
			{
				const ASoccerCharacterBase* Teammate = *It;

				if (!IsValid(Teammate))
				{
					continue;
				}

				if (Teammate == SoccerAICharacter)
				{
					continue;
				}

				if (Teammate->GetTeam() != Team)
				{
					continue;
				}

				const float TeammateDepth =
					FVector::DotProduct(
						Teammate->GetActorLocation() - OwnGoalLocation,
						AttackDirection
					);

				const float TeammateDepthAlpha =
					FMath::Clamp(
						TeammateDepth / FieldLength,
						0.0f,
						1.0f
					);

				if (TeammateDepthAlpha >= AttackNoBallCrowdedFinalThirdAlpha)
				{
					AdvancedTeammatesCount++;
				}
			}
		}

		const bool bAttackIsAlreadyCrowdedHigh =
			AdvancedTeammatesCount >= AttackNoBallCrowdedFinalThirdCount;

		const bool bAttackNeedsMorePeopleHigh =
			AdvancedTeammatesCount <= 1;

		const ESoccerPlayerRole PlayerRole =
			SoccerAICharacter->GetPlayerRole();

		float RecommendedMaxDepthAlpha = 1.0f;

		if (PlayerRole == ESoccerPlayerRole::Defender)
		{
			RecommendedMaxDepthAlpha =
				AttackNoBallDefenderMaxDepthAlpha;

			if (bAttackNeedsMorePeopleHigh)
			{
				RecommendedMaxDepthAlpha += 0.05f;
			}

			if (bAttackIsAlreadyCrowdedHigh)
			{
				RecommendedMaxDepthAlpha -= 0.06f;
			}
		}
		else if (PlayerRole == ESoccerPlayerRole::Midfielder)
		{
			RecommendedMaxDepthAlpha =
				AttackNoBallMidfielderMaxDepthAlpha;

			if (bAttackNeedsMorePeopleHigh)
			{
				RecommendedMaxDepthAlpha += 0.05f;
			}

			if (bAttackIsAlreadyCrowdedHigh)
			{
				RecommendedMaxDepthAlpha -= 0.08f;
			}
		}
		else if (PlayerRole == ESoccerPlayerRole::Forward)
		{
			RecommendedMaxDepthAlpha =
				AttackNoBallForwardMaxDepthAlpha;
		}
		else if (PlayerRole == ESoccerPlayerRole::Goalkeeper)
		{
			RecommendedMaxDepthAlpha = 0.22f;
		}

		RecommendedMaxDepthAlpha =
			FMath::Clamp(
				RecommendedMaxDepthAlpha,
				0.10f,
				0.98f
			);

		const float RecommendedMaxDepth =
			RecommendedMaxDepthAlpha * FieldLength;

		if (DesiredDepth > RecommendedMaxDepth)
		{
			DesiredDepth =
				FMath::Lerp(
					DesiredDepth,
					RecommendedMaxDepth,
					AttackNoBallRoleDisciplineStrength
				);
		}
	}

	if (bHasFormationStructure)
	{
		// Tactical attacking orders remain authoritative, but their destination is
		// pulled toward the formation-derived open-play shape. This is what lets a
		// 1-5-1 remain visibly deeper or a 1-3-3 remain visibly higher without
		// changing legacy PlayerRole or replacing support/run behaviours.
		const FVector FormationStructureLocation =
			BuildDynamicTeamShapeLocation(Team, SoccerAICharacter);

		if (!FormationStructureLocation.IsNearlyZero())
		{
			const float FormationStructureDepth =
				FVector::DotProduct(
					FormationStructureLocation - OwnGoalLocation,
					AttackDirection
				);

			const float FormationStructureLateral =
				FVector::DotProduct(
					FormationStructureLocation - OwnGoalLocation,
					RightDirection
				);

			const float FormationInfluence =
				AttackOrder == ESoccerAIOrder::AttackRestDefense
				? FormationAttackRestDefenseInfluence
				: FormationAttackShapeInfluence;

			DesiredDepth =
				FMath::Lerp(
					DesiredDepth,
					FormationStructureDepth,
					FMath::Clamp(FormationInfluence, 0.0f, 1.0f)
				);

			DesiredLateral =
				FMath::Lerp(
					DesiredLateral,
					FormationStructureLateral,
					FMath::Clamp(FormationInfluence, 0.0f, 1.0f)
				);
		}
	}

	if (
		ShouldApplyCollectiveTacticsToOpenPlay(Team) &&
		AttackOrder != ESoccerAIOrder::AttackRestDefense
		)
	{
		const FSoccerTeamTacticalPlan& TacticalPlan =
			GetTacticalPlanForTeamInternal(Team);

		// Width changes separation around the existing tactical destination; it
		// never replaces the formation slot or the support/run order itself.
		DesiredLateral *= GetCollectiveAttackWidthScale(Team);

		if (TacticalPlan.AttackChannel == ESoccerAttackChannel::Center)
		{
			DesiredLateral *= 0.70f;
		}
		else
		{
			DesiredLateral += GetCollectiveAttackChannelLateralShift(Team);
		}

		const bool bForwardProgressOrder =
			AttackOrder == ESoccerAIOrder::AttackSupportForward ||
			AttackOrder == ESoccerAIOrder::AttackRunIntoSpace ||
			AttackOrder == ESoccerAIOrder::AttackWideSupport;

		if (bForwardProgressOrder && DesiredDepth > ReferenceDepth)
		{
			float ProgressScale = 1.0f;

			if (TacticalPlan.BuildUpStyle == ESoccerBuildUpStyle::ShortPossession)
			{
				ProgressScale *= 0.94f;
			}
			else if (TacticalPlan.BuildUpStyle == ESoccerBuildUpStyle::Direct)
			{
				ProgressScale *= 1.07f;
			}

			if (TacticalPlan.AttackingTempo == ESoccerAttackingTempo::Patient)
			{
				ProgressScale *= 0.90f;
			}
			else if (TacticalPlan.AttackingTempo == ESoccerAttackingTempo::Fast)
			{
				ProgressScale *= 1.10f;
			}

			if (IsCollectiveAttackingTransitionActiveForTeam(Team))
			{
				if (TacticalPlan.AttackingTransition == ESoccerAttackingTransition::RetainPossession)
				{
					ProgressScale *= 0.88f;
				}
				else if (TacticalPlan.AttackingTransition == ESoccerAttackingTransition::CounterAttack)
				{
					ProgressScale *= 1.18f;
				}
			}

			DesiredDepth =
				ReferenceDepth +
				(DesiredDepth - ReferenceDepth) * ProgressScale;
		}
	}

	DesiredDepth =
		FMath::Clamp(
			DesiredDepth,
			120.0f,
			FieldLength - 320.0f
		);

	const float ScaledAttackShapeMaxLateralOffset =
		FMath::Min(
			AttackShapeMaxLateralOffset * PitchWidthScale,
			FMath::Max(
				0.0f,
				SoccerFieldDimensions::HalfPitchWidthCm - 120.0f
			)
		);

	DesiredLateral =
		FMath::Clamp(
			DesiredLateral,
			-ScaledAttackShapeMaxLateralOffset,
			ScaledAttackShapeMaxLateralOffset
		);

	FVector DesiredLocation =
		OwnGoalLocation
		+ AttackDirection * DesiredDepth
		+ RightDirection * DesiredLateral;

	DesiredLocation.Z =
		SoccerAICharacter->GetActorLocation().Z;

	DesiredLocation =
		ProjectLocationToNavigation(
			DesiredLocation,
			SoccerAICharacter
		);

	return AdjustAttackMoveLocationUsingSpace(
		SoccerAICharacter,
		DesiredLocation,
		AttackOrder,
        bUseFutureDestinationsIC2
	);
}

FVector ASoccerMatchManager::GetMaintainTeamShapeMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (SoccerAICharacter == nullptr)
	{
		return FVector::ZeroVector;
	}

	return BuildDynamicTeamShapeLocation(
		SoccerAICharacter->GetTeam(),
		SoccerAICharacter
	);
}

float ASoccerMatchManager::ScoreAttackingSupportCandidate(
	ESoccerTeam AttackingTeam,
	const ASoccerAICharacter* Candidate
) const
{
	if (!IsValid(Candidate))
	{
		return -TNumericLimits<float>::Max();
	}

	if (Candidate->GetTeam() != AttackingTeam)
	{
		return -TNumericLimits<float>::Max();
	}

	if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
	{
		return -TNumericLimits<float>::Max();
	}

	if (Candidate == PossessingCharacter)
	{
		return -TNumericLimits<float>::Max();
	}

	ESoccerAIOrder DesiredSupportOrder =
		ESoccerAIOrder::AttackSupportShort;

	const ESoccerPlayerRole PlayerRole =
		Candidate->GetPlayerRole();

	if (PlayerRole == ESoccerPlayerRole::Forward)
	{
		DesiredSupportOrder = ESoccerAIOrder::AttackWideSupport;
	}
	else if (PlayerRole == ESoccerPlayerRole::Defender)
	{
		DesiredSupportOrder = ESoccerAIOrder::AttackRestDefense;
	}

    if (ShouldUseCollectiveSupportRolesIC2(AttackingTeam))
    {
        if (!IsCollectiveSupportCandidateIC2(Candidate))
        {
            return -TNumericLimits<float>::Max();
        }
        DesiredSupportOrder = ApplyIndividualAttackInstructionToOrder(Candidate, DesiredSupportOrder);
    }

	const FVector DesiredLocation =
		BuildAttackShapeLocation(
			Candidate,
			DesiredSupportOrder
		);

	const float DistanceToDesiredLocation =
		FVector::Dist2D(
			Candidate->GetActorLocation(),
			DesiredLocation
		);

	float Score =
		5000.0f -
		DistanceToDesiredLocation * AttackSupportDistanceWeight;

	const ASoccerAICharacter* CurrentSupportAI =
		AttackingTeam == ESoccerTeam::PlayerTeam
		? PlayerTeamSupportAI
		: OpponentTeamSupportAI;

	if (Candidate == CurrentSupportAI)
	{
		Score += AttackSupportCurrentRoleBonus;
	}

	if (PlayerRole == ESoccerPlayerRole::Midfielder)
	{
		Score += AttackSupportMidfielderBonus;
	}
	else if (PlayerRole == ESoccerPlayerRole::Forward)
	{
		Score += AttackSupportForwardBonus;
	}
	else if (PlayerRole == ESoccerPlayerRole::Defender)
	{
		Score -= AttackSupportDefenderPenalty;
	}

	const ASoccerCharacterBase* CurrentCarrier =
		GetCurrentAttackingBallCarrier(AttackingTeam);

	if (!IsValid(CurrentCarrier))
	{
		CurrentCarrier = PossessingCharacter;
	}

	if (IsValid(CurrentCarrier))
	{
		const float DistanceToCarrier =
			FVector::Dist2D(
				Candidate->GetActorLocation(),
				CurrentCarrier->GetActorLocation()
			);

		if (DistanceToCarrier < AttackSupportMinDistanceToCarrier)
		{
			Score -= AttackSupportTooClosePenalty;
		}
		else if (DistanceToCarrier > AttackSupportMaxDistanceToCarrier)
		{
			Score -= AttackSupportTooFarPenalty;
		}
	}

	FSoccerSlotTacticalInstruction IndividualInstruction;

	if (
		TryGetOpenPlayIndividualInstructionForCharacter(
			Candidate,
			IndividualInstruction
		)
		)
	{
		switch (IndividualInstruction.AttackInstruction)
		{
		case ESoccerIndividualAttackInstruction::LinkPlay:
		case ESoccerIndividualAttackInstruction::ComeShort:
			Score += IndividualPreferredRoleScoreBonus;
			break;

		case ESoccerIndividualAttackInstruction::StayWide:
		case ESoccerIndividualAttackInstruction::TargetPlayer:
			Score += IndividualSecondaryRoleScoreBonus;
			break;

		case ESoccerIndividualAttackInstruction::HoldPosition:
			Score -= IndividualAvoidRoleScorePenalty;
			break;

		default:
			break;
		}
	}

	return Score;
}

ASoccerAICharacter* ASoccerMatchManager::FindBestAttackingSupportAI(
	ESoccerTeam AttackingTeam,
	const TArray<const ASoccerAICharacter*>& ExcludedCharacters
) const
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	ASoccerAICharacter* BestCharacter = nullptr;
	float BestScore = -TNumericLimits<float>::Max();

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		if (Candidate->GetTeam() != AttackingTeam)
		{
			continue;
		}

		if (ExcludedCharacters.Contains(Candidate))
		{
			continue;
		}

		const float CandidateScore =
			ScoreAttackingSupportCandidate(
				AttackingTeam,
				Candidate
			);

		if (CandidateScore > BestScore)
		{
			BestScore = CandidateScore;
			BestCharacter = Candidate;
		}
	}

	return BestCharacter;
}

float ASoccerMatchManager::ScoreAttackingSecondaryCandidate(
	ESoccerTeam AttackingTeam,
	const ASoccerAICharacter* Candidate,
	const ASoccerAICharacter* SelectedSupportAI
) const
{
	if (!IsValid(Candidate))
	{
		return -TNumericLimits<float>::Max();
	}

	if (Candidate->GetTeam() != AttackingTeam)
	{
		return -TNumericLimits<float>::Max();
	}

	if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
	{
		return -TNumericLimits<float>::Max();
	}

	if (Candidate == PossessingCharacter)
	{
		return -TNumericLimits<float>::Max();
	}

	ESoccerAIOrder DesiredSecondaryOrder =
		ESoccerAIOrder::AttackSupportForward;

	const ESoccerPlayerRole PlayerRole =
		Candidate->GetPlayerRole();

	if (PlayerRole == ESoccerPlayerRole::Forward)
	{
		DesiredSecondaryOrder = ESoccerAIOrder::AttackRunIntoSpace;
	}
	else if (PlayerRole == ESoccerPlayerRole::Defender)
	{
		DesiredSecondaryOrder = ESoccerAIOrder::AttackRestDefense;
	}

    if (ShouldUseCollectiveSupportRolesIC2(AttackingTeam))
    {
        if (!IsCollectiveSupportCandidateIC2(Candidate))
        {
            return -TNumericLimits<float>::Max();
        }
        DesiredSecondaryOrder = ESoccerAIOrder::AttackSupportForward;
        DesiredSecondaryOrder = ApplyIndividualAttackInstructionToOrder(Candidate, DesiredSecondaryOrder);
    }

	const FVector DesiredLocation =
		BuildAttackShapeLocation(
			Candidate,
			DesiredSecondaryOrder
		);

	const float DistanceToDesiredLocation =
		FVector::Dist2D(
			Candidate->GetActorLocation(),
			DesiredLocation
		);

	float Score =
		4500.0f -
		DistanceToDesiredLocation * AttackSecondaryDistanceWeight;

	const ASoccerAICharacter* CurrentSecondaryAI =
		AttackingTeam == ESoccerTeam::PlayerTeam
		? PlayerTeamCoverAI
		: OpponentTeamCoverAI;

	if (Candidate == CurrentSecondaryAI)
	{
		Score += AttackSecondaryCurrentRoleBonus;
	}

	if (PlayerRole == ESoccerPlayerRole::Forward)
	{
		Score += AttackSecondaryForwardBonus;
	}
	else if (PlayerRole == ESoccerPlayerRole::Midfielder)
	{
		Score += AttackSecondaryMidfielderBonus;
	}
	else if (PlayerRole == ESoccerPlayerRole::Defender)
	{
		Score -= AttackSecondaryDefenderPenalty;
	}

	if (IsValid(SelectedSupportAI))
	{
		const float DistanceToSelectedSupport =
			FVector::Dist2D(
				Candidate->GetActorLocation(),
				SelectedSupportAI->GetActorLocation()
			);

		if (DistanceToSelectedSupport < AttackSecondaryMinDistanceFromSupport)
		{
			Score -= AttackSecondaryTooCloseToSupportPenalty;
		}
	}

	FSoccerSlotTacticalInstruction IndividualInstruction;

	if (
		TryGetOpenPlayIndividualInstructionForCharacter(
			Candidate,
			IndividualInstruction
		)
		)
	{
		switch (IndividualInstruction.AttackInstruction)
		{
		case ESoccerIndividualAttackInstruction::MakeForwardRuns:
		case ESoccerIndividualAttackInstruction::StayWide:
		case ESoccerIndividualAttackInstruction::TargetPlayer:
			Score += IndividualPreferredRoleScoreBonus;
			break;

		case ESoccerIndividualAttackInstruction::LinkPlay:
		case ESoccerIndividualAttackInstruction::ComeShort:
			Score += IndividualSecondaryRoleScoreBonus;
			break;

		case ESoccerIndividualAttackInstruction::HoldPosition:
			Score -= IndividualAvoidRoleScorePenalty;
			break;

		default:
			break;
		}
	}

	return Score;
}

ASoccerAICharacter* ASoccerMatchManager::FindBestAttackingSecondaryAI(
	ESoccerTeam AttackingTeam,
	const TArray<const ASoccerAICharacter*>& ExcludedCharacters,
	const ASoccerAICharacter* SelectedSupportAI
) const
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	ASoccerAICharacter* BestCharacter = nullptr;
	float BestScore = -TNumericLimits<float>::Max();

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		if (Candidate->GetTeam() != AttackingTeam)
		{
			continue;
		}

		if (ExcludedCharacters.Contains(Candidate))
		{
			continue;
		}

		const float CandidateScore =
			ScoreAttackingSecondaryCandidate(
				AttackingTeam,
				Candidate,
				SelectedSupportAI
			);

		if (CandidateScore > BestScore)
		{
			BestScore = CandidateScore;
			BestCharacter = Candidate;
		}
	}

	return BestCharacter;
}

bool ASoccerMatchManager::CanCharacterBePassReceiverNow(
	const ASoccerCharacterBase* Passer,
	const ASoccerCharacterBase* Receiver
) const
{
	if (!IsValid(Receiver))
	{
		return false;
	}

	if (!bNoRetouchRestrictionActive)
	{
		return true;
	}

	if (!IsValid(NoRetouchRestrictedCharacter))
	{
		return true;
	}

	// Si el receptor no es el jugador restringido,
	// no hay problema.
	if (Receiver != NoRetouchRestrictedCharacter)
	{
		return true;
	}

	// Si el receptor es el jugador restringido,
	// solo puede recibir si el pase viene de otro jugador.
	// Ese toque del otro jugador libera la restricción.
	return IsValid(Passer) && Passer != NoRetouchRestrictedCharacter;
}

// Share the exact defender reference used by the existing referee. At t=0 this
// is the original last-field-player rule (not a new interpretation of Law 11).
bool ASoccerMatchManager::TryGetOffsideDefenderProgress(ESoccerTeam AttackingTeam,
    const FVector& OwnGoalLocation, const FVector& AttackDirection,
    float PredictionTime, float& OutProgress) const
{
    OutProgress = -TNumericLimits<float>::Max();
    UWorld* World = GetWorld();
    if (!World) return false;
    bool bFound = false;
    const ESoccerTeam DefendingTeam = GetOppositeTeam(AttackingTeam);
    for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
    {
        const ASoccerCharacterBase* Defender = *It;
        if (!IsValid(Defender) || Defender->GetTeam() != DefendingTeam ||
            Defender->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper) continue;
        FVector Location = Defender->GetActorLocation();
        if (PredictionTime > 0.0f) Location += Defender->GetVelocity() * PredictionTime;
        const float Progress = FVector::DotProduct(Location - OwnGoalLocation, AttackDirection);
        OutProgress = FMath::Max(OutProgress, Progress);
        bFound = true;
    }
    return bFound;
}

bool ASoccerMatchManager::IsAIPassReceiverOffside(const ASoccerAICharacter* Passer,
    const ASoccerCharacterBase* Receiver, float ContactDelay, bool bLog) const
{
    if (!bEnableAIPassOffsideAwareness || !bEnableOffsideRule ||
        MatchPlayState != ESoccerMatchPlayState::Playing || IsRestartContextActive() ||
        !IsValid(Passer) || !IsValid(Receiver) || !IsValid(SoccerBall) || Passer == Receiver ||
        Passer->GetTeam() != Receiver->GetTeam() || Receiver->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
    {
        return false;
    }
    const ESoccerTeam Team = Passer->GetTeam();
    FVector OwnGoal, Direction;
    float FieldLength = 0.0f, DefenderProgress = 0.0f;
    if (!TryGetAttackFieldFrame(Team, OwnGoal, Direction, FieldLength) ||
        !TryGetOffsideDefenderProgress(Team, OwnGoal, Direction, 0.0f, DefenderProgress)) return false;
    const float Midfield = FieldLength * 0.5f;
    const float BallProgress = FVector::DotProduct(SoccerBall->GetActorLocation() - OwnGoal, Direction);
    const float ReceiverProgress = FVector::DotProduct(Receiver->GetActorLocation() - OwnGoal, Direction);
    const float NowMargin = SoccerPassShared::OffsideProgressMargin(ReceiverProgress, BallProgress,
        DefenderProgress, Midfield, OffsidePositionTolerance);
    const float Anticipation = bEnableAttackPassProfileIntelligence ? Passer->GetPlayerProfileAnticipationAlpha() : 1.0f;
    const float Time = SoccerPassShared::OffsidePredictionTime(ContactDelay, AIPassOffsideMaxPredictionTime, Anticipation);
    float FutureMargin = NowMargin;
    if (NowMargin <= 0.0f && Time > KINDA_SMALL_NUMBER)
    {
        float FutureDefender = DefenderProgress;
        if (TryGetOffsideDefenderProgress(Team, OwnGoal, Direction, Time, FutureDefender))
        {
            const float FutureReceiver = ReceiverProgress + FVector::DotProduct(Receiver->GetVelocity(), Direction) * Time;
            // The kick montage stops the carrier. Do not project a new kick's
            // flight before contact; for a loose ball use its current velocity.
            const float FutureBall = BallProgress + (Passer->IsAIPossessingBall() ? 0.0f :
                FVector::DotProduct(SoccerBall->GetBallPhysicsVelocity(), Direction) * Time);
            FutureMargin = SoccerPassShared::OffsideProgressMargin(FutureReceiver, FutureBall,
                FutureDefender, Midfield, OffsidePositionTolerance);
        }
    }
    const bool bOffside = NowMargin > 0.0f || FutureMargin > 0.0f;
    if (bOffside && bLog && bLogAIPassOffside)
    {
        const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
        const uint64 Key = (static_cast<uint64>(Passer->GetUniqueID()) << 32) |
            static_cast<uint64>(Receiver->GetUniqueID());
        const float* Last = LastAIPassOffsideRejectLogTime.Find(Key);
        if (Last && Now >= *Last && Now - *Last < FMath::Max(0.0f, AIPassOffsideRejectLogInterval))
        {
            return bOffside; // Never skip the actual check, only the repeated log.
        }
        if (LastAIPassOffsideRejectLogTime.Num() >= 512) LastAIPassOffsideRejectLogTime.Reset();
        LastAIPassOffsideRejectLogTime.Add(Key, Now);
        UE_LOG(LogTemp, Log, TEXT("[BotPass41] REJECT_OFFSIDE passer=%s receiver=%s reason=%s now=%.1f predicted=%.1f delay=%.3f horizon=%.3f"),
            *Passer->GetName(), *Receiver->GetName(), NowMargin > 0.0f ? TEXT("CURRENT") : TEXT("CONTACT"),
            NowMargin, FutureMargin, ContactDelay, Time);
    }
    return bOffside;
}

bool ASoccerMatchManager::ShouldConsiderAIOffsideRecovery(const ASoccerAICharacter* Character, ESoccerAIOrder Order) const
{
    if (!bEnableAIOffsideRecovery || !bEnableOffsideRule || !bEnableOffsideAwareAttackPositioning ||
        MatchPlayState != ESoccerMatchPlayState::Playing || IsRestartContextActive() ||
        !IsValid(Character) || !IsValid(SoccerBall) || Character->IsAIPossessingBall() ||
        Character->IsAIAutoPassActive() || Character->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
        !ShouldApplyOffsideSafetyToAttackOrder(Order)) return false;

    // Do not interrupt the receiver of a live pass (including kick preparation),
    // the ball chaser, defensive cover, rest defence, or an individual action.
    if (IsValid(PossessingCharacter))
    {
        return PossessingCharacter != Character && PossessingCharacter->GetTeam() == Character->GetTeam();
    }
    return IsOpenPlayPassIntentValid() && OpenPlayIntendedReceiver != Character &&
        OpenPlayPasser != Character && OpenPlayPasser->GetTeam() == Character->GetTeam();
}

bool ASoccerMatchManager::TryBuildAIOffsideRecoveryTarget(const ASoccerAICharacter* Character,
    const FVector& TacticalTarget, bool bAlreadyRecovering, const FVector& PreviousTarget,
    FVector& OutTarget, float& OutMargin, float& OutFutureMargin, float& OutReactionDelay) const
{
    OutMargin = OutFutureMargin = 0.0f;
    OutReactionDelay = 0.0f;
    if (!IsValid(Character) || !IsValid(SoccerBall) || !GetWorld()) return false;
    const ESoccerTeam Team = Character->GetTeam();
    FVector OwnGoal, Direction;
    float Length = 0.0f, Defender = 0.0f;
    if (!TryGetAttackFieldFrame(Team, OwnGoal, Direction, Length) ||
        !TryGetOffsideDefenderProgress(Team, OwnGoal, Direction, 0.0f, Defender)) return false;
    const FVector Location = Character->GetActorLocation();
    const float Progress = FVector::DotProduct(Location - OwnGoal, Direction);
    const float BallProgress = FVector::DotProduct(SoccerBall->GetActorLocation() - OwnGoal, Direction);
    const float Midfield = Length * 0.5f;
    const auto Policy = SoccerPassShared::BuildOffsideRecoveryPolicy(
        Character->GetPlayerProfileOffBallPositioningAlpha(), Character->GetPlayerProfileAnticipationAlpha(),
        Character->GetPlayerProfileDecisionMakingAlpha(), Character->GetPlayerProfileVisionAlpha(),
        Character->GetPlayerProfileCreativityAlpha());
    OutReactionDelay = Policy.ReactionDelay;
    OutMargin = SoccerPassShared::OffsideProgressMargin(Progress, BallProgress, Defender, Midfield, OffsidePositionTolerance);
    // Project the same referee geometry with a short, imperfect reading of motion.
    float FutureDefender = Defender;
    if (!TryGetOffsideDefenderProgress(Team, OwnGoal, Direction, Policy.PredictionTime, FutureDefender))
    {
        FutureDefender = Defender;
    }
    const FVector BallVelocity = IsValid(PossessingCharacter) ? PossessingCharacter->GetVelocity() : SoccerBall->GetBallPhysicsVelocity();
    const float FutureBall = BallProgress + FVector::DotProduct(BallVelocity, Direction) * Policy.PredictionTime;
    const float FutureProgress = Progress + FVector::DotProduct(Character->GetVelocity(), Direction) * Policy.PredictionTime;
    OutFutureMargin = SoccerPassShared::OffsideProgressMargin(FutureProgress, FutureBall, FutureDefender, Midfield, OffsidePositionTolerance);
    if (!SoccerPassShared::NeedsOffsideRecovery(OutMargin, OutFutureMargin, Policy, bAlreadyRecovering)) return false;

    // Aim behind the stricter of the observed and predicted lines, but do not
    // chase a moving line forward during recovery. Normal locomotion remains in charge.
    const float CurrentLine = FMath::Max(Midfield, FMath::Max(BallProgress, Defender));
    const float FutureLine = FMath::Max(Midfield, FMath::Max(FutureBall, FutureDefender));
    const float TargetProgress = SoccerPassShared::OffsideRecoveryTargetProgress(Progress, CurrentLine, FutureLine, Policy);
    const FVector Right(-Direction.Y, Direction.X, 0.0f);
    const FVector Straight = Location + Direction * (TargetProgress - Progress);
    auto MakeTarget = [&](float SideOffset)
    {
        FVector Target = Straight + Right * SideOffset;
        Target = IsValid(SoccerField) ? SoccerField->ClampWorldLocationInsidePitch(Target, 100.0f)
            : SoccerFieldDimensions::ClampLocationInsidePitch(Target, 100.0f);
        Target.Z = Location.Z;
        return Target;
    };
    if (bAlreadyRecovering)
    {
        // Keep the chosen lateral corridor throughout this episode.
        OutTarget = MakeTarget(FVector::DotProduct(PreviousTarget - Location, Right));
        return true;
    }

    const float Preferred = TacticalTarget.IsNearlyZero() || TacticalTarget.ContainsNaN() ? 0.0f :
        FMath::Clamp(FVector::DotProduct(TacticalTarget - Location, Right), -Policy.LateralSearchDistance, Policy.LateralSearchDistance);
    FVector Candidates[3] = { MakeTarget(Preferred), MakeTarget(0.0f),
        MakeTarget(Preferred >= 0.0f ? -Policy.LateralSearchDistance : Policy.LateralSearchDistance) };
    const int32 Count = Character->GetPlayerProfileCreativityAlpha() >= 0.55f ? 3 : 1;
    // Cheap local spacing comparison, only when choosing a new recovery corridor.
    float Clearance[3] = { 650.0f, 650.0f, 650.0f };
    for (TActorIterator<ASoccerCharacterBase> It(GetWorld()); It; ++It)
    {
        const ASoccerCharacterBase* Other = *It;
        if (!IsValid(Other) || Other == Character) continue;
        for (int32 I = 0; I < Count; ++I)
        {
            const float Distance = FVector::Dist2D(Candidates[I], Other->GetActorLocation());
            Clearance[I] = FMath::Min(Clearance[I], Distance + (Other->GetTeam() == Team ? 100.0f : 0.0f));
        }
    }
    int32 Best = 0;
    float BestScore = -BIG_NUMBER;
    for (int32 I = 0; I < Count; ++I)
    {
        const float Score = Clearance[I] - 0.30f * FMath::Abs(FVector::DotProduct(Candidates[I] - Candidates[0], Right));
        if (Score > BestScore) { BestScore = Score; Best = I; }
    }
    OutTarget = Candidates[Best];
    return true;
}

bool ASoccerMatchManager::CanAIExecuteOpenPlayPass(const ASoccerAICharacter* Passer,
    const ASoccerCharacterBase* Receiver, const FVector& Target, float Speed) const
{
    if (!IsValid(Passer) || !IsValid(Receiver) || Passer == Receiver || Passer->GetTeam() != Receiver->GetTeam()) return false;
    if (bEnableOpenPlayPassContactPreparation52 && MatchPlayState == ESoccerMatchPlayState::Playing &&
        !IsRestartContextActive() && Passer->IsAIPossessingBall() && !Passer->IsReadyForOpenPlayPass52(SoccerBall)) return false;
    if (!bEnableAIPassOffsideAwareness || !bEnableOffsideRule ||
        MatchPlayState != ESoccerMatchPlayState::Playing || IsRestartContextActive()) return true;
    float ContactDelay = 0.0f, NominalSpeed = Speed;
    Passer->EstimateOpenPlayKickPreparation(Target, Speed, ContactDelay, NominalSpeed);
    return !IsAIPassReceiverOffside(Passer, Receiver, ContactDelay);
}

void ASoccerMatchManager::NotifyDelayedOpenPlayPassContact(ASoccerAICharacter* Passer, ASoccerBall* Ball)
{
    // The existing order-time touch already applied rules/statistics. Only
    // refresh the snapshot and release window, never register a second touch.
    if (!bRefreshDelayedPassOffsideAtContact || !bEnableOffsideRule ||
        MatchPlayState != ESoccerMatchPlayState::Playing || IsRestartContextActive() ||
        !IsValid(Passer) || !IsValid(Ball) || Ball != SoccerBall || LastTouchCharacter != Passer ||
        !bOpenPlayPassIntentActive || !bOpenPlayPassAwaitingOffsideContact || OpenPlayPasser != Passer || !IsValid(OpenPlayIntendedReceiver) ||
        (IsValid(PossessingCharacter) && PossessingCharacter != Passer)) return;
    bOpenPlayPassAwaitingOffsideContact = false;
    OpenPlayPassIntentStartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
    RefreshPendingOffsideSnapshotForTouch(Passer);
    StartAttackRunReleaseForTeam(Passer->GetTeam());
    if (bLogAIPassOffside)
    {
        UE_LOG(LogTemp, Log, TEXT("[BotPass41] CONTACT passer=%s receiver=%s restricted=%d count=%d"),
            *Passer->GetName(), *OpenPlayIntendedReceiver->GetName(), PendingOffsideRestrictedPlayers.Contains(OpenPlayIntendedReceiver) ? 1 : 0,
            PendingOffsideRestrictedPlayers.Num());
    }
}

void ASoccerMatchManager::ClearPendingOffsideSnapshot()
{
	bHasPendingOffsideSnapshot = false;
PendingOffsideRestrictedPlayers.Empty();
}

bool ASoccerMatchManager::IsCharacterInOffsidePositionForCurrentTouch(
	const ASoccerCharacterBase* Candidate,
	ESoccerTeam AttackingTeam,
	float BallProgress,
	float LastFieldDefenderProgress,
	float MidfieldProgress,
	const FVector& OwnGoalLocation,
	const FVector& AttackDirection
) const
{
	if (!IsValid(Candidate))
	{
		return false;
	}

	if (Candidate->GetTeam() != AttackingTeam)
	{
		return false;
	}

	if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
	{
		return false;
	}

	const float CandidateProgress =
		FVector::DotProduct(
			Candidate->GetActorLocation() - OwnGoalLocation,
			AttackDirection
		);

    return SoccerPassShared::OffsideProgressMargin(CandidateProgress, BallProgress,
        LastFieldDefenderProgress, MidfieldProgress, OffsidePositionTolerance) > 0.0f;
}

bool ASoccerMatchManager::IsCharacterStillInOffsidePositionAtReception(
	const ASoccerCharacterBase* Candidate,
	ESoccerTeam AttackingTeam
) const
{
	if (!IsValid(Candidate))
	{
		return false;
	}

	if (Candidate->GetTeam() != AttackingTeam)
	{
		return false;
	}

	if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
	{
		return false;
	}

	FVector OwnGoalLocation = FVector::ZeroVector;
	FVector AttackDirection = FVector::ZeroVector;
	float FieldLength = 0.0f;

	if (
		!TryGetAttackFieldFrame(
			AttackingTeam,
			OwnGoalLocation,
			AttackDirection,
			FieldLength
		)
		)
	{
		return false;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	float LastFieldDefenderProgress = 0.0f;
	if (!TryGetOffsideDefenderProgress(AttackingTeam, OwnGoalLocation, AttackDirection, 0.0f, LastFieldDefenderProgress))
	{
		return false;
	}

	const float CandidateProgress =
		FVector::DotProduct(
			Candidate->GetActorLocation() - OwnGoalLocation,
			AttackDirection
		);

	const float MidfieldProgress = FieldLength * 0.5f;

	// Segunda validación solicitada para esta regla de juego:
	// además de haber estado adelantado al salir el pase, el receptor
	// debe seguir por delante de la línea defensiva cuando interviene.
	// No se compara contra la pelota en este instante porque, al recibirla,
	// ambos ocupan prácticamente el mismo avance longitudinal.
	if (CandidateProgress <= MidfieldProgress + OffsidePositionTolerance)
	{
		return false;
	}

	if (
		CandidateProgress <=
		LastFieldDefenderProgress + OffsidePositionTolerance
		)
	{
		return false;
	}

	return true;
}

void ASoccerMatchManager::RefreshPendingOffsideSnapshotForTouch(
	ASoccerCharacterBase* TouchingCharacter
)
{
	ClearPendingOffsideSnapshot();

	if (!bEnableOffsideRule)
	{
		return;
	}

	if (!IsValid(TouchingCharacter))
	{
		return;
	}

	if (!IsValid(SoccerBall))
	{
		return;
	}

	if (MatchPlayState != ESoccerMatchPlayState::Playing)
	{
		return;
	}

	const ESoccerTeam AttackingTeam =
		TouchingCharacter->GetTeam();

	FVector OwnGoalLocation = FVector::ZeroVector;
	FVector AttackDirection = FVector::ZeroVector;
	float FieldLength = 0.0f;

	if (
		!TryGetAttackFieldFrame(
			AttackingTeam,
			OwnGoalLocation,
			AttackDirection,
			FieldLength
		)
		)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World) return;
	float LastFieldDefenderProgress = 0.0f;
	if (!TryGetOffsideDefenderProgress(AttackingTeam, OwnGoalLocation, AttackDirection, 0.0f, LastFieldDefenderProgress))
	{
		return;
	}

	const float BallProgress =
		FVector::DotProduct(
			SoccerBall->GetActorLocation() - OwnGoalLocation,
			AttackDirection
		);

	const float MidfieldProgress =
		FieldLength * 0.5f;

	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		ASoccerCharacterBase* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		if (Candidate == TouchingCharacter)
		{
			continue;
		}

		if (
			IsCharacterInOffsidePositionForCurrentTouch(
				Candidate,
				AttackingTeam,
				BallProgress,
				LastFieldDefenderProgress,
				MidfieldProgress,
				OwnGoalLocation,
				AttackDirection
			)
			)
		{
			PendingOffsideRestrictedPlayers.Add(Candidate);
		}
	}

	if (PendingOffsideRestrictedPlayers.Num() <= 0)
	{
		return;
	}

	bHasPendingOffsideSnapshot = true;
	PendingOffsideAttackingTeam = AttackingTeam;
}

bool ASoccerMatchManager::TryHandlePendingOffsideTouch(
	ASoccerCharacterBase* TouchingCharacter
)
{
	if (!bEnableOffsideRule)
	{
		return false;
	}

	if (!bHasPendingOffsideSnapshot)
	{
		return false;
	}

	if (!IsValid(TouchingCharacter))
	{
		return false;
	}

	// Si toca un rival, se considera que la jugada cambió.
	// Para la primera versión tomamos todo toque intencional rival
	// como liberador del offside pendiente.
	if (TouchingCharacter->GetTeam() != PendingOffsideAttackingTeam)
	{
		ClearPendingOffsideSnapshot();
		return false;
	}

	if (PendingOffsideRestrictedPlayers.Contains(TouchingCharacter))
	{
		// Estar adelantado al salir el pase lo convierte solamente en
		// candidato. La falta se confirma si también sigue adelantado
		// respecto de la línea defensiva cuando recibe o interviene.
		if (
			!IsCharacterStillInOffsidePositionAtReception(
				TouchingCharacter,
				PendingOffsideAttackingTeam
			)
			)
		{
			ClearPendingOffsideSnapshot();
			return false;
		}

		HandleOffsideOffense(TouchingCharacter);
		return true;
	}

	// Tocó un compañero que no estaba adelantado.
	// Ese toque reinicia la jugada y después se creará un nuevo snapshot.
	ClearPendingOffsideSnapshot();

	return false;
}

void ASoccerMatchManager::HandleOffsideOffense(
	ASoccerCharacterBase* OffendingCharacter
)
{
	if (!IsValid(OffendingCharacter))
	{
		return;
	}

    if (bLogAIPassOffside)
    {
        UE_LOG(LogTemp, Log, TEXT("[BotPass41] OFFSIDE lastTouch=%s receiver=%s team=%d"),
            *GetNameSafe(LastTouchCharacter), *OffendingCharacter->GetName(), static_cast<int32>(OffendingCharacter->GetTeam()));
    }

	const ESoccerTeam RestartTeam =
		GetOppositeTeam(OffendingCharacter->GetTeam());

	FVector RestartLocation =
		OffendingCharacter->GetActorLocation();

	if (IsValid(SoccerBall))
	{
		RestartLocation.Z =
			SoccerBall->GetActorLocation().Z;
	}

	PlayRefereeWhistle(RefereeWhistleStoppageSound);
	StartOffsideFreezePresentation(
		RestartTeam,
		RestartLocation
	);

    RecordConfirmedDecision5D(RestartTeam, ESoccerConfirmedDecision5D::Offside);
    PublishMatchAnnouncement(
        TEXT("FUERA DE JUEGO"),
        FString::Printf(TEXT("TIRO LIBRE PARA %s"), *GetAnnouncementClubName(RestartTeam)),
        FLinearColor(1.0f, 0.66f, 0.20f, 1.0f),
        3.7f
    );
}

void ASoccerMatchManager::StartOffsideFreezePresentation(
	ESoccerTeam RestartTeam,
	const FVector& RestartLocation
)
{
	if (GetWorld() == nullptr)
	{
		return;
	}

	PendingOffsideFreezeRestartTeam = RestartTeam;
	PendingOffsideFreezeRestartLocation = RestartLocation;

	if (!bEnableOffsideFreezePresentation || OffsideFreezeDuration <= 0.0f)
	{
		RequestMatchStateTransition(
			ESoccerMatchStateTransition::OffsideConfigurationAfterFreeze
		);
		return;
	}

	RequestMatchStateTransition(
		ESoccerMatchStateTransition::OffsideReviewFreeze
	);
}

void ASoccerMatchManager::SpawnOffsideFreezeLine(
	const FVector& RestartLocation
)
{
	DestroyOffsideFreezeLine();

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return;
	}

	TSubclassOf<ASoccerOffsideLineActor> LineClass =
		OffsideLineActorClass;

	if (!LineClass)
	{
		LineClass = ASoccerOffsideLineActor::StaticClass();
	}

	const float LineWidth = SoccerFieldDimensions::PitchWidthCm;

	FVector LineCenter = RestartLocation;
	FRotator LineRotation = FRotator::ZeroRotator;

	if (IsValid(SoccerField))
	{
		FVector LineLocal = SoccerField->WorldToPitchLocal(RestartLocation);
		LineLocal.Y = SoccerFieldDimensions::CenterY;
		LineLocal.Z = OffsideFreezeLineCenterZ;
		LineCenter = SoccerField->PitchLocalToWorld(LineLocal);
		LineRotation = SoccerField->GetActorRotation();
	}
	else
	{
		LineCenter.Y = SoccerFieldDimensions::CenterY;
		LineCenter.Z = OffsideFreezeLineCenterZ;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ActiveOffsideLineActor =
		World->SpawnActor<ASoccerOffsideLineActor>(
			LineClass,
			LineCenter,
			LineRotation,
			SpawnParameters
		);

	if (!IsValid(ActiveOffsideLineActor))
	{
		return;
	}

	ActiveOffsideLineActor->ConfigureLine(
		LineCenter,
		FVector(
			FMath::Max(1.0f, OffsideFreezeLineThickness),
			LineWidth,
			FMath::Max(1.0f, OffsideFreezeLineHeight)
		),
		OffsideFreezeLineColor
	);
}

void ASoccerMatchManager::DestroyOffsideFreezeLine()
{
	if (IsValid(ActiveOffsideLineActor))
	{
		ActiveOffsideLineActor->Destroy();
	}

	ActiveOffsideLineActor = nullptr;
}

void ASoccerMatchManager::StartDirectFreeKickRestart(
	ESoccerTeam RestartTeam,
	const FVector& RestartLocation
)
{
	if (ActivateMatchState(
		MakeUnique<FSoccerFaultConfigurationState>(RestartTeam, RestartLocation)
	))
	{
        PlayRefereeWhistle(RefereeWhistleStoppageSound);
        RecordConfirmedDecision5D(RestartTeam, ESoccerConfirmedDecision5D::FreeKick);
        PublishMatchAnnouncement(
            TEXT("TIRO LIBRE"),
            FString::Printf(TEXT("PARA %s"), *GetAnnouncementClubName(RestartTeam)),
            FLinearColor(1.0f, 0.66f, 0.20f, 1.0f),
            3.7f
        );
	}
}

bool ASoccerMatchManager::IsOffsideRestartActive() const
{
	return FreeKickRestart.IsActive(*this);
}

bool ASoccerMatchManager::IsOffsideRestartTaker(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return FreeKickRestart.IsTaker(*this, SoccerAICharacter);
}

bool ASoccerMatchManager::ShouldDefendingFreeKickCharacterFaceBall(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return FreeKickRestart.ShouldDefendingCharacterFaceBall(SoccerAICharacter);
}

bool ASoccerMatchManager::IsFreeKickDefensiveWallMember(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return FreeKickRestart.IsDefensiveWallMember(SoccerAICharacter);
}

float ASoccerMatchManager::GetFreeKickWallMoveAcceptanceRadius() const
{
	return FMath::Clamp(FreeKickWallMoveAcceptanceRadius, 1.0f, 50.0f);
}

bool ASoccerMatchManager::IsHumanFreeKickTaker(
	const AThirdPersonCppCharacter* HumanCharacter
) const
{
	return FreeKickRestart.IsHumanTaker(*this, HumanCharacter);
}

bool ASoccerMatchManager::CanHumanFreeKickTakerExecuteNow(
	const AThirdPersonCppCharacter* HumanCharacter
) const
{
	return FreeKickRestart.CanHumanTakerExecute(*this, HumanCharacter);
}

bool ASoccerMatchManager::IsHumanFootRestartTaker(
	const AThirdPersonCppCharacter* HumanCharacter
) const
{
	if (!IsValid(HumanCharacter))
	{
		return false;
	}

	if (FreeKickRestart.IsHumanTaker(*this, HumanCharacter))
	{
		return true;
	}

	return
		bActiveNonFreeKickHumanTakerClaimed &&
		IsValid(ActiveNonFreeKickHumanTaker) &&
		HumanCharacter == ActiveNonFreeKickHumanTaker &&
		(
			ActiveNonFreeKickHumanTakerType == ESoccerRestartType::Kickoff ||
			ActiveNonFreeKickHumanTakerType == ESoccerRestartType::GoalKick ||
			ActiveNonFreeKickHumanTakerType == ESoccerRestartType::CornerKick
		);
}

bool ASoccerMatchManager::CanHumanFootRestartTakerExecuteNow(
	const AThirdPersonCppCharacter* HumanCharacter
) const
{
	if (FreeKickRestart.CanHumanTakerExecute(*this, HumanCharacter))
	{
		return true;
	}

	if (
		!bActiveNonFreeKickHumanExecutionAuthorized ||
		!IsHumanFootRestartTaker(HumanCharacter) ||
		!IsRestartContextActive() ||
		ActiveRestartType != ActiveNonFreeKickHumanTakerType
	)
	{
		return false;
	}

	switch (ActiveNonFreeKickHumanTakerType)
	{
	case ESoccerRestartType::Kickoff:
		return MatchPlayState == ESoccerMatchPlayState::KickoffTaking;

	case ESoccerRestartType::GoalKick:
	case ESoccerRestartType::CornerKick:
		return MatchPlayState == ESoccerMatchPlayState::GoalLineRestartTaking;

	default:
		return false;
	}
}

bool ASoccerMatchManager::IsOffsideRestartFinalRunActiveForCharacter(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return FreeKickRestart.IsFinalRunActiveForCharacter(*this, SoccerAICharacter);
}

float ASoccerMatchManager::GetOffsideRestartRunUpMoveAcceptanceRadius() const
{
	return FMath::Max(1.0f, OffsideRestartRunUpMoveAcceptanceRadius);
}

ESoccerAIOrder ASoccerMatchManager::GetDefaultRestartAttackOrderForCharacter(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return ESoccerAIOrder::MaintainTeamShape;
	}

	const ESoccerPlayerRole PlayerRole =
		SoccerAICharacter->GetPlayerRole();

	if (PlayerRole == ESoccerPlayerRole::Defender)
	{
		return ESoccerAIOrder::AttackRestDefense;
	}

	if (PlayerRole == ESoccerPlayerRole::Forward)
	{
		return ESoccerAIOrder::AttackSupportForward;
	}

	return ESoccerAIOrder::AttackSupportShort;
}

FVector ASoccerMatchManager::GetOffsideRestartMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return FreeKickRestart.GetMoveLocation(*this, SoccerAICharacter);
}

FVector ASoccerMatchManager::BuildOffsideRestartOpponentMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return FreeKickRestart.BuildOpponentMoveLocation(*this, SoccerAICharacter);
}

void ASoccerMatchManager::ReleaseAllHumanBallPossessions()
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return;
	}

	for (TActorIterator<AThirdPersonCppCharacter> It(World); It; ++It)
	{
		AThirdPersonCppCharacter* HumanCharacter = *It;

		if (!IsValid(HumanCharacter))
		{
			continue;
		}

		const bool bWasPossessingBall =
			HumanCharacter->HasHumanLogicalBallControl();

		if (bWasPossessingBall)
		{
			HumanCharacter->ReleaseBallForMatchRestart();
		}
		else
		{
			// A restart must also erase assisted actions that do not own the ball:
			// chase, steal, aerial interception, queued kick and charged release.
			HumanCharacter->ClearBallActionsForMatchRestriction();
		}
	}
}



bool ASoccerMatchManager::IsPenaltyKickRestartActive() const
{
	return PenaltyKickRestart.IsActive(*this);
}

bool ASoccerMatchManager::IsPenaltyKickTaker(
	const ASoccerCharacterBase* Character
) const
{
	return PenaltyKickRestart.IsTaker(Character);
}

bool ASoccerMatchManager::IsHumanPenaltyTaker(
	const AThirdPersonCppCharacter* Character
) const
{
	return PenaltyKickRestart.IsHumanTaker(Character);
}

bool ASoccerMatchManager::IsPenaltyKickDefendingGoalkeeper(
	const ASoccerAICharacter* Character
) const
{
	return PenaltyKickRestart.IsDefendingGoalkeeper(Character);
}

float ASoccerMatchManager::GetPenaltyKickRunUpMoveAcceptanceRadius() const
{
	return FMath::Max(10.0f, PenaltyKickRunUpMoveAcceptanceRadius);
}

float ASoccerMatchManager::GetPenaltyKickGoalkeeperMoveAcceptanceRadius() const
{
	return FMath::Max(5.0f, PenaltyKickGoalkeeperCenterAcceptanceRadius);
}

AThirdPersonCppCharacter* ASoccerMatchManager::FindHumanCharacterForTeam(
	ESoccerTeam Team
) const
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return nullptr;
	}

	for (TActorIterator<AThirdPersonCppCharacter> It(World); It; ++It)
	{
		AThirdPersonCppCharacter* Candidate = *It;
		if (IsValid(Candidate) && Candidate->GetTeam() == Team)
		{
			return Candidate;
		}
	}

	return nullptr;
}

FVector ASoccerMatchManager::BuildPenaltyKickMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return PenaltyKickRestart.BuildMoveLocation(*this, SoccerAICharacter);
}

bool ASoccerMatchManager::DebugStartPenaltyKickForTeam(ESoccerTeam RestartTeam)
{
	// The tester intentionally bypasses foul classification, but it uses the
	// exact same penalty restart path as a real foul from this point onward.
	const FVector IncidentLocation = PenaltyKickRestart.GetSpotLocation(*this, RestartTeam);

	ASoccerDebugManager::Message(
		this,
		ESoccerDebugCategory::Restarts,
		FString::Printf(
			TEXT("NUMPAD 6 PENAL TEST: iniciando penal para team=%d"),
			static_cast<int32>(RestartTeam)
		),
		FColor::Yellow
	);

	return StartPenaltyKickRestart(RestartTeam, IncidentLocation);
}

bool ASoccerMatchManager::BeginPenaltyFoulDelay(
	ESoccerTeam RestartTeam,
	const FVector& IncidentLocation
)
{
	const bool bStarted = ActivateMatchState(
		MakeUnique<FSoccerPenaltyFoulDelayState>(
			RestartTeam,
			IncidentLocation
		)
	);
	if (bStarted)
	{
		PlayRefereeWhistle(RefereeWhistleStoppageSound);
	}
	return bStarted;
}

bool ASoccerMatchManager::StartPenaltyKickRestart(
	ESoccerTeam RestartTeam,
	const FVector& IncidentLocation
)
{
	PendingPenaltyFoulRestartTeam = ESoccerTeam::PlayerTeam;
	PendingPenaltyFoulIncidentLocation = FVector::ZeroVector;

    const bool bActivated = ActivateMatchState(
        MakeUnique<FSoccerPenaltyConfigurationState>(RestartTeam, IncidentLocation)
    );
    if (bActivated)
    {
        RecordConfirmedDecision5D(RestartTeam, ESoccerConfirmedDecision5D::Penalty);
        PublishMatchAnnouncement(
            TEXT("PENAL"),
            FString::Printf(TEXT("PARA %s"), *GetAnnouncementClubName(RestartTeam)),
            FLinearColor(1.0f, 0.72f, 0.23f, 1.0f),
            4.0f
        );
    }
    return bActivated;
}

void ASoccerMatchManager::CancelPenaltyKickRestart()
{
	if (IsPenaltyMatchStateActive())
	{
		ClearActiveMatchState();
	}

	PendingPenaltyFoulRestartTeam = ESoccerTeam::PlayerTeam;
	PendingPenaltyFoulIncidentLocation = FVector::ZeroVector;
	PenaltyKickRestart.Cancel(*this);
}

//DEFENSE////////////////////////////////               ///////////////////////////////////////
//DEFENSE////////////////////////////////               ///////////////////////////////////////
//DEFENSE////////////////////////////////               ///////////////////////////////////////
//DEFENSE////////////////////////////////               ///////////////////////////////////////
//DEFENSE////////////////////////////////               ///////////////////////////////////////
//DEFENSE////////////////////////////////               ///////////////////////////////////////

FVector ASoccerMatchManager::GetDefensiveMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (SoccerAICharacter == nullptr)
	{
		return FVector::ZeroVector;
	}

	const ESoccerAIOrder Order =
		GetAIOrderForCharacter(SoccerAICharacter);

	FVector BaseDesiredLocation = FVector::ZeroVector;

	if (Order == ESoccerAIOrder::DefendProtectGoalLane)
	{
		BaseDesiredLocation =
			BuildDefendProtectGoalLaneLocation(SoccerAICharacter);
	}
	else if (Order == ESoccerAIOrder::DefendCoverCenter)
	{
        const FVector CenterAnchor = BuildDefendCoverCenterLocation(SoccerAICharacter);
        BaseDesiredLocation = AdjustCollectiveCenterCoverLocationIC51(SoccerAICharacter, CenterAnchor);
        BaseDesiredLocation = AdjustCollectivePassLaneLocationIC53(SoccerAICharacter, CenterAnchor, BaseDesiredLocation);
	}
	else if (Order == ESoccerAIOrder::DefendMarkDangerousReceiver)
	{
		BaseDesiredLocation =
			BuildDefendMarkReceiverLocation(SoccerAICharacter);
	}
	else if (Order == ESoccerAIOrder::DefendCompactShape)
	{
		BaseDesiredLocation =
			BuildDefendCompactShapeLocation(SoccerAICharacter);
        BaseDesiredLocation = AdjustCollectiveVacatedSpaceIC54(SoccerAICharacter, BaseDesiredLocation);
	}
	else
	{
		BaseDesiredLocation = BuildDynamicTeamShapeLocation(
			SoccerAICharacter->GetTeam(),
			SoccerAICharacter
		);
	}

	return AdjustDefensiveMoveLocationForGoalAreaCoordination(
		SoccerAICharacter,
		Order,
		BaseDesiredLocation
	);
}

bool ASoccerMatchManager::IsGoalAreaDefenderCoordinationActiveForCharacter(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return false;
	}

	if (
		SoccerAICharacter->GetPlayerRole() ==
		ESoccerPlayerRole::Goalkeeper
		)
	{
		return false;
	}

	ASoccerAICharacter* Goalkeeper = nullptr;
	FVector ThreatLocation = FVector::ZeroVector;
	FVector OwnGoalLocation = FVector::ZeroVector;
	FVector AttackDirection = FVector::ZeroVector;
	FVector RightDirection = FVector::ZeroVector;

	if (
		!TryBuildGoalAreaDefenderCoordinationContext(
			SoccerAICharacter,
			Goalkeeper,
			ThreatLocation,
			OwnGoalLocation,
			AttackDirection,
			RightDirection
		)
		)
	{
		return false;
	}

	const ESoccerAIOrder Order =
		GetAIOrderForCharacter(SoccerAICharacter);

	if (
		Order == ESoccerAIOrder::DefendProtectGoalLane ||
		Order == ESoccerAIOrder::DefendCoverCenter ||
		Order == ESoccerAIOrder::DefendMarkDangerousReceiver
		)
	{
		return true;
	}

	return FVector::Dist2D(
		SoccerAICharacter->GetActorLocation(),
		OwnGoalLocation
	) <= FMath::Max(
		50.0f,
		GoalAreaDefenderCoordinationParticipationDistance
	);
}

bool ASoccerMatchManager::TryGetGoalAreaAttackerHoldingWaitLocation(
	const ASoccerAICharacter* SoccerAICharacter,
	FVector& OutMoveLocation
) const
{
	OutMoveLocation = FVector::ZeroVector;

	ASoccerAICharacter* Goalkeeper = nullptr;
	FVector BallLocation = FVector::ZeroVector;
	FVector OpponentGoalLocation = FVector::ZeroVector;
	FVector FieldOutwardDirection = FVector::ZeroVector;
	FVector RightDirection = FVector::ZeroVector;
	bool bGoalkeeperHoldingBall = false;
	bool bGoalkeeperActionActive = false;

	if (
		!TryBuildGoalAreaAttackerRespectContext(
			SoccerAICharacter,
			Goalkeeper,
			BallLocation,
			OpponentGoalLocation,
			FieldOutwardDirection,
			RightDirection,
			bGoalkeeperHoldingBall,
			bGoalkeeperActionActive
		) ||
		!bGoalkeeperHoldingBall
		)
	{
		return false;
	}

	OutMoveLocation = BuildGoalAreaAttackerHoldingWaitLocation(
		SoccerAICharacter,
		Goalkeeper,
		OpponentGoalLocation,
		FieldOutwardDirection,
		RightDirection
	);

	return !OutMoveLocation.IsNearlyZero();
}

bool ASoccerMatchManager::TryAdjustGoalAreaAttackerBallChaseLocation(
	const ASoccerAICharacter* SoccerAICharacter,
	const FVector& DesiredBallLocation,
	FVector& OutMoveLocation
) const
{
	OutMoveLocation = DesiredBallLocation;

	ASoccerAICharacter* Goalkeeper = nullptr;
	FVector BallLocation = FVector::ZeroVector;
	FVector OpponentGoalLocation = FVector::ZeroVector;
	FVector FieldOutwardDirection = FVector::ZeroVector;
	FVector RightDirection = FVector::ZeroVector;
	bool bGoalkeeperHoldingBall = false;
	bool bGoalkeeperActionActive = false;

	if (
		!TryBuildGoalAreaAttackerRespectContext(
			SoccerAICharacter,
			Goalkeeper,
			BallLocation,
			OpponentGoalLocation,
			FieldOutwardDirection,
			RightDirection,
			bGoalkeeperHoldingBall,
			bGoalkeeperActionActive
		)
		)
	{
		return false;
	}

	if (bGoalkeeperHoldingBall)
	{
		OutMoveLocation = BuildGoalAreaAttackerHoldingWaitLocation(
			SoccerAICharacter,
			Goalkeeper,
			OpponentGoalLocation,
			FieldOutwardDirection,
			RightDirection
		);
		return !OutMoveLocation.IsNearlyZero();
	}

	// Con otro jugador en posesion no modificamos el duelo normal. La
	// aproximacion lateral se reserva para una pelota libre que el arquero
	// esta intentando capturar, bloquear o desviar.
	if (
		!bGoalkeeperActionActive ||
		IsValid(PossessingCharacter)
		)
	{
		return false;
	}

	if (
		FVector::Dist2D(
			SoccerAICharacter->GetActorLocation(),
			BallLocation
		) <= FMath::Max(0.0f, GoalAreaAttackerDirectContestDistance)
		)
	{
		return false;
	}

	OutMoveLocation = BuildGoalAreaAttackerSideApproachLocation(
		SoccerAICharacter,
		Goalkeeper,
		BallLocation,
		OpponentGoalLocation,
		FieldOutwardDirection,
		RightDirection
	);

	return !OutMoveLocation.IsNearlyZero();
}

ASoccerAICharacter* ASoccerMatchManager::FindGoalkeeperForTeam(
	ESoccerTeam Team
) const
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		if (Candidate->GetTeam() != Team)
		{
			continue;
		}

		if (
			Candidate->GetPlayerRole() ==
			ESoccerPlayerRole::Goalkeeper
			)
		{
			return Candidate;
		}
	}

	return nullptr;
}

bool ASoccerMatchManager::TryBuildGoalAreaDefenderCoordinationContext(
	const ASoccerAICharacter* SoccerAICharacter,
	ASoccerAICharacter*& OutGoalkeeper,
	FVector& OutThreatLocation,
	FVector& OutOwnGoalLocation,
	FVector& OutAttackDirection,
	FVector& OutRightDirection
) const
{
	OutGoalkeeper = nullptr;
	OutThreatLocation = FVector::ZeroVector;
	OutOwnGoalLocation = FVector::ZeroVector;
	OutAttackDirection = FVector::ZeroVector;
	OutRightDirection = FVector::ZeroVector;

	if (
		!bUseGoalAreaDefenderCoordination ||
		!IsValid(SoccerAICharacter)
		)
	{
		return false;
	}

	const ESoccerTeam Team = SoccerAICharacter->GetTeam();

	if (!IsTeamCurrentlyDefending(Team))
	{
		return false;
	}

	ASoccerAICharacter* Goalkeeper =
		FindGoalkeeperForTeam(Team);

	if (!IsValid(Goalkeeper))
	{
		return false;
	}

	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(Team);

	const FVector OpponentGoalLocation =
		GetOpponentGoalReferenceLocation(Team);

	FVector AttackDirection =
		OpponentGoalLocation - OwnGoalLocation;

	AttackDirection.Z = 0.0f;
	AttackDirection = AttackDirection.GetSafeNormal();

	const FVector RightDirection =
		GetFieldRightDirectionForTeam(Team);

	if (
		AttackDirection.IsNearlyZero() ||
		RightDirection.IsNearlyZero()
		)
	{
		return false;
	}

	const float ActivationMargin =
		FMath::Max(
			0.0f,
			GoalAreaDefenderCoordinationActivationMargin
		);

	FVector ThreatLocation =
		GetCurrentDefensiveThreatLocation(Team);

	bool bThreatInsideAuthorityArea =
		!ThreatLocation.IsNearlyZero() &&
		IsLocationInsideGoalAreaForTeam(
			ThreatLocation,
			Team,
			ActivationMargin
		);

	if (IsValid(SoccerBall))
	{
		const FVector BallLocation =
			SoccerBall->GetActorLocation();

		const bool bBallInsideAuthorityArea =
			IsLocationInsideGoalAreaForTeam(
				BallLocation,
				Team,
				ActivationMargin
			);

		const bool bGoalkeeperActionNearAuthorityArea =
			Goalkeeper->IsGoalkeeperActionActive() &&
			IsLocationInsideGoalAreaForTeam(
				BallLocation,
				Team,
				ActivationMargin +
				FMath::Max(
					0.0f,
					GoalAreaGoalkeeperCorridorFrontExtension
				)
			);

		if (
			bBallInsideAuthorityArea ||
			bGoalkeeperActionNearAuthorityArea
			)
		{
			ThreatLocation = BallLocation;
			bThreatInsideAuthorityArea = true;
		}
	}

	if (!bThreatInsideAuthorityArea)
	{
		return false;
	}

	OutGoalkeeper = Goalkeeper;
	OutThreatLocation = ThreatLocation;
	OutOwnGoalLocation = OwnGoalLocation;
	OutAttackDirection = AttackDirection;
	OutRightDirection = RightDirection;

	return true;
}

FVector ASoccerMatchManager::AdjustDefensiveMoveLocationForGoalAreaCoordination(
	const ASoccerAICharacter* SoccerAICharacter,
	ESoccerAIOrder CurrentOrder,
	const FVector& BaseDesiredLocation
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return BaseDesiredLocation;
	}

	ASoccerAICharacter* Goalkeeper = nullptr;
	FVector ThreatLocation = FVector::ZeroVector;
	FVector OwnGoalLocation = FVector::ZeroVector;
	FVector AttackDirection = FVector::ZeroVector;
	FVector RightDirection = FVector::ZeroVector;

	if (
		!TryBuildGoalAreaDefenderCoordinationContext(
			SoccerAICharacter,
			Goalkeeper,
			ThreatLocation,
			OwnGoalLocation,
			AttackDirection,
			RightDirection
		)
		)
	{
		return BaseDesiredLocation;
	}

	FVector CoordinatedLocation = BaseDesiredLocation;

	if (CurrentOrder == ESoccerAIOrder::DefendProtectGoalLane)
	{
		CoordinatedLocation = BuildGoalAreaFarPostCoverLocation(
			SoccerAICharacter,
			Goalkeeper,
			ThreatLocation,
			OwnGoalLocation,
			AttackDirection,
			RightDirection
		);
	}
	else if (CurrentOrder == ESoccerAIOrder::DefendCoverCenter)
	{
		CoordinatedLocation = BuildGoalAreaSecondaryCoverLocation(
			SoccerAICharacter,
			Goalkeeper,
			ThreatLocation,
			OwnGoalLocation,
			AttackDirection,
			RightDirection
		);
	}

	CoordinatedLocation =
		MoveDefensiveLocationOutsideGoalkeeperCorridor(
			SoccerAICharacter,
			Goalkeeper,
			ThreatLocation,
			OwnGoalLocation,
			AttackDirection,
			RightDirection,
			CoordinatedLocation
		);

	CoordinatedLocation.Z =
		SoccerAICharacter->GetActorLocation().Z;

	return ProjectLocationToNavigation(
		CoordinatedLocation,
		SoccerAICharacter
	);
}

FVector ASoccerMatchManager::BuildGoalAreaFarPostCoverLocation(
	const ASoccerAICharacter* SoccerAICharacter,
	const ASoccerAICharacter* Goalkeeper,
	const FVector& ThreatLocation,
	const FVector& OwnGoalLocation,
	const FVector& AttackDirection,
	const FVector& RightDirection
) const
{
	if (!IsValid(SoccerAICharacter) || !IsValid(Goalkeeper))
	{
		return SoccerAICharacter != nullptr
			? SoccerAICharacter->GetActorLocation()
			: FVector::ZeroVector;
	}

	const float ThreatLateral = FVector::DotProduct(
		ThreatLocation - OwnGoalLocation,
		RightDirection
	);

	const float GoalkeeperLateral = FVector::DotProduct(
		Goalkeeper->GetActorLocation() - OwnGoalLocation,
		RightDirection
	);

	float CoverSideSign = 0.0f;

	if (FMath::Abs(ThreatLateral) >= 55.0f)
	{
		CoverSideSign = ThreatLateral >= 0.0f ? -1.0f : 1.0f;
	}
	else if (FMath::Abs(GoalkeeperLateral) >= 40.0f)
	{
		CoverSideSign = GoalkeeperLateral >= 0.0f ? -1.0f : 1.0f;
	}
	else
	{
		const float CharacterLateral = FVector::DotProduct(
			SoccerAICharacter->GetActorLocation() - OwnGoalLocation,
			RightDirection
		);

		CoverSideSign = CharacterLateral >= 0.0f ? 1.0f : -1.0f;
	}

	const float LateralMagnitude = FMath::Clamp(
		SoccerFieldDimensions::GoalHalfWidthCm -
		FMath::Max(0.0f, GoalAreaFarPostInsetFromPost),
		80.0f,
		SoccerFieldDimensions::GoalAreaHalfWidthCm - 45.0f
	);

	FVector DesiredLocation =
		OwnGoalLocation +
		AttackDirection * FMath::Max(45.0f, GoalAreaFarPostCoverDepth) +
		RightDirection * CoverSideSign * LateralMagnitude;

	DesiredLocation.Z = SoccerAICharacter->GetActorLocation().Z;
	return DesiredLocation;
}

FVector ASoccerMatchManager::BuildGoalAreaSecondaryCoverLocation(
	const ASoccerAICharacter* SoccerAICharacter,
	const ASoccerAICharacter* Goalkeeper,
	const FVector& ThreatLocation,
	const FVector& OwnGoalLocation,
	const FVector& AttackDirection,
	const FVector& RightDirection
) const
{
	if (!IsValid(SoccerAICharacter) || !IsValid(Goalkeeper))
	{
		return SoccerAICharacter != nullptr
			? SoccerAICharacter->GetActorLocation()
			: FVector::ZeroVector;
	}

	const float ThreatLateral = FVector::DotProduct(
		ThreatLocation - OwnGoalLocation,
		RightDirection
	);

	const float GoalkeeperLateral = FVector::DotProduct(
		Goalkeeper->GetActorLocation() - OwnGoalLocation,
		RightDirection
	);

	float CoverSideSign = 0.0f;

	if (FMath::Abs(ThreatLateral) >= 55.0f)
	{
		CoverSideSign = ThreatLateral >= 0.0f ? -1.0f : 1.0f;
	}
	else if (FMath::Abs(GoalkeeperLateral) >= 40.0f)
	{
		CoverSideSign = GoalkeeperLateral >= 0.0f ? -1.0f : 1.0f;
	}
	else
	{
		const float CharacterLateral = FVector::DotProduct(
			SoccerAICharacter->GetActorLocation() - OwnGoalLocation,
			RightDirection
		);

		CoverSideSign = CharacterLateral >= 0.0f ? 1.0f : -1.0f;
	}

	const float DesiredLateralMagnitude = FMath::Clamp(
		FMath::Max(
			GoalAreaGoalkeeperMobilityCorridorHalfWidth +
			GoalAreaDefenderCorridorClearance +
			GoalAreaSecondaryCoverExtraLateralClearance,
			170.0f
		),
		120.0f,
		SoccerFieldDimensions::GoalAreaHalfWidthCm - 45.0f
	);

	FVector DesiredLocation =
		OwnGoalLocation +
		AttackDirection * FMath::Max(100.0f, GoalAreaSecondaryCoverDepth) +
		RightDirection * CoverSideSign * DesiredLateralMagnitude;

	DesiredLocation.Z = SoccerAICharacter->GetActorLocation().Z;
	return DesiredLocation;
}

bool ASoccerMatchManager::IsLocationInsideGoalkeeperMobilityCorridor2D(
	const FVector& Location,
	const FVector& GoalkeeperLocation,
	const FVector& ThreatLocation,
	float CorridorHalfWidth
) const
{
	FVector CorridorDirection =
		ThreatLocation - GoalkeeperLocation;

	CorridorDirection.Z = 0.0f;

	const float BaseCorridorLength =
		CorridorDirection.Size();

	if (BaseCorridorLength <= 1.0f)
	{
		return FVector::Dist2D(
			Location,
			GoalkeeperLocation
		) <= FMath::Max(1.0f, CorridorHalfWidth);
	}

	CorridorDirection /= BaseCorridorLength;

	FVector CorridorStart =
		GoalkeeperLocation -
		CorridorDirection *
		FMath::Max(0.0f, GoalAreaGoalkeeperCorridorBackExtension);

	FVector CorridorEnd =
		ThreatLocation +
		CorridorDirection *
		FMath::Max(0.0f, GoalAreaGoalkeeperCorridorFrontExtension);

	CorridorStart.Z = 0.0f;
	CorridorEnd.Z = 0.0f;

	FVector FlatLocation = Location;
	FlatLocation.Z = 0.0f;

	const FVector CorridorVector = CorridorEnd - CorridorStart;
	const float CorridorLengthSquared = CorridorVector.SizeSquared();

	if (CorridorLengthSquared <= 1.0f)
	{
		return FVector::Dist2D(
			FlatLocation,
			CorridorStart
		) <= FMath::Max(1.0f, CorridorHalfWidth);
	}

	const float SegmentAlpha = FMath::Clamp(
		FVector::DotProduct(
			FlatLocation - CorridorStart,
			CorridorVector
		) / CorridorLengthSquared,
		0.0f,
		1.0f
	);

	const FVector ClosestPoint =
		CorridorStart + CorridorVector * SegmentAlpha;

	return FVector::Dist2D(
		FlatLocation,
		ClosestPoint
	) <= FMath::Max(1.0f, CorridorHalfWidth);
}

FVector ASoccerMatchManager::MoveDefensiveLocationOutsideGoalkeeperCorridor(
	const ASoccerAICharacter* SoccerAICharacter,
	const ASoccerAICharacter* Goalkeeper,
	const FVector& ThreatLocation,
	const FVector& OwnGoalLocation,
	const FVector& AttackDirection,
	const FVector& RightDirection,
	const FVector& DesiredLocation
) const
{
	if (!IsValid(SoccerAICharacter) || !IsValid(Goalkeeper))
	{
		return DesiredLocation;
	}

	const FVector CharacterLocation =
		SoccerAICharacter->GetActorLocation();

	const FVector GoalkeeperLocation =
		Goalkeeper->GetActorLocation();

	const float CorridorHalfWidth = FMath::Max(
		30.0f,
		GoalAreaGoalkeeperMobilityCorridorHalfWidth
	);

	const bool bCharacterInsideCorridor =
		IsLocationInsideGoalkeeperMobilityCorridor2D(
			CharacterLocation,
			GoalkeeperLocation,
			ThreatLocation,
			CorridorHalfWidth
		);

	const bool bDesiredInsideCorridor =
		IsLocationInsideGoalkeeperMobilityCorridor2D(
			DesiredLocation,
			GoalkeeperLocation,
			ThreatLocation,
			CorridorHalfWidth
		);

	const bool bCharacterTooCloseToGoalkeeper =
		FVector::Dist2D(
			CharacterLocation,
			GoalkeeperLocation
		) < FMath::Max(
			30.0f,
			GoalAreaDefenderMinDistanceFromGoalkeeper
		);

	const bool bDesiredTooCloseToGoalkeeper =
		FVector::Dist2D(
			DesiredLocation,
			GoalkeeperLocation
		) < FMath::Max(
			30.0f,
			GoalAreaDefenderMinDistanceFromGoalkeeper
		);

	if (
		!bCharacterInsideCorridor &&
		!bDesiredInsideCorridor &&
		!bCharacterTooCloseToGoalkeeper &&
		!bDesiredTooCloseToGoalkeeper
		)
	{
		return DesiredLocation;
	}

	FVector CorridorDirection =
		ThreatLocation - GoalkeeperLocation;

	CorridorDirection.Z = 0.0f;

	if (CorridorDirection.SizeSquared() <= 1.0f)
	{
		CorridorDirection = AttackDirection;
	}

	CorridorDirection = CorridorDirection.GetSafeNormal();

	if (CorridorDirection.IsNearlyZero())
	{
		return DesiredLocation;
	}

	const FVector CorridorNormal(
		-CorridorDirection.Y,
		CorridorDirection.X,
		0.0f
	);

	FVector CorridorStart =
		GoalkeeperLocation -
		CorridorDirection *
		FMath::Max(0.0f, GoalAreaGoalkeeperCorridorBackExtension);

	FVector CorridorEnd =
		ThreatLocation +
		CorridorDirection *
		FMath::Max(0.0f, GoalAreaGoalkeeperCorridorFrontExtension);

	CorridorStart.Z = CharacterLocation.Z;
	CorridorEnd.Z = CharacterLocation.Z;

	const FVector ReferenceLocation =
		bCharacterInsideCorridor || bCharacterTooCloseToGoalkeeper
		? CharacterLocation
		: DesiredLocation;

	const FVector CorridorVector = CorridorEnd - CorridorStart;
	const float CorridorLengthSquared = CorridorVector.SizeSquared();

	const float SegmentAlpha =
		CorridorLengthSquared > 1.0f
		? FMath::Clamp(
			FVector::DotProduct(
				ReferenceLocation - CorridorStart,
				CorridorVector
			) / CorridorLengthSquared,
			0.0f,
			1.0f
		)
		: 0.0f;

	const FVector ClosestPoint =
		CorridorStart + CorridorVector * SegmentAlpha;

	const float RequiredOffset =
		CorridorHalfWidth +
		FMath::Max(0.0f, GoalAreaDefenderCorridorClearance);

	FVector CandidateA =
		ClosestPoint + CorridorNormal * RequiredOffset;

	FVector CandidateB =
		ClosestPoint - CorridorNormal * RequiredOffset;

	const float MaxLateral =
		SoccerFieldDimensions::GoalAreaHalfWidthCm +
		FMath::Max(0.0f, GoalAreaCoordinationMaxLateralBeyondArea);

	const float MaxDepth =
		SoccerFieldDimensions::GoalAreaDepthCm +
		FMath::Max(
			120.0f,
			GoalAreaDefenderCoordinationActivationMargin
		);

	const float CandidateADepth = FMath::Clamp(
		FVector::DotProduct(
			CandidateA - OwnGoalLocation,
			AttackDirection
		),
		45.0f,
		MaxDepth
	);

	const float CandidateALateral = FMath::Clamp(
		FVector::DotProduct(
			CandidateA - OwnGoalLocation,
			RightDirection
		),
		-MaxLateral,
		MaxLateral
	);

	CandidateA =
		OwnGoalLocation +
		AttackDirection * CandidateADepth +
		RightDirection * CandidateALateral;

	const float CandidateBDepth = FMath::Clamp(
		FVector::DotProduct(
			CandidateB - OwnGoalLocation,
			AttackDirection
		),
		45.0f,
		MaxDepth
	);

	const float CandidateBLateral = FMath::Clamp(
		FVector::DotProduct(
			CandidateB - OwnGoalLocation,
			RightDirection
		),
		-MaxLateral,
		MaxLateral
	);

	CandidateB =
		OwnGoalLocation +
		AttackDirection * CandidateBDepth +
		RightDirection * CandidateBLateral;

	CandidateA.Z = CharacterLocation.Z;
	CandidateB.Z = CharacterLocation.Z;

	const float MinimumGoalkeeperDistance =
		FMath::Max(
			30.0f,
			GoalAreaDefenderMinDistanceFromGoalkeeper
		);

	FVector FromGoalkeeperToA = CandidateA - GoalkeeperLocation;
	FromGoalkeeperToA.Z = 0.0f;

	if (
		FromGoalkeeperToA.Size() < MinimumGoalkeeperDistance &&
		!FromGoalkeeperToA.IsNearlyZero()
		)
	{
		CandidateA = GoalkeeperLocation +
			FromGoalkeeperToA.GetSafeNormal() *
			MinimumGoalkeeperDistance;
		CandidateA.Z = CharacterLocation.Z;
	}

	FVector FromGoalkeeperToB = CandidateB - GoalkeeperLocation;
	FromGoalkeeperToB.Z = 0.0f;

	if (
		FromGoalkeeperToB.Size() < MinimumGoalkeeperDistance &&
		!FromGoalkeeperToB.IsNearlyZero()
		)
	{
		CandidateB = GoalkeeperLocation +
			FromGoalkeeperToB.GetSafeNormal() *
			MinimumGoalkeeperDistance;
		CandidateB.Z = CharacterLocation.Z;
	}

	float ScoreA = FVector::Dist2D(CandidateA, DesiredLocation);
	float ScoreB = FVector::Dist2D(CandidateB, DesiredLocation);

	if (
		IsLocationInsideGoalkeeperMobilityCorridor2D(
			CandidateA,
			GoalkeeperLocation,
			ThreatLocation,
			CorridorHalfWidth
		)
		)
	{
		ScoreA += 100000.0f;
	}

	if (
		IsLocationInsideGoalkeeperMobilityCorridor2D(
			CandidateB,
			GoalkeeperLocation,
			ThreatLocation,
			CorridorHalfWidth
		)
		)
	{
		ScoreB += 100000.0f;
	}

	return ScoreA <= ScoreB ? CandidateA : CandidateB;
}


bool ASoccerMatchManager::TryBuildGoalAreaAttackerRespectContext(
	const ASoccerAICharacter* SoccerAICharacter,
	ASoccerAICharacter*& OutGoalkeeper,
	FVector& OutBallLocation,
	FVector& OutOpponentGoalLocation,
	FVector& OutFieldOutwardDirection,
	FVector& OutRightDirection,
	bool& bOutGoalkeeperHoldingBall,
	bool& bOutGoalkeeperActionActive
) const
{
	OutGoalkeeper = nullptr;
	OutBallLocation = FVector::ZeroVector;
	OutOpponentGoalLocation = FVector::ZeroVector;
	OutFieldOutwardDirection = FVector::ZeroVector;
	OutRightDirection = FVector::ZeroVector;
	bOutGoalkeeperHoldingBall = false;
	bOutGoalkeeperActionActive = false;

	if (
		!bUseGoalAreaAttackerRespect ||
		!IsValid(SoccerAICharacter) ||
		SoccerAICharacter->GetPlayerRole() ==
			ESoccerPlayerRole::Goalkeeper ||
		!IsValid(SoccerBall)
		)
	{
		return false;
	}

	const ESoccerTeam GoalkeeperTeam =
		GetOppositeTeam(SoccerAICharacter->GetTeam());

	ASoccerAICharacter* Goalkeeper =
		FindGoalkeeperForTeam(GoalkeeperTeam);

	if (!IsValid(Goalkeeper))
	{
		return false;
	}

	const FVector OpponentGoalLocation =
		GetOwnGoalReferenceLocation(GoalkeeperTeam);

	const FVector OppositeFieldGoalLocation =
		GetOpponentGoalReferenceLocation(GoalkeeperTeam);

	FVector FieldOutwardDirection =
		OppositeFieldGoalLocation - OpponentGoalLocation;
	FieldOutwardDirection.Z = 0.0f;
	FieldOutwardDirection = FieldOutwardDirection.GetSafeNormal();

	const FVector RightDirection =
		GetFieldRightDirectionForTeam(GoalkeeperTeam);

	if (
		FieldOutwardDirection.IsNearlyZero() ||
		RightDirection.IsNearlyZero()
		)
	{
		return false;
	}

	const bool bGoalkeeperHoldingBall =
		PossessingCharacter == Goalkeeper &&
		Goalkeeper->IsGoalkeeperHoldingBall();

	const ASoccerAIController* GoalkeeperController =
		Cast<ASoccerAIController>(Goalkeeper->GetController());

	const bool bGoalkeeperActionActive =
		Goalkeeper->IsGoalkeeperActionActive() ||
		(
			IsValid(GoalkeeperController) &&
			GoalkeeperController->IsGoalkeeperActivelyClaimingBall()
		);

	if (!bGoalkeeperHoldingBall && !bGoalkeeperActionActive)
	{
		return false;
	}

	const FVector BallLocation = SoccerBall->GetActorLocation();
	const float ActivationMargin = FMath::Max(
		0.0f,
		GoalAreaAttackerRespectActivationMargin
	);

	const bool bBallInsideRespectArea =
		IsLocationInsideGoalAreaForTeam(
			BallLocation,
			GoalkeeperTeam,
			ActivationMargin
		);

	const bool bGoalkeeperInsideRespectArea =
		IsLocationInsideGoalAreaForTeam(
			Goalkeeper->GetActorLocation(),
			GoalkeeperTeam,
			ActivationMargin
		);

	if (!bBallInsideRespectArea && !bGoalkeeperInsideRespectArea)
	{
		return false;
	}

	const bool bCharacterInsideRespectArea =
		IsLocationInsideGoalAreaForTeam(
			SoccerAICharacter->GetActorLocation(),
			GoalkeeperTeam,
			ActivationMargin
		);

	if (
		!bCharacterInsideRespectArea &&
		FVector::Dist2D(
			SoccerAICharacter->GetActorLocation(),
			OpponentGoalLocation
		) > FMath::Max(
			50.0f,
			GoalAreaAttackerRespectParticipationDistance
		)
		)
	{
		return false;
	}

	OutGoalkeeper = Goalkeeper;
	OutBallLocation = BallLocation;
	OutOpponentGoalLocation = OpponentGoalLocation;
	OutFieldOutwardDirection = FieldOutwardDirection;
	OutRightDirection = RightDirection;
	bOutGoalkeeperHoldingBall = bGoalkeeperHoldingBall;
	bOutGoalkeeperActionActive = bGoalkeeperActionActive;
	return true;
}

FVector ASoccerMatchManager::BuildGoalAreaAttackerHoldingWaitLocation(
	const ASoccerAICharacter* SoccerAICharacter,
	const ASoccerAICharacter* Goalkeeper,
	const FVector& OpponentGoalLocation,
	const FVector& FieldOutwardDirection,
	const FVector& RightDirection
) const
{
	if (!IsValid(SoccerAICharacter) || !IsValid(Goalkeeper))
	{
		return FVector::ZeroVector;
	}

	const FVector CharacterLocation =
		SoccerAICharacter->GetActorLocation();

	const float CurrentDepth = FVector::DotProduct(
		CharacterLocation - OpponentGoalLocation,
		FieldOutwardDirection
	);

	const float MinimumWaitDepth =
		SoccerFieldDimensions::GoalAreaDepthCm +
		FMath::Max(0.0f, GoalAreaAttackerHoldingWaitOutsideDepth);

	const float DesiredDepth = FMath::Max(
		MinimumWaitDepth,
		CurrentDepth
	);

	const float CurrentLateral = FVector::DotProduct(
		CharacterLocation - OpponentGoalLocation,
		RightDirection
	);

	const int32 SpreadBucket =
		static_cast<int32>(SoccerAICharacter->GetUniqueID() % 3) - 1;

	// Un atacante que ya esta abierto no debe cerrarse hacia el arquero
	// solo porque este aseguro la pelota. Conservamos casi todo el ancho
	// disponible del campo y solamente separamos a los jugadores cercanos.
	const float MaxLateral = FMath::Max(
		SoccerFieldDimensions::GoalAreaHalfWidthCm,
		SoccerFieldDimensions::HalfPitchWidthCm - 100.0f
	);

	const float DesiredLateral = FMath::Clamp(
		CurrentLateral +
		static_cast<float>(SpreadBucket) *
		FMath::Max(0.0f, GoalAreaAttackerHoldingLateralSpread),
		-MaxLateral,
		MaxLateral
	);

	FVector DesiredLocation =
		OpponentGoalLocation +
		FieldOutwardDirection * DesiredDepth +
		RightDirection * DesiredLateral;

	FVector AwayFromGoalkeeper =
		DesiredLocation - Goalkeeper->GetActorLocation();
	AwayFromGoalkeeper.Z = 0.0f;

	const float MinimumGoalkeeperDistance = FMath::Max(
		50.0f,
		GoalAreaAttackerHoldingMinGoalkeeperDistance
	);

	if (AwayFromGoalkeeper.Size() < MinimumGoalkeeperDistance)
	{
		if (!AwayFromGoalkeeper.Normalize())
		{
			AwayFromGoalkeeper = FieldOutwardDirection;
		}

		DesiredLocation =
			Goalkeeper->GetActorLocation() +
			AwayFromGoalkeeper * MinimumGoalkeeperDistance;
	}

	DesiredLocation.Z = CharacterLocation.Z;
	return ProjectLocationToNavigation(
		DesiredLocation,
		SoccerAICharacter
	);
}

FVector ASoccerMatchManager::BuildGoalAreaAttackerSideApproachLocation(
	const ASoccerAICharacter* SoccerAICharacter,
	const ASoccerAICharacter* Goalkeeper,
	const FVector& BallLocation,
	const FVector& OpponentGoalLocation,
	const FVector& FieldOutwardDirection,
	const FVector& RightDirection
) const
{
	if (!IsValid(SoccerAICharacter) || !IsValid(Goalkeeper))
	{
		return FVector::ZeroVector;
	}

	FVector CorridorDirection =
		BallLocation - Goalkeeper->GetActorLocation();
	CorridorDirection.Z = 0.0f;

	if (!CorridorDirection.Normalize())
	{
		CorridorDirection = FieldOutwardDirection;
	}

	FVector CorridorNormal(
		-CorridorDirection.Y,
		CorridorDirection.X,
		0.0f
	);
	CorridorNormal = CorridorNormal.GetSafeNormal();

	float SideDot = FVector::DotProduct(
		SoccerAICharacter->GetActorLocation() -
		Goalkeeper->GetActorLocation(),
		CorridorNormal
	);

	float SideSign = SideDot >= 0.0f ? 1.0f : -1.0f;

	if (FMath::Abs(SideDot) < 25.0f)
	{
		SideSign = SoccerAICharacter->GetUniqueID() % 2 == 0
			? 1.0f
			: -1.0f;
	}

	FVector DesiredLocation =
		BallLocation +
		CorridorNormal * SideSign *
		FMath::Max(30.0f, GoalAreaAttackerApproachLateralOffset) +
		FieldOutwardDirection *
		FMath::Max(0.0f, GoalAreaAttackerApproachFieldOffset);

	const float MaxDepth =
		SoccerFieldDimensions::GoalAreaDepthCm +
		FMath::Max(
			GoalAreaAttackerRespectActivationMargin + 180.0f,
			GoalAreaAttackerApproachFieldOffset + 120.0f
		);

	const float DesiredDepth = FMath::Clamp(
		FVector::DotProduct(
			DesiredLocation - OpponentGoalLocation,
			FieldOutwardDirection
		),
		35.0f,
		MaxDepth
	);

	const float MaxLateral =
		SoccerFieldDimensions::GoalAreaHalfWidthCm +
		FMath::Max(0.0f, GoalAreaAttackerMaxLateralBeyondArea);

	const float DesiredLateral = FMath::Clamp(
		FVector::DotProduct(
			DesiredLocation - OpponentGoalLocation,
			RightDirection
		),
		-MaxLateral,
		MaxLateral
	);

	DesiredLocation =
		OpponentGoalLocation +
		FieldOutwardDirection * DesiredDepth +
		RightDirection * DesiredLateral;

	FVector AwayFromGoalkeeper =
		DesiredLocation - Goalkeeper->GetActorLocation();
	AwayFromGoalkeeper.Z = 0.0f;

	const float MinimumGoalkeeperDistance = FMath::Max(
		40.0f,
		GoalAreaAttackerMinDistanceFromGoalkeeper
	);

	if (AwayFromGoalkeeper.Size() < MinimumGoalkeeperDistance)
	{
		if (!AwayFromGoalkeeper.Normalize())
		{
			AwayFromGoalkeeper = CorridorNormal * SideSign;
		}

		DesiredLocation =
			Goalkeeper->GetActorLocation() +
			AwayFromGoalkeeper * MinimumGoalkeeperDistance;
	}

	DesiredLocation.Z = SoccerAICharacter->GetActorLocation().Z;
	return ProjectLocationToNavigation(
		DesiredLocation,
		SoccerAICharacter
	);
}

FVector ASoccerMatchManager::MoveAttackLocationOutsideGoalkeeperCorridor(
	const ASoccerAICharacter* SoccerAICharacter,
	const ASoccerAICharacter* Goalkeeper,
	const FVector& BallLocation,
	const FVector& OpponentGoalLocation,
	const FVector& FieldOutwardDirection,
	const FVector& RightDirection,
	const FVector& DesiredLocation
) const
{
	if (!IsValid(SoccerAICharacter) || !IsValid(Goalkeeper))
	{
		return DesiredLocation;
	}

	const FVector CharacterLocation =
		SoccerAICharacter->GetActorLocation();
	const FVector GoalkeeperLocation =
		Goalkeeper->GetActorLocation();

	const float CorridorHalfWidth = FMath::Max(
		30.0f,
		GoalAreaAttackerCorridorHalfWidth
	);

	const bool bCharacterInsideCorridor =
		IsLocationInsideGoalkeeperMobilityCorridor2D(
			CharacterLocation,
			GoalkeeperLocation,
			BallLocation,
			CorridorHalfWidth
		);

	const bool bDesiredInsideCorridor =
		IsLocationInsideGoalkeeperMobilityCorridor2D(
			DesiredLocation,
			GoalkeeperLocation,
			BallLocation,
			CorridorHalfWidth
		);

	const float MinimumGoalkeeperDistance = FMath::Max(
		40.0f,
		GoalAreaAttackerMinDistanceFromGoalkeeper
	);

	const bool bCharacterTooClose =
		FVector::Dist2D(CharacterLocation, GoalkeeperLocation) <
		MinimumGoalkeeperDistance;

	const bool bDesiredTooClose =
		FVector::Dist2D(DesiredLocation, GoalkeeperLocation) <
		MinimumGoalkeeperDistance;

	if (
		!bCharacterInsideCorridor &&
		!bDesiredInsideCorridor &&
		!bCharacterTooClose &&
		!bDesiredTooClose
		)
	{
		return DesiredLocation;
	}

	FVector CorridorDirection = BallLocation - GoalkeeperLocation;
	CorridorDirection.Z = 0.0f;

	if (!CorridorDirection.Normalize())
	{
		CorridorDirection = FieldOutwardDirection;
	}

	FVector CorridorNormal(
		-CorridorDirection.Y,
		CorridorDirection.X,
		0.0f
	);
	CorridorNormal = CorridorNormal.GetSafeNormal();

	const FVector ReferenceLocation =
		bCharacterInsideCorridor || bCharacterTooClose
		? CharacterLocation
		: DesiredLocation;

	const float ReferenceSideDot = FVector::DotProduct(
		ReferenceLocation - GoalkeeperLocation,
		CorridorNormal
	);

	float PreferredSideSign =
		ReferenceSideDot >= 0.0f ? 1.0f : -1.0f;

	if (FMath::Abs(ReferenceSideDot) < 20.0f)
	{
		PreferredSideSign =
			SoccerAICharacter->GetUniqueID() % 2 == 0
			? 1.0f
			: -1.0f;
	}

	const float RequiredOffset =
		CorridorHalfWidth +
		FMath::Max(0.0f, GoalAreaAttackerCorridorClearance);

	FVector CandidateA =
		DesiredLocation + CorridorNormal * RequiredOffset;
	FVector CandidateB =
		DesiredLocation - CorridorNormal * RequiredOffset;

	const float MaxDepth =
		SoccerFieldDimensions::GoalAreaDepthCm +
		FMath::Max(
			GoalAreaAttackerRespectActivationMargin + 180.0f,
			220.0f
		);

	const float MaxLateral =
		SoccerFieldDimensions::GoalAreaHalfWidthCm +
		FMath::Max(0.0f, GoalAreaAttackerMaxLateralBeyondArea);

	auto ClampCandidate = [&](FVector Candidate)
	{
		const float Depth = FMath::Clamp(
			FVector::DotProduct(
				Candidate - OpponentGoalLocation,
				FieldOutwardDirection
			),
			35.0f,
			MaxDepth
		);

		const float Lateral = FMath::Clamp(
			FVector::DotProduct(
				Candidate - OpponentGoalLocation,
				RightDirection
			),
			-MaxLateral,
			MaxLateral
		);

		Candidate =
			OpponentGoalLocation +
			FieldOutwardDirection * Depth +
			RightDirection * Lateral;

		FVector AwayFromGoalkeeper = Candidate - GoalkeeperLocation;
		AwayFromGoalkeeper.Z = 0.0f;

		if (AwayFromGoalkeeper.Size() < MinimumGoalkeeperDistance)
		{
			if (!AwayFromGoalkeeper.Normalize())
			{
				AwayFromGoalkeeper = FieldOutwardDirection;
			}

			Candidate =
				GoalkeeperLocation +
				AwayFromGoalkeeper * MinimumGoalkeeperDistance;
		}

		Candidate.Z = CharacterLocation.Z;
		return Candidate;
	};

	CandidateA = ClampCandidate(CandidateA);
	CandidateB = ClampCandidate(CandidateB);

	float ScoreA = FVector::Dist2D(CandidateA, DesiredLocation);
	float ScoreB = FVector::Dist2D(CandidateB, DesiredLocation);

	const float CandidateASide = FVector::DotProduct(
		CandidateA - GoalkeeperLocation,
		CorridorNormal
	);
	const float CandidateBSide = FVector::DotProduct(
		CandidateB - GoalkeeperLocation,
		CorridorNormal
	);

	if (CandidateASide * PreferredSideSign < 0.0f)
	{
		ScoreA += 90.0f;
	}

	if (CandidateBSide * PreferredSideSign < 0.0f)
	{
		ScoreB += 90.0f;
	}

	if (
		IsLocationInsideGoalkeeperMobilityCorridor2D(
			CandidateA,
			GoalkeeperLocation,
			BallLocation,
			CorridorHalfWidth
		)
		)
	{
		ScoreA += 100000.0f;
	}

	if (
		IsLocationInsideGoalkeeperMobilityCorridor2D(
			CandidateB,
			GoalkeeperLocation,
			BallLocation,
			CorridorHalfWidth
		)
		)
	{
		ScoreB += 100000.0f;
	}

	return ProjectLocationToNavigation(
		ScoreA <= ScoreB ? CandidateA : CandidateB,
		SoccerAICharacter
	);
}

FVector ASoccerMatchManager::AdjustAttackMoveLocationForGoalAreaRespect(
	const ASoccerAICharacter* SoccerAICharacter,
	const FVector& DesiredLocation
) const
{
	ASoccerAICharacter* Goalkeeper = nullptr;
	FVector BallLocation = FVector::ZeroVector;
	FVector OpponentGoalLocation = FVector::ZeroVector;
	FVector FieldOutwardDirection = FVector::ZeroVector;
	FVector RightDirection = FVector::ZeroVector;
	bool bGoalkeeperHoldingBall = false;
	bool bGoalkeeperActionActive = false;

	if (
		!TryBuildGoalAreaAttackerRespectContext(
			SoccerAICharacter,
			Goalkeeper,
			BallLocation,
			OpponentGoalLocation,
			FieldOutwardDirection,
			RightDirection,
			bGoalkeeperHoldingBall,
			bGoalkeeperActionActive
		) ||
		bGoalkeeperHoldingBall ||
		!bGoalkeeperActionActive ||
		!IsTeamCurrentlyAttacking(SoccerAICharacter->GetTeam())
		)
	{
		return DesiredLocation;
	}

	return MoveAttackLocationOutsideGoalkeeperCorridor(
		SoccerAICharacter,
		Goalkeeper,
		BallLocation,
		OpponentGoalLocation,
		FieldOutwardDirection,
		RightDirection,
		DesiredLocation
	);
}

FVector ASoccerMatchManager::BuildDefendProtectGoalLaneLocation(
	const ASoccerAICharacter* SoccerAICharacter, bool bProjectToNav
) const
{
	if (SoccerAICharacter == nullptr)
	{
		return FVector::ZeroVector;
	}

	const ESoccerTeam Team =
		SoccerAICharacter->GetTeam();

	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(Team);

	const FVector OpponentGoalLocation =
		GetOpponentGoalReferenceLocation(Team);

	FVector TeamAttackDirection =
		OpponentGoalLocation - OwnGoalLocation;

	TeamAttackDirection.Z = 0.0f;

	const float FieldLength =
		TeamAttackDirection.Size();

	if (FieldLength <= 1.0f)
	{
		return BuildDynamicTeamShapeLocation(
			Team,
			SoccerAICharacter
		);
	}

	TeamAttackDirection =
		TeamAttackDirection / FieldLength;

	const FVector RightDirection =
		GetFieldRightDirectionForTeam(Team);

	if (RightDirection.IsNearlyZero())
	{
		return BuildDynamicTeamShapeLocation(
			Team,
			SoccerAICharacter
		);
	}

	const FVector ThreatLocation =
		GetCurrentDefensiveThreatLocation(Team);

	if (ThreatLocation.IsNearlyZero())
	{
		return BuildDynamicTeamShapeLocation(
			Team,
			SoccerAICharacter
		);
	}

	FVector DirectionFromGoalToThreat =
		ThreatLocation - OwnGoalLocation;

	DirectionFromGoalToThreat.Z = 0.0f;

	const float DistanceFromGoalToThreat =
		DirectionFromGoalToThreat.Size();

	if (DistanceFromGoalToThreat <= 1.0f)
	{
		return BuildDynamicTeamShapeLocation(
			Team,
			SoccerAICharacter
		);
	}

	DirectionFromGoalToThreat =
		DirectionFromGoalToThreat / DistanceFromGoalToThreat;

	const float ThreatDepthAlpha =
		GetAttackDepthAlphaForLocation(
			ThreatLocation,
			Team
		);

	const float DesiredBlockDistanceFromGoal =
		FMath::Lerp(
			DefensiveGoalLaneBlockDistanceNearGoal,
			DefensiveGoalLaneBlockDistanceMidfield,
			ThreatDepthAlpha
		);

	float ClampedBlockDistanceFromGoal =
		FMath::Clamp(
			DesiredBlockDistanceFromGoal,
			DefensiveProtectGoalLaneMinDistanceFromGoal,
			DefensiveProtectGoalLaneMaxDistanceFromGoal
		);

	// Si la amenaza está demasiado cerca, el bloqueador no puede quedar
	// detrás de la pelota ni pasarse del portador.
	ClampedBlockDistanceFromGoal =
		FMath::Min(
			ClampedBlockDistanceFromGoal,
			DistanceFromGoalToThreat * 0.72f
		);

	FVector DesiredLocation =
		OwnGoalLocation +
		DirectionFromGoalToThreat * ClampedBlockDistanceFromGoal;

	// Pequeño corrimiento lateral hacia el lado de la pelota.
	// No rompe la línea principal, pero evita que quede demasiado rígido.
	const float ThreatLateralOffset =
		GetFieldLateralOffsetForTeam(
			ThreatLocation,
			Team
		);

	DesiredLocation +=
		RightDirection *
		ThreatLateralOffset *
		DefensiveGoalLaneBallSideLateralInfluence;

	const float DesiredDepth =
		FVector::DotProduct(
			DesiredLocation - OwnGoalLocation,
			TeamAttackDirection
		);

	const float DesiredLateral =
		FVector::DotProduct(
			DesiredLocation - OwnGoalLocation,
			RightDirection
		);

	const float ClampedDepth =
		FMath::Clamp(
			DesiredDepth,
			220.0f,
			FieldLength * 0.62f
		);

	const float ScaledShapeMaxLateralOffset =
		FMath::Min(
			SoccerFieldDimensions::ScaleAuthoredLateralDistance(
				AttackShapeMaxLateralOffset
			),
			FMath::Max(0.0f, SoccerFieldDimensions::HalfPitchWidthCm - 120.0f)
		);

	const float ClampedLateral =
		FMath::Clamp(
			DesiredLateral,
			-ScaledShapeMaxLateralOffset,
			ScaledShapeMaxLateralOffset
		);

	DesiredLocation =
		OwnGoalLocation +
		TeamAttackDirection * ClampedDepth +
		RightDirection * ClampedLateral;

	DesiredLocation.Z =
		SoccerAICharacter->GetActorLocation().Z;

	return bProjectToNav ? ProjectLocationToNavigation(DesiredLocation, SoccerAICharacter) : DesiredLocation;
}

FVector ASoccerMatchManager::BuildDefendCoverCenterLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (SoccerAICharacter == nullptr)
	{
		return FVector::ZeroVector;
	}

	const ESoccerTeam Team =
		SoccerAICharacter->GetTeam();

	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(Team);

	const FVector OpponentGoalLocation =
		GetOpponentGoalReferenceLocation(Team);

	FVector AttackDirection =
		OpponentGoalLocation - OwnGoalLocation;

	AttackDirection.Z = 0.0f;

	const float FieldLength =
		AttackDirection.Size();

	if (FieldLength <= 1.0f)
	{
		return BuildDynamicTeamShapeLocation(
			Team,
			SoccerAICharacter
		);
	}

	AttackDirection =
		AttackDirection / FieldLength;

	const FVector RightDirection =
		GetFieldRightDirectionForTeam(Team);

	if (RightDirection.IsNearlyZero())
	{
		return BuildDynamicTeamShapeLocation(
			Team,
			SoccerAICharacter
		);
	}

	const FVector BallLocation =
		IsValid(SoccerBall)
		? SoccerBall->GetActorLocation()
		: SoccerAICharacter->GetActorLocation();

	const float BallDepth =
		FVector::DotProduct(
			BallLocation - OwnGoalLocation,
			AttackDirection
		);

	const float BallDepthAlpha =
		FMath::Clamp(
			BallDepth / FieldLength,
			0.0f,
			1.0f
		);

	const float DesiredDepthAlpha =
		FMath::Lerp(
			DefensiveCoverCenterNearGoalDepthAlpha,
			DefensiveCoverCenterMidfieldDepthAlpha,
			BallDepthAlpha
		);

	const float BallLateralOffset =
		GetFieldLateralOffsetForTeam(
			BallLocation,
			Team
		);

	const float ScaledDefensiveCoverCenterMaxLateralOffset =
		SoccerFieldDimensions::ScaleAuthoredLateralDistance(
			DefensiveCoverCenterMaxLateralOffset
		);

	const float DesiredLateralOffset =
		FMath::Clamp(
			BallLateralOffset * DefensiveCoverCenterBallSideShiftAlpha,
			-ScaledDefensiveCoverCenterMaxLateralOffset,
			ScaledDefensiveCoverCenterMaxLateralOffset
		);

	FVector DesiredLocation =
		OwnGoalLocation +
		AttackDirection * DesiredDepthAlpha * FieldLength +
		RightDirection * DesiredLateralOffset;

	DesiredLocation.Z =
		SoccerAICharacter->GetActorLocation().Z;

	return ProjectLocationToNavigation(
		DesiredLocation,
		SoccerAICharacter
	);
}

FVector ASoccerMatchManager::AdjustCollectiveCenterCoverLocationIC51(
    const ASoccerAICharacter* Cover, const FVector& BaseLocation) const
{
    // No change to the role selector, pressure, lane protector, marking or
    // emergency/goal-area targets. Only refine the reserved central cover.
    if (!bEnableCollectiveCoverSpacingIC51 || !IsValid(Cover) || BaseLocation.ContainsNaN() ||
        BaseLocation.IsNearlyZero() || IsCharacterInVisualSubstitution(Cover)) return BaseLocation;
    const ESoccerTeam Team = Cover->GetTeam();
    const bool bPlayer = Team == ESoccerTeam::PlayerTeam;
    const ASoccerAICharacter* Pressure = bPlayer ? PlayerTeamPressureAI : OpponentTeamPressureAI;
    const ASoccerAICharacter* Lane = bPlayer ? PlayerTeamSupportAI : OpponentTeamSupportAI;
    if (Cover != (bPlayer ? PlayerTeamCoverAI : OpponentTeamCoverAI) ||
        !IsValid(Pressure) || !IsValid(Lane) || Cover == Pressure || Cover == Lane || Pressure == Lane ||
        Lane->GetTeam() != Team || Pressure->GetTeam() != Team ||
        Lane->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper || Cover->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
        Pressure->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
        IsCharacterInVisualSubstitution(Lane)) return BaseLocation;
    FVector Threat;
    if (!TryBuildCollectiveDefenseContextIC5(Team, Pressure, Threat)) return BaseLocation;
    // The shared context already checks goalkeeper authority for this team.
    // Do not override explicit hold/mark instructions, even if reserved.
    FSoccerSlotTacticalInstruction Instruction;
    if (TryGetOpenPlayIndividualInstructionForCharacter(Cover, Instruction) &&
        (Instruction.DefensiveInstruction == ESoccerIndividualDefensiveInstruction::HoldPosition ||
         Instruction.DefensiveInstruction == ESoccerIndividualDefensiveInstruction::MarkTightly)) return BaseLocation;
    if (IsValid(GetExplicitIndividualMarkingTarget(Cover)) || IsValid(GetCollectiveManMarkingTarget(Cover))) return BaseLocation;
    const UWorld* World = GetWorld();
    const UCharacterMovementComponent* Movement = Cover->GetCharacterMovement();
    if (!World || !Movement || Movement->GetMaxSpeed() <= 1.0f || Movement->MaxAcceleration <= 1.0f) return BaseLocation;
    const FVector Goal = GetOwnGoalReferenceLocation(Team);
    FVector Attack = GetOpponentGoalReferenceLocation(Team) - Goal;
    Attack.Z = 0.0f;
    const float FieldLength = Attack.Size();
    const FVector Right = GetFieldRightDirectionForTeam(Team);
    if (FieldLength <= 1.0f || Right.IsNearlyZero()) return BaseLocation;
    Attack /= FieldLength;
    const float LS = FMath::Max(KINDA_SMALL_NUMBER, SoccerFieldDimensions::GetAuthoredLengthScale());
    const float WS = FMath::Max(KINDA_SMALL_NUMBER, SoccerFieldDimensions::GetAuthoredWidthScale());
    using namespace SoccerCollectiveShared;
    const auto Point = [&](const FVector& P) { const FVector D = P - Goal; return FPointIC3(FVector::DotProduct(D, Attack)/LS, FVector::DotProduct(D, Right)/WS); };
    const auto Velocity = [&](const FVector& V) { return FPointIC3(FVector::DotProduct(V, Attack)/LS, FVector::DotProduct(V, Right)/WS); };
    FCoverSpaceIC51 Space;
    Space.Base = Point(BaseLocation);
    Space.Separation = FMath::Clamp(CollectiveCoverSeparationIC51, 300.0f, 1000.0f);
    Space.Reach = FMath::Clamp(CollectiveCoverMaxLateralShiftIC51, 0.0f, 400.0f);
    const float MaxLateral = FMath::Min(FMath::Max(0.0f, DefensiveCoverCenterMaxLateralOffset),
        FMath::Max(0.0f, SoccerFieldDimensions::HalfPitchWidthCm - 120.0f)/WS);
    const FPointIC3 ThreatPoint = Point(Threat);
    if (Space.Reach < 60.0f || Space.Base.X < 0.0f || Space.Base.X > ThreatPoint.X ||
        FMath::Abs(Space.Base.Y) > MaxLateral + 1.0f) return BaseLocation;
    const bool bLog = bLogCollectiveAI5 && !bCollectiveDefenseFinalIC5;
    const double Start = bLog ? FPlatformTime::Seconds() : 0.0;
    auto& Stats = bPlayer ? PlayerCollectiveDefenseIC5 : OpponentCollectiveDefenseIC5;
    const auto Finish = [&]()
    {
        if (!bLog) return;
        const double Ms = (FPlatformTime::Seconds() - Start)*1000.0;
        Stats.SpatialMs += Ms; Stats.SpatialMaxMs = FMath::Max(Stats.SpatialMaxMs, Ms);
    };
    if (bLog) { ++Stats.SpatialSearches; bCollectiveDefenseDirtyIC5 = true; }
    Space.Pressure = Point(Pressure->GetActorLocation());
    Space.PressureFuture = PredictCoverPressureIC51(Space.Pressure, Velocity(Pressure->GetVelocity()), ThreatPoint, Space.Vacancy);
    // Only compensate a departure close to the existing central responsibility,
    // not a presser far upfield or wide on the flank.
    if (Space.Pressure.X > ThreatPoint.X || (Space.Pressure - Space.Base).Size() > 1000.0f) Space.Vacancy = 0.0f;
    // Reuse the goal-lane anchor. Avoid extra navigation work if even the
    // full projection extent cannot bring its target close to central cover.
    const FVector RawLane = BuildDefendProtectGoalLaneLocation(Lane, false);
    const float ProjectionMargin = 1.415f*FMath::Max(0.0f, NavigationProjectionExtent)/FMath::Min(LS, WS);
    if (RawLane.ContainsNaN() || RawLane.IsNearlyZero())
    { if (bLog) ++Stats.SpatialNoNeed; Finish(); return BaseLocation; }
    if ((Space.Base - Point(RawLane)).Size() >= Space.Separation + ProjectionMargin &&
        (Space.Base - Space.PressureFuture).Size() >= Space.Separation && Space.Vacancy <= 0.0f)
    { if (bLog) ++Stats.SpatialNoNeed; Finish(); return BaseLocation; }
    const FVector LaneLocation = ProjectLocationToNavigation(RawLane, Lane);
    if (LaneLocation.ContainsNaN() || LaneLocation.IsNearlyZero())
    { if (bLog) ++Stats.SpatialNoNeed; Finish(); return BaseLocation; }
    Space.Lane = Point(LaneLocation);
    Space.LaneCurrent = Point(Lane->GetActorLocation());
    const float OldLaneGap = (Space.Base - Space.Lane).Size();
    const float OldPressureGap = (Space.Base - Space.PressureFuture).Size();
    if (OldLaneGap >= Space.Separation && OldPressureGap >= Space.Separation && Space.Vacancy <= 0.0f)
    { if (bLog) ++Stats.SpatialNoNeed; Finish(); return BaseLocation; }
    if (Cover->HasPlayerProfile()) Space.Reading = 0.55f*UnitIC3(Cover->GetPlayerProfileDefensivePositioningAlpha()) +
        0.25f*UnitIC3(Cover->GetPlayerProfileAnticipationAlpha()) + 0.20f*UnitIC3(Cover->GetPlayerProfileDecisionMakingAlpha());
    const FVector Current = Cover->GetActorLocation(), CurrentVelocity = Cover->GetVelocity();
    const auto Arrival = [&](const FVector& Target)
    {
        FVector Delta = Target - Current; Delta.Z = 0.0f;
        const float Distance = Delta.Size();
        return ReleaseArrivalSecondsIC43(Distance, FVector::DotProduct(CurrentVelocity, Delta/FMath::Max(1.0f, Distance)),
            Movement->GetMaxSpeed(), Movement->MaxAcceleration);
    };
    Space.BaseArrival = Arrival(BaseLocation);
    FVector Best = BaseLocation;
    float BestGain = 0.025f;
    // Four deterministic probes, at most one candidate navigation projection.
    // Relative offsets remain bounded by both the central role and field width.
    const float Fractions[] = {-1.0f, -0.5f, 0.5f, 1.0f};
    float PreviousY = -TNumericLimits<float>::Max();
    for (float Fraction : Fractions)
    {
        const float Y = FMath::Clamp(Space.Base.Y + Fraction*Space.Reach, -MaxLateral, MaxLateral);
        if (FMath::Abs(Y - Space.Base.Y) < 60.0f || FMath::Abs(Y - PreviousY) < 1.0f) continue;
        PreviousY = Y;
        const FVector Target = BaseLocation + Right*((Y-Space.Base.Y)*WS);
        const auto Value = EvaluateCoverSpaceIC51(Space, Point(Target), Arrival(Target));
        if (bLog) { ++Stats.SpatialCandidates; if (!Value.bSafe) ++Stats.SpatialUnsafe; else if (Value.bLate) ++Stats.SpatialLate; }
        if (Value.bSafe && !Value.bLate && Value.Gain > BestGain) { Best = Target; BestGain = Value.Gain; }
    }
    if (Best.Equals(BaseLocation, 1.0f))
    { if (bLog) ++Stats.SpatialNoGain; Finish(); return BaseLocation; }
    UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    FNavLocation Projected;
    if (!Nav || !Nav->ProjectPointToNavigation(Best, Projected, FVector(NavigationProjectionExtent, NavigationProjectionExtent, NavigationProjectionExtent)))
    { if (bLog) ++Stats.SpatialNavRejected; Finish(); return BaseLocation; }
    FVector Result = Projected.Location; Result.Z = Current.Z;
    if (Result.ContainsNaN())
    { if (bLog) ++Stats.SpatialNavRejected; Finish(); return BaseLocation; }
    const FPointIC3 Effective = Point(Result);
    const float Shift = (Effective - Space.Base).Size(), Seconds = Arrival(Result);
    const auto Value = EvaluateCoverSpaceIC51(Space, Effective, Seconds);
    if (Effective.X < 0.0f || Effective.X > ThreatPoint.X || FMath::Abs(Effective.Y) > MaxLateral + 1.0f ||
        Shift < 60.0f || !Value.bSafe || Value.bLate || Value.Gain <= 0.025f)
    { if (bLog) ++Stats.SpatialNavRejected; Finish(); return BaseLocation; }
    // The already-reserved presser preserves normal human priority; recheck
    // a live claim only for a proposed change, not for every target request.
    if (ShouldAIYieldBallRecoveryToHuman(Team, Pressure))
    { if (bLog) ++Stats.SpatialHumanClaim; Finish(); return BaseLocation; }
    // Avoid creating immediate crowding with another teammate who is not one
    // of the two coordinated roles. Only check the single projected winner.
    for (TActorIterator<ASoccerCharacterBase> It(GetWorld()); It; ++It)
    {
        const ASoccerCharacterBase* Mate = *It;
        if (!IsValid(Mate) || Mate == Cover || Mate == Pressure || Mate == Lane || Mate->GetTeam() != Team) continue;
        const FPointIC3 MatePoint = Point(Mate->GetActorLocation());
        if ((Effective - MatePoint).Size() + 1.0f < FMath::Min(300.0f, (Space.Base - MatePoint).Size()))
        { if (bLog) ++Stats.SpatialCrowded; Finish(); return BaseLocation; }
    }
    if (bLog)
    {
        ++Stats.SpatialChanged; Stats.SpatialLaneDelta += Value.LaneGap - OldLaneGap;
        Stats.SpatialPressureDelta += Value.PressureGap - OldPressureGap; Stats.SpatialVacancyGain += Value.VacancyGain;
        Stats.SpatialArrivalDelta += Seconds - Space.BaseArrival; Stats.SpatialShift += Shift; Stats.SpatialGain += Value.Gain;
    }
    Finish();
    if (bLog && World->GetTimeSeconds() - Stats.LastSpatialLog >= 0.75f)
    {
        Stats.LastSpatialLog = World->GetTimeSeconds();
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.1] TARGET time=%.3f team=%d part=1/5 cover=%s"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, *Cover->GetName());
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.1] TARGET time=%.3f team=%d part=2/5 lane=%s"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, *Lane->GetName());
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.1] TARGET time=%.3f team=%d part=3/5 pressure=%s shift=%.1f"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, *Pressure->GetName(), Shift);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.1] TARGET time=%.3f team=%d part=4/5 laneGap=%.1f->%.1f pressureGap=%.1f->%.1f"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, OldLaneGap, Value.LaneGap, OldPressureGap, Value.PressureGap);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.1] TARGET time=%.3f team=%d part=5/5 arrival=%.3f->%.3f vacancy=%.4f gain=%.4f"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Space.BaseArrival, Seconds, Value.VacancyGain, Value.Gain);
    }
    return Result;
}

FVector ASoccerMatchManager::AdjustCollectivePassLaneLocationIC53(
    const ASoccerAICharacter* Cover, const FVector& AnchorLocation, const FVector& BaseLocation) const
{
    // The reserved central cover is the only player whose target can change.
    // The IC5.1 output is the reference, not a competing second assignment.
    if (!bEnableCollectivePassLaneScreenIC53 || !IsValid(Cover) ||
        AnchorLocation.ContainsNaN() || BaseLocation.ContainsNaN() || AnchorLocation.IsNearlyZero() ||
        BaseLocation.IsNearlyZero() || IsCharacterInVisualSubstitution(Cover)) return BaseLocation;
    const ESoccerTeam Team = Cover->GetTeam();
    const bool bPlayer = Team == ESoccerTeam::PlayerTeam;
    const ASoccerAICharacter* Pressure = bPlayer ? PlayerTeamPressureAI : OpponentTeamPressureAI;
    const ASoccerAICharacter* Lane = bPlayer ? PlayerTeamSupportAI : OpponentTeamSupportAI;
    if (Cover != (bPlayer ? PlayerTeamCoverAI : OpponentTeamCoverAI) ||
        !IsValid(Pressure) || !IsValid(Lane) || Cover == Pressure || Cover == Lane || Pressure == Lane ||
        Lane->GetTeam() != Team || Pressure->GetTeam() != Team || IsCharacterInVisualSubstitution(Lane) ||
        Cover->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper || Lane->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
        Pressure->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper) return BaseLocation;
    FVector Threat;
    if (!TryBuildCollectiveDefenseContextIC5(Team, Pressure, Threat)) return BaseLocation;
    FSoccerSlotTacticalInstruction Instruction;
    if (TryGetOpenPlayIndividualInstructionForCharacter(Cover, Instruction) &&
        (Instruction.DefensiveInstruction == ESoccerIndividualDefensiveInstruction::HoldPosition ||
         Instruction.DefensiveInstruction == ESoccerIndividualDefensiveInstruction::MarkTightly ||
         !Instruction.MarkingTargetSlotId.IsNone())) return BaseLocation;
    if (IsValid(GetExplicitIndividualMarkingTarget(Cover)) || IsValid(GetCollectiveManMarkingTarget(Cover))) return BaseLocation;
    UWorld* World = GetWorld();
    const UCharacterMovementComponent* Movement = Cover->GetCharacterMovement();
    if (!World || !Movement || Movement->GetMaxSpeed() <= 1.0f || Movement->MaxAcceleration <= 1.0f) return BaseLocation;
    const FVector Goal = GetOwnGoalReferenceLocation(Team);
    const FVector OtherGoal = GetOpponentGoalReferenceLocation(Team);
    FVector Attack = OtherGoal - Goal; Attack.Z = 0.0f;
    const float FieldLength = Attack.Size();
    const FVector Right = GetFieldRightDirectionForTeam(Team);
    if (FieldLength <= 1.0f || Right.IsNearlyZero()) return BaseLocation;
    Attack /= FieldLength;
    const float LS = FMath::Max(KINDA_SMALL_NUMBER, SoccerFieldDimensions::GetAuthoredLengthScale());
    const float WS = FMath::Max(KINDA_SMALL_NUMBER, SoccerFieldDimensions::GetAuthoredWidthScale());
    const float Depth = FieldLength/LS;
    const float HalfWidth = SoccerFieldDimensions::HalfPitchWidthCm/WS;
    const float Reach = FMath::Clamp(CollectivePassLaneMaxShiftIC53, 0.0f, 400.0f);
    const float Radius = FMath::Clamp(CollectivePassLaneRadiusIC53, 150.0f, 500.0f);
    const float MinGain = FMath::Clamp(CollectivePassLaneMinGainIC53, 0.0f, 1.0f);
    const float MaxLateral = FMath::Min(FMath::Max(0.0f, DefensiveCoverCenterMaxLateralOffset),
        FMath::Max(0.0f, SoccerFieldDimensions::HalfPitchWidthCm-120.0f)/WS);
    using namespace SoccerCollectiveShared;
    const auto Point = [&](const FVector& P) { const FVector D = P-Goal; return FPointIC3(FVector::DotProduct(D, Attack)/LS, FVector::DotProduct(D, Right)/WS); };
    const auto Velocity = [&](const FVector& V) { return FPointIC3(FVector::DotProduct(V, Attack)/LS, FVector::DotProduct(V, Right)/WS); };
    const auto InField = [&](const FPointIC3& P) { return FMath::IsFinite(P.X) && FMath::IsFinite(P.Y) && P.X >= 0.0f && P.X <= Depth && FMath::Abs(P.Y) <= HalfWidth; };
    const auto Forecast = [&](const ASoccerCharacterBase* P, const FPointIC3& Current)
    {
        const FPointIC3 F = PredictMarkPositionIC52(Current, Velocity(P->GetVelocity()));
        return InField(F) ? F : Current;
    };
    const FPointIC3 Anchor = Point(AnchorLocation), Base = Point(BaseLocation), Source = Point(Threat);
    if (!InField(Source) || !InField(Base) || !InField(Anchor) || Reach < 60.0f ||
        Base.X > Source.X || FMath::Abs(Base.Y) > MaxLateral+1.0f || (Base-Anchor).Size() > Reach+1.0f) return BaseLocation;
    const bool bLog = bLogCollectiveAI5 && !bCollectiveDefenseFinalIC5;
    const double Start = bLog ? FPlatformTime::Seconds() : 0.0;
    auto& Stats = bPlayer ? PlayerCollectiveDefenseIC5 : OpponentCollectiveDefenseIC5;
    const auto Finish = [&]()
    {
        if (!bLog) return;
        const double Ms = (FPlatformTime::Seconds()-Start)*1000.0;
        Stats.PassLaneMs += Ms; Stats.PassLaneMaxMs = FMath::Max(Stats.PassLaneMaxMs, Ms);
    };
    if (bLog) { ++Stats.PassLaneSearches; bCollectiveDefenseDirtyIC5 = true; }
    const ASoccerCharacterBase* Carrier = PossessingCharacter;
    const FPointIC3 FutureSource = Forecast(Carrier, Source);
    struct FScreenMate { FPointIC3 Current, Future; };
    TArray<FScreenMate> Mates;
    TArray<FPassLaneIC53> Lanes;
    TArray<const ASoccerCharacterBase*> Receivers;
    // One snapshot for both the base and every candidate. No hidden opponent
    // pass target, no use of future physics, and no other player's move request.
    const ESoccerTeam AttackingTeam = GetOppositeTeam(Team);
    float DefenderProgress = 0.0f;
    const bool bCheckOffside = bEnableOffsideRule && TryGetOffsideDefenderProgress(AttackingTeam, OtherGoal, -Attack, 0.0f, DefenderProgress);
    const float BallProgress = FVector::DotProduct(SoccerBall->GetActorLocation()-OtherGoal, -Attack);
    for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
    {
        const ASoccerCharacterBase* P = *It;
        if (!IsValid(P) || P == Cover || P == Carrier || P->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper) continue;
        const auto* AI = Cast<const ASoccerAICharacter>(P);
        if (IsValid(AI) && IsCharacterInVisualSubstitution(AI)) continue;
        const FPointIC3 Current = Point(P->GetActorLocation());
        if (!InField(Current)) continue;
        const FPointIC3 Future = Forecast(P, Current);
        if (P->GetTeam() == Team)
        {
            FScreenMate Mate; Mate.Current = Current; Mate.Future = Future; Mates.Add(Mate);
            continue;
        }
        if (P->GetTeam() != AttackingTeam || !CanCharacterBePassReceiverNow(Carrier, P)) continue;
        if (bCheckOffside && IsCharacterInOffsidePositionForCurrentTouch(P, AttackingTeam,
            BallProgress, DefenderProgress, FieldLength*0.5f, OtherGoal, -Attack)) continue;
        FPassLaneIC53 L;
        L.Start = Source; L.End = Current;
        L.Weight = PassLaneWeightIC53(Source, Current, Depth, LS, WS, AttackDecisionMinPassDistance, AttackDecisionMaxPassDistance);
        if (L.Weight <= KINDA_SMALL_NUMBER) continue;
        // A forecast that no longer represents a forward outlet is not used to
        // create a new lane; fall back to the observed segment instead.
        if (PassLaneWeightIC53(FutureSource, Future, Depth, LS, WS, AttackDecisionMinPassDistance, AttackDecisionMaxPassDistance) > KINDA_SMALL_NUMBER)
        { L.FutureStart = FutureSource; L.FutureEnd = Future; }
        else { L.FutureStart = Source; L.FutureEnd = Current; }
        Lanes.Add(L); Receivers.Add(P);
    }
    if (bLog) Stats.PassLaneReceivers += Lanes.Num();
    if (Lanes.Num() == 0)
    { if (bLog) ++Stats.PassLaneNoReceivers; Finish(); return BaseLocation; }
    const float ReceiverRadius = FMath::Clamp(DefensiveDangerousReceiverFreeRadius, 200.0f, 1000.0f);
    for (auto& L : Lanes)
    {
        for (const auto& Mate : Mates)
        {
            L.Other = FMath::Max(L.Other, OtherLaneCoverIC53(L.Start, L.End, Mate.Current, Radius, ReceiverRadius));
            L.FutureOther = FMath::Max(L.FutureOther, OtherLaneCoverIC53(L.FutureStart, L.FutureEnd, Mate.Future, Radius, ReceiverRadius));
        }
    }
    const FVector LaneLocation = BuildDefendProtectGoalLaneLocation(Lane, false);
    if (LaneLocation.ContainsNaN() || LaneLocation.IsNearlyZero())
    { if (bLog) ++Stats.PassLaneNoGain; Finish(); return BaseLocation; }
    const FPointIC3 LaneAnchor = Point(LaneLocation), LaneCurrent = Point(Lane->GetActorLocation());
    const FPointIC3 PressureCurrent = Point(Pressure->GetActorLocation());
    float UnusedVacancy = 0.0f;
    const FPointIC3 PressureFuture = PredictCoverPressureIC51(PressureCurrent, Velocity(Pressure->GetVelocity()), Source, UnusedVacancy);
    const float Separation = FMath::Clamp(CollectiveCoverSeparationIC51, 300.0f, 1000.0f);
    const auto Safe = [&](const FPointIC3& Candidate)
    {
        if (!InField(Candidate) || Candidate.X > Source.X || FMath::Abs(Candidate.Y) > MaxLateral+1.0f ||
            (Candidate-Anchor).Size() > Reach+1.0f || (Candidate-Base).Size() > Reach+1.0f ||
            FMath::Abs(Candidate.X-Anchor.X) > 25.0f || FMath::Abs(Candidate.X-Base.X) > 25.0f ||
            !PreserveCoverGapIC53(Base, Candidate, LaneAnchor, Separation) ||
            !PreserveCoverGapIC53(Base, Candidate, PressureFuture, Separation) ||
            !PreserveCoverGapIC53(Base, Candidate, LaneCurrent, 300.0f) ||
            !PreserveCoverGapIC53(Base, Candidate, PressureCurrent, 300.0f)) return false;
        for (const auto& Mate : Mates)
            if (!PreserveCoverGapIC53(Base, Candidate, Mate.Current, 300.0f) ||
                !PreserveCoverGapIC53(Base, Candidate, Mate.Future, 300.0f)) return false;
        return true;
    };
    float Reading = 0.5f;
    if (Cover->HasPlayerProfile()) Reading = 0.45f*UnitIC3(Cover->GetPlayerProfileDefensivePositioningAlpha()) +
        0.35f*UnitIC3(Cover->GetPlayerProfileAnticipationAlpha()) + 0.20f*UnitIC3(Cover->GetPlayerProfileDecisionMakingAlpha());
    const FVector Current = Cover->GetActorLocation(), CurrentVelocity = Cover->GetVelocity();
    const auto Arrival = [&](const FVector& Target)
    {
        FVector D = Target-Current; D.Z = 0.0f;
        const float Distance = D.Size();
        return ReleaseArrivalSecondsIC43(Distance, FVector::DotProduct(CurrentVelocity, D/FMath::Max(1.0f, Distance)), Movement->GetMaxSpeed(), Movement->MaxAcceleration);
    };
    const float BaseArrival = Arrival(BaseLocation);
    FVector Best = BaseLocation;
    float BestGain = MinGain;
    // All probes are bounded by the ORIGINAL central anchor, never additive
    // to the maximum lateral shift already allowed by IC5.1.
    const float Fractions[] = {-1.0f, -0.5f, 0.0f, 0.5f, 1.0f};
    float PreviousY = -TNumericLimits<float>::Max();
    for (float Fraction : Fractions)
    {
        const float Y = FMath::Clamp(Anchor.Y+Fraction*Reach, -MaxLateral, MaxLateral);
        if (FMath::Abs(Y-Base.Y) < 60.0f || FMath::Abs(Y-PreviousY) < 1.0f) continue;
        PreviousY = Y;
        const FVector Target = BaseLocation+Right*((Y-Base.Y)*WS);
        const FPointIC3 Candidate = Point(Target);
        if (bLog) ++Stats.PassLaneCandidates;
        if (!Safe(Candidate)) { if (bLog) ++Stats.PassLaneUnsafe; continue; }
        const float Seconds = Arrival(Target);
        if (!FMath::IsFinite(Seconds) || !FMath::IsFinite(BaseArrival) || Seconds > 3.0f || Seconds > BaseArrival+0.35f)
        { if (bLog) ++Stats.PassLaneLate; continue; }
        const auto Value = EvaluatePassLanesIC53(Lanes.GetData(), Lanes.Num(), Base, Candidate, Radius, Reading);
        const float Gain = PassLaneGainIC53(Value, Reading, (Candidate-Base).Size(), Reach, Seconds, BaseArrival);
        if (!Value.bSafe || Gain <= MinGain) { if (bLog) ++Stats.PassLaneNoBenefit; continue; }
        if (Gain > BestGain) { Best = Target; BestGain = Gain; }
    }
    if (Best.Equals(BaseLocation, 1.0f))
    { if (bLog) ++Stats.PassLaneNoGain; Finish(); return BaseLocation; }
    UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    FNavLocation Projected;
    if (!Nav || !Nav->ProjectPointToNavigation(Best, Projected, FVector(NavigationProjectionExtent, NavigationProjectionExtent, NavigationProjectionExtent)))
    { if (bLog) ++Stats.PassLaneNavRejected; Finish(); return BaseLocation; }
    FVector Result = Projected.Location; Result.Z = Current.Z;
    const FPointIC3 Effective = Point(Result);
    const float Shift = (Effective-Base).Size(), Seconds = Arrival(Result);
    const auto Value = EvaluatePassLanesIC53(Lanes.GetData(), Lanes.Num(), Base, Effective, Radius, Reading);
    const float Gain = PassLaneGainIC53(Value, Reading, Shift, Reach, Seconds, BaseArrival);
    // Also preserve separation from the existing projected lane target, not
    // just its raw anchor. Extra navigation is only done for the winning probe.
    const FVector EffectiveLane = ProjectLocationToNavigation(LaneLocation, Lane);
    if (Result.ContainsNaN() || EffectiveLane.ContainsNaN() || Shift < 60.0f || !Safe(Effective) ||
        !PreserveCoverGapIC53(Base, Effective, Point(EffectiveLane), Separation) || !Value.bSafe || Gain <= MinGain)
    { if (bLog) ++Stats.PassLaneNavRejected; Finish(); return BaseLocation; }
    if (ShouldAIYieldBallRecoveryToHuman(Team, Pressure))
    { if (bLog) ++Stats.PassLaneHumanClaim; Finish(); return BaseLocation; }
    if (bLog)
    {
        ++Stats.PassLaneChanged; Stats.PassLaneDelta += Value.Delta; Stats.PassLaneCurrentDelta += Value.CurrentDelta;
        Stats.PassLaneFutureDelta += Value.FutureDelta; Stats.PassLaneShift += Shift; Stats.PassLaneArrivalDelta += Seconds-BaseArrival;
        Stats.PassLaneGain += Gain;
    }
    Finish();
    if (bLog && World->GetTimeSeconds()-Stats.LastPassLaneLog >= 0.75f)
    {
        Stats.LastPassLaneLog = World->GetTimeSeconds();
        const ASoccerCharacterBase* Receiver = Receivers.IsValidIndex(Value.BestLane) ? Receivers[Value.BestLane] : nullptr;
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.3] SCREEN time=%.3f team=%d part=1/5 cover=%s"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, *Cover->GetName());
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.3] SCREEN time=%.3f team=%d part=2/5 carrier=%s"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, *Carrier->GetName());
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.3] SCREEN time=%.3f team=%d part=3/5 receiver=%s lanes=%d"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Receiver ? *Receiver->GetName() : TEXT("None"), Lanes.Num());
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.3] SCREEN time=%.3f team=%d part=4/5 shift=%.1f currentDelta=%.4f futureDelta=%.4f"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Shift, Value.CurrentDelta, Value.FutureDelta);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.3] SCREEN time=%.3f team=%d part=5/5 maxLoss=%.4f arrival=%.3f->%.3f gain=%.4f"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Value.MaxLoss, BaseArrival, Seconds, Gain);
    }
    return Result;
}

FVector ASoccerMatchManager::AdjustCollectiveVacatedSpaceIC54(
    const ASoccerAICharacter* Player, const FVector& BaseLocation, FVacancyProbeIC541* Probe) const
{
    // A free compact-shape player can compensate a defensive slot vacated by
    // the actual presser. Never change pressure, marks or IC5.1/5.3 targets.
    if (!bEnableCollectiveVacatedSpaceIC54 || !IsValid(Player) || BaseLocation.ContainsNaN() ||
        BaseLocation.IsNearlyZero()) return BaseLocation;
    const ESoccerTeam Team = Player->GetTeam();
    const bool bPlayer = Team == ESoccerTeam::PlayerTeam;
    const ASoccerAICharacter* Pressure = bPlayer ? PlayerTeamPressureAI : OpponentTeamPressureAI;
    const ASoccerAICharacter* Lane = bPlayer ? PlayerTeamSupportAI : OpponentTeamSupportAI;
    const ASoccerAICharacter* Center = bPlayer ? PlayerTeamCoverAI : OpponentTeamCoverAI;
    const ASoccerAICharacter* Marker = bPlayer ? PlayerTeamDefensiveMarkerAI : OpponentTeamDefensiveMarkerAI;
    const auto Eligible = [&](const ASoccerAICharacter* P)
    {
        if (!IsValid(P) || P->GetTeam() != Team || P == Pressure || P == Lane || P == Center || P == Marker ||
            IsCharacterInVisualSubstitution(P) || (P->GetPlayerRole() != ESoccerPlayerRole::Defender &&
            P->GetPlayerRole() != ESoccerPlayerRole::Midfielder) || IsValid(GetExplicitIndividualMarkingTarget(P)) ||
            IsValid(GetCollectiveManMarkingTarget(P))) return false;
        FSoccerSlotTacticalInstruction Instruction;
        if (TryGetOpenPlayIndividualInstructionForCharacter(P, Instruction) &&
            (!Instruction.MarkingTargetSlotId.IsNone() || (Instruction.DefensiveInstruction != ESoccerIndividualDefensiveInstruction::Balanced &&
             Instruction.DefensiveInstruction != ESoccerIndividualDefensiveInstruction::Cover))) return false;
        const UCharacterMovementComponent* M = P->GetCharacterMovement();
        return M && M->GetMaxSpeed() > 1.0f && M->MaxAcceleration > 1.0f;
    };
    if (!Eligible(Player) || !IsValid(Pressure) || !IsValid(Lane) || !IsValid(Center) ||
        Pressure == Lane || Pressure == Center || Lane == Center || Pressure->GetTeam() != Team ||
        Lane->GetTeam() != Team || Center->GetTeam() != Team || IsCharacterInVisualSubstitution(Lane) ||
        IsCharacterInVisualSubstitution(Center) || Lane->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
        Center->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper || (Pressure->GetPlayerRole() != ESoccerPlayerRole::Defender &&
        Pressure->GetPlayerRole() != ESoccerPlayerRole::Midfielder) ||
        GetLiveTacticalShapeTransitionAlpha(Team) < 1.0f) return BaseLocation;
    FVector Threat;
    if (!TryBuildCollectiveDefenseContextIC5(Team, Pressure, Threat) || GetTeamPhase(Team) != ESoccerTeamPhase::Defending) return BaseLocation;
    UWorld* World = GetWorld();
    if (!World) return BaseLocation;
    const FVector Goal = GetOwnGoalReferenceLocation(Team), OtherGoal = GetOpponentGoalReferenceLocation(Team);
    FVector Attack = OtherGoal-Goal; Attack.Z = 0.0f;
    const float FieldLength = Attack.Size();
    const FVector Right = GetFieldRightDirectionForTeam(Team);
    if (FieldLength <= 1.0f || Right.IsNearlyZero()) return BaseLocation;
    Attack /= FieldLength;
    const float LS = FMath::Max(KINDA_SMALL_NUMBER, SoccerFieldDimensions::GetAuthoredLengthScale());
    const float WS = FMath::Max(KINDA_SMALL_NUMBER, SoccerFieldDimensions::GetAuthoredWidthScale());
    const float Depth = FieldLength/LS, Width = SoccerFieldDimensions::HalfPitchWidthCm/WS;
    const float Reach = FMath::Clamp(CollectiveVacatedSpaceMaxShiftIC54, 0.0f, 600.0f);
    const float Radius = FMath::Clamp(CollectiveVacatedSpaceRadiusIC54, 350.0f, 1000.0f);
    const float MinGain = FMath::Clamp(CollectiveVacatedSpaceMinGainIC54, 0.0f, 1.0f);
    if (Reach < 60.0f) return BaseLocation;
    using namespace SoccerCollectiveShared;
    const auto Point = [&](const FVector& P) { const FVector D = P-Goal; return FPointIC3(FVector::DotProduct(D, Attack)/LS, FVector::DotProduct(D, Right)/WS); };
    const auto Velocity = [&](const FVector& V) { return FPointIC3(FVector::DotProduct(V, Attack)/LS, FVector::DotProduct(V, Right)/WS); };
    const auto InField = [&](const FPointIC3& P) { return FMath::IsFinite(P.X) && FMath::IsFinite(P.Y) && P.X >= 0.0f && P.X <= Depth && FMath::Abs(P.Y) <= Width; };
    const auto Forecast = [&](const ASoccerCharacterBase* P, const FPointIC3& Current)
    {
        const FPointIC3 F = PredictMarkPositionIC52(Current, Velocity(P->GetVelocity()));
        return InField(F) ? F : Current;
    };
    const FPointIC3 Base = Point(BaseLocation), Source = Point(Threat);
    if (!InField(Base) || !InField(Source) || Base.X > Source.X) return BaseLocation;
    const bool bLog = !Probe && bLogCollectiveAI5 && !bCollectiveDefenseFinalIC5;
    const bool bDiag = bLog && bLogCollectiveVacancyIC541;
    const int32 SampleLimit = FMath::Clamp(CollectiveVacancyMaxSamplesIC541, 0, 64);
    double ShadowSeconds = 0.0;
    const double Start = bLog ? FPlatformTime::Seconds() : 0.0;
    auto& Stats = bPlayer ? PlayerCollectiveDefenseIC5 : OpponentCollectiveDefenseIC5;
    const auto Finish = [&]()
    {
        if (!bLog) return;
        const double Ms = FMath::Max(0.0, FPlatformTime::Seconds()-Start-ShadowSeconds)*1000.0;
        Stats.VacancyMs += Ms; Stats.VacancyMaxMs = FMath::Max(Stats.VacancyMaxMs, Ms);
    };
    if (bLog) { ++Stats.VacancySearches; bCollectiveDefenseDirtyIC5 = true; }
    if (bDiag) ++Stats.VacancyDiagSearches;
    if (Probe) Probe->Stage = TEXT("departure");
    // Use the normal defensive formation target, not a stored previous position
    // which may be stale after a tactical change. This is a nominal vacancy.
    const FVector RawVacancy = BuildDynamicTeamShapeLocationRaw(Team, Pressure, false);
    const FPointIC3 Vacancy = Point(RawVacancy), PressureNow = Point(Pressure->GetActorLocation());
    const FPointIC3 PressureNext = Forecast(Pressure, PressureNow);
    const bool bReachable = bEnableCollectiveReachableVacancyIC542;
    const bool bTemporal = bReachable && bEnableCollectiveTemporalVacancyIC543;
    const ASoccerCharacterBase* Carrier = PossessingCharacter; // valid in IC5 context
    const FPointIC3 FutureSource = Forecast(Carrier, Source);
    const FPointIC3 PursuitSource = bReachable ? FutureSource : Source;
    const float OldDeparture = VacatedDepartureIC54(Vacancy, PressureNow, PressureNext, Source, Radius);
    const float Departure = bReachable ? VacatedDepartureIC542(Vacancy,PressureNow,PressureNext,Source,PursuitSource,Radius) : OldDeparture;
    const bool bInvalidAnchor = RawVacancy.ContainsNaN() || RawVacancy.IsNearlyZero() || !InField(Vacancy) || !InField(PressureNow);
    if (bLog && bReachable && !bInvalidAnchor)
    {
        if (OldDeparture <= KINDA_SMALL_NUMBER && Departure > KINDA_SMALL_NUMBER) ++Stats.VacancyRelativeRescuedIC542;
        if (OldDeparture > KINDA_SMALL_NUMBER && Departure <= KINDA_SMALL_NUMBER) ++Stats.VacancyRelativeRejectedIC542;
    }
    if (bDiag)
    {
        const float Gap = (PressureNow-Vacancy).Size(), FutureGap = (PressureNext-Vacancy).Size();
        const float NowThreat = (PressureNow-Source).Size(), FutureThreat = (PressureNext-PursuitSource).Size(), ZoneThreat = (Vacancy-Source).Size();
        const TCHAR* Cause = TEXT("ok");
        if (bInvalidAnchor) { ++Stats.VacancyDiagInvalidAnchor; Cause = TEXT("invalidAnchor"); }
        else
        {
            ++Stats.VacancyDiagValidDeparture;
            Stats.VacancyDiagGapSum += Gap; Stats.VacancyDiagFutureGapSum += FutureGap; Stats.VacancyDiagDepthSum += Source.X-Vacancy.X;
            // Mirror the first failed condition, without replacing the original formula.
            if (Radius <= 1.0f) { ++Stats.VacancyDiagRadius; Cause = TEXT("radius"); }
            else if (Vacancy.X+250.0f > Source.X) { ++Stats.VacancyDiagDepth; Cause = TEXT("depth"); }
            else if (Gap < 0.65f*Radius) { ++Stats.VacancyDiagGap; Cause = TEXT("gap"); }
            else if (FutureGap+25.0f < Gap) { ++Stats.VacancyDiagReturn; Cause = TEXT("returning"); }
            else if (NowThreat >= ZoneThreat) { ++Stats.VacancyDiagNotCloser; Cause = TEXT("notCloser"); }
            else if (FutureThreat > NowThreat+25.0f) { ++Stats.VacancyDiagAway; Cause = TEXT("away"); }
            else if (Departure <= KINDA_SMALL_NUMBER) { ++Stats.VacancyDiagWeak; Cause = TEXT("weak"); }
        }
        if ((bInvalidAnchor || Departure <= KINDA_SMALL_NUMBER) && Stats.VacancyDiagDepartureSamples < SampleLimit &&
            World->GetTimeSeconds()-Stats.LastVacancyDiagDeparture >= 0.75f)
        {
            ++Stats.VacancyDiagDepartureSamples; Stats.LastVacancyDiagDeparture = World->GetTimeSeconds();
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] DEPARTURE_CASE time=%.3f team=%d part=1/8 player=%s"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, *Player->GetName());
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] DEPARTURE_CASE time=%.3f team=%d part=2/8 pressure=%s"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, *Pressure->GetName());
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] DEPARTURE_CASE time=%.3f team=%d part=3/8 cause=%s"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, Cause);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] DEPARTURE_CASE time=%.3f team=%d part=4/8 zone=(%.1f,%.1f) now=(%.1f,%.1f)"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, Vacancy.X, Vacancy.Y, PressureNow.X, PressureNow.Y);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] DEPARTURE_CASE time=%.3f team=%d part=5/8 next=(%.1f,%.1f) source=(%.1f,%.1f)"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, PressureNext.X, PressureNext.Y, Source.X, Source.Y);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] DEPARTURE_CASE time=%.3f team=%d part=6/8 gap=%.1f futureGap=%.1f zoneThreat=%.1f"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, Gap, FutureGap, ZoneThreat);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] DEPARTURE_CASE time=%.3f team=%d part=7/8 nowThreat=%.1f futureThreat=%.1f"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, NowThreat, FutureThreat);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] DEPARTURE_CASE time=%.3f team=%d part=8/8 departure=%.4f"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, Departure);
            if (bReachable)
            {
                UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.2] PURSUIT time=%.3f team=%d part=1/2 sourceNext=(%.1f,%.1f) oldFutureGap=%.1f"),
                    World->GetTimeSeconds(), bPlayer ? 0 : 1, PursuitSource.X, PursuitSource.Y, (PressureNext-Source).Size());
                UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.2] PURSUIT time=%.3f team=%d part=2/2 newFutureGap=%.1f"),
                    World->GetTimeSeconds(), bPlayer ? 0 : 1, FutureThreat);
            }
        }
    }
    if (bInvalidAnchor || Departure <= KINDA_SMALL_NUMBER)
    { if (bLog) ++Stats.VacancyNoDeparture; Finish(); return BaseLocation; }
    // Elect one compact player using only unprojected structural targets,
    // independent of the requesting player and of actor iteration order.
    const ASoccerAICharacter* Chosen = nullptr;
    float BestRank = TNumericLimits<float>::Max();
    struct FVacancyActor { const ASoccerCharacterBase* Actor; FPointIC3 Now, Next; };
    TArray<FVacancyActor> Mates, Rivals;
    TArray<FPointIC3> OtherCompactAnchors;
    struct FVacancyRankIC541 { const ASoccerAICharacter* Actor; float Rank; FVector Normal = FVector(0.0f,0.0f,0.0f); };
    TArray<FVacancyRankIC541> Ranked, Pending;
    struct FNearbyReceiverIC542 { FPointIC3 Pos; float Weight; bool bFuture; };
    TArray<FNearbyReceiverIC542> Nearby;
    if (bDiag) ++Stats.VacancyDiagElections;
    for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
    {
        const ASoccerCharacterBase* P = *It;
        if (!IsValid(P) || P->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper) continue;
        const auto* AI = Cast<const ASoccerAICharacter>(P);
        if (IsValid(AI) && IsCharacterInVisualSubstitution(AI)) continue;
        const FPointIC3 Now = Point(P->GetActorLocation());
        if (!InField(Now)) continue;
        FVacancyActor A; A.Actor = P; A.Now = Now; A.Next = Forecast(P, Now);
        if (P->GetTeam() == Team)
        {
            Mates.Add(A);
            if (!Eligible(AI)) continue;
            if (bDiag) ++Stats.VacancyDiagEligible;
            const FVector Raw = BuildDynamicTeamShapeLocationRaw(Team, AI, false);
            const FPointIC3 Home = Point(Raw);
            if (Raw.ContainsNaN() || Raw.IsNearlyZero() || !InField(Home) || Home.X > Source.X)
            { if (bDiag) ++Stats.VacancyDiagHomeInvalid; continue; }
            if (AI != Player) OtherCompactAnchors.Add(Home);
            const float Rank = (Home-Vacancy).Size();
            if (bReachable)
            {
                if (!Probe) { FVacancyRankIC541 R; R.Actor = AI; R.Rank = Rank; Pending.Add(R); }
                continue;
            }
            if (Rank > Radius+Reach || Rank < 60.0f)
            { if (bDiag) { if (Rank > Radius+Reach) ++Stats.VacancyDiagRankFar; else ++Stats.VacancyDiagRankNear; } continue; }
            if (bDiag) { ++Stats.VacancyDiagRanked; FVacancyRankIC541 R; R.Actor = AI; R.Rank = Rank; Ranked.Add(R); }
            if (!Chosen || Rank < BestRank || (Rank == BestRank && AI->GetUniqueID() < Chosen->GetUniqueID()))
            { Chosen = AI; BestRank = Rank; }
        }
        else if (P->GetTeam() == GetOppositeTeam(Team)) Rivals.Add(A);
    }
    if (bReachable)
    {
        // Only currently lawful, forward passing options near the vacated
        // sector qualify for peripheral coverage. Current and forecast are
        // separate observations, not knowledge of the next actual pass.
        for (const auto& R : Rivals)
        {
            if (R.Actor == Carrier || !CanCharacterBePassReceiverNow(Carrier,R.Actor)) continue;
            const auto AddNearby = [&](const FPointIC3& P, const FPointIC3& From, bool bFuture)
            {
                const float Weight = ZoneCoverIC54(Vacancy,P,Radius)*(bFuture ? 0.75f : 1.0f);
                if (Weight <= KINDA_SMALL_NUMBER || PassLaneWeightIC53(From,P,Depth,LS,WS,AttackDecisionMinPassDistance,AttackDecisionMaxPassDistance) <= KINDA_SMALL_NUMBER) return;
                FNearbyReceiverIC542 N; N.Pos = P; N.Weight = Weight; N.bFuture = bFuture; Nearby.Add(N);
            };
            AddNearby(R.Now,Source,false); AddNearby(R.Next,FutureSource,true);
        }
        for (const auto& R : Pending)
        {
            const FVector Normal = R.Actor == Player ? BaseLocation : BuildDefendCompactShapeLocation(R.Actor);
            const FPointIC3 Home = Point(Normal);
            if (Normal.ContainsNaN() || Normal.IsNearlyZero() || !InField(Home) || Home.X > Source.X)
            { if (bDiag) ++Stats.VacancyDiagHomeInvalid; continue; }
            if ((Home-Vacancy).Size() < 60.0f)
            { if (bDiag) ++Stats.VacancyDiagRankNear; continue; }
            const auto Reachable = [&](const FPointIC3& Target)
            {
                const FPointIC3 Offset = ReachVacancyOffsetIC542(Target-Home,Reach);
                return (Target-(Home+Offset)).Size() < Radius;
            };
            bool bCanCover = Reachable(Vacancy);
            for (const auto& N : Nearby) if (Reachable(N.Pos)) { bCanCover = true; break; }
            if (!bCanCover) { if (bDiag) ++Stats.VacancyDiagRankFar; continue; }
            FVacancyRankIC541 RankedPlayer = R; RankedPlayer.Normal = Normal; Ranked.Add(RankedPlayer);
            if (bDiag) ++Stats.VacancyDiagRanked;
            if (!Chosen || R.Rank < BestRank || (R.Rank == BestRank && R.Actor->GetUniqueID() < Chosen->GetUniqueID()))
            { Chosen = R.Actor; BestRank = R.Rank; }
        }
    }
    // Sample the same scene for each eligible ranked player, using the normal
    // projected compact destination and exactly the IC5.4 raw candidate tests.
    // Only the election gate is bypassed inside a probe; no nested probes,
    // candidate projection, priority mutation or movement publication.
    if (bDiag && Stats.VacancyDiagElectionSamples < SampleLimit &&
        World->GetTimeSeconds()-Stats.LastVacancyDiagElection >= 0.75f)
    {
        const double ShadowStart = FPlatformTime::Seconds();
        ++Stats.VacancyDiagElectionSamples; Stats.LastVacancyDiagElection = World->GetTimeSeconds();
        const int32 Case = Stats.VacancyDiagElectionSamples;
        FVacancyProbeIC541 Nominal, Alternative;
        const ASoccerAICharacter* AlternativeActor = nullptr;
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] ELECTION time=%.3f team=%d part=1/6 case=%d request=%s"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Case, *Player->GetName());
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] ELECTION time=%.3f team=%d part=2/6 pressure=%s"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, *Pressure->GetName());
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] ELECTION time=%.3f team=%d part=3/6 chosen=%s ranked=%d"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Chosen ? *Chosen->GetName() : TEXT("None"), Ranked.Num());
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] ELECTION time=%.3f team=%d part=4/6 rank=%.1f zone=(%.1f,%.1f)"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Chosen ? BestRank : -1.0f, Vacancy.X, Vacancy.Y);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] ELECTION time=%.3f team=%d part=5/6 now=(%.1f,%.1f) next=(%.1f,%.1f)"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, PressureNow.X, PressureNow.Y, PressureNext.X, PressureNext.Y);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] ELECTION time=%.3f team=%d part=6/6 source=(%.1f,%.1f) departure=%.4f"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Source.X, Source.Y, Departure);
        for (const auto& R : Ranked)
        {
            FVacancyProbeIC541 Result;
            const FVector ProbeBase = bReachable ? R.Normal : (R.Actor == Player ? BaseLocation : BuildDefendCompactShapeLocation(R.Actor));
            AdjustCollectiveVacatedSpaceIC54(R.Actor, ProbeBase, &Result);
            ++Stats.VacancyDiagShadowPlayers;
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] PROBE time=%.3f team=%d part=1/6 case=%d player=%s"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, Case, *R.Actor->GetName());
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] PROBE time=%.3f team=%d part=2/6 nominal=%d rank=%.1f currentGap=%.1f"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, R.Actor == Chosen ? 1 : 0, R.Rank, (Point(R.Actor->GetActorLocation())-Vacancy).Size());
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] PROBE time=%.3f team=%d part=3/6 baseGap=%.1f stage=%s"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, (Point(ProbeBase)-Vacancy).Size(), Result.Stage);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] PROBE time=%.3f team=%d part=4/6 threat=%.4f other=%.4f homeThreat=%.4f"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, Result.Threat, Result.Other, Result.HomeThreat);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] PROBE time=%.3f team=%d part=5/6 otherHome=%.4f candidates=%d scored=%d"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, Result.OtherHome, Result.Candidates, Result.Scored);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] PROBE time=%.3f team=%d part=6/6 hasScore=%d bestScore=%.4f rawAccepted=%d"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, Result.bHasScore ? 1 : 0, Result.BestScore, Result.bRawAccepted ? 1 : 0);
            if (R.Actor == Chosen) Nominal = Result;
            else if (Result.bRawAccepted && (!AlternativeActor || Result.BestScore > Alternative.BestScore ||
                (Result.BestScore == Alternative.BestScore && R.Actor->GetUniqueID() < AlternativeActor->GetUniqueID())))
            { Alternative = Result; AlternativeActor = R.Actor; }
        }
        if (Chosen && Ranked.Num() >= 2)
        {
            ++Stats.VacancyDiagShadowComparable;
            if (Nominal.bRawAccepted) ++Stats.VacancyDiagShadowNominalAccepted;
            if (AlternativeActor) ++Stats.VacancyDiagShadowAlternativeAccepted;
            if (!Nominal.bRawAccepted && AlternativeActor) ++Stats.VacancyDiagShadowRescued;
            if (Nominal.bRawAccepted && AlternativeActor && Alternative.BestScore > Nominal.BestScore) ++Stats.VacancyDiagShadowBetter;
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] COMPARE time=%.3f team=%d part=1/4 case=%d nominal=%s"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, Case, *Chosen->GetName());
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] COMPARE time=%.3f team=%d part=2/4 alternative=%s"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, AlternativeActor ? *AlternativeActor->GetName() : TEXT("None"));
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] COMPARE time=%.3f team=%d part=3/4 nominalAccepted=%d alternativeAccepted=%d"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, Nominal.bRawAccepted ? 1 : 0, AlternativeActor ? 1 : 0);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] COMPARE time=%.3f team=%d part=4/4 nominalGain=%.4f alternativeGain=%.4f"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, Nominal.BestScore, Alternative.BestScore);
        }
        ShadowSeconds = FPlatformTime::Seconds()-ShadowStart;
        const double ShadowMs = ShadowSeconds*1000.0;
        Stats.VacancyDiagShadowMs += ShadowMs; Stats.VacancyDiagShadowMaxMs = FMath::Max(Stats.VacancyDiagShadowMaxMs, ShadowMs);
    }
    if (bReachable && !Probe && Ranked.Num() >= 2)
    {
        // Evaluate all raw reachable alternatives using the same scorer and
        // guards. Stable tie by actor ID; no dependence on diagnostic flag or
        // requesting player. Only the elected player's normal call publishes.
        const ASoccerAICharacter* Nominal = Chosen;
        const ASoccerAICharacter* Tactical = nullptr;
        float TacticalGain = MinGain;
        for (const auto& R : Ranked)
        {
            FVacancyProbeIC541 Result; Result.bSilentIC542 = true;
            AdjustCollectiveVacatedSpaceIC54(R.Actor,R.Normal,&Result);
            if (Result.bRawAccepted && (!Tactical || Result.BestScore > TacticalGain ||
                (Result.BestScore == TacticalGain && R.Actor->GetUniqueID() < Tactical->GetUniqueID())))
            { Tactical = R.Actor; TacticalGain = Result.BestScore; }
        }
        if (bLog)
        {
            ++Stats.VacancyTacticalElectionsIC542;
            if (!Tactical) ++Stats.VacancyTacticalNoRawIC542;
            else if (Tactical != Nominal) ++Stats.VacancyTacticalChangedIC542;
        }
        // Keep the nominal for normal noNeed/noGain diagnostics if no raw
        // winner exists. Navigation failure never triggers a second move.
        if (Tactical) Chosen = Tactical;
    }
    if (!Probe && Chosen != Player)
    {
        if (bLog) ++Stats.VacancyOtherPlayer;
        if (bDiag) { if (Chosen) ++Stats.VacancyDiagOtherChosen; else ++Stats.VacancyDiagNoCompensator; }
        Finish(); return BaseLocation;
    }
    if (Probe) Probe->Stage = TEXT("anchors");
    const FVector RawLane = BuildDefendProtectGoalLaneLocation(Lane, false);
    const FVector CenterLocation = BuildDefendCoverCenterLocation(Center);
    if (RawLane.ContainsNaN() || RawLane.IsNearlyZero() || CenterLocation.ContainsNaN() || CenterLocation.IsNearlyZero())
    { if (bLog) ++Stats.VacancyNoNeed; if (bDiag) ++Stats.VacancyDiagAnchor; Finish(); return BaseLocation; }
    const FPointIC3 LaneAnchor = Point(RawLane), CenterAnchor = Point(CenterLocation);
    // Threat near the vacated slot must be observable. A gap without an
    // opponent in reach need not cause a compensation movement.
    float ThreatWeight = 0.0f, HomeThreat = 0.0f, Other = 0.0f, OtherHome = 0.0f;
    for (const auto& R : Rivals)
    {
        ThreatWeight = FMath::Max(ThreatWeight, FMath::Max(ZoneCoverIC54(Vacancy, R.Now, Radius*1.5f), 0.75f*ZoneCoverIC54(Vacancy, R.Next, Radius*1.5f)));
        HomeThreat = FMath::Max(HomeThreat, FMath::Max(ZoneCoverIC54(Base, R.Now, Radius*1.5f), 0.75f*ZoneCoverIC54(Base, R.Next, Radius*1.5f)));
    }
    for (const auto& M : Mates)
    {
        if (M.Actor == Player) continue;
        Other = FMath::Max(Other, FMath::Max(ZoneCoverIC54(Vacancy, M.Now, Radius), ZoneCoverIC54(Vacancy, M.Next, Radius)));
        OtherHome = FMath::Max(OtherHome, FMath::Max(ZoneCoverIC54(Base, M.Now, Radius), ZoneCoverIC54(Base, M.Next, Radius)));
    }
    Other = FMath::Max(Other, FMath::Max(ZoneCoverIC54(Vacancy, LaneAnchor, Radius), ZoneCoverIC54(Vacancy, CenterAnchor, Radius)));
    for (const auto& Home : OtherCompactAnchors)
        Other = FMath::Max(Other, ZoneCoverIC54(Vacancy, Home, Radius));
    if (Probe) { Probe->Threat = ThreatWeight; Probe->Other = Other; Probe->HomeThreat = HomeThreat; Probe->OtherHome = OtherHome; }
    if (ThreatWeight <= 0.05f || Other >= 0.85f || (Base-Vacancy).Size() < 60.0f)
    {
        if (bLog) ++Stats.VacancyNoNeed;
        if (bDiag) { if (ThreatWeight <= 0.05f) ++Stats.VacancyDiagThreat; else if (Other >= 0.85f) ++Stats.VacancyDiagCovered; else ++Stats.VacancyDiagBaseNear; }
        if (Probe) Probe->Stage = ThreatWeight <= 0.05f ? TEXT("threat") : (Other >= 0.85f ? TEXT("covered") : TEXT("baseNear"));
        Finish(); return BaseLocation;
    }
    if (bLog) ++Stats.VacancySignals;
    if (Probe) Probe->Stage = TEXT("noGain");
    const bool bSampleActual = bDiag && Stats.VacancyDiagActualSamples < SampleLimit &&
        World->GetTimeSeconds()-Stats.LastVacancyDiagActual >= 0.75f;
    if (bSampleActual) { ++Stats.VacancyDiagActualSamples; Stats.LastVacancyDiagActual = World->GetTimeSeconds(); }
    // Protect existing forward pass screens too. The selected compact player
    // must not open a line merely to improve coverage of a nominal slot.
    TArray<FPassLaneIC53> Lanes;
    const float LaneRadius = FMath::Clamp(CollectivePassLaneRadiusIC53, 150.0f, 500.0f);
    const float ReceiverRadius = FMath::Clamp(DefensiveDangerousReceiverFreeRadius, 200.0f, 1000.0f);
    for (const auto& R : Rivals)
    {
        if (R.Actor == Carrier || !CanCharacterBePassReceiverNow(Carrier, R.Actor)) continue;
        FPassLaneIC53 L; L.Start = Source; L.End = R.Now;
        L.Weight = PassLaneWeightIC53(Source, R.Now, Depth, LS, WS, AttackDecisionMinPassDistance, AttackDecisionMaxPassDistance);
        if (L.Weight <= KINDA_SMALL_NUMBER) continue;
        if (PassLaneWeightIC53(FutureSource, R.Next, Depth, LS, WS, AttackDecisionMinPassDistance, AttackDecisionMaxPassDistance) > KINDA_SMALL_NUMBER)
        { L.FutureStart = FutureSource; L.FutureEnd = R.Next; }
        else { L.FutureStart = Source; L.FutureEnd = R.Now; }
        for (const auto& M : Mates)
        {
            if (M.Actor == Player) continue;
            L.Other = FMath::Max(L.Other, OtherLaneCoverIC53(L.Start, L.End, M.Now, LaneRadius, ReceiverRadius));
            L.FutureOther = FMath::Max(L.FutureOther, OtherLaneCoverIC53(L.FutureStart, L.FutureEnd, M.Next, LaneRadius, ReceiverRadius));
        }
        Lanes.Add(L);
    }
    const float CenterGuard = 300.0f + FMath::Max(
        bEnableCollectiveCoverSpacingIC51 ? FMath::Clamp(CollectiveCoverMaxLateralShiftIC51,0.0f,400.0f) : 0.0f,
        bEnableCollectivePassLaneScreenIC53 ? FMath::Clamp(CollectivePassLaneMaxShiftIC53,0.0f,400.0f) : 0.0f);
    const auto Safe = [&](const FPointIC3& P)
    {
        if (!InField(P) || P.X > Source.X || FMath::Abs(P.Y) > Width-120.0f/WS ||
            P.X < 120.0f/LS || (P-Base).Size() > Reach+1.0f || FMath::Abs(P.X-Base.X) > 250.0f ||
            !PreserveCoverGapIC53(Base, P, LaneAnchor, 400.0f) || !PreserveCoverGapIC53(Base, P, CenterAnchor, CenterGuard)) return false;
        for (const auto& M : Mates)
            if (M.Actor != Player && (!PreserveCoverGapIC53(Base, P, M.Now, 300.0f) || !PreserveCoverGapIC53(Base, P, M.Next, 300.0f))) return false;
        for (const auto& Home : OtherCompactAnchors)
            if (!PreserveCoverGapIC53(Base, P, Home, 300.0f)) return false;
        for (const auto& L : Lanes)
        {
            if (FMath::Max(L.Other, OtherLaneCoverIC53(L.Start,L.End,Base,LaneRadius,ReceiverRadius)) -
                FMath::Max(L.Other, OtherLaneCoverIC53(L.Start,L.End,P,LaneRadius,ReceiverRadius)) > 0.10f ||
                FMath::Max(L.FutureOther, OtherLaneCoverIC53(L.FutureStart,L.FutureEnd,Base,LaneRadius,ReceiverRadius)) -
                FMath::Max(L.FutureOther, OtherLaneCoverIC53(L.FutureStart,L.FutureEnd,P,LaneRadius,ReceiverRadius)) > 0.10f) return false;
        }
        return true;
    };
    float Reading = 0.5f;
    if (Player->HasPlayerProfile()) Reading = 0.45f*UnitIC3(Player->GetPlayerProfileDefensivePositioningAlpha()) +
        0.35f*UnitIC3(Player->GetPlayerProfileAnticipationAlpha()) + 0.20f*UnitIC3(Player->GetPlayerProfileDecisionMakingAlpha());
    const auto* Movement = Player->GetCharacterMovement();
    const FVector Current = Player->GetActorLocation(), CurrentVelocity = Player->GetVelocity();
    const auto Arrival = [&](const FVector& Target)
    {
        FVector D = Target-Current; D.Z = 0.0f; const float Distance = D.Size();
        return ReleaseArrivalSecondsIC43(Distance, FVector::DotProduct(CurrentVelocity, D/FMath::Max(1.0f, Distance)), Movement->GetMaxSpeed(), Movement->MaxAcceleration);
    };
    const float BaseArrival = Arrival(BaseLocation);
    // Marginal coverage of an actual outlet in the vacancy's neighbourhood.
    // No extra credit for a teammate's already covered receiver.
    struct FOutletIC542 { FPointIC3 Pos; float Weight, Other; };
    TArray<FOutletIC542> Outlets;
    if (bReachable) for (const auto& N : Nearby)
    {
        FOutletIC542 O; O.Pos = N.Pos; O.Weight = N.Weight; O.Other = 0.0f;
        for (const auto& M : Mates) if (M.Actor != Player)
            O.Other = FMath::Max(O.Other,ZoneCoverIC54(N.Pos,N.bFuture ? M.Next : M.Now,Radius));
        O.Other = FMath::Max(O.Other,FMath::Max(ZoneCoverIC54(N.Pos,LaneAnchor,Radius),ZoneCoverIC54(N.Pos,CenterAnchor,Radius)));
        for (const auto& Home : OtherCompactAnchors) O.Other = FMath::Max(O.Other,ZoneCoverIC54(N.Pos,Home,Radius));
        Outlets.Add(O);
    }
    const auto ReceiverDelta = [&](const FPointIC3& P)
    {
        float Delta = 0.0f;
        for (const auto& O : Outlets) Delta = FMath::Max(Delta,VacancyThreatDeltaIC542(Base,P,O.Pos,Radius,O.Weight,O.Other));
        return Delta;
    };
    const auto CoreDelta = [&](const FPointIC3& P)
    { return FMath::Max(Other,ZoneCoverIC54(Vacancy,P,Radius))-FMath::Max(Other,ZoneCoverIC54(Vacancy,Base,Radius)); };
    const auto Value = [&](const FPointIC3& P, float Seconds)
    {
        if (bReachable) return EvaluateVacatedSpaceIC542(Base,P,Vacancy,Radius,Reach,Departure,ThreatWeight,HomeThreat,Other,OtherHome,Reading,Seconds,BaseArrival,ReceiverDelta(P));
        return EvaluateVacatedSpaceIC54(Base,P,Vacancy,Radius,Reach,Departure,ThreatWeight,HomeThreat,Other,OtherHome,Reading,Seconds,BaseArrival);
    };
    const FPointIC3 To = Vacancy-Base;
    const float Distance = To.Size();
    const float Step = FMath::Min(Reach, Distance);
    FVector Best = BaseLocation;
    float BestGain = MinGain;
    // Probe logs are bounded by the outer election sample limit. A raw
    // candidate rejected by geometry or arrival has no evaluated score.
    int32 CandidateIndexIC542 = 0;
    const auto ReportCandidate = [&](const TCHAR* Stage, const FPointIC3& P, float Seconds, const FVacatedSpaceValueIC54* V)
    {
        if ((Probe && Probe->bSilentIC542) || (!Probe && !bSampleActual)) return;
        const float Shift = (P-Base).Size();
        const float Benefit = V ? V->Delta*UnitIC3(Departure)*UnitIC3(ThreatWeight)*(0.35f+0.65f*UnitIC3(Reading)) : 0.0f;
        const float ShiftCost = 0.035f*Shift/Reach;
        const float ArrivalCost = FMath::IsFinite(Seconds) && FMath::IsFinite(BaseArrival) ? 0.20f*FMath::Max(0.0f,Seconds-BaseArrival) : 0.0f;
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] CANDIDATE time=%.3f team=%d part=1/11 shadow=%d case=%d alt=%d"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Probe ? 1 : 0, Probe ? Stats.VacancyDiagElectionSamples : Stats.VacancyDiagActualSamples, CandidateIndexIC542);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] CANDIDATE time=%.3f team=%d part=2/11 player=%s"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, *Player->GetName());
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] CANDIDATE time=%.3f team=%d part=3/11 pressure=%s"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, *Pressure->GetName());
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] CANDIDATE time=%.3f team=%d part=4/11 stage=%s"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Stage);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] CANDIDATE time=%.3f team=%d part=5/11 base=(%.1f,%.1f) target=(%.1f,%.1f)"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Base.X, Base.Y, P.X, P.Y);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] CANDIDATE time=%.3f team=%d part=6/11 shift=%.1f departure=%.4f threat=%.4f"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Shift, Departure, ThreatWeight);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] CANDIDATE time=%.3f team=%d part=7/11 other=%.4f homeThreat=%.4f otherHome=%.4f"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Other, HomeThreat, OtherHome);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] CANDIDATE time=%.3f team=%d part=8/11 reading=%.4f arrival=%.3f->%.3f"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Reading, BaseArrival, Seconds);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] CANDIDATE time=%.3f team=%d part=9/11 hasValue=%d delta=%.4f homeLoss=%.4f"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, V ? 1 : 0, V ? V->Delta : 0.0f, V ? V->HomeLoss : 0.0f);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] CANDIDATE time=%.3f team=%d part=10/11 benefit=%.4f shiftCost=%.4f arrivalCost=%.4f"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Benefit, ShiftCost, ArrivalCost);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.1] CANDIDATE time=%.3f team=%d part=11/11 gain=%.4f minGain=%.4f"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, V ? Benefit-V->HomeLoss-ShiftCost-ArrivalCost : 0.0f, MinGain);
        if (bReachable && V)
        {
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.2] DETAIL time=%.3f team=%d alt=%d core=%.4f receiver=%.4f"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, CandidateIndexIC542, CoreDelta(P), 0.35f*ReceiverDelta(P));
        }
    };
    const float Fractions[] = {0.5f, 1.0f};
    TArray<FPointIC3> Offsets, TemporalRays;
    const auto AddOffset = [&](const FPointIC3& D)
    {
        if (bReachable) for (const auto& Existing : Offsets) if ((D-Existing).Size() < 1.0f) return;
        Offsets.Add(D);
    };
    if (bReachable)
    {
        const auto AddTowards = [&](const FPointIC3& P)
        {
            const FPointIC3 D = ReachVacancyOffsetIC542(P-Base,Reach);
            for (float Fraction : Fractions) AddOffset(D*Fraction);
            if (bTemporal)
            {
                for (const auto& Existing : TemporalRays) if ((D-Existing).Size() < 1.0f) return;
                TemporalRays.Add(D);
            }
        };
        AddTowards(Vacancy);
        for (const auto& O : Outlets) AddTowards(O.Pos);
    }
    else for (float Fraction : Fractions)
    {
        const FPointIC3 D = To*(Fraction*Step/Distance);
        AddOffset(FPointIC3(FMath::Clamp(D.X,-250.0f,250.0f),D.Y));
    }
    // Preserve IC5.4.2 candidates and order. Additional candidates are
    // evaluated by exactly the same safety and scoring functions below.
    const int32 OriginalOffsetCount = Offsets.Num();
    if (bTemporal)
    {
        for (const auto& Ray : TemporalRays)
        {
            const auto Estimate = [&](const FPointIC3& D)
            { return Arrival(BaseLocation+Attack*(D.X*LS)+Right*(D.Y*WS)); };
            const auto Temporal = BuildVacancyTemporalOffsetsIC543(Ray, BaseArrival, Estimate);
            if (bLog)
            {
                ++Stats.VacancyTemporalRaysIC543;
                Stats.VacancyTemporalTestsIC543 += Temporal.Tests;
                if (Temporal.bTriggered) ++Stats.VacancyTemporalTriggeredIC543;
            }
            for (int I = 0; I < Temporal.Count; ++I) AddOffset(Temporal.Offsets[I]);
        }
        if (bLog) Stats.VacancyTemporalAddedIC543 += Offsets.Num()-OriginalOffsetCount;
    }
    bool bBestTemporal = false, bOriginalAdmitted = false;
    for (int32 OffsetIndex = 0; OffsetIndex < Offsets.Num(); ++OffsetIndex)
    {
        const FPointIC3& D = Offsets[OffsetIndex];
        const bool bAdaptive = bTemporal && OffsetIndex >= OriginalOffsetCount;
        const FVector Target = BaseLocation+Attack*(D.X*LS)+Right*(D.Y*WS);
        const FPointIC3 P = Point(Target);
        if ((P-Base).Size() < 60.0f) continue;
        ++CandidateIndexIC542;
        if (bLog) ++Stats.VacancyCandidates;
        if (Probe) ++Probe->Candidates;
        if (!Safe(P)) { if (bLog) ++Stats.VacancyUnsafe; ReportCandidate(TEXT("unsafe"), P, -1.0f, nullptr); continue; }
        const float Seconds = Arrival(Target);
        if (!FMath::IsFinite(Seconds) || !FMath::IsFinite(BaseArrival) || Seconds > 3.0f || Seconds > BaseArrival+0.35f)
        { if (bLog) ++Stats.VacancyLate; ReportCandidate(TEXT("late"), P, Seconds, nullptr); continue; }
        const auto V = Value(P, Seconds);
        const bool bValueValid = Radius > 1.0f && Reach > 0.0f && (P-Base).Size() >= 60.0f && (P-Base).Size() <= Reach+1.0f;
        if (V.bSafe)
        {
            if (bDiag) ++Stats.VacancyDiagScored;
            if (bLog && bAdaptive) ++Stats.VacancyTemporalScoredIC543;
            if (Probe) { ++Probe->Scored; if (!Probe->bHasScore || V.Gain > Probe->BestScore) Probe->BestScore = V.Gain; Probe->bHasScore = true; }
        }
        if (!V.bSafe || V.Gain <= MinGain)
        {
            if (bLog) ++Stats.VacancyNoBenefit;
            const TCHAR* Reason = !bValueValid ? TEXT("valueInvalid") : (V.Delta <= 0.0f ? TEXT("noDelta") : (V.HomeLoss > 0.15f ? TEXT("homeLoss") : TEXT("belowGain")));
            if (bDiag)
            {
                if (!bValueValid) ++Stats.VacancyDiagValueInvalid;
                else if (V.Delta <= 0.0f) ++Stats.VacancyDiagNoDelta;
                else if (V.HomeLoss > 0.15f) ++Stats.VacancyDiagHomeLoss;
                else ++Stats.VacancyDiagBelowGain;
            }
            ReportCandidate(Reason, P, Seconds, bValueValid ? &V : nullptr);
            continue;
        }
        ReportCandidate(TEXT("admissible"), P, Seconds, &V);
        if (bAdaptive) { if (bLog) ++Stats.VacancyTemporalAdmittedIC543; }
        else bOriginalAdmitted = true;
        if (V.Gain > BestGain) { BestGain = V.Gain; Best = Target; bBestTemporal = bAdaptive; }
    }
    if (Probe)
    {
        Probe->bRawAccepted = !Best.Equals(BaseLocation, 1.0f);
        Probe->Stage = Probe->bRawAccepted ? TEXT("rawAccepted") : TEXT("noGain");
        return BaseLocation; // observational only, never project a candidate
    }
    if (Best.Equals(BaseLocation, 1.0f))
    { if (bLog) ++Stats.VacancyNoGain; Finish(); return BaseLocation; }
    UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    FNavLocation Projected;
    if (!Nav || !Nav->ProjectPointToNavigation(Best, Projected, FVector(NavigationProjectionExtent,NavigationProjectionExtent,NavigationProjectionExtent)))
    { if (bLog) ++Stats.VacancyNavRejected; Finish(); return BaseLocation; }
    FVector Result = Projected.Location; Result.Z = Current.Z;
    const FPointIC3 P = Point(Result);
    const float Shift = (P-Base).Size(), Seconds = Arrival(Result);
    const auto V = Value(P, Seconds);
    const FVector EffectiveLane = ProjectLocationToNavigation(RawLane, Lane);
    if (Result.ContainsNaN() || EffectiveLane.ContainsNaN() || Shift < 60.0f || !Safe(P) ||
        !PreserveCoverGapIC53(Base, P, Point(EffectiveLane), 400.0f) || !V.bSafe || V.Gain <= MinGain)
    { if (bLog) ++Stats.VacancyNavRejected; Finish(); return BaseLocation; }
    if (ShouldAIYieldBallRecoveryToHuman(Team, Pressure))
    { if (bLog) ++Stats.VacancyHumanClaim; Finish(); return BaseLocation; }
    if (bLog)
    {
        if (bBestTemporal)
        {
            ++Stats.VacancyTemporalChangedIC543;
            if (!bOriginalAdmitted) ++Stats.VacancyTemporalRescuedIC543;
            Stats.VacancyTemporalShiftIC543 += Shift;
            Stats.VacancyTemporalArrivalIC543 += Seconds-BaseArrival;
        }
        ++Stats.VacancyChanged; Stats.VacancyDelta += V.Delta; Stats.VacancyHomeLoss += V.HomeLoss;
        Stats.VacancyGain += V.Gain; Stats.VacancyShift += Shift; Stats.VacancyArrivalDelta += Seconds-BaseArrival;
        Stats.VacancyDeparture += Departure; Stats.VacancyThreat += ThreatWeight;
        if (bReachable)
        {
            const float Core = CoreDelta(P), Partial = 0.35f*ReceiverDelta(P);
            Stats.VacancyCoreDeltaIC542 += Core;
            Stats.VacancyPartialDeltaIC542 += Partial;
            if (Partial > Core) ++Stats.VacancyPartialChangedIC542;
        }
    }
    Finish();
    if (bLog && World->GetTimeSeconds()-Stats.LastVacancyLog >= 0.75f)
    {
        Stats.LastVacancyLog = World->GetTimeSeconds();
        if (bBestTemporal)
        {
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4.3] ADAPT time=%.3f team=%d rescued=%d shift=%.1f dt=%.3f"),
                World->GetTimeSeconds(), bPlayer ? 0 : 1, bOriginalAdmitted ? 0 : 1, Shift, Seconds-BaseArrival);
        }
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4] COMPENSATE time=%.3f team=%d part=1/5 player=%s"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, *Player->GetName());
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4] COMPENSATE time=%.3f team=%d part=2/5 pressure=%s"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, *Pressure->GetName());
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4] COMPENSATE time=%.3f team=%d part=3/5 departure=%.4f threat=%.4f other=%.4f"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Departure, ThreatWeight, Other);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4] COMPENSATE time=%.3f team=%d part=4/5 gap=%.1f->%.1f delta=%.4f homeLoss=%.4f"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, (Base-Vacancy).Size(), (P-Vacancy).Size(), V.Delta, V.HomeLoss);
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.4] COMPENSATE time=%.3f team=%d part=5/5 shift=%.1f arrival=%.3f->%.3f gain=%.4f"),
            World->GetTimeSeconds(), bPlayer ? 0 : 1, Shift, BaseArrival, Seconds, V.Gain);
    }
    return Result;
}

FVector ASoccerMatchManager::BuildDefendCompactShapeLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (SoccerAICharacter == nullptr)
	{
		return FVector::ZeroVector;
	}

	return BuildDynamicTeamShapeLocation(
		SoccerAICharacter->GetTeam(),
		SoccerAICharacter
	);
}

FVector ASoccerMatchManager::GetCurrentDefensiveThreatLocation(
	ESoccerTeam DefendingTeam
) const
{
	if (
		IsValid(PossessingCharacter) &&
		PossessingCharacter->GetTeam() != DefendingTeam
		)
	{
		return PossessingCharacter->GetActorLocation();
	}

	if (
		IsValid(LastTouchCharacter) &&
		LastTouchCharacter->GetTeam() != DefendingTeam
		)
	{
		return LastTouchCharacter->GetActorLocation();
	}

	if (IsValid(SoccerBall))
	{
		return SoccerBall->GetActorLocation();
	}

	return FVector::ZeroVector;
}

bool ASoccerMatchManager::HasDefensiveCoverBehindCandidate(
	const ASoccerAICharacter* Candidate,
	float MinBehindDepthAlphaGap
) const
{
	if (!IsValid(Candidate))
	{
		return false;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	const ESoccerTeam Team =
		Candidate->GetTeam();

	const float CandidateDepthAlpha =
		GetAttackDepthAlphaForLocation(
			Candidate->GetActorLocation(),
			Team
		);

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		const ASoccerAICharacter* Teammate = *It;

		if (!IsValid(Teammate))
		{
			continue;
		}

		if (Teammate == Candidate)
		{
			continue;
		}

		if (Teammate->GetTeam() != Team)
		{
			continue;
		}

		if (Teammate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
		{
			continue;
		}

		const float TeammateDepthAlpha =
			GetAttackDepthAlphaForLocation(
				Teammate->GetActorLocation(),
				Team
			);

		if (
			TeammateDepthAlpha <=
			CandidateDepthAlpha - MinBehindDepthAlphaGap
			)
		{
			return true;
		}
	}

	return false;
}

float ASoccerMatchManager::ScoreDefensivePressureCandidate(
	ESoccerTeam DefendingTeam,
	const ASoccerAICharacter* Candidate,
	const FVector& ThreatLocation
) const
{
	if (!IsValid(Candidate))
	{
		return -TNumericLimits<float>::Max();
	}

	if (Candidate->GetTeam() != DefendingTeam)
	{
		return -TNumericLimits<float>::Max();
	}

	const ESoccerPlayerRole PlayerRole =
		Candidate->GetPlayerRole();

	if (PlayerRole == ESoccerPlayerRole::Goalkeeper)
	{
		return -TNumericLimits<float>::Max();
	}

	if (!CanCharacterTouchBallNow(Candidate))
	{
		return -TNumericLimits<float>::Max();
	}

	const float DistanceToThreat =
		FVector::Dist2D(
			Candidate->GetActorLocation(),
			ThreatLocation
		);

	float Score =
		5000.0f -
		DistanceToThreat * DefensivePressureDistanceWeight;

	const ASoccerAICharacter* CurrentPressureAI =
		DefendingTeam == ESoccerTeam::PlayerTeam
		? PlayerTeamPressureAI
		: OpponentTeamPressureAI;

	if (Candidate == CurrentPressureAI)
	{
		Score += DefensivePressureCurrentRoleBonus;
	}

	const float CandidateDepthAlpha =
		GetAttackDepthAlphaForLocation(
			Candidate->GetActorLocation(),
			DefendingTeam
		);

	const float ThreatDepthAlpha =
		GetAttackDepthAlphaForLocation(
			ThreatLocation,
			DefendingTeam
		);

	const bool bThreatNearOwnGoal =
		ThreatDepthAlpha <= DefensivePressureNearOwnGoalDepthAlpha;

	const bool bThreatFarFromOwnGoal =
		ThreatDepthAlpha >= DefensivePressureFarFromOwnGoalDepthAlpha;

	const bool bCandidateIsGoalSide =
		CandidateDepthAlpha <= ThreatDepthAlpha + 0.03f;

	if (!bCandidateIsGoalSide)
	{
		Score -= DefensivePressureWrongSidePenalty;
	}

	if (PlayerRole == ESoccerPlayerRole::Forward)
	{
		if (bThreatFarFromOwnGoal)
		{
			Score += 850.0f;
		}
		else if (bThreatNearOwnGoal)
		{
			Score -= 650.0f;
		}
		else
		{
			Score += 250.0f;
		}
	}
	else if (PlayerRole == ESoccerPlayerRole::Midfielder)
	{
		Score += 700.0f;

		if (bThreatNearOwnGoal)
		{
			Score += 150.0f;
		}
	}
	else if (PlayerRole == ESoccerPlayerRole::Defender)
	{
		if (bThreatNearOwnGoal)
		{
			Score += 650.0f;
		}
		else
		{
			Score += 150.0f;
		}

		const bool bHasCoverBehind =
			HasDefensiveCoverBehindCandidate(
				Candidate,
				DefensivePressureCoverBehindDepthGapAlpha
			);

		if (!bHasCoverBehind)
		{
			Score -= DefensivePressureNoCoverPenalty;
		}

		if (bThreatFarFromOwnGoal)
		{
			Score -= DefensivePressureDeepDefenderPenalty;
		}
	}

	FSoccerSlotTacticalInstruction IndividualInstruction;

	if (
		TryGetOpenPlayIndividualInstructionForCharacter(
			Candidate,
			IndividualInstruction
		)
		)
	{
		switch (IndividualInstruction.DefensiveInstruction)
		{
		case ESoccerIndividualDefensiveInstruction::PressBall:
			Score += IndividualPreferredRoleScoreBonus;
			break;

		case ESoccerIndividualDefensiveInstruction::Cover:
		case ESoccerIndividualDefensiveInstruction::MarkTightly:
			Score -= IndividualSecondaryRoleScoreBonus;
			break;

		case ESoccerIndividualDefensiveInstruction::HoldPosition:
		case ESoccerIndividualDefensiveInstruction::ProtectCenter:
			Score -= IndividualAvoidRoleScorePenalty;
			break;

		default:
			break;
		}
	}

	return Score;
}

ASoccerAICharacter* ASoccerMatchManager::FindBestDefensivePressureAI(
	ESoccerTeam DefendingTeam
) const
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	const FVector ThreatLocation =
		GetCurrentDefensiveThreatLocation(DefendingTeam);

	ASoccerAICharacter* CurrentPressureAI =
		DefendingTeam == ESoccerTeam::PlayerTeam
		? PlayerTeamPressureAI
		: OpponentTeamPressureAI;

	if (
		IsValid(CurrentPressureAI) &&
		CurrentPressureAI->GetTeam() == DefendingTeam &&
		CurrentPressureAI->GetPlayerRole() != ESoccerPlayerRole::Goalkeeper &&
		CanCharacterTouchBallNow(CurrentPressureAI) &&
		FVector::Dist2D(
			CurrentPressureAI->GetActorLocation(),
			ThreatLocation
		) <= FMath::Max(0.0f, DefensivePressureCommitDistance)
		)
	{
		return CurrentPressureAI;
	}

	ASoccerAICharacter* BestCharacter = nullptr;
	float BestScore = -TNumericLimits<float>::Max();

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		if (Candidate->GetTeam() != DefendingTeam)
		{
			continue;
		}

		if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
		{
			continue;
		}

		const float CandidateScore =
			ScoreDefensivePressureCandidate(
				DefendingTeam,
				Candidate,
				ThreatLocation
			);

		if (CandidateScore > BestScore)
		{
			BestScore = CandidateScore;
			BestCharacter = Candidate;
		}
	}

	return BestCharacter;
}

float ASoccerMatchManager::ScoreDefensiveGoalLaneCandidate(
	ESoccerTeam DefendingTeam,
	const ASoccerAICharacter* Candidate,
	const FVector& ThreatLocation,
	const ASoccerAICharacter* CurrentPressureAI
) const
{
	if (!IsValid(Candidate))
	{
		return -TNumericLimits<float>::Max();
	}

	if (Candidate->GetTeam() != DefendingTeam)
	{
		return -TNumericLimits<float>::Max();
	}

	const ESoccerPlayerRole PlayerRole =
		Candidate->GetPlayerRole();

	if (PlayerRole == ESoccerPlayerRole::Goalkeeper)
	{
		return -TNumericLimits<float>::Max();
	}

	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(DefendingTeam);

	const float CandidateDistanceToThreat =
		FVector::Dist2D(
			Candidate->GetActorLocation(),
			ThreatLocation
		);

	float Score =
		4000.0f -
		CandidateDistanceToThreat * DefensiveGoalLaneDistanceWeight;

	const ASoccerAICharacter* CurrentGoalLaneAI =
		DefendingTeam == ESoccerTeam::PlayerTeam
		? PlayerTeamSupportAI
		: OpponentTeamSupportAI;

	if (Candidate == CurrentGoalLaneAI)
	{
		Score += DefensiveGoalLaneCurrentRoleBonus;
	}

	const float CandidateDepthAlpha =
		GetAttackDepthAlphaForLocation(
			Candidate->GetActorLocation(),
			DefendingTeam
		);

	const float ThreatDepthAlpha =
		GetAttackDepthAlphaForLocation(
			ThreatLocation,
			DefendingTeam
		);

	const bool bCandidateIsGoalSide =
		CandidateDepthAlpha <= ThreatDepthAlpha + 0.03f;

	if (!bCandidateIsGoalSide)
	{
		Score -= DefensiveGoalLaneWrongSidePenalty;
	}

	if (PlayerRole == ESoccerPlayerRole::Defender)
	{
		Score += DefensiveGoalLaneDefenderBonus;
	}
	else if (PlayerRole == ESoccerPlayerRole::Midfielder)
	{
		Score += DefensiveGoalLaneMidfielderBonus;
	}
	else if (PlayerRole == ESoccerPlayerRole::Forward)
	{
		Score -= DefensiveGoalLaneForwardPenalty;
	}

	if (IsValid(CurrentPressureAI))
	{
		const float DistanceToPressureAI =
			FVector::Dist2D(
				Candidate->GetActorLocation(),
				CurrentPressureAI->GetActorLocation()
			);

		if (DistanceToPressureAI < DefensiveGoalLaneMinDistanceFromPressure)
		{
			Score -= DefensiveGoalLaneTooCloseToPressurePenalty;
		}
	}

	const float DistanceToOwnGoal =
		FVector::Dist2D(
			Candidate->GetActorLocation(),
			OwnGoalLocation
		);

	Score -= DistanceToOwnGoal * 0.10f;

	FSoccerSlotTacticalInstruction IndividualInstruction;

	if (
		TryGetOpenPlayIndividualInstructionForCharacter(
			Candidate,
			IndividualInstruction
		)
		)
	{
		switch (IndividualInstruction.DefensiveInstruction)
		{
		case ESoccerIndividualDefensiveInstruction::ProtectCenter:
			Score += IndividualPreferredRoleScoreBonus;
			break;

		case ESoccerIndividualDefensiveInstruction::Cover:
		case ESoccerIndividualDefensiveInstruction::HoldPosition:
			Score += IndividualSecondaryRoleScoreBonus;
			break;

		case ESoccerIndividualDefensiveInstruction::PressBall:
		case ESoccerIndividualDefensiveInstruction::MarkTightly:
			Score -= IndividualSecondaryRoleScoreBonus;
			break;

		default:
			break;
		}
	}

	return Score;
}


ASoccerAICharacter* ASoccerMatchManager::FindBestDefensiveGoalLaneAI(
	ESoccerTeam DefendingTeam,
	const TArray<const ASoccerAICharacter*>& ExcludedCharacters,
	const ASoccerAICharacter* CurrentPressureAI
) const
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	const FVector ThreatLocation =
		GetCurrentDefensiveThreatLocation(DefendingTeam);

	ASoccerAICharacter* BestCharacter = nullptr;
	float BestScore = -TNumericLimits<float>::Max();

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		if (Candidate->GetTeam() != DefendingTeam)
		{
			continue;
		}

		if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
		{
			continue;
		}

		if (ExcludedCharacters.Contains(Candidate))
		{
			continue;
		}

		const float CandidateScore =
			ScoreDefensiveGoalLaneCandidate(
				DefendingTeam,
				Candidate,
				ThreatLocation,
				CurrentPressureAI
			);

		if (CandidateScore > BestScore)
		{
			BestScore = CandidateScore;
			BestCharacter = Candidate;
		}
	}

	return BestCharacter;
}

bool ASoccerMatchManager::TryBuildCollectiveDefenseContextIC5(ESoccerTeam DefendingTeam,
    const ASoccerAICharacter* Pressure, FVector& Threat) const
{
    // Preserve restarts, loose balls/pass flight, human priority, low pressing,
    // goalkeeper authority and near-goal emergencies. No new pressure assignment.
    if (!bEnableCollectiveDefensiveCoverIC5 || !IsMatchPeriodGameplayActive() || IsImmediateDefensiveDangerForTeam(DefendingTeam) ||
        !ShouldApplyCollectiveTacticsToOpenPlay(DefendingTeam) || !IsTeamCurrentlyDefending(DefendingTeam) ||
        !IsValid(Pressure) || IsCharacterInVisualSubstitution(Pressure) || !CanCharacterTouchBallNow(Pressure) ||
        IsBallProtectedFromCharacter(Pressure) || !ShouldCollectivePressureEngageBall(DefendingTeam, Pressure) ||
        !IsValid(SoccerBall) || !IsValid(PossessingCharacter) || PossessingCharacter->GetTeam() != GetOppositeTeam(DefendingTeam) ||
        !DoesTeamHavePossession(GetOppositeTeam(DefendingTeam))) return false;
    const auto* CarrierAI = Cast<ASoccerAICharacter>(PossessingCharacter);
    const auto* CarrierHuman = Cast<AThirdPersonCppCharacter>(PossessingCharacter);
    if (IsValid(CarrierAI) ? (!CarrierAI->IsAIPossessingBall() || CarrierAI->GetControlledAIBall() != SoccerBall || IsCharacterInVisualSubstitution(CarrierAI))
        : (!IsValid(CarrierHuman) || !CarrierHuman->HasHumanLogicalBallControl())) return false;
    ASoccerAICharacter* Keeper = nullptr;
    FVector AreaThreat, AreaGoal, AreaAttack, AreaRight;
    if (TryBuildGoalAreaDefenderCoordinationContext(Pressure, Keeper, AreaThreat, AreaGoal, AreaAttack, AreaRight)) return false;
    Threat = GetCurrentDefensiveThreatLocation(DefendingTeam);
    if (Threat.IsNearlyZero() || GetAttackDepthAlphaForLocation(Threat, DefendingTeam) <= DefensivePressureNearOwnGoalDepthAlpha) return false;
    return true;
}

bool ASoccerMatchManager::TryAssignCollectiveDefensiveCoverIC5(ESoccerTeam DefendingTeam,
    ASoccerAICharacter* Pressure, ASoccerAICharacter*& OutLane, ASoccerAICharacter*& OutCenter)
{
    FVector Threat;
    if (!TryBuildCollectiveDefenseContextIC5(DefendingTeam, Pressure, Threat)) return false;
    UWorld* World = GetWorld();
    if (!World) return false;
    const bool bLog = bLogCollectiveAI5 && !bCollectiveDefenseFinalIC5;
    const double Start = bLog ? FPlatformTime::Seconds() : 0.0;
    using namespace SoccerCollectiveShared;
    TArray<ASoccerAICharacter*, TInlineAllocator<8>> Players;
    TArray<FCoverCandidateIC5, TInlineAllocator<8>> Candidates;
    const auto& Explicit = GetExplicitIndividualMarkingAssignmentsForTeamInternal(DefendingTeam);
    const auto& Collective = GetCollectiveManMarkingAssignmentsForTeamInternal(DefendingTeam);
    const float ThreatDepth = GetAttackDepthAlphaForLocation(Threat, DefendingTeam);
    // Same enumeration and score functions as the previous sequential search.
    // Score each candidate only once per duty; no per-pair navigation requests.
    for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
    {
        ASoccerAICharacter* Candidate = *It;
        if (!IsValid(Candidate) || Candidate == Pressure || Candidate->GetTeam() != DefendingTeam ||
            Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper) continue;
        FCoverCandidateIC5 S;
        S.LaneScore = ScoreDefensiveGoalLaneCandidate(DefendingTeam, Candidate, Threat, Pressure);
        S.CenterScore = ScoreDefensiveCoverCenterCandidate(DefendingTeam, Candidate);
        S.bUsable = !IsCharacterInVisualSubstitution(Candidate);
        S.bGoalSide = GetAttackDepthAlphaForLocation(Candidate->GetActorLocation(), DefendingTeam) <= ThreatDepth + 0.03f;
        S.bProtected = IsValid(Explicit.FindRef(Candidate)) || IsValid(Collective.FindRef(Candidate));
        FSoccerSlotTacticalInstruction Instruction;
        if (TryGetOpenPlayIndividualInstructionForCharacter(Candidate, Instruction))
        {
            S.bProtected |= Instruction.DefensiveInstruction == ESoccerIndividualDefensiveInstruction::HoldPosition ||
                Instruction.DefensiveInstruction == ESoccerIndividualDefensiveInstruction::MarkTightly;
        }
        if (Candidate->HasPlayerProfile())
        {
            const float Positioning = UnitIC3(Candidate->GetPlayerProfileDefensivePositioningAlpha());
            const float Anticipation = UnitIC3(Candidate->GetPlayerProfileAnticipationAlpha());
            const float Decision = UnitIC3(Candidate->GetPlayerProfileDecisionMakingAlpha());
            S.LaneReading = 0.45f*Positioning + 0.35f*Anticipation + 0.20f*Decision;
            S.CenterReading = 0.55f*Positioning + 0.25f*Anticipation + 0.20f*Decision;
        }
        Players.Add(Candidate); Candidates.Add(S);
    }
    const FCoverPairIC5 Pair = SelectCoverPairIC5(Candidates.GetData(), Candidates.Num(),
        CollectiveDefensiveCoverMaxLaneLossIC5, CollectiveDefensiveCoverMinGainIC5, CollectiveDefensiveCoverReadingBonusIC5);
    const bool bComplete = Pair.Lane >= 0 && Pair.Center >= 0;
    const bool bChanged = bComplete && (Pair.Lane != Pair.BaseLane || Pair.Center != Pair.BaseCenter);
    if (bComplete) { OutLane = Players[Pair.Lane]; OutCenter = Players[Pair.Center]; }
    if (bLog)
    {
        auto& S = DefendingTeam == ESoccerTeam::PlayerTeam ? PlayerCollectiveDefenseIC5 : OpponentCollectiveDefenseIC5;
        bCollectiveDefenseDirtyIC5 = true;
        ++S.Searches; S.Candidates += Candidates.Num(); S.Pairs += Pair.Pairs;
        S.Protected += Pair.Protected; S.LaneLoss += Pair.LaneLoss; S.WrongSide += Pair.WrongSide; S.LegacyLoss += Pair.LegacyLoss;
        if (!bComplete) ++S.Insufficient;
        else if (bChanged)
        {
            ++S.Changed;
            if (Pair.Lane == Pair.BaseCenter && Pair.Center == Pair.BaseLane) ++S.Swapped;
            S.LaneDelta += Pair.LaneDelta; S.CenterDelta += Pair.CenterDelta; S.ReadingDelta += Pair.ReadingDelta; S.Gain += Pair.Gain;
        }
        else if (Pair.bBelowGain) ++S.BelowGain;
        else ++S.NoBetter;
        const double Ms = (FPlatformTime::Seconds() - Start) * 1000.0;
        S.TotalMs += Ms; S.MaxMs = FMath::Max(S.MaxMs, Ms);
        const float Now = World->GetTimeSeconds();
        if (bChanged && Now - S.LastChangeLog >= 0.75f)
        {
            S.LastChangeLog = Now;
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5] COVER time=%.3f team=%d part=1/6 pressure=%s"),
                Now, DefendingTeam == ESoccerTeam::PlayerTeam ? 0 : 1, *Pressure->GetName());
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5] COVER time=%.3f team=%d part=2/6 oldLane=%s"),
                Now, DefendingTeam == ESoccerTeam::PlayerTeam ? 0 : 1, *Players[Pair.BaseLane]->GetName());
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5] COVER time=%.3f team=%d part=3/6 lane=%s"),
                Now, DefendingTeam == ESoccerTeam::PlayerTeam ? 0 : 1, *OutLane->GetName());
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5] COVER time=%.3f team=%d part=4/6 oldCenter=%s"),
                Now, DefendingTeam == ESoccerTeam::PlayerTeam ? 0 : 1, *Players[Pair.BaseCenter]->GetName());
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5] COVER time=%.3f team=%d part=5/6 center=%s laneDelta=%.2f"),
                Now, DefendingTeam == ESoccerTeam::PlayerTeam ? 0 : 1, *OutCenter->GetName(), Pair.LaneDelta);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5] COVER time=%.3f team=%d part=6/6 centerDelta=%.2f readingDelta=%.2f gain=%.2f"),
                Now, DefendingTeam == ESoccerTeam::PlayerTeam ? 0 : 1, Pair.CenterDelta, Pair.ReadingDelta, Pair.Gain);
        }
    }
    return bComplete;
}

float ASoccerMatchManager::ScoreDangerousAttackingReceiver(
	ESoccerTeam DefendingTeam,
	const ASoccerCharacterBase* CandidateReceiver
) const
{
	if (!IsValid(CandidateReceiver))
	{
		return -TNumericLimits<float>::Max();
	}

	const ESoccerTeam AttackingTeam =
		GetOppositeTeam(DefendingTeam);

	if (CandidateReceiver->GetTeam() != AttackingTeam)
	{
		return -TNumericLimits<float>::Max();
	}

	if (CandidateReceiver == PossessingCharacter)
	{
		return -TNumericLimits<float>::Max();
	}

	const ESoccerPlayerRole ReceiverRole =
		CandidateReceiver->GetPlayerRole();

	if (ReceiverRole == ESoccerPlayerRole::Goalkeeper)
	{
		return -TNumericLimits<float>::Max();
	}

	const FVector ReceiverLocation =
		CandidateReceiver->GetActorLocation();

	const float ReceiverDepthAlpha =
		GetAttackDepthAlphaForLocation(
			ReceiverLocation,
			AttackingTeam
		);

	float Score =
		ReceiverDepthAlpha *
		DefensiveDangerousReceiverDepthWeight;

	if (ReceiverRole == ESoccerPlayerRole::Forward)
	{
		Score += DefensiveDangerousReceiverForwardBonus;
	}
	else if (ReceiverRole == ESoccerPlayerRole::Midfielder)
	{
		Score += DefensiveDangerousReceiverMidfielderBonus;
	}

	if (ReceiverDepthAlpha >= DefensiveDangerousReceiverNearGoalDepthAlpha)
	{
		Score += DefensiveDangerousReceiverNearGoalBonus;
	}

	const int32 DefendersNearReceiver =
		CountOpponentsAroundLocation(
			AttackingTeam,
			ReceiverLocation,
			DefensiveDangerousReceiverFreeRadius
		);

	Score -=
		DefendersNearReceiver *
		DefensiveDangerousReceiverDefenderNearPenalty;

	FVector PassSourceLocation =
		GetCurrentDefensiveThreatLocation(DefendingTeam);

	if (PassSourceLocation.IsNearlyZero())
	{
		PassSourceLocation =
			IsValid(SoccerBall)
			? SoccerBall->GetActorLocation()
			: ReceiverLocation;
	}

	const float DistanceFromPassSource =
		FVector::Dist2D(
			PassSourceLocation,
			ReceiverLocation
		);

	if (DistanceFromPassSource < 300.0f)
	{
		Score -= 320.0f;
	}
	else if (DistanceFromPassSource <= 2800.0f)
	{
		Score += 180.0f;
	}
	else
	{
		Score -= 420.0f;
	}

	const bool bPassLaneBlocked =
		IsOpponentBlockingLaneBetweenLocations(
			AttackingTeam,
			PassSourceLocation,
			ReceiverLocation,
			DefensiveDangerousReceiverPassLaneHalfWidth
		);

	if (bPassLaneBlocked)
	{
		Score -= DefensiveDangerousReceiverPassLaneBlockedPenalty;
	}

	return Score;
}

ASoccerCharacterBase* ASoccerMatchManager::FindMostDangerousAttackingReceiver(
	ESoccerTeam DefendingTeam,
	const TArray<const ASoccerCharacterBase*>& ExcludedReceivers
) const
{
	if (
		ShouldApplyCollectiveTacticsToOpenPlay(DefendingTeam) &&
		GetTacticalPlanForTeamInternal(DefendingTeam).MarkingStyle ==
			ESoccerMarkingStyle::Zonal
		)
	{
		// Explicit individual marks were already reserved before this selector.
		// Zonal marking disables only the extra automatic receiver follower.
		return nullptr;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	ASoccerCharacterBase* BestReceiver = nullptr;
	float BestScore = -TNumericLimits<float>::Max();

	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		ASoccerCharacterBase* CandidateReceiver = *It;

		if (!IsValid(CandidateReceiver))
		{
			continue;
		}

		if (ExcludedReceivers.Contains(CandidateReceiver))
		{
			continue;
		}

		const float CandidateScore =
			ScoreDangerousAttackingReceiver(
				DefendingTeam,
				CandidateReceiver
			);

		if (CandidateScore > BestScore)
		{
			BestScore = CandidateScore;
			BestReceiver = CandidateReceiver;
		}
	}

	if (BestScore < DefensiveDangerousReceiverMinScore)
	{
		return nullptr;
	}

	return BestReceiver;
}

float ASoccerMatchManager::ScoreDefensiveMarkerCandidate(
	ESoccerTeam DefendingTeam,
	const ASoccerAICharacter* CandidateMarker,
	const ASoccerCharacterBase* ReceiverToMark
) const
{
	if (!IsValid(CandidateMarker) || !IsValid(ReceiverToMark))
	{
		return -TNumericLimits<float>::Max();
	}

	if (CandidateMarker->GetTeam() != DefendingTeam)
	{
		return -TNumericLimits<float>::Max();
	}

	if (CandidateMarker->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
	{
		return -TNumericLimits<float>::Max();
	}

	const FVector ReceiverLocation =
		ReceiverToMark->GetActorLocation();

	const float DistanceToReceiver =
		FVector::Dist2D(
			CandidateMarker->GetActorLocation(),
			ReceiverLocation
		);

	float Score =
		4000.0f -
		DistanceToReceiver * DefensiveMarkerDistanceWeight;

	const ASoccerAICharacter* CurrentMarkerAI =
		DefendingTeam == ESoccerTeam::PlayerTeam
		? PlayerTeamDefensiveMarkerAI
		: OpponentTeamDefensiveMarkerAI;

	if (CandidateMarker == CurrentMarkerAI)
	{
		Score += DefensiveMarkerCurrentRoleBonus;
	}

	const ESoccerPlayerRole MarkerRole =
		CandidateMarker->GetPlayerRole();

	if (MarkerRole == ESoccerPlayerRole::Defender)
	{
		Score += DefensiveMarkerDefenderBonus;
	}
	else if (MarkerRole == ESoccerPlayerRole::Midfielder)
	{
		Score += DefensiveMarkerMidfielderBonus;
	}
	else if (MarkerRole == ESoccerPlayerRole::Forward)
	{
		Score -= DefensiveMarkerForwardPenalty;
	}

	const float MarkerDepthAlpha =
		GetAttackDepthAlphaForLocation(
			CandidateMarker->GetActorLocation(),
			DefendingTeam
		);

	const float ReceiverDepthAlphaForDefendingTeam =
		GetAttackDepthAlphaForLocation(
			ReceiverLocation,
			DefendingTeam
		);

	const bool bMarkerIsGoalSide =
		MarkerDepthAlpha <= ReceiverDepthAlphaForDefendingTeam + 0.04f;

	if (!bMarkerIsGoalSide)
	{
		Score -= DefensiveMarkerWrongSidePenalty;
	}

	FSoccerSlotTacticalInstruction IndividualInstruction;

	if (
		TryGetOpenPlayIndividualInstructionForCharacter(
			CandidateMarker,
			IndividualInstruction
		)
		)
	{
		switch (IndividualInstruction.DefensiveInstruction)
		{
		case ESoccerIndividualDefensiveInstruction::MarkTightly:
			// With target "Automatic", this instruction means: prefer this
			// player for the legacy dangerous-receiver marking role. Explicit
			// slot targets are coordinated separately before this selector.
			if (IndividualInstruction.MarkingTargetSlotId.IsNone())
			{
				Score += IndividualPreferredRoleScoreBonus;
			}
			break;

		case ESoccerIndividualDefensiveInstruction::Cover:
			Score -= IndividualSecondaryRoleScoreBonus;
			break;

		case ESoccerIndividualDefensiveInstruction::HoldPosition:
		case ESoccerIndividualDefensiveInstruction::ProtectCenter:
		case ESoccerIndividualDefensiveInstruction::PressBall:
			Score -= IndividualAvoidRoleScorePenalty;
			break;

		default:
			break;
		}
	}

	return Score;
}

ASoccerAICharacter* ASoccerMatchManager::FindBestDefensiveMarkerAI(
	ESoccerTeam DefendingTeam,
	const ASoccerCharacterBase* ReceiverToMark,
	const TArray<const ASoccerAICharacter*>& ExcludedCharacters
) const
{
	if (!IsValid(ReceiverToMark))
	{
		return nullptr;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	ASoccerAICharacter* BestMarker = nullptr;
	float BestScore = -TNumericLimits<float>::Max();

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* CandidateMarker = *It;

		if (!IsValid(CandidateMarker))
		{
			continue;
		}

		if (CandidateMarker->GetTeam() != DefendingTeam)
		{
			continue;
		}

		if (CandidateMarker->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
		{
			continue;
		}

		if (ExcludedCharacters.Contains(CandidateMarker))
		{
			continue;
		}

		const float CandidateScore =
			ScoreDefensiveMarkerCandidate(
				DefendingTeam,
				CandidateMarker,
				ReceiverToMark
			);

		if (CandidateScore > BestScore)
		{
			BestScore = CandidateScore;
			BestMarker = CandidateMarker;
		}
	}

	return BestMarker;
}

FVector ASoccerMatchManager::BuildDefendMarkReceiverLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (SoccerAICharacter == nullptr)
	{
		return FVector::ZeroVector;
	}

	const ESoccerTeam DefendingTeam =
		SoccerAICharacter->GetTeam();

	const ASoccerCharacterBase* ReceiverToMark =
		GetDefensiveMarkedReceiverForCharacter(SoccerAICharacter);

	if (!IsValid(ReceiverToMark))
	{
		return BuildDefendCompactShapeLocation(SoccerAICharacter);
	}

	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(DefendingTeam);

	const FVector OpponentGoalLocation =
		GetOpponentGoalReferenceLocation(DefendingTeam);

	FVector TeamAttackDirection =
		OpponentGoalLocation - OwnGoalLocation;

	TeamAttackDirection.Z = 0.0f;

	const float FieldLength =
		TeamAttackDirection.Size();

	if (FieldLength <= 1.0f)
	{
		return BuildDefendCompactShapeLocation(SoccerAICharacter);
	}

	TeamAttackDirection =
		TeamAttackDirection / FieldLength;

	const FVector RightDirection =
		GetFieldRightDirectionForTeam(DefendingTeam);

	if (RightDirection.IsNearlyZero())
	{
		return BuildDefendCompactShapeLocation(SoccerAICharacter);
	}

	FVector DirectionReceiverToGoal =
		OwnGoalLocation - ReceiverToMark->GetActorLocation();

	DirectionReceiverToGoal.Z = 0.0f;

	if (DirectionReceiverToGoal.IsNearlyZero())
	{
		return BuildDefendCompactShapeLocation(SoccerAICharacter);
	}

	DirectionReceiverToGoal =
		DirectionReceiverToGoal.GetSafeNormal();

	float GoalSideMarkingDistance = DefensiveMarkReceiverGoalSideDistance;

	if (
		ShouldApplyCollectiveTacticsToOpenPlay(DefendingTeam) &&
		GetTacticalPlanForTeamInternal(DefendingTeam).MarkingStyle ==
			ESoccerMarkingStyle::ManToMan
		)
	{
		GoalSideMarkingDistance *= 0.75f;
	}

	FVector DesiredLocation =
		ReceiverToMark->GetActorLocation() +
		DirectionReceiverToGoal * GoalSideMarkingDistance;

	const float DesiredDepth =
		FVector::DotProduct(
			DesiredLocation - OwnGoalLocation,
			TeamAttackDirection
		);

	const float DesiredLateral =
		FVector::DotProduct(
			DesiredLocation - OwnGoalLocation,
			RightDirection
		);

	const float ClampedDepth =
		FMath::Clamp(
			DesiredDepth,
			DefensiveMarkReceiverMinDistanceFromOwnGoal,
			FieldLength * 0.82f
		);

	const float ScaledShapeMaxLateralOffset =
		FMath::Min(
			SoccerFieldDimensions::ScaleAuthoredLateralDistance(
				AttackShapeMaxLateralOffset
			),
			FMath::Max(0.0f, SoccerFieldDimensions::HalfPitchWidthCm - 120.0f)
		);

	const float ClampedLateral =
		FMath::Clamp(
			DesiredLateral,
			-ScaledShapeMaxLateralOffset,
			ScaledShapeMaxLateralOffset
		);

	DesiredLocation =
		OwnGoalLocation +
		TeamAttackDirection * ClampedDepth +
		RightDirection * ClampedLateral;

	// Explicit man marking may pull a player away from his normal slot, but it
	// should not drag the whole defensive structure across the pitch. Automatic
	// dangerous-receiver marking keeps the legacy unrestricted behavior.
	if (
		(
			IsValid(GetExplicitIndividualMarkingTarget(SoccerAICharacter)) ||
			IsValid(GetCollectiveManMarkingTarget(SoccerAICharacter))
		) &&
		IndividualMarkingMaxFollowDistanceFromStructure > 0.0f
		)
	{
		FSoccerFormationSlot StructuralSlot;
		FVector StructuralLocation = FVector::ZeroVector;

		if (TryGetFormationStructuralReference(
			SoccerAICharacter,
			StructuralSlot,
			StructuralLocation
		))
		{
			FVector FromStructureToMark = DesiredLocation - StructuralLocation;
			FromStructureToMark.Z = 0.0f;

			const float FollowDistance = FromStructureToMark.Size();

			if (FollowDistance > IndividualMarkingMaxFollowDistanceFromStructure)
			{
				DesiredLocation =
					StructuralLocation +
					FromStructureToMark.GetSafeNormal() *
					IndividualMarkingMaxFollowDistanceFromStructure;
			}
		}
	}

	DesiredLocation.Z =
		SoccerAICharacter->GetActorLocation().Z;

	return ProjectLocationToNavigation(
		DesiredLocation,
		SoccerAICharacter
	);
}

bool ASoccerMatchManager::HasDefensiveCoverBehindPressureCharacter(
	const ASoccerAICharacter* PressureCharacter,
	float MinBehindDepthAlphaGap
) const
{
	if (!IsValid(PressureCharacter))
	{
		return false;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	const ESoccerTeam DefendingTeam =
		PressureCharacter->GetTeam();

	const float PressureDepthAlpha =
		GetAttackDepthAlphaForLocation(
			PressureCharacter->GetActorLocation(),
			DefendingTeam
		);

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		const ASoccerAICharacter* Teammate = *It;

		if (!IsValid(Teammate))
		{
			continue;
		}

		if (Teammate == PressureCharacter)
		{
			continue;
		}

		if (Teammate->GetTeam() != DefendingTeam)
		{
			continue;
		}

		if (Teammate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
		{
			continue;
		}

		const float TeammateDepthAlpha =
			GetAttackDepthAlphaForLocation(
				Teammate->GetActorLocation(),
				DefendingTeam
			);

		if (
			TeammateDepthAlpha <=
			PressureDepthAlpha - MinBehindDepthAlphaGap
			)
		{
			return true;
		}
	}

	return false;
}

float ASoccerMatchManager::ScoreDefensiveStealOpportunity(
	const ASoccerAICharacter* PressureCharacter,
	const ASoccerCharacterBase* InPossessingCharacter,
	const ASoccerBall* InSoccerBall
) const
{
	if (
		!IsValid(PressureCharacter) ||
		!IsValid(InPossessingCharacter) ||
		!IsValid(InSoccerBall)
		)
	{
		return -TNumericLimits<float>::Max();
	}

	const ESoccerTeam DefendingTeam =
		PressureCharacter->GetTeam();

	if (!IsTeamCurrentlyDefending(DefendingTeam))
	{
		return -TNumericLimits<float>::Max();
	}

	if (InPossessingCharacter->GetTeam() == DefendingTeam)
	{
		return -TNumericLimits<float>::Max();
	}

	if (PressureCharacter->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
	{
		return -TNumericLimits<float>::Max();
	}

	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(DefendingTeam);

	const FVector PressureLocation =
		PressureCharacter->GetActorLocation();

	const FVector PossessorLocation =
		InPossessingCharacter->GetActorLocation();

	const float DistanceToBall =
		FVector::Dist2D(
			PressureLocation,
			InSoccerBall->GetActorLocation()
		);

	float Score = 0.0f;

	Score +=
		(DefensiveStealIdealDistance - DistanceToBall) *
		DefensiveStealDistanceWeight;

	FVector FromPossessorToOwnGoal =
		OwnGoalLocation - PossessorLocation;

	FromPossessorToOwnGoal.Z = 0.0f;

	FVector FromPossessorToPressure =
		PressureLocation - PossessorLocation;

	FromPossessorToPressure.Z = 0.0f;

	if (
		!FromPossessorToOwnGoal.IsNearlyZero() &&
		!FromPossessorToPressure.IsNearlyZero()
		)
	{
		FromPossessorToOwnGoal =
			FromPossessorToOwnGoal.GetSafeNormal();

		FromPossessorToPressure =
			FromPossessorToPressure.GetSafeNormal();

		const float GoalSideDot =
			FVector::DotProduct(
				FromPossessorToOwnGoal,
				FromPossessorToPressure
			);

		if (GoalSideDot >= DefensiveStealGoalSideDotThreshold)
		{
			Score +=
				DefensiveStealGoalSideBonus *
				FMath::Clamp(GoalSideDot, 0.0f, 1.0f);
		}
		else
		{
			Score -= DefensiveStealWrongSidePenalty;
		}
	}

	const bool bHasCoverBehind =
		HasDefensiveCoverBehindPressureCharacter(
			PressureCharacter,
			DefensiveStealCoverBehindDepthGapAlpha
		);

	if (bHasCoverBehind)
	{
		Score += DefensiveStealCoverBehindBonus;
	}
	else
	{
		Score -= DefensiveStealNoCoverPenalty;
	}

	const float ThreatDepthAlpha =
		GetAttackDepthAlphaForLocation(
			PossessorLocation,
			DefendingTeam
		);

	if (ThreatDepthAlpha <= DefensiveStealDangerNearGoalDepthAlpha)
	{
		const float NearGoalUrgency =
			1.0f - FMath::Clamp(
				ThreatDepthAlpha / DefensiveStealDangerNearGoalDepthAlpha,
				0.0f,
				1.0f
			);

		Score +=
			DefensiveStealDangerNearGoalBonus *
			FMath::Lerp(
				0.65f,
				1.35f,
				NearGoalUrgency
			);
	}

	const ESoccerPlayerRole PressureRole =
		PressureCharacter->GetPlayerRole();

	if (PressureRole == ESoccerPlayerRole::Forward)
	{
		Score += DefensiveStealForwardPressureBonus;
	}
	else if (PressureRole == ESoccerPlayerRole::Midfielder)
	{
		Score += DefensiveStealMidfielderPressureBonus;
	}
	else if (PressureRole == ESoccerPlayerRole::Defender)
	{
		Score += DefensiveStealDefenderPressureBonus;

		if (ThreatDepthAlpha >= DefensiveStealFarFromGoalDepthAlpha)
		{
			Score -= DefensiveStealDefenderFarFromGoalPenalty;
		}
	}

	return Score;
}

bool ASoccerMatchManager::ShouldDefensivePressureAttemptSteal(
	const ASoccerAICharacter* PressureCharacter,
	const ASoccerCharacterBase* InPossessingCharacter,
	const ASoccerBall* InSoccerBall
) const
{
	if (
		!IsValid(PressureCharacter) ||
		!IsValid(InPossessingCharacter) ||
		!IsValid(InSoccerBall)
		)
	{
		return false;
	}

	const ESoccerTeam DefendingTeam =
		PressureCharacter->GetTeam();

	if (!IsTeamCurrentlyDefending(DefendingTeam))
	{
		return false;
	}

	if (InPossessingCharacter->GetTeam() == DefendingTeam)
	{
		return false;
	}

	if (IsBallProtectedFromCharacter(PressureCharacter))
	{
		return false;
	}

	const float ThreatDepthAlpha =
		GetAttackDepthAlphaForLocation(
			InPossessingCharacter->GetActorLocation(),
			DefendingTeam
		);

	const float DistanceToBall =
		FVector::Dist2D(
			PressureCharacter->GetActorLocation(),
			InSoccerBall->GetActorLocation()
		);

	// Zona de emergencia:
	// Si el rival está cerca de nuestro arco y el presionador ya está
	// a distancia razonable, que intente robar aunque la puntuación
	// táctica no sea perfecta.
	const bool bEmergencyNearGoal =
		ThreatDepthAlpha <= DefensiveStealEmergencyDepthAlpha &&
		DistanceToBall <= DefensiveStealEmergencyBallDistance;

	if (bEmergencyNearGoal)
	{
		return true;
	}

	const float OpportunityScore =
		ScoreDefensiveStealOpportunity(
			PressureCharacter,
			InPossessingCharacter,
			InSoccerBall
		);

	// Cerca del arco somos más agresivos.
	// No exigimos la misma puntuación que en mitad de cancha.
	if (ThreatDepthAlpha <= DefensiveStealDangerNearGoalDepthAlpha)
	{
		return OpportunityScore >= DefensiveStealMinOpportunityScore * 0.35f;
	}

	return OpportunityScore >= DefensiveStealMinOpportunityScore;
}

float ASoccerMatchManager::ScoreDefensiveCoverCenterCandidate(
	ESoccerTeam DefendingTeam,
	const ASoccerAICharacter* Candidate
) const
{
	if (!IsValid(Candidate))
	{
		return -TNumericLimits<float>::Max();
	}

	if (Candidate->GetTeam() != DefendingTeam)
	{
		return -TNumericLimits<float>::Max();
	}

	const ESoccerPlayerRole PlayerRole =
		Candidate->GetPlayerRole();

	if (PlayerRole == ESoccerPlayerRole::Goalkeeper)
	{
		return -TNumericLimits<float>::Max();
	}

	const FVector DesiredCoverLocation =
		BuildDefendCoverCenterLocation(Candidate);

	const float DistanceToCoverLocation =
		FVector::Dist2D(
			Candidate->GetActorLocation(),
			DesiredCoverLocation
		);

	float Score =
		4000.0f -
		DistanceToCoverLocation * DefensiveCoverCenterDistanceWeight;

	const ASoccerAICharacter* CurrentCoverCenterAI =
		DefendingTeam == ESoccerTeam::PlayerTeam
		? PlayerTeamCoverAI
		: OpponentTeamCoverAI;

	if (Candidate == CurrentCoverCenterAI)
	{
		Score += DefensiveCoverCenterCurrentRoleBonus;
	}

	if (PlayerRole == ESoccerPlayerRole::Midfielder)
	{
		Score += DefensiveCoverCenterMidfielderBonus;
	}
	else if (PlayerRole == ESoccerPlayerRole::Defender)
	{
		Score += DefensiveCoverCenterDefenderBonus;
	}
	else if (PlayerRole == ESoccerPlayerRole::Forward)
	{
		Score -= DefensiveCoverCenterForwardPenalty;
	}

	FSoccerSlotTacticalInstruction IndividualInstruction;

	if (
		TryGetOpenPlayIndividualInstructionForCharacter(
			Candidate,
			IndividualInstruction
		)
		)
	{
		switch (IndividualInstruction.DefensiveInstruction)
		{
		case ESoccerIndividualDefensiveInstruction::Cover:
		case ESoccerIndividualDefensiveInstruction::ProtectCenter:
			Score += IndividualPreferredRoleScoreBonus;
			break;

		case ESoccerIndividualDefensiveInstruction::HoldPosition:
			Score += IndividualSecondaryRoleScoreBonus;
			break;

		case ESoccerIndividualDefensiveInstruction::PressBall:
			Score -= IndividualAvoidRoleScorePenalty;
			break;

		case ESoccerIndividualDefensiveInstruction::MarkTightly:
			Score -= IndividualSecondaryRoleScoreBonus;
			break;

		default:
			break;
		}
	}

	return Score;
}

ASoccerAICharacter* ASoccerMatchManager::FindBestDefensiveCoverCenterAI(
	ESoccerTeam DefendingTeam,
	const TArray<const ASoccerAICharacter*>& ExcludedCharacters
) const
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	ASoccerAICharacter* BestCharacter = nullptr;
	float BestScore = -TNumericLimits<float>::Max();

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		if (Candidate->GetTeam() != DefendingTeam)
		{
			continue;
		}

		if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
		{
			continue;
		}

		if (ExcludedCharacters.Contains(Candidate))
		{
			continue;
		}

		const float CandidateScore =
			ScoreDefensiveCoverCenterCandidate(
				DefendingTeam,
				Candidate
			);

		if (CandidateScore > BestScore)
		{
			BestScore = CandidateScore;
			BestCharacter = Candidate;
		}
	}

	return BestCharacter;
}

//////

// ============================================================
// THROW IN
// ============================================================

bool ASoccerMatchManager::IsThrowInRestartActive() const
{
	return
		IsThrowInMatchStateActive() ||
		IsThrowInDelayPositioningActive() ||
		MatchPlayState == ESoccerMatchPlayState::ThrowInSetup ||
		MatchPlayState == ESoccerMatchPlayState::ThrowInPositioning ||
		MatchPlayState == ESoccerMatchPlayState::ThrowInExecuting ||
		bThrowInExecutionActive;
}

bool ASoccerMatchManager::IsThrowInDelayPositioningActive() const
{
	return
		bThrowInStagedDuringBallOutOfPlayDelay &&
		IsBallOutOfPlayDelayActive() &&
		IsRestartContextActive() &&
		ActiveRestartType == ESoccerRestartType::ThrowIn &&
		ActiveRestartTeam == ThrowInTeam &&
		IsValid(ThrowInTakerAI) &&
		IsValid(ThrowInReceiverAI);
}

bool ASoccerMatchManager::IsThrowInTaker(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return
		!bThrowInHumanTakerClaimed &&
		!bThrowInHumanTakerCommitted &&
		IsValid(SoccerAICharacter) &&
		SoccerAICharacter == ThrowInTakerAI &&
		(IsThrowInRestartActive() || bThrowInExecutionActive);
}

bool ASoccerMatchManager::IsHumanThrowInTaker(
	const AThirdPersonCppCharacter* HumanCharacter
) const
{
	return
		IsValid(HumanCharacter) &&
		IsValid(ThrowInHumanTaker) &&
		HumanCharacter == ThrowInHumanTaker &&
		(bThrowInHumanTakerClaimed || bThrowInHumanTakerCommitted);
}

bool ASoccerMatchManager::CanHumanThrowInTakerExecuteNow(
	const AThirdPersonCppCharacter* HumanCharacter
) const
{
	return
		bThrowInHumanTakerCommitted &&
		bThrowInHumanExecutionAuthorized &&
		!bThrowInBallReleased &&
		bThrowInExecutionActive &&
		MatchPlayState == ESoccerMatchPlayState::ThrowInExecuting &&
		IsHumanThrowInTaker(HumanCharacter) &&
		IsValid(HumanCharacter) &&
		HumanCharacter->IsHoldingThrowInBall();
}

bool ASoccerMatchManager::IsHumanThrowInMovementLocked(
	const AThirdPersonCppCharacter* HumanCharacter
) const
{
	return
		IsValid(HumanCharacter) &&
		IsValid(ThrowInHumanTaker) &&
		HumanCharacter == ThrowInHumanTaker &&
		bThrowInHumanTakerCommitted &&
		bThrowInExecutionActive;
}

bool ASoccerMatchManager::TryStartHumanThrowInToTarget(
	AThirdPersonCppCharacter* HumanCharacter,
	const FVector& RequestedTargetLocation
)
{
	if (
		!CanHumanThrowInTakerExecuteNow(HumanCharacter) ||
		bThrowInHumanTargetSelected ||
		bThrowInHumanMontageStarted
	)
	{
		return false;
	}

	if (!PrepareHumanThrowInDirectionAndStartLocation(RequestedTargetLocation))
	{
		return false;
	}

	// The click commits the restart. Off-ball targets remain valid but stop
	// changing while the human walks to the exact throw start and animates.
	LockActiveRestartLivePositioning();
	bThrowInHumanTargetSelected = true;
	bThrowInHumanRepositioningForTarget = true;

	ASoccerDebugManager::Message(
		this,
		ESoccerDebugCategory::Restarts,
		TEXT("LATERAL HUMANO: destino elegido, acomodando ejecutor"),
		FColor::Cyan
	);

	return true;
}

float ASoccerMatchManager::GetThrowInPickupMoveAcceptanceRadius() const
{
	return FMath::Max(1.0f, ThrowInPickupMoveAcceptanceRadius);
}

bool ASoccerMatchManager::IsThrowInTakerAnimationLocked(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return
		bThrowInExecutionActive &&
		!bThrowInHumanTakerCommitted &&
		IsValid(SoccerAICharacter) &&
		SoccerAICharacter == ThrowInTakerAI;
}

void ASoccerMatchManager::UpdateBallBoundaryTrackingAndDetectOutOfPlay()
{
	if (!IsValid(SoccerBall))
	{
		return;
	}

	const FVector CurrentLocation = SoccerBall->GetActorLocation();

	if (!bBallBoundarySampleInitialized)
	{
		PreviousBallBoundarySampleLocation = CurrentLocation;
		bBallBoundarySampleInitialized = true;
		return;
	}

	const float BallRadius = SoccerBall->GetBallRadiusCm();
	const FVector CurrentLocal = IsValid(SoccerField)
		? SoccerField->WorldToPitchLocal(CurrentLocation)
		: CurrentLocation;

	const bool bBallFullyInsidePitch =
		FMath::Abs(CurrentLocal.X) <=
			SoccerFieldDimensions::HalfPitchLengthCm - BallRadius &&
		FMath::Abs(CurrentLocal.Y) <=
			SoccerFieldDimensions::HalfPitchWidthCm - BallRadius;

	if (bBallOutOfPlayLatched)
	{
		if (bBallFullyInsidePitch)
		{
			bBallOutOfPlayLatched = false;
		}

		PreviousBallBoundarySampleLocation = CurrentLocation;
		return;
	}

	if (
		!bHasLastTouchTeam ||
		SoccerBall->GetAttachParentActor() != nullptr
	)
	{
		PreviousBallBoundarySampleLocation = CurrentLocation;
		return;
	}

	bool bTouchlineCrossing = false;
	float BoundarySign = 0.0f;
	FVector CrossingLocation = FVector::ZeroVector;

	if (
		TryFindFirstPitchBoundaryCrossing(
			PreviousBallBoundarySampleLocation,
			CurrentLocation,
			BallRadius,
			bTouchlineCrossing,
			BoundarySign,
			CrossingLocation
		)
	)
	{
		bBallOutOfPlayLatched = true;

		if (bTouchlineCrossing)
		{
			if (bEnableThrowInRule)
			{
				FVector TouchlineLocal = IsValid(SoccerField)
					? SoccerField->WorldToPitchLocal(CrossingLocation)
					: CrossingLocation;

				TouchlineLocal.X = FMath::Clamp(
					TouchlineLocal.X,
					SoccerFieldDimensions::LeftGoalLineX + 35.0f,
					SoccerFieldDimensions::RightGoalLineX - 35.0f
				);
				TouchlineLocal.Y =
					BoundarySign * SoccerFieldDimensions::HalfPitchWidthCm;
				TouchlineLocal.Z = BallRadius;

				const FVector TouchlineLocation = IsValid(SoccerField)
					? SoccerField->PitchLocalToWorld(TouchlineLocal)
					: TouchlineLocal;

				const FVector WidthDirection = IsValid(SoccerField)
					? SoccerField->GetPitchWidthWorldDirection()
					: FVector::RightVector;
				const FVector InwardDirection =
					WidthDirection * -BoundarySign;

				BeginBallOutOfPlayDelay(
					ESoccerRestartType::ThrowIn,
					GetOppositeTeam(LastTouchTeam),
					TouchlineLocation,
					InwardDirection,
					0.0f
				);
			}
		}
		else if (bEnableGoalLineRestartRule)
		{
			// Goals have their own detector. A crossing through the actual goal
			// mouth must not be converted into a goal kick/corner.
			if (
				!IsPotentialGoalCrossing(
					PreviousBallBoundarySampleLocation,
					CurrentLocation,
					BoundarySign
				)
			)
			{
				const ESoccerTeam DefendingTeam =
					GetDefendingTeamForGoalLine(BoundarySign);
				const bool bLastTouchedByDefender =
					LastTouchTeam == DefendingTeam;
				const ESoccerGoalLineRestartType RestartType =
					bLastTouchedByDefender
						? ESoccerGoalLineRestartType::CornerKick
						: ESoccerGoalLineRestartType::GoalKick;
				const ESoccerTeam RestartTeam =
					bLastTouchedByDefender
						? GetOppositeTeam(DefendingTeam)
						: DefendingTeam;

				BeginBallOutOfPlayDelay(
					RestartType == ESoccerGoalLineRestartType::CornerKick
						? ESoccerRestartType::CornerKick
						: ESoccerRestartType::GoalKick,
					RestartTeam,
					CrossingLocation,
					FVector::ZeroVector,
					BoundarySign
				);
			}
		}
	}

	PreviousBallBoundarySampleLocation = CurrentLocation;
}

bool ASoccerMatchManager::TryFindFirstPitchBoundaryCrossing(
	const FVector& PreviousLocation,
	const FVector& CurrentLocation,
	float BallRadius,
	bool& bOutTouchline,
	float& OutBoundarySign,
	FVector& OutCrossingLocation
) const
{
	bOutTouchline = false;
	OutBoundarySign = 0.0f;
	OutCrossingLocation = FVector::ZeroVector;

	const FVector PreviousLocal = IsValid(SoccerField)
		? SoccerField->WorldToPitchLocal(PreviousLocation)
		: PreviousLocation;
	const FVector CurrentLocal = IsValid(SoccerField)
		? SoccerField->WorldToPitchLocal(CurrentLocation)
		: CurrentLocation;

	const float ExpandedHalfLength =
		SoccerFieldDimensions::HalfPitchLengthCm + BallRadius;
	const float ExpandedHalfWidth =
		SoccerFieldDimensions::HalfPitchWidthCm + BallRadius;

	const bool bPreviousInside =
		FMath::Abs(PreviousLocal.X) <= ExpandedHalfLength &&
		FMath::Abs(PreviousLocal.Y) <= ExpandedHalfWidth;
	const bool bCurrentInside =
		FMath::Abs(CurrentLocal.X) <= ExpandedHalfLength &&
		FMath::Abs(CurrentLocal.Y) <= ExpandedHalfWidth;

	if (!bPreviousInside || bCurrentInside)
	{
		return false;
	}

	const FVector Segment = CurrentLocal - PreviousLocal;
	float BestAlpha = TNumericLimits<float>::Max();
	bool bFound = false;
	FVector BestLocalCrossing = FVector::ZeroVector;

	auto ConsiderBoundary = [&]
	(
		float Alpha,
		bool bTouchline,
		float BoundarySign
	)
	{
		if (
			Alpha < 0.0f ||
			Alpha > 1.0f ||
			Alpha >= BestAlpha
		)
		{
			return;
		}

		const FVector Point =
			FMath::Lerp(PreviousLocal, CurrentLocal, Alpha);

		if (
			bTouchline &&
			FMath::Abs(Point.X) > ExpandedHalfLength + 1.0f
		)
		{
			return;
		}

		if (
			!bTouchline &&
			FMath::Abs(Point.Y) > ExpandedHalfWidth + 1.0f
		)
		{
			return;
		}

		BestAlpha = Alpha;
		bFound = true;
		bOutTouchline = bTouchline;
		OutBoundarySign = BoundarySign;
		BestLocalCrossing = Point;
	};

	if (Segment.Y > KINDA_SMALL_NUMBER && CurrentLocal.Y > ExpandedHalfWidth)
	{
		ConsiderBoundary(
			(ExpandedHalfWidth - PreviousLocal.Y) / Segment.Y,
			true,
			1.0f
		);
	}
	if (Segment.Y < -KINDA_SMALL_NUMBER && CurrentLocal.Y < -ExpandedHalfWidth)
	{
		ConsiderBoundary(
			(-ExpandedHalfWidth - PreviousLocal.Y) / Segment.Y,
			true,
			-1.0f
		);
	}
	if (Segment.X > KINDA_SMALL_NUMBER && CurrentLocal.X > ExpandedHalfLength)
	{
		ConsiderBoundary(
			(ExpandedHalfLength - PreviousLocal.X) / Segment.X,
			false,
			1.0f
		);
	}
	if (Segment.X < -KINDA_SMALL_NUMBER && CurrentLocal.X < -ExpandedHalfLength)
	{
		ConsiderBoundary(
			(-ExpandedHalfLength - PreviousLocal.X) / Segment.X,
			false,
			-1.0f
		);
	}

	if (!bFound)
	{
		return false;
	}

	OutCrossingLocation = IsValid(SoccerField)
		? SoccerField->PitchLocalToWorld(BestLocalCrossing)
		: BestLocalCrossing;
	return true;
}

bool ASoccerMatchManager::IsPotentialGoalCrossing(
	const FVector& PreviousLocation,
	const FVector& CurrentLocation,
	float GoalLineSign
) const
{
	const FVector PreviousLocal = IsValid(SoccerField)
		? SoccerField->WorldToPitchLocal(PreviousLocation)
		: PreviousLocation;
	const FVector CurrentLocal = IsValid(SoccerField)
		? SoccerField->WorldToPitchLocal(CurrentLocation)
		: CurrentLocation;
	const FVector Segment = CurrentLocal - PreviousLocal;

	if (FMath::Abs(Segment.X) <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	const float GoalLineX =
		SoccerFieldDimensions::GetGoalLineX(GoalLineSign);
	const float Alpha =
		(GoalLineX - PreviousLocal.X) / Segment.X;

	if (Alpha < 0.0f || Alpha > 1.0f)
	{
		return false;
	}

	const FVector GoalPlaneCrossing =
		FMath::Lerp(PreviousLocal, CurrentLocal, Alpha);
	const float AllowedHalfWidth =
		SoccerFieldDimensions::GoalHalfWidthCm +
		FMath::Max(0.0f, GoalLinePotentialGoalSideMargin);

	if (FMath::Abs(GoalPlaneCrossing.Y - SoccerFieldDimensions::CenterY) > AllowedHalfWidth)
	{
		return false;
	}

	const float MinZ = -FMath::Abs(GoalLinePotentialGoalBottomMargin);
	const float MaxZ =
		SoccerFieldDimensions::GoalHeightCm +
		FMath::Max(0.0f, GoalLinePotentialGoalTopMargin);

	return GoalPlaneCrossing.Z >= MinZ && GoalPlaneCrossing.Z <= MaxZ;
}

ESoccerTeam ASoccerMatchManager::GetDefendingTeamForGoalLine(
	float GoalLineSign
) const
{
	const float NormalizedGoalLineSign =
		SoccerFieldDimensions::NormalizeGoalLineSign(GoalLineSign);

	return FMath::IsNearlyEqual(
		NormalizedGoalLineSign,
		GetOwnGoalLineSign(ESoccerTeam::PlayerTeam)
	)
		? ESoccerTeam::PlayerTeam
		: ESoccerTeam::OpponentTeam;
}

bool ASoccerMatchManager::IsBallOutOfPlayDelayActive() const
{
	return
		MatchPlayState ==
			ESoccerMatchPlayState::BallOutOfPlayDelay &&
		PendingBallOutOfPlayRestartType !=
			ESoccerRestartType::None;
}

void ASoccerMatchManager::BeginBallOutOfPlayDelay(
	ESoccerRestartType RestartType,
	ESoccerTeam RestartTeam,
	const FVector& RestartReferenceLocation,
	const FVector& RequestedThrowInInwardDirection,
	float GoalLineSign
)
{
	const bool bSupportedRestart =
		RestartType == ESoccerRestartType::ThrowIn ||
		RestartType == ESoccerRestartType::CornerKick ||
		RestartType == ESoccerRestartType::GoalKick;

	if (GetWorld() == nullptr || !IsValid(SoccerBall) || !bSupportedRestart)
	{
		return;
	}

    bPendingShot5E = false;
	PendingBallOutOfPlayRestartType = RestartType;
	PendingBallOutOfPlayRestartTeam = RestartTeam;
	PendingBallOutOfPlayRestartReferenceLocation = RestartReferenceLocation;
	PendingBallOutOfPlayThrowInInwardDirection = RequestedThrowInInwardDirection.GetSafeNormal();
	PendingBallOutOfPlayGoalLineSign =
		FMath::IsNearlyZero(GoalLineSign) ? 0.0f : (GoalLineSign > 0.0f ? 1.0f : -1.0f);

    // Announce the referee's decision once, not every preparation/taking state.
    const FString ClubName = GetAnnouncementClubName(RestartTeam);
    if (RestartType == ESoccerRestartType::ThrowIn)
    {
        RecordConfirmedDecision5D(RestartTeam, ESoccerConfirmedDecision5D::ThrowIn);
        PublishMatchAnnouncement(TEXT("SAQUE LATERAL"),
            FString::Printf(TEXT("PARA %s"), *ClubName),
            FLinearColor(0.35f, 0.78f, 0.94f, 1.0f));
    }
    else if (RestartType == ESoccerRestartType::CornerKick)
    {
        RecordConfirmedDecision5D(RestartTeam, ESoccerConfirmedDecision5D::Corner);
        PublishMatchAnnouncement(TEXT("CÓRNER"),
            FString::Printf(TEXT("PARA %s"), *ClubName),
            FLinearColor(0.35f, 0.78f, 0.94f, 1.0f));
    }
    else if (RestartType == ESoccerRestartType::GoalKick)
    {
        RecordConfirmedDecision5D(RestartTeam, ESoccerConfirmedDecision5D::GoalKick);
        PublishMatchAnnouncement(TEXT("SAQUE DE ARCO"),
            FString::Printf(TEXT("PARA %s"), *ClubName),
            FLinearColor(0.35f, 0.78f, 0.94f, 1.0f));
    }

	RequestMatchStateTransition(
		ESoccerMatchStateTransition::BallOutOfPlayDelay
	);
}

void ASoccerMatchManager::CompleteBallOutOfPlayDelay()
{
	if (!IsBallOutOfPlayDelayActive())
	{
		CancelBallOutOfPlayDelay();
		return;
	}

	const ESoccerRestartType RestartType =
		PendingBallOutOfPlayRestartType;
	const ESoccerTeam RestartTeam =
		PendingBallOutOfPlayRestartTeam;
	const FVector RestartReferenceLocation =
		PendingBallOutOfPlayRestartReferenceLocation;
	const FVector SavedThrowInInwardDirection =
		PendingBallOutOfPlayThrowInInwardDirection;
	const float GoalLineSign =
		PendingBallOutOfPlayGoalLineSign;
	const bool bUseStagedThrowIn =
		RestartType == ESoccerRestartType::ThrowIn &&
		IsThrowInDelayPositioningActive();
	const bool bUseStagedGoalLineRestart =
		(RestartType == ESoccerRestartType::CornerKick ||
		 RestartType == ESoccerRestartType::GoalKick) &&
		IsGoalLineRestartDelayPositioningActive();

	CancelBallOutOfPlayDelay();

	// Give the concrete restart function a neutral source state. This also
	// guarantees a safe fallback to normal play if no valid taker is found.
	MatchPlayState = ESoccerMatchPlayState::Playing;

	if (RestartType == ESoccerRestartType::ThrowIn)
	{
		if (bUseStagedThrowIn)
		{
			bThrowInStagedDuringBallOutOfPlayDelay = false;

			if (ActivateMatchState(
				MakeUnique<FSoccerThrowInPreparationState>()
			))
			{
				return;
			}

			// An assigned participant may have become invalid on the transition
			// frame. Re-run the normal configuration path as a safe fallback.
		}

		StartThrowIn(
			RestartTeam,
			RestartReferenceLocation,
			SavedThrowInInwardDirection
		);
		return;
	}

	if (RestartType == ESoccerRestartType::CornerKick)
	{
		if (
			bUseStagedGoalLineRestart &&
			GoalLineRestart.GetType() ==
				ESoccerGoalLineRestartType::CornerKick
			)
		{
			bGoalLineRestartStagedDuringBallOutOfPlayDelay = false;

			if (ActivateMatchState(
				MakeUnique<FSoccerCornerPreparationState>()
			))
			{
				return;
			}
		}

		ActivateMatchState(MakeUnique<FSoccerCornerConfigurationState>(
			RestartTeam,
			RestartReferenceLocation,
			GoalLineSign
		));
		return;
	}

	if (
		bUseStagedGoalLineRestart &&
		GoalLineRestart.GetType() ==
			ESoccerGoalLineRestartType::GoalKick
		)
	{
		bGoalLineRestartStagedDuringBallOutOfPlayDelay = false;

		if (ActivateMatchState(
			MakeUnique<FSoccerGoalKickPreparationState>()
		))
		{
			return;
		}
	}

	ActivateMatchState(MakeUnique<FSoccerGoalKickConfigurationState>(
		RestartTeam,
		RestartReferenceLocation,
		GoalLineSign
	));
}

void ASoccerMatchManager::CancelBallOutOfPlayDelay()
{
	PendingBallOutOfPlayRestartType = ESoccerRestartType::None;
	PendingBallOutOfPlayRestartTeam = ESoccerTeam::PlayerTeam;
	PendingBallOutOfPlayRestartReferenceLocation = FVector::ZeroVector;
	PendingBallOutOfPlayThrowInInwardDirection = FVector::ZeroVector;
	PendingBallOutOfPlayGoalLineSign = 0.0f;
}

void ASoccerMatchManager::StartThrowIn(
	ESoccerTeam RestartTeam,
	const FVector& TouchlineLocation,
	const FVector& InwardDirection
)
{
	if (GetWorld() == nullptr || !IsValid(SoccerBall))
	{
		return;
	}

	ActivateMatchState(MakeUnique<FSoccerThrowInConfigurationState>(
		RestartTeam,
		TouchlineLocation,
		InwardDirection
	));
}

void ASoccerMatchManager::ResetHumanThrowInTakerRuntime()
{
	ThrowInHumanTaker = nullptr;
	bThrowInHumanTakerClaimed = false;
	bThrowInHumanTakerCommitted = false;
	bThrowInHumanExecutionAuthorized = false;
	bThrowInHumanTargetSelected = false;
	bThrowInHumanRepositioningForTarget = false;
	bThrowInHumanMontageStarted = false;
	ThrowInHumanTargetLocation = FVector::ZeroVector;
}

bool ASoccerMatchManager::UpdateHumanThrowInTakerClaimDuringPreparation()
{
	if (
		bThrowInHumanTakerCommitted ||
		!IsRestartContextActive() ||
		ActiveRestartType != ESoccerRestartType::ThrowIn ||
		MatchPlayState != ESoccerMatchPlayState::ThrowInSetup
	)
	{
		return false;
	}

	const bool bPreviousClaim = bThrowInHumanTakerClaimed;
	AThirdPersonCppCharacter* CandidateHuman =
		FindHumanCharacterForTeam(ThrowInTeam);

	ThrowInHumanTaker = IsValid(CandidateHuman)
		? CandidateHuman
		: nullptr;
	bThrowInHumanExecutionAuthorized = false;

	if (!IsValid(ThrowInHumanTaker))
	{
		bThrowInHumanTakerClaimed = false;
		return bPreviousClaim;
	}

	const float ClaimRadius = FMath::Max(
		50.0f,
		ThrowInHumanTakerClaimRadius
	);
	const float ReleaseRadius = FMath::Max(
		ClaimRadius,
		ThrowInHumanTakerReleaseRadius
	);
	const float DistanceToRestart = FVector::Dist2D(
		ThrowInHumanTaker->GetActorLocation(),
		ThrowInLocation
	);

	bThrowInHumanTakerClaimed = bPreviousClaim
		? DistanceToRestart <= ReleaseRadius
		: DistanceToRestart <= ClaimRadius;

	if (bPreviousClaim != bThrowInHumanTakerClaimed)
	{
		ASoccerDebugManager::Message(
			this,
			ESoccerDebugCategory::Restarts,
			bThrowInHumanTakerClaimed
				? TEXT("LATERAL: humano reclama el saque")
				: TEXT("LATERAL: humano cede el saque al bot"),
			bThrowInHumanTakerClaimed
				? FColor::Cyan
				: FColor::Yellow
		);
	}

	return bPreviousClaim != bThrowInHumanTakerClaimed;
}

bool ASoccerMatchManager::PrepareHumanThrowInDirectionAndStartLocation(
	const FVector& RequestedTargetLocation
)
{
	if (
		!bThrowInHumanTakerCommitted ||
		!IsValid(ThrowInHumanTaker)
	)
	{
		return false;
	}

	FVector TargetLocation = RequestedTargetLocation;
	if (IsValid(SoccerField))
	{
		TargetLocation = SoccerField->ClampWorldLocationInsidePitch(
			TargetLocation,
			80.0f
		);
	}
	else
	{
		TargetLocation = SoccerFieldDimensions::ClampLocationInsidePitch(
			TargetLocation,
			80.0f
		);
	}

	FVector RawDirection = TargetLocation - ThrowInLocation;
	RawDirection.Z = 0.0f;

	if (RawDirection.Size2D() < 120.0f)
	{
		RawDirection = ThrowInInwardDirection;
		TargetLocation = ThrowInLocation + ThrowInInwardDirection * 700.0f;
	}
	RawDirection = RawDirection.GetSafeNormal();

	const FVector AlongTouchline = IsValid(SoccerField)
		? SoccerField->GetPitchLengthWorldDirection()
		: FVector::ForwardVector;

	const float InwardComponent = FMath::Max(
		0.05f,
		FVector::DotProduct(RawDirection, ThrowInInwardDirection)
	);
	float AlongComponent = FVector::DotProduct(
		RawDirection,
		AlongTouchline
	);
	const float MaximumSideTangent = FMath::Tan(
		FMath::DegreesToRadians(
			FMath::Clamp(ThrowInMaximumSideAngleDegrees, 0.0f, 85.0f)
		)
	);
	AlongComponent = FMath::Clamp(
		AlongComponent,
		-InwardComponent * MaximumSideTangent,
		InwardComponent * MaximumSideTangent
	);

	ThrowInDirection = (
		ThrowInInwardDirection * InwardComponent +
		AlongTouchline * AlongComponent
	).GetSafeNormal();
	if (ThrowInDirection.IsNearlyZero())
	{
		ThrowInDirection = ThrowInInwardDirection;
	}
	ThrowInRightDirection = FVector::CrossProduct(
		FVector::UpVector,
		ThrowInDirection
	).GetSafeNormal();

	FVector WorldMotionAtRelease = FVector::ZeroVector;
	FVector2D ReleaseLocalDisplacement = FVector2D::ZeroVector;
	const bool bHasReleaseCurveDisplacement =
		bUseThrowInCurveMotion &&
		EvaluateThrowInLocalDisplacementNormalized(
			ThrowInReleaseNormalizedTime,
			ReleaseLocalDisplacement
		);

	if (bHasReleaseCurveDisplacement)
	{
		WorldMotionAtRelease =
			ThrowInDirection *
			(ReleaseLocalDisplacement.X * ThrowInForwardMotionScale) +
			ThrowInRightDirection *
			(ReleaseLocalDisplacement.Y * ThrowInLateralMotionScale);
	}

	FVector DesiredReleaseLocation =
		ThrowInLocation -
		ThrowInInwardDirection * ThrowInDesiredCapsuleOutsideOffsetAtRelease;

	ThrowInOutsideStartLocation = bHasReleaseCurveDisplacement
		? DesiredReleaseLocation - WorldMotionAtRelease
		: ThrowInLocation -
			ThrowInInwardDirection * ThrowInFallbackOutsideDistance;
	ThrowInOutsideStartLocation.Z = ThrowInHumanTaker->GetActorLocation().Z;

	TargetLocation.Z = IsValid(SoccerBall)
		? SoccerBall->GetActorLocation().Z
		: TargetLocation.Z;
	ThrowInHumanTargetLocation = TargetLocation;
	return true;
}

bool ASoccerMatchManager::CompleteHumanThrowInRelease()
{
	if (
		!IsValid(ThrowInHumanTaker) ||
		!IsValid(SoccerBall) ||
		!CanHumanThrowInTakerExecuteNow(ThrowInHumanTaker) ||
		!bThrowInHumanTargetSelected
	)
	{
		return false;
	}

	FVector TargetLocation = ThrowInHumanTargetLocation;
	TargetLocation.Z = SoccerBall->GetActorLocation().Z;

	// Throw-ins never create an offside offence directly.
	ClearPendingOffsideSnapshot();

	if (!TryRegisterIntentionalBallTouch(ThrowInHumanTaker))
	{
		return false;
	}

	if (!ThrowInHumanTaker->ReleaseHeldThrowInBallToAirTarget(
		TargetLocation,
		ThrowInPassHorizontalSpeed,
		ThrowInPassMinTravelTime,
		ThrowInPassMaxTravelTime
	))
	{
		return false;
	}

	AThirdPersonCppCharacter* CompletedThrower = ThrowInHumanTaker;

	// The release frame is the restart boundary. Keep the throw-in accessory
	// runtime alive for montage completion/return-to-field, but end the legal
	// restart context immediately so normal open play can resume.
	EndRestartContext();
	ClearPendingOffsideSnapshot();
	StartNoRetouchRestriction(CompletedThrower);
	StartAttackRunReleaseForTeam(ThrowInTeam);

	bThrowInBallReleased = true;
	bThrowInHumanExecutionAuthorized = false;
	PossessingCharacter = nullptr;
	PossessionTeam = ESoccerPossessionTeam::None;
	MatchPlayState = ESoccerMatchPlayState::Playing;
	ClearAssignedAI();
	bThrowInReturningToField = true;

	ASoccerDebugManager::Message(
		this,
		ESoccerDebugCategory::Restarts,
		TEXT("Saque lateral realizado por el humano"),
		FColor::Green
	);

	RequestMatchStateTransition(ESoccerMatchStateTransition::Playing);
	return true;
}

bool ASoccerMatchManager::ConfigureThrowInRestart(
	ESoccerTeam RestartTeam,
	const FVector& TouchlineLocation,
	const FVector& InwardDirection
)
{
	UWorld* World = GetWorld();

	if (World == nullptr || !IsValid(SoccerBall))
	{
		return false;
	}

	ResetHumanThrowInTakerRuntime();
	bThrowInAICommittedTargetSelected = false;
	ThrowInAICommittedTargetLocation = FVector::ZeroVector;

	ThrowInTeam = RestartTeam;
	ThrowInLocation = TouchlineLocation;
	ThrowInInwardDirection = InwardDirection.GetSafeNormal();

	if (ThrowInInwardDirection.IsNearlyZero())
	{
		return false;
	}

	ThrowInSetupStartTime = World->GetTimeSeconds();
	ThrowInTakerAI =
		FindBestThrowInTakerForTeam(RestartTeam, TouchlineLocation);
	ThrowInReceiverAI =
		FindBestThrowInReceiverForTeam(
			RestartTeam,
			ThrowInTakerAI,
			TouchlineLocation
		);

	if (!IsValid(ThrowInTakerAI) || !IsValid(ThrowInReceiverAI))
	{
		ThrowInTakerAI = nullptr;
		ThrowInReceiverAI = nullptr;
		return false;
	}

	RecalculateThrowInGeometry();
	return true;
}

bool ASoccerMatchManager::StageThrowInDuringBallOutOfPlayDelay(
	ESoccerTeam RestartTeam,
	const FVector& TouchlineLocation,
	const FVector& InwardDirection
)
{
	if (
		!IsBallOutOfPlayDelayActive() ||
		!ConfigureThrowInRestart(
			RestartTeam,
			TouchlineLocation,
			InwardDirection
		)
		)
	{
		return false;
	}

	BeginRestartContext(
		ESoccerRestartType::ThrowIn,
		RestartTeam,
		TouchlineLocation
	);

	bThrowInStagedDuringBallOutOfPlayDelay = true;
	CaptureActiveRestartAITargetLocations(false);
	return true;
}

ASoccerAICharacter* ASoccerMatchManager::FindBestThrowInTakerForTeam(
	ESoccerTeam Team,
	const FVector& TouchlineLocation
) const
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	ASoccerAICharacter* BestCandidate = nullptr;
	float BestScore = TNumericLimits<float>::Max();

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (!IsValid(Candidate) || Candidate->GetTeam() != Team)
		{
			continue;
		}

		float Score = FVector::Dist2D(
			Candidate->GetActorLocation(),
			TouchlineLocation
		);

		switch (Candidate->GetPlayerRole())
		{
		case ESoccerPlayerRole::Midfielder:
			Score += ThrowInMidfielderRolePenalty;
			break;

		case ESoccerPlayerRole::Forward:
			Score += ThrowInForwardRolePenalty;
			break;

		case ESoccerPlayerRole::Goalkeeper:
			Score += ThrowInGoalkeeperRolePenalty;
			break;

		case ESoccerPlayerRole::Defender:
		default:
			break;
		}

		AActor* HomePositionActor = Candidate->GetHomePositionActor();

		if (IsValid(HomePositionActor))
		{
			const FVector HomeLocation = GetTeamRebasedFieldReferenceLocation(
				Candidate->GetTeam(),
				HomePositionActor->GetActorLocation()
			);

			Score +=
				FVector::Dist2D(
					HomeLocation,
					TouchlineLocation
				) * ThrowInHomeDisruptionWeight;
		}

		if (Score < BestScore)
		{
			BestScore = Score;
			BestCandidate = Candidate;
		}
	}

	return BestCandidate;
}

ASoccerAICharacter* ASoccerMatchManager::FindBestThrowInReceiverForTeam(
	ESoccerTeam Team,
	const ASoccerAICharacter* Thrower,
	const FVector& TouchlineLocation
) const
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	ASoccerAICharacter* BestCandidate = nullptr;
	float BestScore = -TNumericLimits<float>::Max();

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (
			!IsValid(Candidate) ||
			Candidate->GetTeam() != Team ||
			Candidate == Thrower ||
			Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper
			)
		{
			continue;
		}

		const float Distance = FVector::Dist2D(
			Candidate->GetActorLocation(),
			TouchlineLocation
		);

		float Score = -FMath::Abs(Distance - 900.0f);

		if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Midfielder)
		{
			Score += 260.0f;
		}
		else if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Forward)
		{
			Score += 120.0f;
		}

		Score -=
			CountOpponentsAroundLocation(
				Team,
				Candidate->GetActorLocation(),
				420.0f
			) * 220.0f;

		if (Score > BestScore)
		{
			BestScore = Score;
			BestCandidate = Candidate;
		}
	}

	return BestCandidate;
}

void ASoccerMatchManager::RecalculateThrowInGeometry()
{
	if (!IsValid(ThrowInTakerAI))
	{
		return;
	}

	ThrowInReceiverMoveLocation = BuildThrowInReceiverMoveLocation();
	const FVector DirectionTargetLocation =
		bThrowInAICommittedTargetSelected
		? ThrowInAICommittedTargetLocation
		: GetActiveRestartExecutionTargetLocation(
			ThrowInReceiverMoveLocation
		);

	FVector RawDirection =
		DirectionTargetLocation - ThrowInLocation;
	RawDirection.Z = 0.0f;
	RawDirection = RawDirection.GetSafeNormal();

	if (RawDirection.IsNearlyZero())
	{
		RawDirection = ThrowInInwardDirection;
	}

	const FVector AlongTouchline = IsValid(SoccerField)
		? SoccerField->GetPitchLengthWorldDirection()
		: FVector::ForwardVector;
	const float InwardComponent = FMath::Max(
		0.05f,
		FVector::DotProduct(RawDirection, ThrowInInwardDirection)
	);

	float AlongComponent =
		FVector::DotProduct(RawDirection, AlongTouchline);

	const float MaximumSideTangent =
		FMath::Tan(FMath::DegreesToRadians(
			FMath::Clamp(ThrowInMaximumSideAngleDegrees, 0.0f, 85.0f)
		));

	AlongComponent = FMath::Clamp(
		AlongComponent,
		-InwardComponent * MaximumSideTangent,
		InwardComponent * MaximumSideTangent
	);

	ThrowInDirection =
		(ThrowInInwardDirection * InwardComponent +
		 AlongTouchline * AlongComponent).GetSafeNormal();

	if (ThrowInDirection.IsNearlyZero())
	{
		ThrowInDirection = ThrowInInwardDirection;
	}

	ThrowInRightDirection =
		FVector::CrossProduct(FVector::UpVector, ThrowInDirection)
		.GetSafeNormal();

	FVector WorldMotionAtRelease = FVector::ZeroVector;
	FVector2D ReleaseLocalDisplacement = FVector2D::ZeroVector;

	const bool bHasReleaseCurveDisplacement =
		bUseThrowInCurveMotion &&
		EvaluateThrowInLocalDisplacementNormalized(
			ThrowInReleaseNormalizedTime,
			ReleaseLocalDisplacement
		);

	if (bHasReleaseCurveDisplacement)
	{
		WorldMotionAtRelease =
			ThrowInDirection *
			(ReleaseLocalDisplacement.X * ThrowInForwardMotionScale)
			+
			ThrowInRightDirection *
			(ReleaseLocalDisplacement.Y * ThrowInLateralMotionScale);
	}

	// Queremos que la cápsula llegue al punto reglamentario de saque
	// en el frame de liberación, aunque la carrera sea diagonal.
	// Por eso restamos el vector COMPLETO de la curva: no solo su
	// componente perpendicular a la banda, sino también el avance
	// longitudinal que de otro modo desplazaría el saque varios metros.
	FVector DesiredReleaseLocation =
		ThrowInLocation -
		ThrowInInwardDirection *
		ThrowInDesiredCapsuleOutsideOffsetAtRelease;

	if (bHasReleaseCurveDisplacement)
	{
		ThrowInOutsideStartLocation =
			DesiredReleaseLocation - WorldMotionAtRelease;
	}
	else
	{
		ThrowInOutsideStartLocation =
			ThrowInLocation -
			ThrowInInwardDirection * ThrowInFallbackOutsideDistance;
	}

	// Quinta migracion: la preparacion termina junto a la pelota.
	// El ejecutor la toma aqui y despues se desplaza con ella hasta
	// el inicio exterior exacto calculado a partir de las curvas.
	ThrowInStagingLocation =
		ThrowInLocation +
		ThrowInInwardDirection * ThrowInPickupInsideDistance;

	ThrowInStagingLocation.Z = ThrowInTakerAI->GetActorLocation().Z;
	ThrowInOutsideStartLocation.Z = ThrowInTakerAI->GetActorLocation().Z;

	ThrowInStagingLocation =
		ProjectLocationToNavigation(ThrowInStagingLocation, ThrowInTakerAI);
}

FVector ASoccerMatchManager::BuildThrowInReceiverMoveLocation() const
{
	if (!IsValid(ThrowInReceiverAI))
	{
		return ThrowInLocation + ThrowInInwardDirection * 700.0f;
	}

	if (IsActiveRestartLivePositioningActive())
	{
		if (const FRestartLivePositioningPlan* ReceiverPlan =
			ActiveRestartLiveAttackingPlans.Find(ThrowInReceiverAI))
		{
			if (!ReceiverPlan->CommittedTargetLocation.IsNearlyZero())
			{
				return ReceiverPlan->CommittedTargetLocation;
			}
		}
	}

	const FVector PitchLengthDirection = IsValid(SoccerField)
		? SoccerField->GetPitchLengthWorldDirection()
		: FVector::ForwardVector;
	const float AlongOffset = FMath::Clamp(
		FVector::DotProduct(
			ThrowInReceiverAI->GetActorLocation() - ThrowInLocation,
			PitchLengthDirection
		),
		-900.0f,
		900.0f
	);

	FVector DesiredLocation =
		ThrowInLocation +
		ThrowInInwardDirection * 700.0f +
		PitchLengthDirection * AlongOffset;

	if (IsValid(SoccerField))
	{
		DesiredLocation =
			SoccerField->ClampWorldLocationInsidePitch(DesiredLocation, 180.0f);
	}
	else
	{
		DesiredLocation = SoccerFieldDimensions::ClampLocationInsidePitch(
			DesiredLocation,
			180.0f
		);
	}

	DesiredLocation.Z = ThrowInReceiverAI->GetActorLocation().Z;

	return ProjectLocationToNavigation(
		DesiredLocation,
		ThrowInReceiverAI
	);
}

FVector ASoccerMatchManager::BuildThrowInOpponentMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return FVector::ZeroVector;
	}

	const ESoccerAIOrder Order =
		GetDefaultRestartAttackOrderForCharacter(SoccerAICharacter);
	const FVector DesiredLocation =
		BuildAttackShapeLocation(SoccerAICharacter, Order);

	return BuildCircularRestartOpponentMoveLocation(
		SoccerAICharacter,
		DesiredLocation,
		ThrowInLocation,
		ThrowInOpponentRequiredDistance,
		ThrowInOpponentMoveExtraDistance
	);
}

FVector ASoccerMatchManager::GetThrowInMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsThrowInRestartActive() || !IsValid(SoccerAICharacter))
	{
		return FVector::ZeroVector;
	}

	if (SoccerAICharacter == ThrowInTakerAI)
	{
		if (bThrowInHumanTakerClaimed || bThrowInHumanTakerCommitted)
		{
			return BuildNonFreeKickFallbackTakerMoveLocation(SoccerAICharacter);
		}

		return
			(MatchPlayState == ESoccerMatchPlayState::ThrowInSetup ||
			 IsThrowInDelayPositioningActive())
			? ThrowInStagingLocation
			: ThrowInOutsideStartLocation;
	}

	// Un arquero que no ejecuta el lateral conserva su posicion especifica.
	// La forma colectiva del saque esta pensada para jugadores de campo y,
	// aplicada al arquero, puede arrastrarlo varios metros fuera del arco.
	if (SoccerAICharacter->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
	{
		return ProjectLocationToNavigation(
			GetGoalkeeperMoveLocation(SoccerAICharacter),
			SoccerAICharacter
		);
	}

	if (SoccerAICharacter == ThrowInReceiverAI)
	{
		return ThrowInReceiverMoveLocation;
	}

	if (SoccerAICharacter->GetTeam() != ThrowInTeam)
	{
		return BuildThrowInOpponentMoveLocation(SoccerAICharacter);
	}

	const ESoccerAIOrder Order =
		GetDefaultRestartAttackOrderForCharacter(SoccerAICharacter);

	FVector DesiredLocation =
		BuildAttackShapeLocation(SoccerAICharacter, Order);

	return ProjectLocationToNavigation(
		DesiredLocation,
		SoccerAICharacter
	);
}

bool ASoccerMatchManager::EvaluateThrowInLocalDisplacementNormalized(
	float NormalizedTime,
	FVector2D& OutLocalDisplacement
) const
{
	OutLocalDisplacement = FVector2D::ZeroVector;

	if (ThrowInMotionCurveTable == nullptr)
	{
		return false;
	}

	const FRealCurve* ForwardCurve =
		ThrowInMotionCurveTable->FindCurve(
			FName(TEXT("Forward")),
			TEXT("ThrowInCurveMotion"),
			false
		);

	const FRealCurve* LateralCurve =
		ThrowInMotionCurveTable->FindCurve(
			FName(TEXT("Lateral")),
			TEXT("ThrowInCurveMotion"),
			false
		);

	if (ForwardCurve == nullptr || LateralCurve == nullptr)
	{
		return false;
	}

	float MinTime = 0.0f;
	float MaxTime = 0.0f;
	ForwardCurve->GetTimeRange(MinTime, MaxTime);

	const float CurveTime = FMath::Lerp(
		MinTime,
		MaxTime,
		FMath::Clamp(NormalizedTime, 0.0f, 1.0f)
	);

	OutLocalDisplacement.X = ForwardCurve->Eval(CurveTime);
	OutLocalDisplacement.Y = LateralCurve->Eval(CurveTime);
	return true;
}

bool ASoccerMatchManager::ApplyThrowInCurveMotionNormalized(
	float NormalizedTime
)
{
	if (!bThrowInCurveMotionInitialized)
	{
		return false;
	}

	ASoccerCharacterBase* ActiveThrower = nullptr;
	if (bThrowInHumanTakerCommitted && IsValid(ThrowInHumanTaker))
	{
		ActiveThrower = ThrowInHumanTaker;
	}
	else if (IsValid(ThrowInTakerAI))
	{
		ActiveThrower = ThrowInTakerAI;
	}

	if (!IsValid(ActiveThrower))
	{
		return false;
	}

	FVector2D LocalDisplacement;
	if (!EvaluateThrowInLocalDisplacementNormalized(
		NormalizedTime,
		LocalDisplacement
	))
	{
		return false;
	}

	const FVector DesiredHorizontalOffset =
		ThrowInDirection *
		(LocalDisplacement.X * ThrowInForwardMotionScale) +
		ThrowInRightDirection *
		(LocalDisplacement.Y * ThrowInLateralMotionScale);

	FVector DesiredLocation =
		ThrowInCurveMotionStartLocation + DesiredHorizontalOffset;
	DesiredLocation.Z = ActiveThrower->GetActorLocation().Z;

	FVector Delta = DesiredLocation - ActiveThrower->GetActorLocation();
	Delta.Z = 0.0f;

	if (bThrowInHumanTakerCommitted && ActiveThrower == ThrowInHumanTaker)
	{
		ThrowInHumanTaker->MoveThrowInByWorldDelta(Delta);
	}
	else if (IsValid(ThrowInTakerAI))
	{
		ThrowInTakerAI->MoveThrowInByWorldDelta(Delta);
	}

	if (
		ASoccerDebugManager::IsWorldDrawingEnabled(
			this,
			ESoccerDebugCategory::Restarts
		) &&
		GetWorld() != nullptr
	)
	{
		DrawDebugLine(
			GetWorld(),
			ThrowInCurveMotionStartLocation,
			DesiredLocation,
			FColor::Yellow,
			false,
			0.05f,
			0,
			3.0f
		);
	}

	return true;
}

void ASoccerMatchManager::UpdateThrowInReturnToField(float DeltaTime)
{
	const bool bHumanThrower =
		bThrowInHumanTakerCommitted && IsValid(ThrowInHumanTaker);

	if (!bHumanThrower && !IsValid(ThrowInTakerAI))
	{
		CancelThrowInRestart();
		return;
	}

	float MontagePosition = 0.0f;
	float MontageLength = 0.0f;
	const bool bThrowInMontageStillActive = bHumanThrower
		? ThrowInHumanTaker->GetThrowInMontagePlaybackState(
			MontagePosition,
			MontageLength
		)
		: ThrowInTakerAI->GetThrowInMontagePlaybackState(
			MontagePosition,
			MontageLength
		);

	if (bThrowInMontageStillActive)
	{
		if (bThrowInCurveMotionInitialized)
		{
			const float NormalizedTime = FMath::Clamp(
				MontagePosition /
					FMath::Max(MontageLength, KINDA_SMALL_NUMBER),
				0.0f,
				1.0f
			);
			ApplyThrowInCurveMotionNormalized(NormalizedTime);
		}

		if (bHumanThrower)
		{
			ThrowInHumanTaker->ClearThrowInScriptedMovementVelocity();
		}
		else
		{
			ThrowInTakerAI->ClearScriptedLocomotionVelocity();
		}
		return;
	}

	if (bThrowInCurveMotionInitialized)
	{
		ApplyThrowInCurveMotionNormalized(1.0f);
		bThrowInCurveMotionInitialized = false;
	}

	FVector ReturnLocation =
		ThrowInLocation +
		ThrowInInwardDirection * ThrowInStagingInsideDistance;

	if (bHumanThrower)
	{
		ReturnLocation.Z = ThrowInHumanTaker->GetActorLocation().Z;
		const FVector CurrentLocation = ThrowInHumanTaker->GetActorLocation();
		FVector ToReturn = ReturnLocation - CurrentLocation;
		ToReturn.Z = 0.0f;
		const float DistanceToReturn = ToReturn.Size();

		if (DistanceToReturn > 4.0f)
		{
			const FVector MoveDirection = ToReturn.GetSafeNormal();
			ThrowInHumanTaker->SetActorRotation(MoveDirection.Rotation());
			ThrowInHumanTaker->SetThrowInScriptedMovementVelocity(
				MoveDirection * FMath::Max(1.0f, ThrowInReturnToFieldSpeed)
			);
			return;
		}

		ThrowInHumanTaker->ClearThrowInScriptedMovementVelocity();
		ThrowInHumanTaker->SetActorLocation(
			ReturnLocation,
			false,
			nullptr,
			ETeleportType::TeleportPhysics
		);
		bThrowInReturningToField = false;
		FinishThrowInExecution();
		return;
	}

	ReturnLocation.Z = ThrowInTakerAI->GetActorLocation().Z;
	ReturnLocation = ProjectLocationToNavigation(
		ReturnLocation,
		ThrowInTakerAI
	);

	const FVector CurrentLocation = ThrowInTakerAI->GetActorLocation();
	const FVector NewLocation = FMath::VInterpConstantTo(
		CurrentLocation,
		ReturnLocation,
		DeltaTime,
		FMath::Max(1.0f, ThrowInReturnToFieldSpeed)
	);

	FVector ScriptedVelocity =
		DeltaTime > KINDA_SMALL_NUMBER
		? (NewLocation - CurrentLocation) / DeltaTime
		: FVector::ZeroVector;
	ScriptedVelocity.Z = 0.0f;

	if (!ScriptedVelocity.IsNearlyZero())
	{
		ThrowInTakerAI->SetActorRotation(
			ScriptedVelocity.GetSafeNormal().Rotation()
		);
	}

	ThrowInTakerAI->SetActorLocation(
		NewLocation,
		true,
		nullptr,
		ETeleportType::None
	);
	ThrowInTakerAI->SetScriptedLocomotionVelocity(
		ScriptedVelocity,
		ESoccerAIMovementMode::Jog,
		ESoccerAIMovementReason::NearbyReposition
	);

	if (FVector::Dist2D(NewLocation, ReturnLocation) <= 4.0f)
	{
		ThrowInTakerAI->SetActorLocation(
			ReturnLocation,
			false,
			nullptr,
			ETeleportType::TeleportPhysics
		);
		ThrowInTakerAI->ClearScriptedLocomotionVelocity();
		bThrowInReturningToField = false;
		FinishThrowInExecution();
	}
}

void ASoccerMatchManager::FinishThrowInExecution()
{
	if (!bThrowInExecutionActive)
	{
		return;
	}

	// Return-to-field starts only after ThrowInExecutionState has released
	// the ball. Reaching Finish without release means the execution was invalid.
	if (!bThrowInBallReleased)
	{
		CancelThrowInRestart();
		return;
	}

	if (IsValid(ThrowInTakerAI))
	{
		ThrowInTakerAI->ClearScriptedLocomotionVelocity();
	}

	if (IsValid(ThrowInHumanTaker))
	{
		ThrowInHumanTaker->ClearThrowInScriptedMovementVelocity();
	}

	bThrowInExecutionActive = false;
	bThrowInReturningToField = false;
	bThrowInCurveMotionInitialized = false;
	bThrowInStagedDuringBallOutOfPlayDelay = false;
	bThrowInAICommittedTargetSelected = false;
	ThrowInAICommittedTargetLocation = FVector::ZeroVector;

	if (MatchPlayState == ESoccerMatchPlayState::ThrowInExecuting)
	{
		MatchPlayState = ESoccerMatchPlayState::Playing;
	}

	ThrowInTakerAI = nullptr;
	ThrowInReceiverAI = nullptr;
	ResetHumanThrowInTakerRuntime();
}

void ASoccerMatchManager::CancelThrowInRestart()
{
	bThrowInStagedDuringBallOutOfPlayDelay = false;

	if (ActiveRestartType == ESoccerRestartType::ThrowIn)
	{
		EndRestartContext();
	}

	if (IsValid(ThrowInTakerAI))
	{
		ThrowInTakerAI->ClearScriptedLocomotionVelocity();

		if (ThrowInTakerAI->IsAIPossessingBall())
		{
			ThrowInTakerAI->ReleaseAIBall();
		}
	}

	if (IsValid(ThrowInHumanTaker))
	{
		ThrowInHumanTaker->CancelHeldThrowInBall();
		ThrowInHumanTaker->ClearThrowInScriptedMovementVelocity();
	}

	if (IsValid(SoccerBall))
	{
		if (SoccerBall->GetAttachParentActor() != nullptr)
		{
			SoccerBall->DetachFromActor(
				FDetachmentTransformRules::KeepWorldTransform
			);
		}

		SoccerBall->SetActorEnableCollision(true);
		SoccerBall->SetPossessed(false);
	}

	bThrowInExecutionActive = false;
	bThrowInBallReleased = false;
	bThrowInReturningToField = false;
	bThrowInCurveMotionInitialized = false;
	bThrowInAICommittedTargetSelected = false;
	ThrowInAICommittedTargetLocation = FVector::ZeroVector;
	ThrowInTakerAI = nullptr;
	ThrowInReceiverAI = nullptr;
	ResetHumanThrowInTakerRuntime();

	if (
		MatchPlayState == ESoccerMatchPlayState::ThrowInSetup ||
		MatchPlayState == ESoccerMatchPlayState::ThrowInPositioning ||
		MatchPlayState == ESoccerMatchPlayState::ThrowInExecuting
		)
	{
		MatchPlayState = ESoccerMatchPlayState::Playing;
	}
}


// ============================================================
// GOAL LINE RESTARTS: GOAL KICK / CORNER KICK
// ============================================================

bool ASoccerMatchManager::IsGoalLineRestartActive() const
{
	return
		GoalLineRestart.IsActive(*this) ||
		IsGoalLineRestartDelayPositioningActive();
}

bool ASoccerMatchManager::IsGoalLineRestartTaker(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	const ESoccerRestartType ExpectedType =
		GoalLineRestart.RestartType == ESoccerGoalLineRestartType::CornerKick
		? ESoccerRestartType::CornerKick
		: ESoccerRestartType::GoalKick;

	return
		IsGoalLineRestartActive() &&
		!IsNonFreeKickHumanTakerClaimedFor(ExpectedType) &&
		IsValid(SoccerAICharacter) &&
		SoccerAICharacter == GoalLineRestart.TakerAI;
}

bool ASoccerMatchManager::IsGoalLineRestartDelayPositioningActive() const
{
	if (
		!bGoalLineRestartStagedDuringBallOutOfPlayDelay ||
		!IsBallOutOfPlayDelayActive() ||
		!IsRestartContextActive() ||
		ActiveRestartTeam != GoalLineRestart.GetRestartTeam()
		)
	{
		return false;
	}

	if (
		GoalLineRestart.GetType() ==
			ESoccerGoalLineRestartType::CornerKick
		)
	{
		return
			PendingBallOutOfPlayRestartType ==
				ESoccerRestartType::CornerKick &&
			ActiveRestartType == ESoccerRestartType::CornerKick &&
			GoalLineRestart.IsCornerConfigured();
	}

	if (
		GoalLineRestart.GetType() ==
			ESoccerGoalLineRestartType::GoalKick
		)
	{
		return
			PendingBallOutOfPlayRestartType ==
				ESoccerRestartType::GoalKick &&
			ActiveRestartType == ESoccerRestartType::GoalKick &&
			GoalLineRestart.IsGoalKickConfigured();
	}

	return false;
}

bool ASoccerMatchManager::IsGoalLineRestartTakerMovementLocked(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	const bool bCornerExecutionLock =
		IsGoalLineRestartTaker(SoccerAICharacter) &&
		GoalLineRestart.RestartType ==
			ESoccerGoalLineRestartType::CornerKick &&
		(
			MatchPlayState ==
			ESoccerMatchPlayState::GoalLineRestartPositioning ||
			MatchPlayState ==
			ESoccerMatchPlayState::GoalLineRestartTaking
		);

	const bool bReturnLock =
		GoalLineRestart.bCornerReturnToFieldActive &&
		IsValid(SoccerAICharacter) &&
		SoccerAICharacter == GoalLineRestart.CornerReturningTakerAI;

	return bCornerExecutionLock || bReturnLock;
}

bool ASoccerMatchManager::IsGoalKickTakerFinalApproach(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return
		IsGoalLineRestartTaker(SoccerAICharacter) &&
		GoalLineRestart.RestartType ==
			ESoccerGoalLineRestartType::GoalKick &&
		MatchPlayState ==
			ESoccerMatchPlayState::GoalLineRestartTaking;
}

float ASoccerMatchManager::
GetGoalKickRunUpMoveAcceptanceRadius() const
{
	return FMath::Max(1.0f, GoalKickRunUpMoveAcceptanceRadius);
}

ESoccerGoalLineRestartType
ASoccerMatchManager::GetGoalLineRestartType() const
{
	return GoalLineRestart.GetType();
}

bool ASoccerMatchManager::ConfigureGoalLineRestart(
	ESoccerGoalLineRestartType RestartType,
	ESoccerTeam RestartTeam,
	const FVector& CrossingLocation,
	float GoalLineSign
)
{
	UWorld* World = GetWorld();

	if (
		World == nullptr ||
		!IsValid(SoccerBall) ||
		RestartType == ESoccerGoalLineRestartType::None
		)
	{
		return false;
	}

	const float NormalizedGoalLineSign =
		GoalLineSign >= 0.0f ? 1.0f : -1.0f;
	const FVector BallLocation =
		RestartType == ESoccerGoalLineRestartType::CornerKick
		? BuildCornerKickBallLocation(
			CrossingLocation,
			NormalizedGoalLineSign
		)
		: BuildGoalKickBallLocation(
			CrossingLocation,
			NormalizedGoalLineSign
		);

	if (RestartType == ESoccerGoalLineRestartType::CornerKick)
	{
		GoalLineRestart.ConfigureCorner(
			RestartTeam,
			GetOppositeTeam(RestartTeam),
			NormalizedGoalLineSign,
			CrossingLocation,
			BallLocation,
			World->GetTimeSeconds()
		);
	}
	else
	{
		GoalLineRestart.ConfigureGoalKick(
			RestartTeam,
			NormalizedGoalLineSign,
			CrossingLocation,
			BallLocation,
			World->GetTimeSeconds()
		);
	}

	ASoccerAICharacter* TakerAI =
		FindBestGoalLineRestartTakerForTeam(
			RestartTeam,
			RestartType,
			BallLocation
		);
	ASoccerAICharacter* ReceiverAI =
		FindBestGoalLineRestartReceiverForTeam(
			RestartTeam,
			RestartType,
			TakerAI,
			BallLocation
		);

	if (RestartType == ESoccerGoalLineRestartType::CornerKick)
	{
		GoalLineRestart.SetCornerParticipants(TakerAI, ReceiverAI);
	}
	else
	{
		GoalLineRestart.SetGoalKickParticipants(TakerAI, ReceiverAI);
	}

	const bool bConfigured =
		RestartType == ESoccerGoalLineRestartType::CornerKick
		? GoalLineRestart.IsCornerConfigured()
		: GoalLineRestart.IsGoalKickConfigured();

	if (!bConfigured)
	{
		GoalLineRestart.ResetRuntime();
		return false;
	}

	RecalculateGoalLineRestartGeometry();
	return true;
}

bool ASoccerMatchManager::StageGoalLineRestartDuringBallOutOfPlayDelay(
	ESoccerRestartType RestartType,
	ESoccerTeam RestartTeam,
	const FVector& CrossingLocation,
	float GoalLineSign
)
{
	const bool bCornerKick =
		RestartType == ESoccerRestartType::CornerKick;
	const bool bGoalKick =
		RestartType == ESoccerRestartType::GoalKick;

	if (!IsBallOutOfPlayDelayActive() || (!bCornerKick && !bGoalKick))
	{
		return false;
	}

	const ESoccerGoalLineRestartType GoalLineRestartType =
		bCornerKick
		? ESoccerGoalLineRestartType::CornerKick
		: ESoccerGoalLineRestartType::GoalKick;

	if (!ConfigureGoalLineRestart(
		GoalLineRestartType,
		RestartTeam,
		CrossingLocation,
		GoalLineSign
	))
	{
		return false;
	}

	BeginRestartContext(
		RestartType,
		RestartTeam,
		GoalLineRestart.GetBallLocation()
	);

	bGoalLineRestartStagedDuringBallOutOfPlayDelay = true;
	CaptureActiveRestartAITargetLocations(false);
	return true;
}

FVector ASoccerMatchManager::BuildGoalKickBallLocation(
	const FVector& CrossingLocation,
	float GoalLineSign
) const
{
	const float NormalizedGoalLineSign =
		SoccerFieldDimensions::NormalizeGoalLineSign(GoalLineSign);
	const FVector CrossingLocal = IsValid(SoccerField)
		? SoccerField->WorldToPitchLocal(CrossingLocation)
		: CrossingLocation;
	const FVector LastTouchLocal = IsValid(SoccerField)
		? SoccerField->WorldToPitchLocal(LastTouchLocation)
		: LastTouchLocation;

	float LateralSign = FMath::Sign(CrossingLocal.Y);
	if (FMath::IsNearlyZero(LateralSign))
	{
		LateralSign = FMath::Sign(LastTouchLocal.Y);
	}
	if (FMath::IsNearlyZero(LateralSign))
	{
		LateralSign = 1.0f;
	}

	const float MaxLateralOffset = FMath::Max(
		0.0f,
		SoccerFieldDimensions::GoalAreaHalfWidthCm - 55.0f
	);
	const float InwardDistance = FMath::Clamp(
		GoalKickBallInwardDistance,
		55.0f,
		SoccerFieldDimensions::GoalAreaDepthCm - 35.0f
	);
	const float BallRadius = IsValid(SoccerBall)
		? SoccerBall->GetBallRadiusCm()
		: 22.0f;

	FVector LocalLocation(
		NormalizedGoalLineSign *
			(SoccerFieldDimensions::HalfPitchLengthCm - InwardDistance),
		LateralSign * FMath::Min(
			FMath::Abs(GoalKickBallLateralOffset),
			MaxLateralOffset
		),
		BallRadius
	);

	return IsValid(SoccerField)
		? SoccerField->PitchLocalToWorld(LocalLocation)
		: LocalLocation;
}

FVector ASoccerMatchManager::BuildCornerKickBallLocation(
	const FVector& CrossingLocation,
	float GoalLineSign
) const
{
	const FVector CrossingLocal = IsValid(SoccerField)
		? SoccerField->WorldToPitchLocal(CrossingLocation)
		: CrossingLocation;
	const FVector LastTouchLocal = IsValid(SoccerField)
		? SoccerField->WorldToPitchLocal(LastTouchLocation)
		: LastTouchLocation;

	float TouchlineSign = FMath::Sign(CrossingLocal.Y);
	if (FMath::IsNearlyZero(TouchlineSign))
	{
		TouchlineSign = FMath::Sign(LastTouchLocal.Y);
	}
	if (FMath::IsNearlyZero(TouchlineSign))
	{
		TouchlineSign = 1.0f;
	}

	const float Inset = FMath::Clamp(
		CornerKickBallInsetFromLines,
		5.0f,
		SoccerFieldDimensions::CornerArcRadiusCm - 5.0f
	);
	const float BallRadius = IsValid(SoccerBall)
		? SoccerBall->GetBallRadiusCm()
		: 22.0f;

	if (IsValid(SoccerField))
	{
		return SoccerField->GetCornerWorldLocation(
			GoalLineSign,
			TouchlineSign,
			Inset,
			BallRadius
		);
	}

	return SoccerFieldDimensions::GetCornerLocalLocation(
		GoalLineSign,
		TouchlineSign,
		Inset,
		BallRadius
	);
}

ASoccerAICharacter*
ASoccerMatchManager::FindBestGoalLineRestartTakerForTeam(
	ESoccerTeam Team,
	ESoccerGoalLineRestartType RestartType,
	const FVector& RestartLocation
) const
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	ASoccerAICharacter* BestCandidate = nullptr;
	float BestScore = TNumericLimits<float>::Max();

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (!IsValid(Candidate) || Candidate->GetTeam() != Team)
		{
			continue;
		}

		float Score = FVector::Dist2D(
			Candidate->GetActorLocation(),
			RestartLocation
		);

		const ESoccerPlayerRole PlayerRole = Candidate->GetPlayerRole();

		if (
			RestartType == ESoccerGoalLineRestartType::CornerKick &&
			PlayerRole == ESoccerPlayerRole::Goalkeeper
			)
		{
			continue;
		}

		if (RestartType == ESoccerGoalLineRestartType::GoalKick)
		{
			if (PlayerRole == ESoccerPlayerRole::Goalkeeper)
			{
				Score -= GoalLineRestartGoalkeeperGoalKickBonus;
			}
			else if (PlayerRole == ESoccerPlayerRole::Forward)
			{
				Score += 450.0f;
			}
		}
		else if (
			RestartType == ESoccerGoalLineRestartType::CornerKick &&
			PlayerRole == ESoccerPlayerRole::Goalkeeper
			)
		{
			Score += GoalLineRestartGoalkeeperCornerPenalty;
		}

		if (AActor* HomeActor = Candidate->GetHomePositionActor())
		{
			Score += FVector::Dist2D(
				GetTeamRebasedFieldReferenceLocation(
					Candidate->GetTeam(),
					HomeActor->GetActorLocation()
				),
				RestartLocation
			) * GoalLineRestartHomeDisruptionWeight;
		}

		if (Score < BestScore)
		{
			BestScore = Score;
			BestCandidate = Candidate;
		}
	}

	return BestCandidate;
}

ASoccerAICharacter*
ASoccerMatchManager::FindBestGoalLineRestartReceiverForTeam(
	ESoccerTeam Team,
	ESoccerGoalLineRestartType RestartType,
	const ASoccerAICharacter* Taker,
	const FVector& RestartLocation
) const
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	const FVector AttackDirection =
		GetFieldAttackDirectionForTeam(Team);

	FVector ReferenceTarget = RestartLocation + AttackDirection * 850.0f;

	if (RestartType == ESoccerGoalLineRestartType::CornerKick)
	{
		ReferenceTarget =
			GetOpponentGoalReferenceLocation(Team) -
			AttackDirection * 650.0f;
	}

	ASoccerAICharacter* BestCandidate = nullptr;
	float BestScore = TNumericLimits<float>::Max();

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (
			!IsValid(Candidate) ||
			Candidate == Taker ||
			Candidate->GetTeam() != Team
			)
		{
			continue;
		}

		float Score = FVector::Dist2D(
			Candidate->GetActorLocation(),
			ReferenceTarget
		);

		const ESoccerPlayerRole PlayerRole = Candidate->GetPlayerRole();

		if (PlayerRole == ESoccerPlayerRole::Goalkeeper)
		{
			continue;
		}
		else if (RestartType == ESoccerGoalLineRestartType::GoalKick)
		{
			if (PlayerRole == ESoccerPlayerRole::Forward)
			{
				Score += 250.0f;
			}
			else if (PlayerRole == ESoccerPlayerRole::Defender)
			{
				Score -= 120.0f;
			}
		}
		else if (RestartType == ESoccerGoalLineRestartType::CornerKick)
		{
			if (PlayerRole == ESoccerPlayerRole::Forward)
			{
				Score -= 260.0f;
			}
			else if (PlayerRole == ESoccerPlayerRole::Midfielder)
			{
				Score -= 110.0f;
			}
			else if (PlayerRole == ESoccerPlayerRole::Defender)
			{
				Score += 140.0f;
			}
		}

		if (Score < BestScore)
		{
			BestScore = Score;
			BestCandidate = Candidate;
		}
	}

	return BestCandidate;
}

void ASoccerMatchManager::RecalculateGoalLineRestartGeometry()
{
	if (
		!IsValid(GoalLineRestart.TakerAI) ||
		!IsValid(GoalLineRestart.ReceiverAI)
		)
	{
		return;
	}

	GoalLineRestart.ReceiverMoveLocation =
		BuildGoalLineRestartReceiverMoveLocation();

	const FVector ExecutionReceiverLocation =
		GetActiveRestartExecutionTargetLocation(
			GoalLineRestart.ReceiverMoveLocation
		);

	GoalLineRestart.KickDirection =
		ExecutionReceiverLocation -
		GoalLineRestart.BallLocation;
	GoalLineRestart.KickDirection.Z = 0.0f;

	if (!GoalLineRestart.KickDirection.Normalize())
	{
		GoalLineRestart.KickDirection =
			GetFieldAttackDirectionForTeam(GoalLineRestart.RestartTeam);
	}

	if (GoalLineRestart.RestartType == ESoccerGoalLineRestartType::GoalKick)
	{
		GoalLineRestart.GoalKickRunUpStartLocation =
			GoalLineRestart.BallLocation -
			GoalLineRestart.KickDirection *
			FMath::Max(50.0f, GoalKickRunUpDistance);

		GoalLineRestart.GoalKickRunUpStartLocation.Z =
			GoalLineRestart.TakerAI->GetActorLocation().Z;

		GoalLineRestart.GoalKickRunUpStartLocation =
			ProjectLocationToNavigation(
				GoalLineRestart.GoalKickRunUpStartLocation,
				GoalLineRestart.TakerAI
			);

		GoalLineRestart.GoalKickRunThroughLocation =
			GoalLineRestart.BallLocation +
			GoalLineRestart.KickDirection *
			FMath::Max(50.0f, GoalKickRunThroughDistance);

		GoalLineRestart.GoalKickRunThroughLocation.Z =
			GoalLineRestart.TakerAI->GetActorLocation().Z;

		GoalLineRestart.GoalKickRunThroughLocation =
			ProjectLocationToNavigation(
				GoalLineRestart.GoalKickRunThroughLocation,
				GoalLineRestart.TakerAI
			);

		GoalLineRestart.TakerMoveLocation = GoalLineRestart.GoalKickRunUpStartLocation;
		GoalLineRestart.CornerStagingLocation = FVector::ZeroVector;
		GoalLineRestart.CornerOutsideStartLocation = FVector::ZeroVector;
		GoalLineRestart.CornerRunThroughLocation = FVector::ZeroVector;
		GoalLineRestart.bCornerFinalRunActive = false;
		return;
	}

	GoalLineRestart.GoalKickRunUpStartLocation = FVector::ZeroVector;
	GoalLineRestart.GoalKickRunThroughLocation = FVector::ZeroVector;
	GoalLineRestart.bGoalKickFinalRunActive = false;

	const FVector BallLocal = IsValid(SoccerField)
		? SoccerField->WorldToPitchLocal(GoalLineRestart.BallLocation)
		: GoalLineRestart.BallLocation;
	const float TouchlineSign = BallLocal.Y >= 0.0f ? 1.0f : -1.0f;

	const FVector PitchLengthDirection = IsValid(SoccerField)
		? SoccerField->GetPitchLengthWorldDirection()
		: FVector::ForwardVector;
	const FVector PitchWidthDirection = IsValid(SoccerField)
		? SoccerField->GetPitchWidthWorldDirection()
		: FVector::RightVector;

	const FVector GoalLineInward =
		PitchLengthDirection * -SoccerFieldDimensions::NormalizeGoalLineSign(
			GoalLineRestart.GoalLineSign
		);
	const FVector TouchlineInward = PitchWidthDirection * -TouchlineSign;

	GoalLineRestart.bCornerFinalRunActive = false;

	GoalLineRestart.CornerOutsideStartLocation =
		GoalLineRestart.BallLocation -
		GoalLineRestart.KickDirection *
		FMath::Max(50.0f, CornerKickRunUpDistance);
	GoalLineRestart.CornerOutsideStartLocation.Z =
		GoalLineRestart.TakerAI->GetActorLocation().Z;

	GoalLineRestart.CornerRunThroughLocation =
		GoalLineRestart.BallLocation +
		GoalLineRestart.KickDirection *
		FMath::Max(50.0f, CornerKickRunThroughDistance);
	GoalLineRestart.CornerRunThroughLocation.Z =
		GoalLineRestart.TakerAI->GetActorLocation().Z;

	GoalLineRestart.CornerStagingLocation =
		GoalLineRestart.BallLocation +
		GoalLineInward * CornerKickStagingInsideDistance +
		TouchlineInward * CornerKickStagingInsideDistance;
	GoalLineRestart.CornerStagingLocation.Z =
		GoalLineRestart.TakerAI->GetActorLocation().Z;

	GoalLineRestart.CornerStagingLocation =
		ProjectLocationToNavigation(
			GoalLineRestart.CornerStagingLocation,
			GoalLineRestart.TakerAI
		);

	GoalLineRestart.TakerMoveLocation = GoalLineRestart.CornerStagingLocation;
}

FVector ASoccerMatchManager::BuildGoalLineRestartReceiverMoveLocation() const
{
	if (!IsValid(GoalLineRestart.ReceiverAI))
	{
		return GoalLineRestart.BallLocation;
	}

	if (
		IsActiveRestartLivePositioningActive() &&
		(
			ActiveRestartType == ESoccerRestartType::CornerKick ||
			ActiveRestartType == ESoccerRestartType::GoalKick
		)
	)
	{
		if (const FRestartLivePositioningPlan* ReceiverPlan =
			ActiveRestartLiveAttackingPlans.Find(GoalLineRestart.ReceiverAI))
		{
			if (!ReceiverPlan->CommittedTargetLocation.IsNearlyZero())
			{
				return ReceiverPlan->CommittedTargetLocation;
			}
		}
	}

	const FVector AttackDirection =
		GetFieldAttackDirectionForTeam(GoalLineRestart.RestartTeam);

	FVector LateralDirection =
		FVector::CrossProduct(FVector::UpVector, AttackDirection);
	LateralDirection.Z = 0.0f;

	if (!LateralDirection.Normalize())
	{
		LateralDirection = FVector::RightVector;
	}

	const FVector FieldCenter = IsValid(SoccerField)
		? SoccerField->GetPitchCenterWorldLocation()
		: FVector::ZeroVector;
	const float ReceiverSide =
		FVector::DotProduct(
			GoalLineRestart.ReceiverAI->GetActorLocation() - FieldCenter,
			LateralDirection
		) >= 0.0f
		? 1.0f
		: -1.0f;

	FVector DesiredLocation;

	if (GoalLineRestart.RestartType == ESoccerGoalLineRestartType::GoalKick)
	{
		DesiredLocation =
			GoalLineRestart.BallLocation +
			AttackDirection * 850.0f +
			LateralDirection * ReceiverSide * 300.0f;
	}
	else
	{
		DesiredLocation =
			GetOpponentGoalReferenceLocation(GoalLineRestart.RestartTeam) -
			AttackDirection * 650.0f +
			LateralDirection * ReceiverSide * 210.0f;
	}

	if (IsValid(SoccerField))
	{
		DesiredLocation =
			SoccerField->ClampWorldLocationInsidePitch(DesiredLocation, 120.0f);
	}
	else
	{
		DesiredLocation = SoccerFieldDimensions::ClampLocationInsidePitch(
			DesiredLocation,
			120.0f
		);
	}
	DesiredLocation.Z = GoalLineRestart.ReceiverAI->GetActorLocation().Z;

	return ProjectLocationToNavigation(
		DesiredLocation,
		GoalLineRestart.ReceiverAI
	);
}

bool ASoccerMatchManager::IsLocationInsidePenaltyAreaForTeam(
	const FVector& Location,
	ESoccerTeam DefendingTeam,
	float ExtraDepth,
	float ExtraHalfWidth
) const
{
	const float GoalLineSign = GetOwnGoalLineSign(DefendingTeam);

	if (IsValid(SoccerField))
	{
		return SoccerField->IsWorldLocationInsidePenaltyArea(
			Location,
			GoalLineSign,
			ExtraDepth,
			ExtraHalfWidth
		);
	}

	return SoccerFieldDimensions::IsLocationInsidePenaltyArea2D(
		Location,
		GoalLineSign,
		ExtraDepth,
		ExtraHalfWidth
	);
}

bool ASoccerMatchManager::IsLocationInsideGoalAreaForTeam(
	const FVector& Location,
	ESoccerTeam DefendingTeam,
	float MarginCm
) const
{
	const float GoalLineSign = GetOwnGoalLineSign(DefendingTeam);

	if (IsValid(SoccerField))
	{
		return SoccerField->IsWorldLocationInsideGoalArea(
			Location,
			GoalLineSign,
			MarginCm
		);
	}

	return SoccerFieldDimensions::IsLocationInsideGoalArea2D(
		Location,
		GoalLineSign,
		MarginCm
	);
}

FVector ASoccerMatchManager::BuildGoalLineRestartOpponentMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return FVector::ZeroVector;
	}

	FVector DesiredLocation =
		BuildDefendCompactShapeLocation(SoccerAICharacter);
	DesiredLocation.Z = SoccerAICharacter->GetActorLocation().Z;

	if (GoalLineRestart.RestartType == ESoccerGoalLineRestartType::GoalKick)
	{
		return BuildPenaltyAreaRestartOpponentMoveLocation(
			SoccerAICharacter,
			DesiredLocation
		);
	}

	return BuildCircularRestartOpponentMoveLocation(
		SoccerAICharacter,
		DesiredLocation,
		GoalLineRestart.BallLocation,
		CornerKickOpponentRequiredDistance,
		CornerKickOpponentMoveExtraDistance
	);
}

FVector ASoccerMatchManager::GetGoalLineRestartMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsGoalLineRestartActive() || !IsValid(SoccerAICharacter))
	{
		return FVector::ZeroVector;
	}

	if (SoccerAICharacter == GoalLineRestart.TakerAI)
	{
		const ESoccerRestartType ExpectedType =
			GoalLineRestart.RestartType == ESoccerGoalLineRestartType::CornerKick
			? ESoccerRestartType::CornerKick
			: ESoccerRestartType::GoalKick;

		if (IsNonFreeKickHumanTakerClaimedFor(ExpectedType))
		{
			return BuildNonFreeKickFallbackTakerMoveLocation(SoccerAICharacter);
		}
		// El corner usa movimiento manual fuera del NavMesh.
		if (
			GoalLineRestart.RestartType ==
				ESoccerGoalLineRestartType::CornerKick &&
			(
				MatchPlayState ==
					ESoccerMatchPlayState::GoalLineRestartPositioning ||
				MatchPlayState ==
					ESoccerMatchPlayState::GoalLineRestartTaking
			)
			)
		{
			return FVector::ZeroVector;
		}

		if (
			GoalLineRestart.RestartType ==
				ESoccerGoalLineRestartType::GoalKick
			)
		{
			return GoalLineRestart.bGoalKickFinalRunActive
				? GoalLineRestart.GoalKickRunThroughLocation
				: GoalLineRestart.GoalKickRunUpStartLocation;
		}

		return GoalLineRestart.TakerMoveLocation;
	}

	const ESoccerPlayerRole PlayerRole =
		SoccerAICharacter->GetPlayerRole();

	if (PlayerRole == ESoccerPlayerRole::Goalkeeper)
	{
		const FVector GoalkeeperLocation =
			GetGoalkeeperMoveLocation(SoccerAICharacter);

		return ProjectLocationToNavigation(
			GoalkeeperLocation,
			SoccerAICharacter
		);
	}

	if (SoccerAICharacter == GoalLineRestart.ReceiverAI)
	{
		return GoalLineRestart.ReceiverMoveLocation;
	}

	if (SoccerAICharacter->GetTeam() != GoalLineRestart.RestartTeam)
	{
		return BuildGoalLineRestartOpponentMoveLocation(
			SoccerAICharacter
		);
	}

	const ESoccerAIOrder Order =
		GetDefaultRestartAttackOrderForCharacter(SoccerAICharacter);

	const FVector DesiredLocation =
		BuildAttackShapeLocation(SoccerAICharacter, Order);

	return ProjectLocationToNavigation(
		DesiredLocation,
		SoccerAICharacter
	);
}

void ASoccerMatchManager::UpdateCornerKickReturnToField(
	float DeltaTime
)
{
	if (!GoalLineRestart.bCornerReturnToFieldActive)
	{
		return;
	}

	if (!IsValid(GoalLineRestart.CornerReturningTakerAI))
	{
		GoalLineRestart.bCornerReturnToFieldActive = false;
		GoalLineRestart.CornerReturningTakerAI = nullptr;
		return;
	}

	// Let the authored kick montage finish before the special outside-to-field
	// return movement takes ownership of the corner taker.
	if (GoalLineRestart.CornerReturningTakerAI->IsAIKickMontageActive())
	{
		return;
	}

	const FVector CurrentLocation =
		GoalLineRestart.CornerReturningTakerAI->GetActorLocation();
	const FVector NewLocation = FMath::VInterpConstantTo(
		CurrentLocation,
		GoalLineRestart.CornerReturnLocation,
		DeltaTime,
		FMath::Max(1.0f, CornerKickOutsidePositioningSpeed)
	);

	FVector ScriptedVelocity =
		DeltaTime > KINDA_SMALL_NUMBER
		? (NewLocation - CurrentLocation) / DeltaTime
		: FVector::ZeroVector;
	ScriptedVelocity.Z = 0.0f;

	if (!ScriptedVelocity.IsNearlyZero())
	{
		GoalLineRestart.CornerReturningTakerAI->SetActorRotation(
			ScriptedVelocity.GetSafeNormal().Rotation()
		);
	}

	GoalLineRestart.CornerReturningTakerAI->SetActorLocation(
		NewLocation,
		true,
		nullptr,
		ETeleportType::None
	);

	GoalLineRestart.CornerReturningTakerAI->SetScriptedLocomotionVelocity(
		ScriptedVelocity,
		ESoccerAIMovementMode::Jog,
		ESoccerAIMovementReason::NearbyReposition
	);

	if (FVector::Dist2D(NewLocation, GoalLineRestart.CornerReturnLocation) <= 4.0f)
	{
		GoalLineRestart.CornerReturningTakerAI->SetActorLocation(
			GoalLineRestart.CornerReturnLocation,
			false,
			nullptr,
			ETeleportType::TeleportPhysics
		);

		GoalLineRestart.CornerReturningTakerAI->ClearScriptedLocomotionVelocity();
		GoalLineRestart.bCornerReturnToFieldActive = false;
		GoalLineRestart.CornerReturningTakerAI = nullptr;
		GoalLineRestart.CornerReturnLocation = FVector::ZeroVector;
	}
}

void ASoccerMatchManager::CompleteGoalLineRestart()
{
	if (
		!IsValid(SoccerBall) ||
		!IsValid(GoalLineRestart.TakerAI) ||
		!IsValid(GoalLineRestart.ReceiverAI) ||
		GoalLineRestart.RestartType == ESoccerGoalLineRestartType::None
		)
	{
		CancelGoalLineRestart();
		return;
	}

	if (
		GoalLineRestart.RestartType == ESoccerGoalLineRestartType::GoalKick &&
		!GoalLineRestart.HasGoalKickContactConfirmed() &&
		!GoalLineRestart.bAIKickMontageStarted
		)
	{
		return;
	}

	if (
		GoalLineRestart.RestartType == ESoccerGoalLineRestartType::CornerKick &&
		!GoalLineRestart.HasCornerKickContactConfirmed() &&
		!GoalLineRestart.bAIKickMontageStarted
		)
	{
		return;
	}

	if (!GoalLineRestart.bAIKickMontageStarted)
	{
		// The approach uses a stable receiver identity, while that receiver and
		// every marker may keep adjusting. Freeze the contest only at contact and
		// sample the final pass direction immediately before the kick montage.
		CommitActiveRestartLivePositioningForAIAction();

		if (!IsValid(GetActiveRestartExecutionReceiver()))
		{
			SelectActiveRestartExecutionReceiver(
				GoalLineRestart.RestartTeam,
				GoalLineRestart.TakerAI,
				GoalLineRestart.ReceiverAI,
				true
			);
		}
	}

	const ESoccerGoalLineRestartType CompletedType = GoalLineRestart.RestartType;
	ASoccerAICharacter* CompletedTaker = GoalLineRestart.TakerAI;
	ASoccerAICharacter* CompletedReceiver = GoalLineRestart.ReceiverAI;

	const bool bUseStoredMontageTarget =
		GoalLineRestart.bAIKickMontageStarted;

	FVector TargetLocation =
		bUseStoredMontageTarget
		? GoalLineRestart.PendingAIKickTargetLocation
		: GetActiveRestartExecutionTargetLocation(
			CompletedReceiver->GetActorLocation()
		);

	if (!bUseStoredMontageTarget)
	{
		TargetLocation.Z = SoccerBall->GetActorLocation().Z;
	}

	const float HorizontalSpeed =
		CompletedType == ESoccerGoalLineRestartType::CornerKick
		? CornerKickPassHorizontalSpeed
		: GoalKickPassHorizontalSpeed;
	const float MinTravelTime =
		CompletedType == ESoccerGoalLineRestartType::CornerKick
		? CornerKickPassMinTravelTime
		: GoalKickPassMinTravelTime;
	const float MaxTravelTime =
		CompletedType == ESoccerGoalLineRestartType::CornerKick
		? CornerKickPassMaxTravelTime
		: GoalKickPassMaxTravelTime;

	if (!GoalLineRestart.bAIKickMontageStarted)
	{
		FVector FacingDirection = TargetLocation - CompletedTaker->GetActorLocation();
		FacingDirection.Z = 0.0f;

		if (FacingDirection.Normalize())
		{
			CompletedTaker->SetActorRotation(FacingDirection.Rotation());
		}

		if (CompletedTaker->StartAIKickMontageForRestart(
			SoccerBall,
			TargetLocation,
			HorizontalSpeed,
			MinTravelTime,
			MaxTravelTime,
			true
		))
		{
			GoalLineRestart.bAIKickMontageStarted = true;
			GoalLineRestart.PendingAIKickTargetLocation =
				CompletedTaker->GetPendingAIKickTarget();
			return;
		}

		// Fallback path only: the authored montage did not start, so restore
		// the old behavior of stopping the run immediately before the kick.
		CompletedTaker->ClearScriptedLocomotionVelocity();
	}

	const bool bMontageImpactAlreadyLaunchedBall =
		GoalLineRestart.bAIKickMontageStarted &&
		CompletedTaker->HasAIKickMontageImpactedBall();

	if (GoalLineRestart.bAIKickMontageStarted && !bMontageImpactAlreadyLaunchedBall)
	{
		if (CompletedTaker->IsAIKickMontageActive())
		{
			return;
		}

		// Interrupted before impact. Clear only the montage runtime so the
		// execution state can re-evaluate contact and try again.
		GoalLineRestart.bAIKickMontageStarted = false;
		GoalLineRestart.PendingAIKickTargetLocation = FVector::ZeroVector;
		return;
	}

	ASoccerCharacterBase* CompletedExecutionReceiver =
		GetActiveRestartExecutionReceiver();
	const bool bPassWasIntendedForHuman =
		IsActiveRestartExecutionReceiverHuman();

	MatchPlayState = ESoccerMatchPlayState::Playing;
	ClearPendingOffsideSnapshot();

	if (!TryRegisterIntentionalBallTouch(CompletedTaker))
	{
		CancelGoalLineRestart();
		return;
	}

	EndRestartContext();
	ClearPendingOffsideSnapshot();
	StartNoRetouchRestriction(CompletedTaker);
	StartAttackRunReleaseForTeam(GoalLineRestart.RestartTeam);

	if (!bMontageImpactAlreadyLaunchedBall)
	{
		CompletedTaker->PlayAIKickAnimationForRestart();
		SoccerBall->KickToAirTarget(
			TargetLocation,
			HorizontalSpeed,
			MinTravelTime,
			MaxTravelTime
		);
	}

	PossessingCharacter = nullptr;
	PossessionTeam = ESoccerPossessionTeam::None;
	ClearAssignedAI();

	if (bPassWasIntendedForHuman && IsValid(CompletedExecutionReceiver))
	{
		RegisterOpenPlayPassIntent(
			CompletedTaker,
			CompletedExecutionReceiver,
			TargetLocation
		);
	}

	if (CompletedType == ESoccerGoalLineRestartType::CornerKick)
	{
		GoalLineRestart.bCornerReturnToFieldActive = true;
		GoalLineRestart.CornerReturningTakerAI = CompletedTaker;
		GoalLineRestart.CornerReturnLocation = GoalLineRestart.CornerStagingLocation;
		GoalLineRestart.ResetCornerFinalRunRuntime(*this);
	}

	GoalLineRestart.bAIKickMontageStarted = false;
	GoalLineRestart.PendingAIKickTargetLocation = FVector::ZeroVector;
	GoalLineRestart.RestartType = ESoccerGoalLineRestartType::None;
	GoalLineRestart.TakerAI = nullptr;
	GoalLineRestart.ReceiverAI = nullptr;

	if (ASoccerDebugManager::IsEnabled(this, ESoccerDebugCategory::Restarts))
	{
		ASoccerDebugManager::Message(
			this, ESoccerDebugCategory::Restarts,
			CompletedType == ESoccerGoalLineRestartType::CornerKick
			? TEXT("CORNER ejecutado") : TEXT("SAQUE DE ARCO ejecutado"),
			FColor::Green);
	}
}

void ASoccerMatchManager::CancelGoalLineRestart()
{
	const bool bWasActive = IsGoalLineRestartActive();
	bGoalLineRestartStagedDuringBallOutOfPlayDelay = false;

	if (
		ActiveRestartType == ESoccerRestartType::CornerKick ||
		ActiveRestartType == ESoccerRestartType::GoalKick
		)
	{
		EndRestartContext();
	}

	if (bWasActive && IsValid(SoccerBall))
	{
		if (SoccerBall->GetAttachParentActor() != nullptr)
		{
			SoccerBall->DetachFromActor(
				FDetachmentTransformRules::KeepWorldTransform
			);
		}

		SoccerBall->SetActorEnableCollision(true);
		SoccerBall->SetPossessed(false);
	}

	if (bWasActive)
	{
		MatchPlayState = ESoccerMatchPlayState::Playing;
	}

	if (IsValid(GoalLineRestart.TakerAI))
	{
		if (GoalLineRestart.bAIKickMontageStarted)
		{
			GoalLineRestart.TakerAI->CancelAIKickMontageBeforeImpact();
		}

		GoalLineRestart.TakerAI->ClearScriptedLocomotionVelocity();
	}

	if (IsValid(GoalLineRestart.CornerReturningTakerAI))
	{
		GoalLineRestart.CornerReturningTakerAI->ClearScriptedLocomotionVelocity();
	}

	GoalLineRestart.ResetGoalKickFinalRunRuntime(*this);
	GoalLineRestart.ResetCornerFinalRunRuntime(*this);

	GoalLineRestart.ResetRuntime();
}


void ASoccerMatchManager::FindSoccerField()
{
	SoccerField = nullptr;

	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	for (TActorIterator<ASoccerField> It(World); It; ++It)
	{
		ASoccerField* Candidate = *It;
		if (!IsValid(Candidate))
		{
			continue;
		}

		SoccerField = Candidate;
		return;
	}
}

void ASoccerMatchManager::InitializeTeamFieldSides()
{
	// Stable first-half convention. If the level starts with the teams on the
	// opposite ends, the actual goalkeeper positions below override it.
	PlayerTeamOwnGoalLineSign = -1.0f;
	OpponentTeamOwnGoalLineSign = 1.0f;

	auto CaptureInitialSigns = [this]()
	{
		PlayerTeamInitialOwnGoalLineSign = PlayerTeamOwnGoalLineSign;
		OpponentTeamInitialOwnGoalLineSign = OpponentTeamOwnGoalLineSign;
	};

	if (!IsValid(SoccerField))
	{
		CaptureInitialSigns();
		return;
	}

	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		CaptureInitialSigns();
		return;
	}

	bool bFoundPlayerGoalkeeper = false;
	bool bFoundOpponentGoalkeeper = false;
	float PlayerGoalkeeperSign = -1.0f;
	float OpponentGoalkeeperSign = 1.0f;

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		const ASoccerAICharacter* Candidate = *It;
		if (
			!IsValid(Candidate) ||
			Candidate->GetPlayerRole() != ESoccerPlayerRole::Goalkeeper
			)
		{
			continue;
		}

		const float CandidateSign =
			SoccerField->GetNearestGoalLineSign(Candidate->GetActorLocation());

		if (Candidate->GetTeam() == ESoccerTeam::PlayerTeam)
		{
			PlayerGoalkeeperSign = CandidateSign;
			bFoundPlayerGoalkeeper = true;
		}
		else
		{
			OpponentGoalkeeperSign = CandidateSign;
			bFoundOpponentGoalkeeper = true;
		}
	}

	if (bFoundPlayerGoalkeeper && bFoundOpponentGoalkeeper)
	{
		if (!FMath::IsNearlyEqual(PlayerGoalkeeperSign, OpponentGoalkeeperSign))
		{
			PlayerTeamOwnGoalLineSign = PlayerGoalkeeperSign;
			OpponentTeamOwnGoalLineSign = OpponentGoalkeeperSign;
		}
	}
	else if (bFoundPlayerGoalkeeper)
	{
		PlayerTeamOwnGoalLineSign = PlayerGoalkeeperSign;
		OpponentTeamOwnGoalLineSign = -PlayerGoalkeeperSign;
	}
	else if (bFoundOpponentGoalkeeper)
	{
		OpponentTeamOwnGoalLineSign = OpponentGoalkeeperSign;
		PlayerTeamOwnGoalLineSign = -OpponentGoalkeeperSign;
	}

	CaptureInitialSigns();
}

void ASoccerMatchManager::CaptureInitialHumanFieldReferences()
{
	bHasPlayerTeamInitialHumanFieldReference = false;
	bHasOpponentTeamInitialHumanFieldReference = false;

	if (AThirdPersonCppCharacter* PlayerHuman =
		FindHumanCharacterForTeam(ESoccerTeam::PlayerTeam))
	{
		PlayerTeamInitialHumanFieldReferenceLocation =
			PlayerHuman->GetActorLocation();
		bHasPlayerTeamInitialHumanFieldReference = true;
	}

	if (AThirdPersonCppCharacter* OpponentHuman =
		FindHumanCharacterForTeam(ESoccerTeam::OpponentTeam))
	{
		OpponentTeamInitialHumanFieldReferenceLocation =
			OpponentHuman->GetActorLocation();
		bHasOpponentTeamInitialHumanFieldReference = true;
	}
}

void ASoccerMatchManager::ApplySecondHalfFieldSideSwap()
{
	// Resolve from the immutable first-half baseline instead of multiplying the
	// current values. This makes the operation deterministic even if the method
	// is ever called again while recovering a state transition.
	PlayerTeamOwnGoalLineSign =
		-SoccerFieldDimensions::NormalizeGoalLineSign(
			PlayerTeamInitialOwnGoalLineSign
		);

	OpponentTeamOwnGoalLineSign =
		-SoccerFieldDimensions::NormalizeGoalLineSign(
			OpponentTeamInitialOwnGoalLineSign
		);

	RepositionHumansForCurrentFieldSide();
}

void ASoccerMatchManager::RepositionHumansForCurrentFieldSide()
{
	auto RepositionHuman = [this](
		ESoccerTeam Team,
		bool bHasInitialReference,
		const FVector& InitialReferenceLocation
	)
	{
		AThirdPersonCppCharacter* HumanCharacter =
			FindHumanCharacterForTeam(Team);

		if (!IsValid(HumanCharacter) || !bHasInitialReference)
		{
			return;
		}

		const FVector TargetLocation =
			GetTeamRebasedFieldReferenceLocation(
				Team,
				InitialReferenceLocation
			);

		HumanCharacter->SetActorLocation(
			TargetLocation,
			false,
			nullptr,
			ETeleportType::TeleportPhysics
		);

		if (UCharacterMovementComponent* Movement =
			HumanCharacter->GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
		}
	};

	RepositionHuman(
		ESoccerTeam::PlayerTeam,
		bHasPlayerTeamInitialHumanFieldReference,
		PlayerTeamInitialHumanFieldReferenceLocation
	);

	RepositionHuman(
		ESoccerTeam::OpponentTeam,
		bHasOpponentTeamInitialHumanFieldReference,
		OpponentTeamInitialHumanFieldReferenceLocation
	);
}

ASoccerInstantReplayManager* ASoccerMatchManager::GetInstantReplayManager() const
{
	return InstantReplayManager;
}

void ASoccerMatchManager::InitializeInstantReplayRecorder()
{
	InstantReplayManager = nullptr;
	bOwnsInstantReplayManager = false;

	if (!bEnableInstantReplayRecording)
	{
		return;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return;
	}

	/*
	 * Reuse a recorder deliberately placed in the level if one exists. The
	 * normal path needs no editor setup: MatchManager simply creates one.
	 */
	for (TActorIterator<ASoccerInstantReplayManager> It(World); It; ++It)
	{
		ASoccerInstantReplayManager* ExistingRecorder = *It;

		if (IsValid(ExistingRecorder))
		{
			InstantReplayManager = ExistingRecorder;
			break;
		}
	}

	if (!IsValid(InstantReplayManager))
	{
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = this;
		SpawnParameters.SpawnCollisionHandlingOverride =
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		InstantReplayManager = World->SpawnActor<ASoccerInstantReplayManager>(
			FVector::ZeroVector,
			FRotator::ZeroRotator,
			SpawnParameters
		);

		bOwnsInstantReplayManager = IsValid(InstantReplayManager);
	}

	if (!IsValid(InstantReplayManager))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[InstantReplay] MatchManager could not create the recorder.")
		);
		return;
	}

	InstantReplayManager->InitializeRecorder(
		this,
		SoccerBall,
		InstantReplayHistorySeconds,
		InstantReplaySamplesPerSecond,
		InstantReplayManualPlaybackSeconds
	);

	FSoccerGoalReplayCameraConfig LeftCamera;
	LeftCamera.Distance = InstantReplayGoalLeftCameraDistance;
	LeftCamera.InfieldOffset = InstantReplayGoalLeftCameraInfieldOffset;
	LeftCamera.Height = InstantReplayGoalLeftCameraHeight;
	LeftCamera.FOV = InstantReplayGoalLeftCameraFOV;

	FSoccerGoalReplayCameraConfig RightCamera;
	RightCamera.Distance = InstantReplayGoalRightCameraDistance;
	RightCamera.InfieldOffset = InstantReplayGoalRightCameraInfieldOffset;
	RightCamera.Height = InstantReplayGoalRightCameraHeight;
	RightCamera.FOV = InstantReplayGoalRightCameraFOV;

	FSoccerGoalReplayCameraConfig FrontCamera;
	FrontCamera.Distance = InstantReplayGoalFrontCameraDistance;
	FrontCamera.Height = InstantReplayGoalFrontCameraHeight;
	FrontCamera.FOV = InstantReplayGoalFrontCameraFOV;

	FSoccerGoalReplayCameraConfig BehindCamera;
	BehindCamera.Distance = InstantReplayGoalBehindCameraDistance;
	BehindCamera.Height = InstantReplayGoalBehindCameraHeight;
	BehindCamera.FOV = InstantReplayGoalBehindCameraFOV;

	InstantReplayManager->ConfigureGoalReplayPresentation(
		LeftCamera,
		RightCamera,
		FrontCamera,
		BehindCamera,
		InstantReplayGoalCameraFadeSeconds,
		InstantReplayGoalCameraCollisionPadding
	);
}

void ASoccerMatchManager::ShutdownInstantReplayRecorder()
{
	if (!IsValid(InstantReplayManager))
	{
		InstantReplayManager = nullptr;
		bOwnsInstantReplayManager = false;
		return;
	}

	InstantReplayManager->SetRecordingEnabled(false);

	if (bOwnsInstantReplayManager)
	{
		InstantReplayManager->Destroy();
	}

	InstantReplayManager = nullptr;
	bOwnsInstantReplayManager = false;
}

void ASoccerMatchManager::TryStartGoalInstantReplay(ESoccerTeam ScoringTeam)
{
    if (
        !bEnableInstantReplayAfterGoal ||
        !IsValid(InstantReplayManager)
    )
    {
        return;
    }

	PendingGoalReplayScoringTeam = ScoringTeam;

	const float PostEventSeconds = FMath::Max(
		0.0f,
		InstantReplayGoalPostEventSeconds
	);

	if (PostEventSeconds > KINDA_SMALL_NUMBER)
	{
		GetWorldTimerManager().ClearTimer(GoalReplayStartTimerHandle);
		GetWorldTimerManager().SetTimer(
			GoalReplayStartTimerHandle,
			this,
			&ASoccerMatchManager::StartPendingGoalInstantReplay,
			PostEventSeconds,
			false
		);
		return;
	}

	StartPendingGoalInstantReplay();
}

void ASoccerMatchManager::StartPendingGoalInstantReplay()
{
	GetWorldTimerManager().ClearTimer(GoalReplayStartTimerHandle);

	if (
		MatchPlayState != ESoccerMatchPlayState::GoalScored ||
		!bEnableInstantReplayAfterGoal ||
		!IsValid(InstantReplayManager)
	)
	{
		return;
	}

	const float PreEventSeconds = FMath::Max(
		0.0f,
		InstantReplayGoalPreEventSeconds
	);
	const float PostEventSeconds = FMath::Max(
		0.0f,
		InstantReplayGoalPostEventSeconds
	);
    const float RequestedSeconds = FMath::Clamp(
		PreEventSeconds + PostEventSeconds,
        1.0f,
        FMath::Max(1.0f, InstantReplayHistorySeconds)
    );

	const float ScoredGoalLineSign =
		GetOpponentGoalLineSign(PendingGoalReplayScoringTeam);

    if (!InstantReplayManager->StartEventReplay(
        ESoccerInstantReplayPlaybackReason::Goal,
        RequestedSeconds,
        ScoredGoalLineSign
    ))
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[InstantReplay] Goal replay could not start; normal goal flow continues.")
        );
    }
}


void ASoccerMatchManager::FindSoccerBall()
{
	SoccerBall = nullptr;

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return;
	}

	for (TActorIterator<ASoccerBall> It(World); It; ++It)
	{
		SoccerBall = *It;

		if (IsValid(SoccerBall))
		{
			PreviousBallBoundarySampleLocation =
				SoccerBall->GetActorLocation();
			bBallBoundarySampleInitialized = true;
		}

		return;
	}
}

void ASoccerMatchManager::DetectPossession()
{
	PossessionTeam = ESoccerPossessionTeam::None;
	PossessingCharacter = nullptr;

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return;
	}

	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		ASoccerCharacterBase* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		// La bandera base alimenta al AnimBlueprint y puede quedar con el valor
		// del frame anterior. Para la logica del partido usamos el control efectivo
		// de cada tipo de personaje, incluso durante una accion fisica antes del impacto.
		bool bCandidateReallyPossessesBall =
			Candidate->GetSoccerIsPossessingBall();

		if (const ASoccerAICharacter* CandidateAI =
			Cast<ASoccerAICharacter>(Candidate))
		{
			bCandidateReallyPossessesBall =
				CandidateAI->IsAIPossessingBall();
		}
		else if (const AThirdPersonCppCharacter* CandidateHuman =
			Cast<AThirdPersonCppCharacter>(Candidate))
		{
			bCandidateReallyPossessesBall =
				CandidateHuman->HasHumanLogicalBallControl();
		}

		if (!bCandidateReallyPossessesBall)
		{
			continue;
		}

		PossessingCharacter = Candidate;
		PossessionTeam = ConvertTeamToPossessionTeam(Candidate->GetTeam());
        TrackControlledPossession5H(Candidate);

		return;
	}
}

void ASoccerMatchManager::AssignFreeBallRoles()
{
	ClearExplicitIndividualMarkingAssignmentsForTeam(
		ESoccerTeam::PlayerTeam
	);
	ClearExplicitIndividualMarkingAssignmentsForTeam(
		ESoccerTeam::OpponentTeam
	);

	FindClosestTwoAICharactersToBall(
		ESoccerTeam::PlayerTeam,
		PlayerTeamPressureAI,
		PlayerTeamSupportAI
	);

	if (ShouldAIYieldBallRecoveryToHuman(
		ESoccerTeam::PlayerTeam,
		PlayerTeamPressureAI
	))
	{
		PlayerTeamPressureAI = nullptr;
	}

	FindClosestTwoAICharactersToBall(
		ESoccerTeam::OpponentTeam,
		OpponentTeamPressureAI,
		OpponentTeamSupportAI
	);

	if (ShouldAIYieldBallRecoveryToHuman(
		ESoccerTeam::OpponentTeam,
		OpponentTeamPressureAI
	))
	{
		OpponentTeamPressureAI = nullptr;
	}
}

void ASoccerMatchManager::AssignAttackDefenseRoles()
{
	if (!HasActiveAttack())
	{
		AssignFreeBallRoles();
		return;
	}

	UpdateCollectiveTacticalTransitionTracking();

	ESoccerTeam AttackingTeam =
		GetCurrentAttackingTeam();

	ESoccerTeam DefendingTeam =
		GetCurrentDefendingTeam();

	ESoccerTeam EmergencyDefendingTeam = DefendingTeam;
	const bool bDangerousLooseBallEmergency =
		TryGetDangerousLooseBallEmergencyDefendingTeam(
			EmergencyDefendingTeam
		);

	if (bDangerousLooseBallEmergency)
	{
		DefendingTeam = EmergencyDefendingTeam;
		AttackingTeam = GetOppositeTeam(EmergencyDefendingTeam);
	}

	// Explicit man marking only belongs to the side currently defending.
	ClearExplicitIndividualMarkingAssignmentsForTeam(AttackingTeam);

	const bool bAttackingTeamHasCurrentPossession =
		PossessionTeam != ESoccerPossessionTeam::None &&
		DoesTeamHavePossession(AttackingTeam);

	ASoccerAICharacter* AttackingRecoveryAI = nullptr;
	ASoccerAICharacter* UnusedSecondClosestAttacker = nullptr;

	if (!bAttackingTeamHasCurrentPossession)
	{
		const bool bPassIntentControlsRecovery =
			HasOpenPlayPassIntentForTeam(AttackingTeam);

		if (bPassIntentControlsRecovery)
		{
			// Si el receptor es un bot, solo ese bot ataca el pase. Si es el
			// humano, ningun bot del equipo compite con el durante el trayecto.
			ASoccerAICharacter* IntendedReceiverAI =
				Cast<ASoccerAICharacter>(OpenPlayIntendedReceiver);

			if (
				IsValid(IntendedReceiverAI) &&
				IntendedReceiverAI->GetTeam() == AttackingTeam &&
				IntendedReceiverAI->GetPlayerRole() !=
					ESoccerPlayerRole::Goalkeeper &&
				CanCharacterTouchBallNow(IntendedReceiverAI)
				)
			{
				AttackingRecoveryAI = IntendedReceiverAI;
			}
		}
		else
		{
			FindClosestTwoAICharactersToBall(
				AttackingTeam,
				AttackingRecoveryAI,
				UnusedSecondClosestAttacker
			);
		}
	}

	if (ShouldAIYieldBallRecoveryToHuman(
		AttackingTeam,
		AttackingRecoveryAI
	))
	{
		AttackingRecoveryAI = nullptr;
	}

	TArray<const ASoccerAICharacter*> ExcludedAttackers;

	if (AttackingRecoveryAI != nullptr)
	{
		ExcludedAttackers.Add(AttackingRecoveryAI);
	}

    const bool bSupportIC2 = ShouldUseCollectiveSupportRolesIC2(AttackingTeam) && !bDangerousLooseBallEmergency;
    if (bSupportIC2)
    {
        if (ASoccerAICharacter* Compensation = FindBestAttackCompensationAI(AttackingTeam))
        {
            ExcludedAttackers.AddUnique(Compensation);
        }
    }

    const ASoccerAICharacter* PreviousPrimaryIC2 = AttackingTeam == ESoccerTeam::PlayerTeam
        ? PlayerTeamSupportAI : OpponentTeamSupportAI;
    const ASoccerAICharacter* PreviousSecondaryIC2 = AttackingTeam == ESoccerTeam::PlayerTeam
        ? PlayerTeamCoverAI : OpponentTeamCoverAI;

	ASoccerAICharacter* AttackingSupportAI =
		FindBestAttackingSupportAI(
			AttackingTeam,
			ExcludedAttackers
		);

	if (AttackingSupportAI != nullptr)
	{
		ExcludedAttackers.Add(AttackingSupportAI);
	}

	ASoccerAICharacter* AttackingSecondaryAI =
		FindBestAttackingSecondaryAI(
			AttackingTeam,
			ExcludedAttackers,
			AttackingSupportAI
		);

    if (bSupportIC2 && bLogCollectiveAI2 &&
        (PreviousPrimaryIC2 != AttackingSupportAI || PreviousSecondaryIC2 != AttackingSecondaryAI))
    {
        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI2] ROLES team=%d primary=%s secondary=%s recovery=%s"),
            static_cast<int32>(AttackingTeam), *GetNameSafe(AttackingSupportAI),
            *GetNameSafe(AttackingSecondaryAI), *GetNameSafe(AttackingRecoveryAI));
    }

	if (AttackingTeam == ESoccerTeam::PlayerTeam)
	{
		PlayerTeamPressureAI =
			bAttackingTeamHasCurrentPossession
			? nullptr
			: AttackingRecoveryAI;

		PlayerTeamSupportAI = AttackingSupportAI;
		PlayerTeamCoverAI = AttackingSecondaryAI;
	}
	else
	{
		OpponentTeamPressureAI =
			bAttackingTeamHasCurrentPossession
			? nullptr
			: AttackingRecoveryAI;

		OpponentTeamSupportAI = AttackingSupportAI;
		OpponentTeamCoverAI = AttackingSecondaryAI;
	}

	ASoccerAICharacter* DefendingPressure = nullptr;
	ASoccerAICharacter* DefendingGoalLane = nullptr;
	ASoccerAICharacter* DefendingCoverCenter = nullptr;
	ASoccerAICharacter* DefendingMarker = nullptr;
	ASoccerCharacterBase* DangerousReceiver = nullptr;

	if (bDangerousLooseBallEmergency)
	{
		ASoccerAICharacter* UnusedSecondEmergencyDefender = nullptr;
		FindClosestTwoAICharactersToBall(
			DefendingTeam,
			DefendingPressure,
			UnusedSecondEmergencyDefender
		);
	}
	else
	{
		DefendingPressure =
			FindBestDefensivePressureAI(DefendingTeam);
	}

	if (ShouldAIYieldBallRecoveryToHuman(
		DefendingTeam,
		DefendingPressure
	))
	{
		DefendingPressure = nullptr;
	}

	TArray<const ASoccerAICharacter*> ExcludedDefenders;

	if (DefendingPressure != nullptr)
	{
		ExcludedDefenders.Add(DefendingPressure);
	}

    const bool bJointCoverIC5 = !bDangerousLooseBallEmergency &&
        TryAssignCollectiveDefensiveCoverIC5(DefendingTeam, DefendingPressure, DefendingGoalLane, DefendingCoverCenter);
    if (!bJointCoverIC5)
    {
        DefendingGoalLane = FindBestDefensiveGoalLaneAI(DefendingTeam, ExcludedDefenders, DefendingPressure);
    }
    if (DefendingGoalLane != nullptr)
    {
        ExcludedDefenders.Add(DefendingGoalLane);
    }
    if (!bJointCoverIC5)
    {
        DefendingCoverCenter = FindBestDefensiveCoverCenterAI(DefendingTeam, ExcludedDefenders);
    }

	if (DefendingCoverCenter != nullptr)
	{
		ExcludedDefenders.Add(DefendingCoverCenter);
	}

	// Stage 8: pressure, goal-lane protection and central cover are reserved
	// before man-marking requests. The remaining explicit requests are then
	// coordinated one-to-one so two players do not chase the same receiver.
	RebuildExplicitIndividualMarkingAssignmentsForTeam(
		DefendingTeam,
		ExcludedDefenders,
        bJointCoverIC5 && IsValid(DefendingGoalLane) && IsValid(DefendingCoverCenter) &&
        !IsCharacterInVisualSubstitution(DefendingGoalLane) && !IsCharacterInVisualSubstitution(DefendingCoverCenter)
	);

	TArray<const ASoccerCharacterBase*> ExplicitlyMarkedReceivers;
	const TMap<ASoccerAICharacter*, ASoccerCharacterBase*>& ExplicitMarks =
		GetExplicitIndividualMarkingAssignmentsForTeamInternal(DefendingTeam);

	for (
		const TPair<ASoccerAICharacter*, ASoccerCharacterBase*>& ExplicitMark :
		ExplicitMarks
		)
	{
		if (IsValid(ExplicitMark.Key))
		{
			ExcludedDefenders.AddUnique(ExplicitMark.Key);
		}

		if (IsValid(ExplicitMark.Value))
		{
			ExplicitlyMarkedReceivers.AddUnique(ExplicitMark.Value);
		}
	}

	const TMap<ASoccerAICharacter*, ASoccerCharacterBase*>& CollectiveMarks =
		GetCollectiveManMarkingAssignmentsForTeamInternal(DefendingTeam);

	for (
		const TPair<ASoccerAICharacter*, ASoccerCharacterBase*>& CollectiveMark :
		CollectiveMarks
		)
	{
		if (IsValid(CollectiveMark.Key))
		{
			ExcludedDefenders.AddUnique(CollectiveMark.Key);
		}

		if (IsValid(CollectiveMark.Value))
		{
			ExplicitlyMarkedReceivers.AddUnique(CollectiveMark.Value);
		}
	}

	DangerousReceiver =
		FindMostDangerousAttackingReceiver(
			DefendingTeam,
			ExplicitlyMarkedReceivers
		);

	DefendingMarker =
		FindBestDefensiveMarkerAI(
			DefendingTeam,
			DangerousReceiver,
			ExcludedDefenders
		);

	if (DefendingTeam == ESoccerTeam::PlayerTeam)
	{
		PlayerTeamPressureAI = DefendingPressure;
		PlayerTeamSupportAI = DefendingGoalLane;
		PlayerTeamCoverAI = DefendingCoverCenter;
		PlayerTeamDefensiveMarkerAI = DefendingMarker;
		PlayerTeamDefensiveMarkedReceiver = DangerousReceiver;
	}
	else
	{
		OpponentTeamPressureAI = DefendingPressure;
		OpponentTeamSupportAI = DefendingGoalLane;
		OpponentTeamCoverAI = DefendingCoverCenter;
		OpponentTeamDefensiveMarkerAI = DefendingMarker;
		OpponentTeamDefensiveMarkedReceiver = DangerousReceiver;
	}
}

ASoccerAICharacter* ASoccerMatchManager::FindActiveAIAutoPassRecoveryCharacterForTeam(
	ESoccerTeam Team
) const
{
	if (!IsValid(SoccerBall))
	{
		return nullptr;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	ASoccerAICharacter* BestCharacter = nullptr;
	float BestAutoPassAge = TNumericLimits<float>::Max();

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		if (Candidate->GetTeam() != Team)
		{
			continue;
		}

		if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
		{
			continue;
		}

		if (
			!Candidate->IsAIAutoPassActive() ||
			Candidate->GetAIAutoPassBall() != SoccerBall
			)
		{
			continue;
		}

		// TryRegisterAIKickTouchForRules registra al autor antes de ejecutar
		// el autopase. Si otro jugador toca despues, la reserva deja de ser
		// valida aunque el Character aun no haya limpiado su estado local.
		if (
			IsValid(LastTouchCharacter) &&
			LastTouchCharacter != Candidate
			)
		{
			continue;
		}

		if (!CanCharacterTouchBallNow(Candidate))
		{
			continue;
		}

		const float AutoPassAge =
			FMath::Max(0.0f, Candidate->GetTimeSinceAIAutoPassStarted());

		if (AutoPassAge < BestAutoPassAge)
		{
			BestAutoPassAge = AutoPassAge;
			BestCharacter = Candidate;
		}
	}

	return BestCharacter;
}

float ASoccerMatchManager::GetBallRecoveryRankingTime(
	const ASoccerCharacterBase* Candidate
) const
{
	if (!IsValid(Candidate) || !IsValid(SoccerBall))
	{
		return TNumericLimits<float>::Max();
	}

	FSoccerBallInterceptionResult InterceptionResult;

	if (Candidate->FindBestBallInterception(
		SoccerBall,
		InterceptionResult
	))
	{
		if (InterceptionResult.bCanArriveInTime)
		{
			return FMath::Max(
				InterceptionResult.BallArrivalTime,
				InterceptionResult.PlayerArrivalTime
			);
		}

		return
			FreeBallUnreachableCandidatePenalty +
			InterceptionResult.PlayerArrivalTime +
			FMath::Max(
				0.0f,
				-InterceptionResult.ArrivalTimeMargin
			);
	}

	return
		FreeBallNoPredictionCandidatePenalty +
		Candidate->EstimateArrivalTimeToLocation(
			SoccerBall->GetActorLocation()
		);
}

bool ASoccerMatchManager::ShouldAIYieldBallRecoveryToHuman(
	ESoccerTeam Team,
	const ASoccerAICharacter* CandidateAI
) const
{
	if (
		!bEnableHumanBallClaimPriority ||
		MatchPlayState != ESoccerMatchPlayState::Playing ||
		IsRestartContextActive() ||
		!IsValid(SoccerBall) ||
		!IsValid(CandidateAI) ||
		CandidateAI->GetTeam() != Team
		)
	{
		return false;
	}

	AThirdPersonCppCharacter* HumanCharacter =
		FindHumanCharacterForTeam(Team);

	if (
		!IsValid(HumanCharacter) ||
		!HumanCharacter->HasActiveHumanBallClaim() ||
		!CanCharacterTouchBallNow(HumanCharacter)
		)
	{
		return false;
	}

	// Close to the team's own goal, defensive safety deliberately wins over
	// the anti-crowding preference. The existing emergency depth is the single
	// source of truth for this exception.
	if (
		bAllowAIHumanClaimDefensiveEmergencyHelp &&
		IsImmediateDefensiveDangerForTeam(Team)
		)
	{
		return false;
	}

	// Preserve the existing reservation for the author of an AI auto-pass. It
	// is an intentional continuation of possession, not a generic teammate
	// joining a loose-ball race.
	if (
		FindActiveAIAutoPassRecoveryCharacterForTeam(Team) ==
			CandidateAI
		)
	{
		return false;
	}

	const float HumanRankingTime =
		GetBallRecoveryRankingTime(HumanCharacter);

	const float AIRankingTime =
		GetBallRecoveryRankingTime(CandidateAI);

	const float InvalidRankingThreshold =
		TNumericLimits<float>::Max() * 0.5f;

	if (
		!FMath::IsFinite(HumanRankingTime) ||
		HumanRankingTime >= InvalidRankingThreshold
		)
	{
		// If the human has no usable route/prediction, do not suppress the bot.
		return false;
	}

	if (
		!FMath::IsFinite(AIRankingTime) ||
		AIRankingTime >= InvalidRankingThreshold
		)
	{
		return true;
	}

	const float AIInterceptionAdvantage =
		HumanRankingTime - AIRankingTime;

	return AIInterceptionAdvantage < FMath::Max(
		0.0f,
		HumanBallClaimAIRequiredTimeAdvantage
	);
}

void ASoccerMatchManager::FindClosestTwoAICharactersToBall(
	ESoccerTeam Team,
	ASoccerAICharacter*& OutClosest,
	ASoccerAICharacter*& OutSecondClosest
)
{
	OutClosest = nullptr;
	OutSecondClosest = nullptr;

	if (!IsValid(SoccerBall))
	{
		return;
	}

	// Un autopase ya es una decision de recuperacion tomada por su autor.
	// Mientras siga siendo el ultimo jugador que toco esa misma pelota, no
	// hacemos competir a un companero mediante el ranking generico de pelota
	// libre. El segundo recuperador queda vacio deliberadamente.
	if (ASoccerAICharacter* AutoPassRecoveryCharacter =
		FindActiveAIAutoPassRecoveryCharacterForTeam(Team))
	{
		OutClosest = AutoPassRecoveryCharacter;
		return;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return;
	}

	struct FRecoveryCandidate
	{
		ASoccerAICharacter* Character = nullptr;
		float RankingTime = TNumericLimits<float>::Max();
	};

	TArray<FRecoveryCandidate> Candidates;

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		if (Candidate->GetTeam() != Team)
		{
			continue;
		}

		if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
		{
			continue;
		}

		if (!CanCharacterTouchBallNow(Candidate))
		{
			continue;
		}

		const float RankingTime =
			GetBallRecoveryRankingTime(Candidate);

		if (!FMath::IsFinite(RankingTime))
		{
			continue;
		}

		FRecoveryCandidate Entry;
		Entry.Character = Candidate;
		Entry.RankingTime = RankingTime;
		Candidates.Add(Entry);
	}

	Candidates.Sort(
		[](const FRecoveryCandidate& A, const FRecoveryCandidate& B)
		{
			return A.RankingTime < B.RankingTime;
		}
	);

	if (Candidates.Num() <= 0)
	{
		return;
	}

	ASoccerAICharacter* PreviousChaser =
		Team == ESoccerTeam::PlayerTeam
		? LastPlayerTeamFreeBallChaser
		: LastOpponentTeamFreeBallChaser;

	int32 SelectedIndex = 0;

	if (IsValid(PreviousChaser))
	{
		for (int32 Index = 0; Index < Candidates.Num(); ++Index)
		{
			if (Candidates[Index].Character != PreviousChaser)
			{
				continue;
			}

			const float ChallengerAdvantage =
				Candidates[Index].RankingTime -
				Candidates[0].RankingTime;

			const float PreviousChaserDistanceToBall =
				FVector::Dist2D(
					PreviousChaser->GetActorLocation(),
					SoccerBall->GetActorLocation()
				);

			const bool bPreviousChaserCommittedAtCloseRange =
				PreviousChaserDistanceToBall <=
				FMath::Max(0.0f, FreeBallChaserCommitDistance);

			if (
				bPreviousChaserCommittedAtCloseRange ||
				ChallengerAdvantage <=
				FreeBallChaserSwitchRequiredTimeAdvantage
				)
			{
				SelectedIndex = Index;
			}

			break;
		}
	}

	OutClosest = Candidates[SelectedIndex].Character;

	for (int32 Index = 0; Index < Candidates.Num(); ++Index)
	{
		if (Index == SelectedIndex)
		{
			continue;
		}

		OutSecondClosest = Candidates[Index].Character;
		break;
	}

	if (Team == ESoccerTeam::PlayerTeam)
	{
		LastPlayerTeamFreeBallChaser = OutClosest;
	}
	else
	{
		LastOpponentTeamFreeBallChaser = OutClosest;
	}
}

ESoccerPossessionTeam ASoccerMatchManager::ConvertTeamToPossessionTeam(
	ESoccerTeam Team
) const
{
	if (Team == ESoccerTeam::PlayerTeam)
	{
		return ESoccerPossessionTeam::PlayerTeam;
	}

	return ESoccerPossessionTeam::OpponentTeam;
}

bool ASoccerMatchManager::DoesTeamHavePossession(ESoccerTeam Team) const
{
	return ConvertTeamToPossessionTeam(Team) == PossessionTeam;
}

void ASoccerMatchManager::ClearAttackState()
{
	ClearOpenPlayPassIntent();
	ClearFreeBallChaserMemory();

	bHasLastTouchTeam = false;
	LastTouchCharacter = nullptr;
	LastTouchLocation = FVector::ZeroVector;
	bHasPassiveDeflectionTacticalAttackTeam = false;
	ClearAttackRunRelease();
	ClearPendingOffsideSnapshot();

	// A restart is not a turnover. Reset collective transition history so the
	// first controlled possession after kickoff/throw/free kick establishes a
	// fresh baseline instead of triggering a false counter/regroup window.
	bHasCollectiveLastControlledPossessionTeam = false;
	PlayerTeamLastCollectivePossessionGainTime = -1000.0f;
	OpponentTeamLastCollectivePossessionGainTime = -1000.0f;
	PlayerTeamLastCollectivePossessionLossTime = -1000.0f;
	OpponentTeamLastCollectivePossessionLossTime = -1000.0f;
}

void ASoccerMatchManager::ClearFreeBallChaserMemory()
{
	LastPlayerTeamFreeBallChaser = nullptr;
	LastOpponentTeamFreeBallChaser = nullptr;
}

void ASoccerMatchManager::UpdateActiveRestartRestrictionSystem(
	float DeltaTime
)
{
	UpdateActiveRestartHumanRestrictionIndicator();
	UpdateActiveRestartIllegalBotRecovery(DeltaTime);
}

ESoccerRestartRestrictionShape
ASoccerMatchManager::GetActiveRestartRestrictionShape() const
{
	if (!IsRestartContextActive())
	{
		return ESoccerRestartRestrictionShape::None;
	}

	switch (ActiveRestartType)
	{
	case ESoccerRestartType::OffsideFreeKick:
	case ESoccerRestartType::DirectFreeKick:
	case ESoccerRestartType::ThrowIn:
	case ESoccerRestartType::CornerKick:
		return ESoccerRestartRestrictionShape::Circle;

	case ESoccerRestartType::GoalKick:
		return ESoccerRestartRestrictionShape::PenaltyArea;

	case ESoccerRestartType::PenaltyKick:
		return ESoccerRestartRestrictionShape::None;

	case ESoccerRestartType::Kickoff:
	case ESoccerRestartType::None:
	default:
		return ESoccerRestartRestrictionShape::None;
	}
}

FVector ASoccerMatchManager::GetActiveRestartRestrictionCenter() const
{
	switch (ActiveRestartType)
	{
	case ESoccerRestartType::OffsideFreeKick:
	case ESoccerRestartType::DirectFreeKick:
		return FreeKickRestart.GetRestartLocation();

	case ESoccerRestartType::ThrowIn:
		return ThrowInLocation;

	case ESoccerRestartType::CornerKick:
		return GoalLineRestart.BallLocation;

	case ESoccerRestartType::GoalKick:
		return GetOwnGoalReferenceLocation(GoalLineRestart.DefendingTeam);

	case ESoccerRestartType::Kickoff:
	case ESoccerRestartType::None:
	default:
		return ActiveRestartLocation;
	}
}

float ASoccerMatchManager::GetActiveRestartRestrictionRadius() const
{
	switch (ActiveRestartType)
	{
	case ESoccerRestartType::OffsideFreeKick:
	case ESoccerRestartType::DirectFreeKick:
		return FMath::Max(0.0f, OffsideRestartOpponentRequiredDistance);

	case ESoccerRestartType::ThrowIn:
		return FMath::Max(0.0f, ThrowInOpponentRequiredDistance);

	case ESoccerRestartType::CornerKick:
		return FMath::Max(0.0f, CornerKickOpponentRequiredDistance);

	case ESoccerRestartType::GoalKick:
	case ESoccerRestartType::Kickoff:
	case ESoccerRestartType::None:
	default:
		return 0.0f;
	}
}

bool ASoccerMatchManager::IsLocationIllegalForActiveRestart(
	const FVector& Location,
	ESoccerTeam CharacterTeam
) const
{
	if (!IsRestartContextActive() || CharacterTeam == ActiveRestartTeam)
	{
		return false;
	}

	const ESoccerRestartRestrictionShape RestrictionShape =
		GetActiveRestartRestrictionShape();

	if (RestrictionShape == ESoccerRestartRestrictionShape::Circle)
	{
		return FVector::Dist2D(
			Location,
			GetActiveRestartRestrictionCenter()
		) < GetActiveRestartRestrictionRadius();
	}

	if (RestrictionShape == ESoccerRestartRestrictionShape::PenaltyArea)
	{
		return IsLocationInsidePenaltyAreaForTeam(
			Location,
			GoalLineRestart.DefendingTeam
		);
	}

	return false;
}

bool ASoccerMatchManager::IsCharacterIllegalForActiveRestart(
	const ASoccerCharacterBase* Character
) const
{
	return
		IsValid(Character) &&
		IsLocationIllegalForActiveRestart(
			Character->GetActorLocation(),
			Character->GetTeam()
		);
}

bool ASoccerMatchManager::AreActiveRestartOpponentsLegal() const
{
	if (GetActiveRestartRestrictionShape() ==
		ESoccerRestartRestrictionShape::None)
	{
		return true;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		const ASoccerCharacterBase* Candidate = *It;

		if (IsCharacterIllegalForActiveRestart(Candidate))
		{
			return false;
		}
	}

	return true;
}

FVector ASoccerMatchManager::BuildCircularRestartOpponentMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter,
	const FVector& DesiredTacticalLocation,
	const FVector& RestrictionCenter,
	float RequiredDistance,
	float ExtraDistance
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return FVector::ZeroVector;
	}

	FVector ProjectedTacticalLocation = ProjectLocationToNavigation(
		DesiredTacticalLocation,
		SoccerAICharacter
	);

	const FVector CurrentLocation = SoccerAICharacter->GetActorLocation();

	if (ProjectedTacticalLocation.IsNearlyZero())
	{
		ProjectedTacticalLocation = CurrentLocation;
	}
	const float SafeRequiredDistance = FMath::Max(0.0f, RequiredDistance);
	const float SafeTargetDistance =
		SafeRequiredDistance + FMath::Max(20.0f, ExtraDistance);

	const bool bCurrentLocationIllegal =
		FVector::Dist2D(CurrentLocation, RestrictionCenter) <
		SafeRequiredDistance;

	const bool bDesiredLocationIllegal =
		FVector::Dist2D(ProjectedTacticalLocation, RestrictionCenter) <
		SafeRequiredDistance;

	if (!bCurrentLocationIllegal && !bDesiredLocationIllegal)
	{
		return ProjectedTacticalLocation;
	}

	const FVector ReferenceLocation =
		bCurrentLocationIllegal ? CurrentLocation : ProjectedTacticalLocation;

	FVector BaseAwayDirection = ReferenceLocation - RestrictionCenter;
	BaseAwayDirection.Z = 0.0f;

	if (BaseAwayDirection.IsNearlyZero())
	{
		BaseAwayDirection =
			GetOwnGoalReferenceLocation(SoccerAICharacter->GetTeam()) -
			RestrictionCenter;
		BaseAwayDirection.Z = 0.0f;
	}

	if (!BaseAwayDirection.Normalize())
	{
		BaseAwayDirection =
			-GetFieldAttackDirectionForTeam(SoccerAICharacter->GetTeam());
		BaseAwayDirection.Z = 0.0f;
		BaseAwayDirection.Normalize();
	}

	auto DistancePointToSegment2D = [](
		const FVector& Point,
		const FVector& SegmentStart,
		const FVector& SegmentEnd
	)
	{
		FVector Segment = SegmentEnd - SegmentStart;
		Segment.Z = 0.0f;

		FVector ToPoint = Point - SegmentStart;
		ToPoint.Z = 0.0f;

		const float SegmentSizeSquared = Segment.SizeSquared();

		if (SegmentSizeSquared <= KINDA_SMALL_NUMBER)
		{
			return ToPoint.Size();
		}

		const float Alpha = FMath::Clamp(
			FVector::DotProduct(ToPoint, Segment) / SegmentSizeSquared,
			0.0f,
			1.0f
		);

		return FVector::Dist2D(
			Point,
			SegmentStart + Segment * Alpha
		);
	};

	const float AngleStep = FMath::Clamp(
		RestartRestrictionEscapeAngleStepDegrees,
		5.0f,
		80.0f
	);

	const float CandidateAngles[] =
	{
		0.0f,
		AngleStep,
		-AngleStep,
		AngleStep * 2.0f,
		-AngleStep * 2.0f,
		AngleStep * 3.0f,
		-AngleStep * 3.0f,
		AngleStep * 4.0f,
		-AngleStep * 4.0f,
		180.0f
	};

	const float SafeFieldInset = FMath::Clamp(
		FMath::Max(0.0f, RestartRestrictionFieldInset),
		0.0f,
		FMath::Min(
			SoccerFieldDimensions::HalfPitchLengthCm - 1.0f,
			SoccerFieldDimensions::HalfPitchWidthCm - 1.0f
		)
	);

	auto ClampRestartCandidateInsideField =
		[this, SafeFieldInset, &CurrentLocation](FVector CandidateLocation)
	{
		if (IsValid(SoccerField))
		{
			CandidateLocation = SoccerField->ClampWorldLocationInsidePitch(
				CandidateLocation,
				SafeFieldInset
			);
		}
		else
		{
			CandidateLocation = SoccerFieldDimensions::ClampLocationInsidePitch(
				CandidateLocation,
				SafeFieldInset
			);
		}
		CandidateLocation.Z = CurrentLocation.Z;
		return CandidateLocation;
	};

	FVector BestMoveLocation = ClampRestartCandidateInsideField(
		RestrictionCenter + BaseAwayDirection * SafeTargetDistance
	);

	float BestScore = -TNumericLimits<float>::Max();
	UWorld* World = GetWorld();

	for (const float CandidateAngle : CandidateAngles)
	{
		FVector CandidateDirection = BaseAwayDirection.RotateAngleAxis(
			CandidateAngle,
			FVector::UpVector
		);
		CandidateDirection.Z = 0.0f;

		if (!CandidateDirection.Normalize())
		{
			continue;
		}

		FVector CandidateLocation =
			RestrictionCenter + CandidateDirection * SafeTargetDistance;

		CandidateLocation =
			ClampRestartCandidateInsideField(CandidateLocation);

		CandidateLocation = ProjectLocationToNavigation(
			CandidateLocation,
			SoccerAICharacter
		);

		CandidateLocation =
			ClampRestartCandidateInsideField(CandidateLocation);

		if (FVector::Dist2D(CandidateLocation, RestrictionCenter) <
			SafeRequiredDistance + 10.0f)
		{
			continue;
		}

		float CandidateScore =
			-FMath::Abs(CandidateAngle) * 1.5f -
			FVector::Dist2D(CurrentLocation, CandidateLocation) * 0.02f;

		if (World != nullptr)
		{
			for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
			{
				const ASoccerCharacterBase* OtherCharacter = *It;

				if (!IsValid(OtherCharacter) ||
					OtherCharacter == SoccerAICharacter)
				{
					continue;
				}

				const float CorridorClearance = DistancePointToSegment2D(
					OtherCharacter->GetActorLocation(),
					CurrentLocation,
					CandidateLocation
				);

				const float ClearanceShortage = FMath::Max(
					0.0f,
					RestartRestrictionEscapeBodyClearance -
					CorridorClearance
				);

				CandidateScore -= ClearanceShortage * 8.0f;
			}
		}

		if (CandidateScore > BestScore)
		{
			BestScore = CandidateScore;
			BestMoveLocation = CandidateLocation;
		}
	}

	if (BestScore <= -TNumericLimits<float>::Max() * 0.5f)
	{
		for (int32 AngleIndex = 0; AngleIndex < 16; ++AngleIndex)
		{
			const float CandidateAngle =
				static_cast<float>(AngleIndex) * 22.5f;

			FVector CandidateDirection = BaseAwayDirection.RotateAngleAxis(
				CandidateAngle,
				FVector::UpVector
			);
			CandidateDirection.Z = 0.0f;

			if (!CandidateDirection.Normalize())
			{
				continue;
			}

			FVector CandidateLocation =
				RestrictionCenter +
				CandidateDirection * SafeTargetDistance;

			CandidateLocation =
				ClampRestartCandidateInsideField(CandidateLocation);

			CandidateLocation = ProjectLocationToNavigation(
				CandidateLocation,
				SoccerAICharacter
			);

			CandidateLocation =
				ClampRestartCandidateInsideField(CandidateLocation);

			if (
				FVector::Dist2D(CandidateLocation, RestrictionCenter) >=
					SafeRequiredDistance + 10.0f
			)
			{
				BestMoveLocation = CandidateLocation;
				break;
			}
		}
	}

	return BestMoveLocation;
}

FVector ASoccerMatchManager::BuildPenaltyAreaRestartOpponentMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter,
	const FVector& DesiredTacticalLocation
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return FVector::ZeroVector;
	}

	FVector ProjectedTacticalLocation = ProjectLocationToNavigation(
		DesiredTacticalLocation,
		SoccerAICharacter
	);

	const FVector CurrentLocation = SoccerAICharacter->GetActorLocation();

	if (ProjectedTacticalLocation.IsNearlyZero())
	{
		ProjectedTacticalLocation = CurrentLocation;
	}

	const FVector OwnGoal =
		GetOwnGoalReferenceLocation(GoalLineRestart.DefendingTeam);
	const FVector InwardDirection =
		GetFieldAttackDirectionForTeam(GoalLineRestart.DefendingTeam);

	FVector LateralDirection =
		FVector::CrossProduct(FVector::UpVector, InwardDirection);
	LateralDirection.Z = 0.0f;

	if (!LateralDirection.Normalize())
	{
		LateralDirection = FVector::RightVector;
	}

	const float ExtraDistance =
		FMath::Max(20.0f, GoalKickOpponentPenaltyAreaExtraDistance);
	const float PenaltyDepth = SoccerFieldDimensions::PenaltyAreaDepthCm;
	const float PenaltyHalfWidth =
		SoccerFieldDimensions::PenaltyAreaHalfWidthCm;

	auto GetPenaltyCoordinates = [&](
		const FVector& Location,
		float& OutDepth,
		float& OutLateral
	)
	{
		FVector FromGoal = Location - OwnGoal;
		FromGoal.Z = 0.0f;

		OutDepth = FVector::DotProduct(
			FromGoal,
			InwardDirection
		);
		OutLateral = FVector::DotProduct(
			FromGoal,
			LateralDirection
		);
	};

	auto SegmentIntersectsSafePenaltyArea = [&](
		const FVector& SegmentStart,
		const FVector& SegmentEnd
	)
	{
		float StartDepth = 0.0f;
		float StartLateral = 0.0f;
		float EndDepth = 0.0f;
		float EndLateral = 0.0f;

		GetPenaltyCoordinates(
			SegmentStart,
			StartDepth,
			StartLateral
		);
		GetPenaltyCoordinates(
			SegmentEnd,
			EndDepth,
			EndLateral
		);

		float EnterAlpha = 0.0f;
		float ExitAlpha = 1.0f;

		auto ClipAxis = [&](
			float StartValue,
			float DeltaValue,
			float MinimumValue,
			float MaximumValue
		)
		{
			if (FMath::Abs(DeltaValue) <= KINDA_SMALL_NUMBER)
			{
				return
					StartValue >= MinimumValue &&
					StartValue <= MaximumValue;
			}

			float AxisEnterAlpha =
				(MinimumValue - StartValue) / DeltaValue;
			float AxisExitAlpha =
				(MaximumValue - StartValue) / DeltaValue;

			if (AxisEnterAlpha > AxisExitAlpha)
			{
				Swap(AxisEnterAlpha, AxisExitAlpha);
			}

			EnterAlpha = FMath::Max(
				EnterAlpha,
				AxisEnterAlpha
			);
			ExitAlpha = FMath::Min(
				ExitAlpha,
				AxisExitAlpha
			);

			return EnterAlpha <= ExitAlpha;
		};

		const float DepthDelta = EndDepth - StartDepth;
		const float LateralDelta = EndLateral - StartLateral;

		if (!ClipAxis(
			StartDepth,
			DepthDelta,
			-25.0f,
			PenaltyDepth + ExtraDistance
		))
		{
			return false;
		}

		return ClipAxis(
			StartLateral,
			LateralDelta,
			-PenaltyHalfWidth - ExtraDistance,
			PenaltyHalfWidth + ExtraDistance
		);
	};

	const bool bCurrentLocationIllegal =
		IsLocationInsidePenaltyAreaForTeam(
			CurrentLocation,
			GoalLineRestart.DefendingTeam
		);
	const bool bDesiredLocationIllegal =
		IsLocationInsidePenaltyAreaForTeam(
			ProjectedTacticalLocation,
			GoalLineRestart.DefendingTeam
		);

	if (!bCurrentLocationIllegal && !bDesiredLocationIllegal)
	{
		if (!SegmentIntersectsSafePenaltyArea(
			CurrentLocation,
			ProjectedTacticalLocation
			))
		{
			return ProjectedTacticalLocation;
		}

		// Los dos extremos pueden ser legales y aun asi el camino mas corto
		// atravesar el area penal. En ese caso se usa como waypoint una de
		// las esquinas exteriores. El bot permanece fuera durante todo el
		// recorrido y deja de alternar entre entrar y volver a salir.
		float CurrentDepth = 0.0f;
		float CurrentLateral = 0.0f;
		float DesiredDepth = 0.0f;
		float DesiredLateral = 0.0f;

		GetPenaltyCoordinates(
			CurrentLocation,
			CurrentDepth,
			CurrentLateral
		);
		GetPenaltyCoordinates(
			ProjectedTacticalLocation,
			DesiredDepth,
			DesiredLateral
		);

		float PreferredLateral = CurrentLateral;

		if (
			FMath::Abs(CurrentLateral) <=
				PenaltyHalfWidth + 5.0f &&
			FMath::Abs(DesiredLateral) >
				PenaltyHalfWidth + 5.0f
			)
		{
			PreferredLateral = DesiredLateral;
		}

		if (FMath::IsNearlyZero(PreferredLateral))
		{
			PreferredLateral =
				FMath::IsNearlyZero(DesiredLateral)
				? 1.0f
				: DesiredLateral;
		}

		const float PreferredSideSign =
			PreferredLateral >= 0.0f ? 1.0f : -1.0f;

		FVector SafeCornerWaypoint =
			OwnGoal +
			InwardDirection * (PenaltyDepth + ExtraDistance) +
			LateralDirection *
			PreferredSideSign *
			(PenaltyHalfWidth + ExtraDistance);
		SafeCornerWaypoint.Z = CurrentLocation.Z;
		SafeCornerWaypoint = ProjectLocationToNavigation(
			SafeCornerWaypoint,
			SoccerAICharacter
		);

		if (
			!SafeCornerWaypoint.IsNearlyZero() &&
			!IsLocationInsidePenaltyAreaForTeam(
				SafeCornerWaypoint,
				GoalLineRestart.DefendingTeam
			)
			)
		{
			return SafeCornerWaypoint;
		}

		// Es preferible conservar la posicion legal actual antes que enviar
		// al bot por una ruta cuyo segmento vuelve a cruzar el area.
		return CurrentLocation;
	}

	const FVector ReferenceLocation =
		bCurrentLocationIllegal ? CurrentLocation : ProjectedTacticalLocation;

	float CurrentDepth = 0.0f;
	float CurrentLateral = 0.0f;
	GetPenaltyCoordinates(
		ReferenceLocation,
		CurrentDepth,
		CurrentLateral
	);

	TArray<FVector> CandidateLocations;
	CandidateLocations.Reserve(3);

	FVector FrontCandidate =
		OwnGoal +
		InwardDirection * (PenaltyDepth + ExtraDistance) +
		LateralDirection * FMath::Clamp(
			CurrentLateral,
			-PenaltyHalfWidth - ExtraDistance,
			PenaltyHalfWidth + ExtraDistance
		);
	FrontCandidate.Z = CurrentLocation.Z;
	CandidateLocations.Add(FrontCandidate);

	const float SideDepth = FMath::Clamp(
		CurrentDepth,
		35.0f,
		PenaltyDepth - 35.0f
	);

	const float PreferredSideSign =
		CurrentLateral >= 0.0f ? 1.0f : -1.0f;
	const float SideSigns[] =
	{
		PreferredSideSign,
		-PreferredSideSign
	};

	for (const float SideSign : SideSigns)
	{
		FVector SideCandidate =
			OwnGoal +
			InwardDirection * SideDepth +
			LateralDirection *
			SideSign * (PenaltyHalfWidth + ExtraDistance);
		SideCandidate.Z = CurrentLocation.Z;
		CandidateLocations.Add(SideCandidate);
	}

	FVector BestLocation = CurrentLocation;
	float BestScore = TNumericLimits<float>::Max();

	for (int32 CandidateIndex = 0;
		CandidateIndex < CandidateLocations.Num();
		++CandidateIndex)
	{
		FVector CandidateLocation =
			ProjectLocationToNavigation(
				CandidateLocations[CandidateIndex],
				SoccerAICharacter
			);

		if (
			CandidateLocation.IsNearlyZero() ||
			IsLocationInsidePenaltyAreaForTeam(
				CandidateLocation,
				GoalLineRestart.DefendingTeam
			)
			)
		{
			continue;
		}

		float CandidateScore = FVector::Dist2D(
			CurrentLocation,
			CandidateLocation
		);

		// La segunda salida lateral es la del lado opuesto del area.
		// Solo debe usarse como ultimo recurso, no por diferencias minimas
		// causadas por proyeccion o redondeo.
		if (CandidateIndex == 2)
		{
			CandidateScore += PenaltyHalfWidth * 2.0f;
		}

		if (CandidateScore < BestScore)
		{
			BestScore = CandidateScore;
			BestLocation = CandidateLocation;
		}
	}

	return BestLocation;
}

FVector ASoccerMatchManager::BuildActiveRestartOpponentLegalLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsValid(SoccerAICharacter) ||
		SoccerAICharacter->GetTeam() == ActiveRestartTeam)
	{
		return FVector::ZeroVector;
	}

	switch (ActiveRestartType)
	{
	case ESoccerRestartType::OffsideFreeKick:
	case ESoccerRestartType::DirectFreeKick:
		return BuildOffsideRestartOpponentMoveLocation(SoccerAICharacter);

	case ESoccerRestartType::ThrowIn:
		return BuildThrowInOpponentMoveLocation(SoccerAICharacter);

	case ESoccerRestartType::CornerKick:
	case ESoccerRestartType::GoalKick:
		return BuildGoalLineRestartOpponentMoveLocation(SoccerAICharacter);

	case ESoccerRestartType::Kickoff:
	case ESoccerRestartType::None:
	default:
		return FVector::ZeroVector;
	}
}

float ASoccerMatchManager::GetActiveRestartRestrictionViolationDepth(
	const FVector& Location
) const
{
	const ESoccerRestartRestrictionShape Shape =
		GetActiveRestartRestrictionShape();

	if (Shape == ESoccerRestartRestrictionShape::Circle)
	{
		return FMath::Max(
			0.0f,
			GetActiveRestartRestrictionRadius() -
			FVector::Dist2D(
				Location,
				GetActiveRestartRestrictionCenter()
			)
		);
	}

	if (Shape == ESoccerRestartRestrictionShape::PenaltyArea)
	{
		if (!IsLocationInsidePenaltyAreaForTeam(
			Location,
			GoalLineRestart.DefendingTeam))
		{
			return 0.0f;
		}

		const FVector OwnGoal =
			GetOwnGoalReferenceLocation(GoalLineRestart.DefendingTeam);
		const FVector InwardDirection =
			GetFieldAttackDirectionForTeam(GoalLineRestart.DefendingTeam);
		FVector LateralDirection =
			FVector::CrossProduct(FVector::UpVector, InwardDirection);
		LateralDirection.Z = 0.0f;

		if (!LateralDirection.Normalize())
		{
			LateralDirection = FVector::RightVector;
		}

		const FVector FromGoal = Location - OwnGoal;
		const float Depth = FVector::DotProduct(
			FromGoal,
			InwardDirection
		);
		const float Lateral = FMath::Abs(
			FVector::DotProduct(FromGoal, LateralDirection)
		);

		const float FrontExitDistance = FMath::Max(
			0.0f,
			SoccerFieldDimensions::PenaltyAreaDepthCm - Depth
		);
		const float SideExitDistance = FMath::Max(
			0.0f,
			SoccerFieldDimensions::PenaltyAreaHalfWidthCm - Lateral
		);

		return FMath::Min(FrontExitDistance, SideExitDistance);
	}

	return 0.0f;
}

bool ASoccerMatchManager::IsActiveRestartHumanIndicatorEnabled() const
{
	switch (ActiveRestartType)
	{
	case ESoccerRestartType::OffsideFreeKick:
	case ESoccerRestartType::DirectFreeKick:
		return bEnableOffsideRestartHumanRadiusIndicator;

	case ESoccerRestartType::ThrowIn:
		return bEnableThrowInHumanRestrictionIndicator;

	case ESoccerRestartType::CornerKick:
		return bEnableCornerKickHumanRestrictionIndicator;

	case ESoccerRestartType::GoalKick:
		return bEnableGoalKickHumanPenaltyAreaIndicator;

	case ESoccerRestartType::Kickoff:
	case ESoccerRestartType::None:
	default:
		return false;
	}
}

bool ASoccerMatchManager::IsHumanOpponentIllegalForActiveRestart() const
{
	if (!IsRestartContextActive())
	{
		return false;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	for (TActorIterator<AThirdPersonCppCharacter> It(World); It; ++It)
	{
		const AThirdPersonCppCharacter* HumanCharacter = *It;

		if (IsCharacterIllegalForActiveRestart(HumanCharacter))
		{
			return true;
		}
	}

	return false;
}

void ASoccerMatchManager::UpdateActiveRestartHumanRestrictionIndicator()
{
	UWorld* World = GetWorld();

	if (World == nullptr ||
		UGameplayStatics::IsGamePaused(World) ||
		!IsActiveRestartHumanIndicatorEnabled() ||
		GetActiveRestartRestrictionShape() ==
			ESoccerRestartRestrictionShape::None ||
		!IsHumanOpponentIllegalForActiveRestart())
	{
		DestroyActiveRestartHumanRestrictionIndicator();
		return;
	}

	if (!IsValid(ActiveRestartHumanRestrictionActor))
	{
		SpawnActiveRestartHumanRestrictionIndicator();
	}
}

void ASoccerMatchManager::SpawnActiveRestartHumanRestrictionIndicator()
{
	DestroyActiveRestartHumanRestrictionIndicator();

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return;
	}

	TSubclassOf<ASoccerRestartRadiusActor> IndicatorClass =
		(ActiveRestartType == ESoccerRestartType::OffsideFreeKick ||
		 ActiveRestartType == ESoccerRestartType::DirectFreeKick) &&
		OffsideRestartHumanRadiusActorClass
		? OffsideRestartHumanRadiusActorClass
		: RestartHumanRestrictionIndicatorActorClass;

	if (!IndicatorClass)
	{
		IndicatorClass = ASoccerRestartRadiusActor::StaticClass();
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ActiveRestartHumanRestrictionActor =
		World->SpawnActor<ASoccerRestartRadiusActor>(
			IndicatorClass,
			FVector::ZeroVector,
			FRotator::ZeroRotator,
			SpawnParameters
		);

	if (!IsValid(ActiveRestartHumanRestrictionActor))
	{
		return;
	}

	const ESoccerRestartRestrictionShape Shape =
		GetActiveRestartRestrictionShape();

	const bool bUseLegacyOffsidePresentation =
		ActiveRestartType == ESoccerRestartType::OffsideFreeKick;
	const float IndicatorCenterZ = bUseLegacyOffsidePresentation
		? OffsideRestartHumanRadiusCircleCenterZ
		: RestartHumanRestrictionIndicatorCenterZ;
	const float IndicatorThickness = bUseLegacyOffsidePresentation
		? OffsideRestartHumanRadiusCircleThickness
		: RestartHumanRestrictionIndicatorThickness;
	const FLinearColor IndicatorColor = bUseLegacyOffsidePresentation
		? OffsideRestartHumanRadiusCircleColor
		: RestartHumanRestrictionIndicatorColor;

	if (Shape == ESoccerRestartRestrictionShape::Circle)
	{
		FVector CircleCenter = GetActiveRestartRestrictionCenter();
		CircleCenter.Z = IndicatorCenterZ;

		ActiveRestartHumanRestrictionActor->ConfigureRadiusCircle(
			CircleCenter,
			GetActiveRestartRestrictionRadius(),
			IndicatorThickness,
			IndicatorColor
		);
		return;
	}

	if (Shape == ESoccerRestartRestrictionShape::PenaltyArea)
	{
		const FVector InwardDirection =
			GetFieldAttackDirectionForTeam(GoalLineRestart.DefendingTeam);
		const float GoalLineSign =
			GetOwnGoalLineSign(GoalLineRestart.DefendingTeam);

		FVector RectangleCenter = IsValid(SoccerField)
			? SoccerField->GetGoalCenterWorldLocation(
				GoalLineSign,
				IndicatorCenterZ + 4.0f
			)
			: FVector(
				SoccerFieldDimensions::GetGoalLineX(GoalLineSign),
				SoccerFieldDimensions::CenterY,
				IndicatorCenterZ + 4.0f
			);

		RectangleCenter +=
			InwardDirection *
			(SoccerFieldDimensions::PenaltyAreaDepthCm * 0.5f);

		ActiveRestartHumanRestrictionActor->ConfigurePenaltyAreaRectangle(
			RectangleCenter,
			InwardDirection,
			SoccerFieldDimensions::PenaltyAreaDepthCm,
			SoccerFieldDimensions::PenaltyAreaHalfWidthCm,
			IndicatorThickness,
			IndicatorColor
		);
	}
}

void ASoccerMatchManager::DestroyActiveRestartHumanRestrictionIndicator()
{
	if (IsValid(ActiveRestartHumanRestrictionActor))
	{
		ActiveRestartHumanRestrictionActor->Destroy();
	}

	ActiveRestartHumanRestrictionActor = nullptr;
}

FVector ASoccerMatchManager::BuildRestartEmergencyRecoveryStep(
	const ASoccerAICharacter* SoccerAICharacter,
	const FVector& LegalTargetLocation,
	float DeltaTime
) const
{
	if (!IsValid(SoccerAICharacter) || DeltaTime <= KINDA_SMALL_NUMBER)
	{
		return IsValid(SoccerAICharacter)
			? SoccerAICharacter->GetActorLocation()
			: FVector::ZeroVector;
	}

	const FVector CurrentLocation = SoccerAICharacter->GetActorLocation();
	FVector DirectDirection = LegalTargetLocation - CurrentLocation;
	DirectDirection.Z = 0.0f;

	if (!DirectDirection.Normalize())
	{
		return CurrentLocation;
	}

	const float StepDistance =
		FMath::Max(1.0f, RestartIllegalBotEmergencySpeed) * DeltaTime;
	const float AngleStep = FMath::Clamp(
		RestartRestrictionEscapeAngleStepDegrees,
		5.0f,
		80.0f
	);
	const float CandidateAngles[] =
	{
		0.0f,
		AngleStep,
		-AngleStep,
		AngleStep * 2.0f,
		-AngleStep * 2.0f
	};

	auto DistancePointToSegment2D = [](
		const FVector& Point,
		const FVector& SegmentStart,
		const FVector& SegmentEnd
	)
	{
		FVector Segment = SegmentEnd - SegmentStart;
		Segment.Z = 0.0f;
		FVector ToPoint = Point - SegmentStart;
		ToPoint.Z = 0.0f;
		const float SegmentSizeSquared = Segment.SizeSquared();

		if (SegmentSizeSquared <= KINDA_SMALL_NUMBER)
		{
			return ToPoint.Size();
		}

		const float Alpha = FMath::Clamp(
			FVector::DotProduct(ToPoint, Segment) / SegmentSizeSquared,
			0.0f,
			1.0f
		);
		return FVector::Dist2D(
			Point,
			SegmentStart + Segment * Alpha
		);
	};

	FVector BestStepLocation = CurrentLocation;
	float BestScore = -TNumericLimits<float>::Max();
	UWorld* World = GetWorld();

	for (const float CandidateAngle : CandidateAngles)
	{
		FVector CandidateDirection = DirectDirection.RotateAngleAxis(
			CandidateAngle,
			FVector::UpVector
		);
		CandidateDirection.Z = 0.0f;

		if (!CandidateDirection.Normalize())
		{
			continue;
		}

		FVector CandidateLocation =
			CurrentLocation + CandidateDirection * StepDistance;
		CandidateLocation.Z = CurrentLocation.Z;
		CandidateLocation = ProjectLocationToNavigation(
			CandidateLocation,
			SoccerAICharacter
		);

		const float ViolationDepth =
			GetActiveRestartRestrictionViolationDepth(CandidateLocation);

		float CandidateScore =
			-ViolationDepth * 1000.0f -
			FVector::Dist2D(CandidateLocation, LegalTargetLocation) -
			FMath::Abs(CandidateAngle) * 0.5f;

		if (ViolationDepth <= KINDA_SMALL_NUMBER)
		{
			CandidateScore += 1000000.0f;
		}

		if (World != nullptr)
		{
			for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
			{
				const ASoccerCharacterBase* OtherCharacter = *It;

				if (!IsValid(OtherCharacter) ||
					OtherCharacter == SoccerAICharacter)
				{
					continue;
				}

				const float CorridorClearance = DistancePointToSegment2D(
					OtherCharacter->GetActorLocation(),
					CurrentLocation,
					CandidateLocation
				);
				const float ClearanceShortage = FMath::Max(
					0.0f,
					RestartRestrictionEscapeBodyClearance -
					CorridorClearance
				);
				CandidateScore -= ClearanceShortage * 12.0f;
			}
		}

		if (CandidateScore > BestScore)
		{
			BestScore = CandidateScore;
			BestStepLocation = CandidateLocation;
		}
	}

	return BestStepLocation;
}

void ASoccerMatchManager::UpdateActiveRestartIllegalBotRecovery(
	float DeltaTime
)
{
	if (GetActiveRestartRestrictionShape() ==
		ESoccerRestartRestrictionShape::None)
	{
		ResetActiveRestartRestrictionRecovery();
		return;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return;
	}

	const float CurrentTime = World->GetTimeSeconds();
	TSet<ASoccerAICharacter*> CurrentIllegalBots;

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (!IsValid(Candidate) ||
			Candidate->GetTeam() == ActiveRestartTeam)
		{
			continue;
		}

		if (!IsCharacterIllegalForActiveRestart(Candidate))
		{
			ActiveRestartIllegalBotSinceTimes.Remove(Candidate);
			ActiveRestartEmergencyTargetLocations.Remove(Candidate);

			if (ActiveRestartEmergencyAssistedBots.Remove(Candidate) > 0)
			{
				Candidate->ClearScriptedLocomotionVelocity();
			}
			continue;
		}

		CurrentIllegalBots.Add(Candidate);

		float* IllegalSince =
			ActiveRestartIllegalBotSinceTimes.Find(Candidate);

		if (IllegalSince == nullptr)
		{
			ActiveRestartIllegalBotSinceTimes.Add(Candidate, CurrentTime);
			continue;
		}

		if (CurrentTime - *IllegalSince < RestartIllegalBotEmergencyDelay)
		{
			continue;
		}

		FVector LegalTargetLocation = FVector::ZeroVector;

		if (const FVector* ExistingTarget =
			ActiveRestartEmergencyTargetLocations.Find(Candidate))
		{
			LegalTargetLocation = *ExistingTarget;
		}
		else
		{
			LegalTargetLocation =
				BuildActiveRestartOpponentLegalLocation(Candidate);

			if (
				LegalTargetLocation.IsNearlyZero() ||
				IsLocationIllegalForActiveRestart(
					LegalTargetLocation,
					Candidate->GetTeam()
				)
				)
			{
				continue;
			}

			// El destino de emergencia queda fijo mientras el bot siga
			// ilegal. Recalcularlo cada frame cerca de una esquina del area
			// hacia alternar entre la salida frontal y la lateral.
			ActiveRestartEmergencyTargetLocations.Add(
				Candidate,
				LegalTargetLocation
			);
		}

		ActiveRestartAITargetLocations.Add(
			Candidate,
			LegalTargetLocation
		);

		if (
			ActiveRestartType == ESoccerRestartType::OffsideFreeKick ||
			ActiveRestartType == ESoccerRestartType::DirectFreeKick
		)
		{
			FreeKickRestart.AdoptOpponentRecoveryTarget(
				Candidate,
				LegalTargetLocation
			);
		}

		const FVector CurrentLocation = Candidate->GetActorLocation();
		const FVector StepLocation = BuildRestartEmergencyRecoveryStep(
			Candidate,
			LegalTargetLocation,
			DeltaTime
		);

		Candidate->SetActorLocation(
			StepLocation,
			true,
			nullptr,
			ETeleportType::None
		);

		const FVector ActualLocation = Candidate->GetActorLocation();
		FVector ScriptedVelocity =
			DeltaTime > KINDA_SMALL_NUMBER
			? (ActualLocation - CurrentLocation) / DeltaTime
			: FVector::ZeroVector;
		ScriptedVelocity.Z = 0.0f;

		if (!ScriptedVelocity.IsNearlyZero())
		{
			Candidate->SetActorRotation(
				ScriptedVelocity.GetSafeNormal().Rotation()
			);
			Candidate->SetScriptedLocomotionVelocity(
				ScriptedVelocity,
				ESoccerAIMovementMode::Jog,
				ESoccerAIMovementReason::NearbyReposition
			);
			ActiveRestartEmergencyAssistedBots.Add(Candidate);
		}
	}

	for (auto It = ActiveRestartIllegalBotSinceTimes.CreateIterator(); It; ++It)
	{
		if (!IsValid(It.Key()) || !CurrentIllegalBots.Contains(It.Key()))
		{
			ActiveRestartEmergencyTargetLocations.Remove(It.Key());
			It.RemoveCurrent();
		}
	}
}

void ASoccerMatchManager::ResetActiveRestartRestrictionRecovery()
{
	for (ASoccerAICharacter* AssistedBot :
		ActiveRestartEmergencyAssistedBots)
	{
		if (IsValid(AssistedBot))
		{
			AssistedBot->ClearScriptedLocomotionVelocity();
		}
	}

	ActiveRestartEmergencyAssistedBots.Empty();
	ActiveRestartIllegalBotSinceTimes.Empty();
	ActiveRestartEmergencyTargetLocations.Empty();
}

bool ASoccerMatchManager::IsNonFreeKickHumanTakerClaimedFor(
	ESoccerRestartType ExpectedRestartType
) const
{
	return
		bActiveNonFreeKickHumanTakerClaimed &&
		ActiveNonFreeKickHumanTakerType == ExpectedRestartType &&
		IsValid(ActiveNonFreeKickHumanTaker);
}

bool ASoccerMatchManager::UpdateNonFreeKickHumanTakerClaimDuringPreparation(
	ESoccerRestartType ExpectedRestartType
)
{
	if (
		!IsRestartContextActive() ||
		ActiveRestartType != ExpectedRestartType ||
		(
			ExpectedRestartType != ESoccerRestartType::Kickoff &&
			ExpectedRestartType != ESoccerRestartType::GoalKick &&
			ExpectedRestartType != ESoccerRestartType::CornerKick
		)
	)
	{
		return false;
	}

	AThirdPersonCppCharacter* CandidateHuman =
		FindHumanCharacterForTeam(ActiveRestartTeam);

	const bool bPreviousClaim =
		IsNonFreeKickHumanTakerClaimedFor(ExpectedRestartType);

	ActiveNonFreeKickHumanTaker = IsValid(CandidateHuman)
		? CandidateHuman
		: nullptr;
	ActiveNonFreeKickHumanTakerType = ExpectedRestartType;
	bActiveNonFreeKickHumanExecutionAuthorized = false;

	if (!IsValid(ActiveNonFreeKickHumanTaker))
	{
		bActiveNonFreeKickHumanTakerClaimed = false;
		return bPreviousClaim;
	}

	const float ClaimRadius =
		FMath::Max(50.0f, RestartHumanTakerClaimRadius);
	const float ReleaseRadius =
		FMath::Max(ClaimRadius, RestartHumanTakerReleaseRadius);

	const float DistanceToRestart = FVector::Dist2D(
		ActiveNonFreeKickHumanTaker->GetActorLocation(),
		ActiveRestartLocation
	);

	bActiveNonFreeKickHumanTakerClaimed = bPreviousClaim
		? DistanceToRestart <= ReleaseRadius
		: DistanceToRestart <= ClaimRadius;

	if (bPreviousClaim != bActiveNonFreeKickHumanTakerClaimed)
	{
		const TCHAR* RestartLabel = TEXT("REANUDACION");
		if (ExpectedRestartType == ESoccerRestartType::Kickoff)
		{
			RestartLabel = TEXT("KICKOFF");
		}
		else if (ExpectedRestartType == ESoccerRestartType::GoalKick)
		{
			RestartLabel = TEXT("SAQUE DE ARCO");
		}
		else if (ExpectedRestartType == ESoccerRestartType::CornerKick)
		{
			RestartLabel = TEXT("CORNER");
		}

		ASoccerDebugManager::Message(
			this,
			ESoccerDebugCategory::Restarts,
			FString::Printf(
				TEXT("%s: humano %s el saque"),
				RestartLabel,
				bActiveNonFreeKickHumanTakerClaimed
					? TEXT("reclama")
					: TEXT("cede")
			),
			bActiveNonFreeKickHumanTakerClaimed
				? FColor::Cyan
				: FColor::Yellow
		);
	}

	return bPreviousClaim != bActiveNonFreeKickHumanTakerClaimed;
}

bool ASoccerMatchManager::ShouldNonFreeKickHumanTakerKeepExecutionClaim(
	ESoccerRestartType ExpectedRestartType
) const
{
	if (
		!bActiveNonFreeKickHumanExecutionAuthorized ||
		!IsNonFreeKickHumanTakerClaimedFor(ExpectedRestartType)
	)
	{
		return false;
	}

	const float ReleaseRadius = FMath::Max(
		FMath::Max(50.0f, RestartHumanTakerClaimRadius),
		RestartHumanTakerReleaseRadius
	);

	return FVector::Dist2D(
		ActiveNonFreeKickHumanTaker->GetActorLocation(),
		ActiveRestartLocation
	) <= ReleaseRadius;
}

void ASoccerMatchManager::AuthorizeNonFreeKickHumanTakerExecution(
	ESoccerRestartType ExpectedRestartType
)
{
	bActiveNonFreeKickHumanExecutionAuthorized =
		IsNonFreeKickHumanTakerClaimedFor(ExpectedRestartType) &&
		IsRestartContextActive() &&
		ActiveRestartType == ExpectedRestartType;
}

void ASoccerMatchManager::ReleaseNonFreeKickHumanTakerClaim()
{
	bActiveNonFreeKickHumanTakerClaimed = false;
	bActiveNonFreeKickHumanExecutionAuthorized = false;
}

void ASoccerMatchManager::ResetNonFreeKickHumanTakerRuntime()
{
	ActiveNonFreeKickHumanTaker = nullptr;
	ActiveNonFreeKickHumanTakerType = ESoccerRestartType::None;
	bActiveNonFreeKickHumanTakerClaimed = false;
	bActiveNonFreeKickHumanExecutionAuthorized = false;
}

FVector ASoccerMatchManager::BuildNonFreeKickFallbackTakerMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return FVector::ZeroVector;
	}

	if (SoccerAICharacter->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
	{
		return ProjectLocationToNavigation(
			GetGoalkeeperMoveLocation(SoccerAICharacter),
			SoccerAICharacter
		);
	}

	const ESoccerAIOrder RestartAttackOrder =
		GetDefaultRestartAttackOrderForCharacter(SoccerAICharacter);

	FVector DesiredLocation = BuildAttackShapeLocation(
		SoccerAICharacter,
		RestartAttackOrder
	);
	DesiredLocation = ApplyOffsideSafetyToAttackMoveLocation(
		SoccerAICharacter,
		DesiredLocation,
		RestartAttackOrder
	);

	return ProjectLocationToNavigation(DesiredLocation, SoccerAICharacter);
}

void ASoccerMatchManager::BeginRestartContext(
	ESoccerRestartType RestartType,
	ESoccerTeam RestartTeam,
	const FVector& RestartLocation
)
{
	DestroyActiveRestartHumanRestrictionIndicator();
	ResetActiveRestartRestrictionRecovery();
	ClearActiveRestartExecutionReceiver();
	ResetActiveRestartLivePositioning();

	bRestartContextActive = RestartType != ESoccerRestartType::None;
	ActiveRestartType = RestartType;
	ActiveRestartTeam = RestartTeam;
	ActiveRestartLocation = RestartLocation;
	bActiveRestartPreviousLegalConditionsSatisfied = false;
	ActiveRestartAITargetLocations.Empty();
	ActiveRestartLastPositioningRecoveryTime =
		GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: -1000.0f;
	ResetActiveRestartReadyHold();
}

void ASoccerMatchManager::EndRestartContext()
{
	DestroyActiveRestartHumanRestrictionIndicator();
	ResetActiveRestartRestrictionRecovery();
	ClearActiveRestartExecutionReceiver();
	ResetActiveRestartLivePositioning();
	ResetKickoffRunUpState();
	FreeKickRestart.ResetRuntime(*this);
	GoalLineRestart.ResetGoalKickFinalRunRuntime(*this);
	GoalLineRestart.ResetCornerFinalRunRuntime(*this);
	ResetNonFreeKickHumanTakerRuntime();

	if (ActiveRestartType == ESoccerRestartType::ThrowIn)
	{
		bThrowInStagedDuringBallOutOfPlayDelay = false;
	}
	else if (
		ActiveRestartType == ESoccerRestartType::CornerKick ||
		ActiveRestartType == ESoccerRestartType::GoalKick
		)
	{
		bGoalLineRestartStagedDuringBallOutOfPlayDelay = false;
	}

	bRestartContextActive = false;
	ActiveRestartType = ESoccerRestartType::None;
	ActiveRestartLocation = FVector::ZeroVector;
	bActiveRestartPreviousLegalConditionsSatisfied = false;
	bCapturingActiveRestartAITargetLocations = false;
	ActiveRestartAITargetLocations.Empty();
	ActiveRestartLastPositioningRecoveryTime = -1000.0f;
	ResetActiveRestartReadyHold();
}

bool ASoccerMatchManager::IsRestartContextActive() const
{
	return bRestartContextActive &&
		ActiveRestartType != ESoccerRestartType::None;
}

void ASoccerMatchManager::ResetActiveRestartReadyHold()
{
	ActiveRestartAllBotsReadySince = -1000.0f;
}

bool ASoccerMatchManager::IsActiveRestartLivePositioningActive() const
{
	const bool bSupportedRestart =
		ActiveRestartType == ESoccerRestartType::ThrowIn ||
		ActiveRestartType == ESoccerRestartType::CornerKick ||
		ActiveRestartType == ESoccerRestartType::GoalKick ||
		ActiveRestartType == ESoccerRestartType::OffsideFreeKick ||
		ActiveRestartType == ESoccerRestartType::DirectFreeKick;

	return
		bActiveRestartLivePositioning &&
		IsRestartContextActive() &&
		bSupportedRestart;
}

bool ASoccerMatchManager::HasActiveRestartLivePositioningPlan(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return
		IsActiveRestartLivePositioningActive() &&
		IsValid(SoccerAICharacter) &&
		(
			ActiveRestartLiveAttackingPlans.Contains(SoccerAICharacter) ||
			ActiveRestartLiveDefensivePlans.Contains(SoccerAICharacter)
		);
}

float ASoccerMatchManager::GetActiveRestartLivePositioningMoveAcceptanceRadius()
	const
{
	return FMath::Max(5.0f, RestartLiveMoveAcceptanceRadius);
}

void ASoccerMatchManager::CommitActiveRestartLivePositioningForHumanAction()
{
	LockActiveRestartLivePositioning();
}

void ASoccerMatchManager::CommitActiveRestartLivePositioningForAIAction()
{
	// The planned receiver is selected before the approach/run, but every
	// off-ball plan remains live until the physical action actually begins.
	LockActiveRestartLivePositioning();
}

void ASoccerMatchManager::ResetActiveRestartLivePositioning()
{
	bActiveRestartLivePositioning = false;
	bActiveRestartLivePositioningLocked = false;
	ActiveRestartLivePositioningStartTime = -1000.0f;
	ActiveRestartLivePositioningAIWaitEndTime = -1000.0f;
	ActiveRestartLiveNextDefensiveDecisionTime = -1000.0f;
	ActiveRestartLiveDefensiveDecisionIndex = 0;
	ActiveRestartLiveAttackingPlans.Empty();
	ActiveRestartLiveDefensivePlans.Empty();
}

int32 ASoccerMatchManager::BuildActiveRestartLivePositioningSeed(
	const ASoccerCharacterBase* SubjectCharacter,
	int32 DecisionIndex,
	int32 Salt
) const
{
	uint32 Seed = HashCombine(
		GetTypeHash(ActiveRestartLivePositioningSequence),
		GetTypeHash(DecisionIndex)
	);
	Seed = HashCombine(Seed, GetTypeHash(Salt));

	if (IsValid(SubjectCharacter))
	{
		Seed = HashCombine(Seed, GetTypeHash(SubjectCharacter->GetUniqueID()));
	}

	return static_cast<int32>(Seed & 0x7fffffffu);
}

void ASoccerMatchManager::BeginActiveRestartLivePositioning()
{
	UWorld* World = GetWorld();
	const bool bSupportedRestart =
		(
			ActiveRestartType == ESoccerRestartType::ThrowIn &&
			bEnableThrowInLivePositioning
		) ||
		(
			ActiveRestartType == ESoccerRestartType::CornerKick &&
			bEnableCornerKickLivePositioning
		) ||
		(
			ActiveRestartType == ESoccerRestartType::GoalKick &&
			bEnableGoalKickLivePositioning
		) ||
		(
			ActiveRestartType == ESoccerRestartType::OffsideFreeKick &&
			bEnableOffsideFreeKickLivePositioning
		) ||
		(
			ActiveRestartType == ESoccerRestartType::DirectFreeKick &&
			bEnableDirectFreeKickLivePositioning
		);
	if (
		!bEnableRestartLivePositioning ||
		!bSupportedRestart ||
		World == nullptr ||
		GetNetMode() == NM_Client ||
		!IsRestartContextActive()
	)
	{
		return;
	}

	ResetActiveRestartLivePositioning();
	bActiveRestartLivePositioning = true;
	bActiveRestartLivePositioningLocked = false;
	ActiveRestartLivePositioningSequence++;
	if (ActiveRestartLivePositioningSequence <= 0)
	{
		ActiveRestartLivePositioningSequence = 1;
	}

	const float CurrentWorldTime = World->GetTimeSeconds();
	ActiveRestartLivePositioningStartTime = CurrentWorldTime;

	const float SafeMinimumWait = FMath::Max(
		0.0f,
		RestartLiveAIWaitMinTime
	);
	const float SafeMaximumWait = FMath::Max(
		SafeMinimumWait,
		RestartLiveAIWaitMaxTime
	);
	FRandomStream WaitRandom(BuildActiveRestartLivePositioningSeed(
		nullptr,
		0,
		101
	));
	ActiveRestartLivePositioningAIWaitEndTime =
		CurrentWorldTime +
		WaitRandom.FRandRange(SafeMinimumWait, SafeMaximumWait);

	InitializeActiveRestartLivePositioningPlans(CurrentWorldTime);

	ASoccerDebugManager::Message(
		this,
		ESoccerDebugCategory::Restarts,
		ActiveRestartType == ESoccerRestartType::CornerKick
			? TEXT("CORNER: comienza disputa dinamica de posiciones")
			: ActiveRestartType == ESoccerRestartType::GoalKick
				? TEXT("SAQUE DE ARCO: comienza disputa dinamica de posiciones")
				: ActiveRestartType == ESoccerRestartType::DirectFreeKick
					? TEXT("TIRO LIBRE: comienza disputa dinamica de posiciones")
					: ActiveRestartType == ESoccerRestartType::OffsideFreeKick
						? TEXT("OFFSIDE: comienza disputa dinamica de posiciones")
						: TEXT("LATERAL: comienza disputa dinamica de posiciones"),
		FColor::Cyan
	);
}

void ASoccerMatchManager::LockActiveRestartLivePositioning()
{
	if (!IsActiveRestartLivePositioningActive())
	{
		return;
	}

	bActiveRestartLivePositioningLocked = true;
}

bool ASoccerMatchManager::IsActiveRestartAILivePositioningWaitComplete() const
{
	if (!IsActiveRestartLivePositioningActive())
	{
		return true;
	}

	if (bActiveRestartLivePositioningLocked)
	{
		return true;
	}

	const UWorld* World = GetWorld();
	return
		World == nullptr ||
		World->GetTimeSeconds() >=
			ActiveRestartLivePositioningAIWaitEndTime;
}

FVector ASoccerMatchManager::SanitizeActiveRestartLivePositioningTarget(
	const ASoccerAICharacter* SoccerAICharacter,
	const FVector& RequestedLocation
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return RequestedLocation;
	}

	const float SafeFieldInset = FMath::Max(0.0f, RestartLiveFieldInset);
	FVector ResultLocation = RequestedLocation;

	if (IsValid(SoccerField))
	{
		ResultLocation = SoccerField->ClampWorldLocationInsidePitch(
			ResultLocation,
			SafeFieldInset
		);
	}
	else
	{
		ResultLocation = SoccerFieldDimensions::ClampLocationInsidePitch(
			ResultLocation,
			SafeFieldInset
		);
	}

	ResultLocation.Z = SoccerAICharacter->GetActorLocation().Z;
	ResultLocation = ProjectLocationToNavigation(
		ResultLocation,
		SoccerAICharacter
	);

	if (IsValid(SoccerField))
	{
		ResultLocation = SoccerField->ClampWorldLocationInsidePitch(
			ResultLocation,
			SafeFieldInset
		);
	}
	else
	{
		ResultLocation = SoccerFieldDimensions::ClampLocationInsidePitch(
			ResultLocation,
			SafeFieldInset
		);
	}

	ResultLocation.Z = SoccerAICharacter->GetActorLocation().Z;
	return ResultLocation;
}

bool ASoccerMatchManager::IsActiveRestartLiveTaker(
	const ASoccerCharacterBase* Character
) const
{
	if (!IsValid(Character))
	{
		return false;
	}

	if (const ASoccerAICharacter* SoccerAICharacter =
		Cast<ASoccerAICharacter>(Character))
	{
		if (ActiveRestartType == ESoccerRestartType::ThrowIn)
		{
			return IsThrowInTaker(SoccerAICharacter);
		}

		if (
			ActiveRestartType == ESoccerRestartType::OffsideFreeKick ||
			ActiveRestartType == ESoccerRestartType::DirectFreeKick
		)
		{
			return FreeKickRestart.IsTaker(*this, SoccerAICharacter);
		}

		if (
			ActiveRestartType == ESoccerRestartType::CornerKick ||
			ActiveRestartType == ESoccerRestartType::GoalKick
		)
		{
			return IsGoalLineRestartTaker(SoccerAICharacter);
		}
	}

	if (const AThirdPersonCppCharacter* HumanCharacter =
		Cast<AThirdPersonCppCharacter>(Character))
	{
		if (ActiveRestartType == ESoccerRestartType::ThrowIn)
		{
			return IsHumanThrowInTaker(HumanCharacter);
		}

		if (
			ActiveRestartType == ESoccerRestartType::OffsideFreeKick ||
			ActiveRestartType == ESoccerRestartType::DirectFreeKick
		)
		{
			return FreeKickRestart.IsHumanTaker(*this, HumanCharacter);
		}

		if (
			ActiveRestartType == ESoccerRestartType::CornerKick ||
			ActiveRestartType == ESoccerRestartType::GoalKick
		)
		{
			return IsHumanFootRestartTaker(HumanCharacter);
		}
	}

	return false;
}

void ASoccerMatchManager::InitializeActiveRestartLivePositioningPlans(
	float CurrentWorldTime
)
{
	UWorld* World = GetWorld();
	if (
		World == nullptr ||
		!IsActiveRestartLivePositioningActive()
	)
	{
		return;
	}

	ActiveRestartLiveAttackingPlans.Empty();
	ActiveRestartLiveDefensivePlans.Empty();

	TArray<ASoccerAICharacter*> AttackingCharacters;
	TArray<ASoccerAICharacter*> DefendingCharacters;
	const bool bFreeKick =
		ActiveRestartType == ESoccerRestartType::OffsideFreeKick ||
		ActiveRestartType == ESoccerRestartType::DirectFreeKick;

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* CandidateCharacter = *It;
		if (
			!IsValid(CandidateCharacter) ||
			CandidateCharacter->IsHidden() ||
			CandidateCharacter->ActorHasTag(
				FName(TEXT("SubstitutionPresentation"))
			) ||
			CandidateCharacter->GetPlayerRole() ==
				ESoccerPlayerRole::Goalkeeper
		)
		{
			continue;
		}

		if (CandidateCharacter->GetTeam() == ActiveRestartTeam)
		{
			if (!IsActiveRestartLiveTaker(CandidateCharacter))
			{
				AttackingCharacters.Add(CandidateCharacter);
			}
		}
		else
		{
			// The authored wall is a fixed legal structure. It continues using its
			// own precise target and facing logic while the other defenders mark.
			if (
				!bFreeKick ||
				!FreeKickRestart.IsDefensiveWallMember(CandidateCharacter)
			)
			{
				DefendingCharacters.Add(CandidateCharacter);
			}
		}
	}

	AttackingCharacters.Sort(
		[](const ASoccerAICharacter& A, const ASoccerAICharacter& B)
		{
			return A.GetUniqueID() < B.GetUniqueID();
		}
	);
	DefendingCharacters.Sort(
		[](const ASoccerAICharacter& A, const ASoccerAICharacter& B)
		{
			return A.GetUniqueID() < B.GetUniqueID();
		}
	);

	auto GetFixedTarget = [this](const ASoccerAICharacter* Character)
	{
		if (const FVector* CapturedTarget =
			ActiveRestartAITargetLocations.Find(Character))
		{
			return *CapturedTarget;
		}

		return BuildActiveRestartMoveLocation(Character);
	};

	for (ASoccerAICharacter* AttackingCharacter : AttackingCharacters)
	{
		FVector BaseTarget = GetFixedTarget(AttackingCharacter);
		if (BaseTarget.IsNearlyZero())
		{
			BaseTarget = AttackingCharacter->GetActorLocation();
		}
		BaseTarget = SanitizeActiveRestartLivePositioningTarget(
			AttackingCharacter,
			BaseTarget
		);

		FRestartLivePositioningPlan NewPlan;
		NewPlan.BaseTargetLocation = BaseTarget;
		NewPlan.CommittedTargetLocation = BaseTarget;
		NewPlan.NextDecisionWorldTime = CurrentWorldTime;
		ActiveRestartLiveAttackingPlans.Add(AttackingCharacter, NewPlan);
	}

	for (ASoccerAICharacter* DefendingCharacter : DefendingCharacters)
	{
		FVector BaseTarget = GetFixedTarget(DefendingCharacter);
		if (BaseTarget.IsNearlyZero())
		{
			BaseTarget = DefendingCharacter->GetActorLocation();
		}
		BaseTarget = SanitizeActiveRestartLivePositioningTarget(
			DefendingCharacter,
			BaseTarget
		);

		FRestartLivePositioningPlan NewPlan;
		NewPlan.BaseTargetLocation = BaseTarget;
		NewPlan.CommittedTargetLocation = BaseTarget;
		NewPlan.NextDecisionWorldTime = CurrentWorldTime;
		ActiveRestartLiveDefensivePlans.Add(DefendingCharacter, NewPlan);
	}

	UpdateActiveRestartLiveAttackingPlans(CurrentWorldTime, true);
	UpdateActiveRestartLiveDefensivePlans(CurrentWorldTime, true);

	int32 RepositioningAttackerCount = 0;
	for (const TPair<const ASoccerAICharacter*, FRestartLivePositioningPlan>& Pair :
		ActiveRestartLiveAttackingPlans)
	{
		if (
			IsValid(Pair.Key) &&
			FVector::Dist2D(
				Pair.Value.BaseTargetLocation,
				Pair.Value.CommittedTargetLocation
			) >= FMath::Max(
				20.0f,
				RestartLiveAttackMinimumRelocationDistance
			)
		)
		{
			RepositioningAttackerCount++;
		}
	}

	ASoccerDebugManager::Message(
		this,
		ESoccerDebugCategory::Restarts,
		FString::Printf(
			TEXT("%s: atacantes con nueva posicion %d/%d"),
			ActiveRestartType == ESoccerRestartType::CornerKick
				? TEXT("CORNER")
				: ActiveRestartType == ESoccerRestartType::GoalKick
					? TEXT("SAQUE DE ARCO")
					: ActiveRestartType == ESoccerRestartType::DirectFreeKick
						? TEXT("TIRO LIBRE")
						: ActiveRestartType == ESoccerRestartType::OffsideFreeKick
							? TEXT("OFFSIDE")
							: TEXT("LATERAL"),
			RepositioningAttackerCount,
			ActiveRestartLiveAttackingPlans.Num()
		),
		RepositioningAttackerCount > 0 ? FColor::Green : FColor::Orange
	);
}

float ASoccerMatchManager::ScoreActiveRestartLiveAttackingCandidate(
	const ASoccerAICharacter* SoccerAICharacter,
	const FVector& CandidateLocation,
	const FVector& BaseLocation,
	int32 DecisionIndex,
	int32 CandidateIndex
) const
{
	if (
		!IsValid(SoccerAICharacter) ||
		SoccerAICharacter->GetTeam() != ActiveRestartTeam
	)
	{
		return -BIG_NUMBER;
	}

	const bool bCornerKick =
		ActiveRestartType == ESoccerRestartType::CornerKick;
	const bool bGoalKick =
		ActiveRestartType == ESoccerRestartType::GoalKick;
	const bool bFreeKick =
		ActiveRestartType == ESoccerRestartType::OffsideFreeKick ||
		ActiveRestartType == ESoccerRestartType::DirectFreeKick;
	const bool bGoalLineKick = bCornerKick || bGoalKick;
	const FVector RestartBallLocation = bFreeKick
		? FreeKickRestart.GetRestartLocation()
		: bGoalLineKick
			? GoalLineRestart.GetBallLocation()
			: ThrowInLocation;
	const ASoccerAICharacter* RestartTakerAI = bFreeKick
		? FreeKickRestart.GetTaker()
		: bGoalLineKick
			? GoalLineRestart.GetTaker()
			: ThrowInTakerAI;

	float Score = 1000.0f;
	Score -= FVector::Dist2D(CandidateLocation, BaseLocation) *
		FMath::Max(0.0f, RestartLiveAttackBaseDistancePenalty);

	const float OwnArrivalTime =
		SoccerAICharacter->EstimateArrivalTimeToLocation(CandidateLocation);
	const float OpponentArrivalTime =
		GetEarliestOpponentArrivalTimeToLocation(
			ActiveRestartTeam,
			CandidateLocation
		);
	// Do not use a direct OpponentArrival - OwnArrival margin here. Because the
	// player has already reached the fixed setup target, OwnArrival is zero at
	// that exact point and used to give it an artificial permanent advantage.
	// Reward genuinely free space strongly and charge only a modest travel cost
	// for offering a few metres away.
	const float MaximumRelevantArrivalTime = 2.50f;
	if (
		FMath::IsFinite(OpponentArrivalTime) &&
		OpponentArrivalTime < BIG_NUMBER * 0.5f
	)
	{
		Score += FMath::Clamp(
			OpponentArrivalTime,
			0.0f,
			MaximumRelevantArrivalTime
		) *
			FMath::Max(
				0.0f,
				RestartLiveAttackArrivalMarginWeight
			);
	}

	if (
		FMath::IsFinite(OwnArrivalTime) &&
		OwnArrivalTime < BIG_NUMBER * 0.5f
	)
	{
		Score -= FMath::Clamp(
			OwnArrivalTime,
			0.0f,
			MaximumRelevantArrivalTime
		) * FMath::Max(
			0.0f,
			RestartLiveAttackOwnTravelTimePenaltyWeight
		);
	}

	if (IsOpponentBlockingLaneBetweenLocations(
		ActiveRestartTeam,
		RestartBallLocation,
		CandidateLocation,
		FMath::Max(0.0f, RestartReceiverAerialLaneHalfWidth)
	))
	{
		Score -= FMath::Max(0.0f, RestartLiveAttackBlockedLanePenalty);
	}

	const float RestartReceiverScore = ScoreRestartPassReceiverCandidate(
		ActiveRestartTeam,
		RestartTakerAI,
		SoccerAICharacter,
		CandidateLocation,
		true
	);
	if (RestartReceiverScore > -BIG_NUMBER * 0.5f)
	{
		Score += RestartReceiverScore * 0.20f;
	}
	else
	{
		Score -= 520.0f;
	}

	if (bCornerKick)
	{
		const FVector AttackedGoalLocation =
			GetOpponentGoalReferenceLocation(ActiveRestartTeam);
		const float IdealGoalDistance =
			SoccerFieldDimensions::ScaleAuthoredLongitudinalDistance(
				FMath::Max(100.0f, RestartLiveCornerIdealGoalDistance)
			);
		Score -= FMath::Abs(
			FVector::Dist2D(CandidateLocation, AttackedGoalLocation) -
			IdealGoalDistance
		) * FMath::Max(
			0.0f,
			RestartLiveCornerGoalDistancePenaltyWeight
		);
	}
	else
	{
		const float IdealPassDistance =
			SoccerFieldDimensions::ScaleAuthoredLongitudinalDistance(
				bGoalKick
					? FMath::Max(
						100.0f,
						RestartLiveGoalKickIdealPassDistance
					)
					: bFreeKick
						? FMath::Max(
							100.0f,
							RestartLiveFreeKickIdealPassDistance
						)
						: 900.0f
			);
		const float PassDistancePenaltyWeight = bGoalKick
			? RestartLiveGoalKickPassDistancePenaltyWeight
			: bFreeKick
				? RestartLiveFreeKickPassDistancePenaltyWeight
				: 0.12f;
		Score -= FMath::Abs(
			FVector::Dist2D(RestartBallLocation, CandidateLocation) -
			IdealPassDistance
		) * FMath::Max(0.0f, PassDistancePenaltyWeight);
	}

	UWorld* World = GetWorld();
	if (World != nullptr)
	{
		const float SafeTeammateRadius = FMath::Max(
			20.0f,
			RestartLiveAttackTeammateAvoidRadius
		);
		const float SafeReservationRadius = FMath::Max(
			20.0f,
			RestartLiveAttackReservationRadius
		);
		const float SafeCrowdingPenalty = FMath::Max(
			0.0f,
			RestartLiveAttackCrowdingPenalty
		);

		for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
		{
			const ASoccerCharacterBase* Teammate = *It;
			if (
				!IsValid(Teammate) ||
				Teammate == SoccerAICharacter ||
				Teammate->GetTeam() != ActiveRestartTeam
			)
			{
				continue;
			}

			// AI teammates reserve their committed destination; a human teammate
			// contributes only their observed position and current movement. This
			// informs bot decisions without ever assigning movement to the human.
			const FVector TeammateReferenceLocation =
				GetActiveRestartLiveThreatLocation(Teammate);

			const float TeammateDistance = FVector::Dist2D(
				CandidateLocation,
				TeammateReferenceLocation
			);
			if (TeammateDistance < SafeTeammateRadius)
			{
				Score -=
					(1.0f - TeammateDistance / SafeTeammateRadius) *
					SafeCrowdingPenalty;
			}

			if (
				Cast<ASoccerAICharacter>(Teammate) != nullptr &&
				TeammateDistance < SafeReservationRadius
			)
			{
				Score -=
					(1.0f - TeammateDistance / SafeReservationRadius) *
					SafeCrowdingPenalty * 1.35f;
			}
		}
	}

	FVector AttackDirection = GetFieldAttackDirectionForTeam(ActiveRestartTeam);
	AttackDirection.Z = 0.0f;
	AttackDirection = AttackDirection.GetSafeNormal();
	const float ForwardProgress = FVector::DotProduct(
		CandidateLocation - BaseLocation,
		AttackDirection
	);

	const ESoccerPlayerRole PlayerRole =
		SoccerAICharacter->GetPlayerRole();
	if (PlayerRole == ESoccerPlayerRole::Forward)
	{
		Score += FMath::Clamp(ForwardProgress, -300.0f, 360.0f) * 0.32f;
		if (bCornerKick)
		{
			Score += 90.0f;
		}
	}
	else if (PlayerRole == ESoccerPlayerRole::Midfielder)
	{
		Score += FMath::Clamp(ForwardProgress, -260.0f, 300.0f) * 0.16f;
		if (bCornerKick)
		{
			Score += 45.0f;
		}
	}
	else if (PlayerRole == ESoccerPlayerRole::Defender)
	{
		Score -= FMath::Max(0.0f, ForwardProgress - 120.0f) * 0.28f;
		if (bGoalKick)
		{
			Score += 80.0f;
		}
	}

	if (
		bGoalKick &&
		PlayerRole == ESoccerPlayerRole::Midfielder
	)
	{
		Score += 45.0f;
	}
	else if (
		bFreeKick &&
		PlayerRole == ESoccerPlayerRole::Midfielder
	)
	{
		Score += 65.0f;
	}
	else if (
		bFreeKick &&
		PlayerRole == ESoccerPlayerRole::Forward
	)
	{
		Score += 45.0f;
	}

	if (CandidateIndex >= 0)
	{
		FRandomStream DecisionRandom(BuildActiveRestartLivePositioningSeed(
			SoccerAICharacter,
			DecisionIndex,
			1000 + CandidateIndex
		));
		const float SafeScoreJitter = FMath::Max(
			0.0f,
			RestartLiveAttackDecisionScoreJitter
		);
		Score += DecisionRandom.FRandRange(-SafeScoreJitter, SafeScoreJitter);
	}

	return Score;
}

void ASoccerMatchManager::UpdateActiveRestartLiveAttackingPlans(
	float CurrentWorldTime,
	bool bForceDecision
)
{
	if (
		!IsActiveRestartLivePositioningActive() ||
		bActiveRestartLivePositioningLocked
	)
	{
		return;
	}

	TArray<const ASoccerAICharacter*> AttackingCharacters;
	ActiveRestartLiveAttackingPlans.GetKeys(AttackingCharacters);
	AttackingCharacters.RemoveAll(
		[](const ASoccerAICharacter* Character)
		{
			return !IsValid(Character);
		}
	);
	AttackingCharacters.Sort(
		[](const ASoccerAICharacter& A, const ASoccerAICharacter& B)
		{
			return A.GetUniqueID() < B.GetUniqueID();
		}
	);

	const bool bCornerKick =
		ActiveRestartType == ESoccerRestartType::CornerKick;
	const bool bGoalKick =
		ActiveRestartType == ESoccerRestartType::GoalKick;
	const bool bFreeKick =
		ActiveRestartType == ESoccerRestartType::OffsideFreeKick ||
		ActiveRestartType == ESoccerRestartType::DirectFreeKick;
	const bool bGoalLineKick = bCornerKick || bGoalKick;
	const bool bUseForwardLateralSearch = bGoalLineKick || bFreeKick;
	FVector PrimarySearchDirection = bUseForwardLateralSearch
		? GetFieldAttackDirectionForTeam(ActiveRestartTeam)
		: ThrowInInwardDirection;
	PrimarySearchDirection.Z = 0.0f;
	PrimarySearchDirection = PrimarySearchDirection.GetSafeNormal();

	FVector SecondarySearchDirection;
	if (bUseForwardLateralSearch)
	{
		SecondarySearchDirection = FVector::CrossProduct(
			FVector::UpVector,
			PrimarySearchDirection
		);
	}
	else
	{
		SecondarySearchDirection = IsValid(SoccerField)
			? SoccerField->GetPitchLengthWorldDirection()
			: FVector::ForwardVector;
	}
	SecondarySearchDirection.Z = 0.0f;
	SecondarySearchDirection = SecondarySearchDirection.GetSafeNormal();

	const float SafeMinimumDecisionInterval = FMath::Max(
		0.10f,
		RestartLiveAttackDecisionMinInterval
	);
	const float SafeMaximumDecisionInterval = FMath::Max(
		SafeMinimumDecisionInterval,
		RestartLiveAttackDecisionMaxInterval
	);
	const int32 SafeMaximumRepositions = FMath::Max(
		0,
		RestartLiveMaximumAttackingRepositions
	);

	for (const ASoccerAICharacter* AttackingCharacter : AttackingCharacters)
	{
		if (!IsValid(AttackingCharacter))
		{
			ActiveRestartLiveAttackingPlans.Remove(AttackingCharacter);
			continue;
		}

		FRestartLivePositioningPlan* Plan =
			ActiveRestartLiveAttackingPlans.Find(AttackingCharacter);
		if (
			Plan == nullptr ||
			(!bForceDecision &&
			 CurrentWorldTime < Plan->NextDecisionWorldTime)
		)
		{
			continue;
		}

		if (Plan->CommittedTargetLocation.IsNearlyZero())
		{
			Plan->CommittedTargetLocation = Plan->BaseTargetLocation;
		}

		const int32 CurrentDecisionIndex = Plan->DecisionIndex;
		const float CurrentTargetScore =
			ScoreActiveRestartLiveAttackingCandidate(
				AttackingCharacter,
				Plan->CommittedTargetLocation,
				Plan->BaseTargetLocation,
				CurrentDecisionIndex,
				-1
			);

		FVector BestTarget = Plan->CommittedTargetLocation;
		float BestTargetScore = CurrentTargetScore;

		float PlayerSearchScale = 1.0f;
		const ESoccerPlayerRole PlayerRole =
			AttackingCharacter->GetPlayerRole();
		if (PlayerRole == ESoccerPlayerRole::Defender)
		{
			PlayerSearchScale = 0.68f;
		}
		else if (PlayerRole == ESoccerPlayerRole::Forward)
		{
			PlayerSearchScale = 1.12f;
		}

		const float PrimarySearchStep = bFreeKick
			? SoccerFieldDimensions::ScaleAuthoredLongitudinalDistance(
				FMath::Max(20.0f, RestartLiveFreeKickForwardSearchStep)
			) * PlayerSearchScale
			: bGoalLineKick
				? SoccerFieldDimensions::ScaleAuthoredLongitudinalDistance(
					FMath::Max(
						20.0f,
						bCornerKick
							? RestartLiveCornerDepthSearchStep
							: RestartLiveGoalKickDepthSearchStep
					)
				) * PlayerSearchScale
				: SoccerFieldDimensions::ScaleAuthoredLateralDistance(
					FMath::Max(20.0f, RestartLiveThrowInInwardSearchStep)
				) * PlayerSearchScale;
		const float SecondarySearchStep = bFreeKick
			? SoccerFieldDimensions::ScaleAuthoredLateralDistance(
				FMath::Max(20.0f, RestartLiveFreeKickLateralSearchStep)
			) * PlayerSearchScale
			: bGoalLineKick
				? SoccerFieldDimensions::ScaleAuthoredLateralDistance(
					FMath::Max(
						20.0f,
						bCornerKick
							? RestartLiveCornerWidthSearchStep
							: RestartLiveGoalKickWidthSearchStep
					)
				) * PlayerSearchScale
				: SoccerFieldDimensions::ScaleAuthoredLongitudinalDistance(
					FMath::Max(20.0f, RestartLiveThrowInAlongLineSearchStep)
				) * PlayerSearchScale;

		const FVector2D CandidateOffsets[] =
		{
			FVector2D(0.0f, 0.0f),
			FVector2D(1.0f, 0.0f),
			FVector2D(-0.55f, 0.0f),
			FVector2D(0.0f, 1.0f),
			FVector2D(0.0f, -1.0f),
			FVector2D(0.80f, 1.0f),
			FVector2D(0.80f, -1.0f),
			FVector2D(-0.35f, 0.85f),
			FVector2D(-0.35f, -0.85f)
		};

		for (int32 CandidateIndex = 0;
			 CandidateIndex < UE_ARRAY_COUNT(CandidateOffsets);
			 ++CandidateIndex)
		{
			const FVector2D& CandidateOffset =
				CandidateOffsets[CandidateIndex];
			FVector CandidateLocation =
				Plan->BaseTargetLocation +
				PrimarySearchDirection *
					(CandidateOffset.X * PrimarySearchStep) +
				SecondarySearchDirection *
					(CandidateOffset.Y * SecondarySearchStep);
			CandidateLocation = SanitizeActiveRestartLivePositioningTarget(
				AttackingCharacter,
				CandidateLocation
			);
			if (bFreeKick)
			{
				const ESoccerAIOrder RestartAttackOrder =
					GetDefaultRestartAttackOrderForCharacter(
						AttackingCharacter
					);
				CandidateLocation = ApplyOffsideSafetyToAttackMoveLocation(
					AttackingCharacter,
					CandidateLocation,
					RestartAttackOrder
				);
				CandidateLocation = SanitizeActiveRestartLivePositioningTarget(
					AttackingCharacter,
					CandidateLocation
				);
			}

			float CandidateScore =
				ScoreActiveRestartLiveAttackingCandidate(
					AttackingCharacter,
					CandidateLocation,
					Plan->BaseTargetLocation,
					CurrentDecisionIndex,
					CandidateIndex
				);

			const bool bInitialSupportingOffer =
				bForceDecision &&
				CurrentDecisionIndex == 0 &&
				CandidateIndex > 0;
			if (bInitialSupportingOffer)
			{
				CandidateScore += FMath::Max(
					0.0f,
					RestartLiveAttackInitialOfferMovementBonus
				);
			}

			if (CandidateScore > BestTargetScore)
			{
				BestTargetScore = CandidateScore;
				BestTarget = CandidateLocation;
			}
		}

		const float RequiredImprovement = bForceDecision
			? 0.0f
			: FMath::Max(
				0.0f,
				RestartLiveAttackMinimumScoreImprovement
			);
		const bool bCanChangeTarget =
			bRestartLiveContinuousAttackingRepositionsUntilCommit ||
			Plan->RepositionCount < SafeMaximumRepositions;
		const bool bTargetIsMateriallyDifferent =
			FVector::Dist2D(
				BestTarget,
				Plan->CommittedTargetLocation
			) >= FMath::Max(
				20.0f,
				RestartLiveAttackMinimumRelocationDistance
			);

		if (
			bCanChangeTarget &&
			bTargetIsMateriallyDifferent &&
			BestTargetScore >= CurrentTargetScore + RequiredImprovement
		)
		{
			Plan->CommittedTargetLocation = BestTarget;
			Plan->LastEvaluatedScore = BestTargetScore;
			Plan->RepositionCount++;
		}
		else
		{
			Plan->LastEvaluatedScore = CurrentTargetScore;
		}

		Plan->DecisionIndex++;
		FRandomStream IntervalRandom(BuildActiveRestartLivePositioningSeed(
			AttackingCharacter,
			Plan->DecisionIndex,
			2001
		));
		Plan->NextDecisionWorldTime =
			CurrentWorldTime +
			IntervalRandom.FRandRange(
				SafeMinimumDecisionInterval,
				SafeMaximumDecisionInterval
			);
	}
}

FVector ASoccerMatchManager::GetActiveRestartLiveThreatLocation(
	const ASoccerCharacterBase* AttackingCharacter
) const
{
	if (!IsValid(AttackingCharacter))
	{
		return FVector::ZeroVector;
	}

	FVector ThreatLocation = AttackingCharacter->GetActorLocation();
	if (const ASoccerAICharacter* AttackingAI =
		Cast<ASoccerAICharacter>(AttackingCharacter))
	{
		if (const FRestartLivePositioningPlan* Plan =
			ActiveRestartLiveAttackingPlans.Find(AttackingAI))
		{
			ThreatLocation = Plan->CommittedTargetLocation;
		}
	}
	else
	{
		FVector HumanVelocity = AttackingCharacter->GetVelocity();
		HumanVelocity.Z = 0.0f;
		ThreatLocation += HumanVelocity * FMath::Max(
			0.0f,
			RestartLiveHumanMotionLookAheadTime
		);
	}

	const float SafeFieldInset = FMath::Max(0.0f, RestartLiveFieldInset);
	if (IsValid(SoccerField))
	{
		ThreatLocation = SoccerField->ClampWorldLocationInsidePitch(
			ThreatLocation,
			SafeFieldInset
		);
	}
	else
	{
		ThreatLocation = SoccerFieldDimensions::ClampLocationInsidePitch(
			ThreatLocation,
			SafeFieldInset
		);
	}
	ThreatLocation.Z = AttackingCharacter->GetActorLocation().Z;
	return ThreatLocation;
}

void ASoccerMatchManager::UpdateActiveRestartLiveDefensivePlans(
	float CurrentWorldTime,
	bool bForceDecision
)
{
	if (
		!IsActiveRestartLivePositioningActive() ||
		bActiveRestartLivePositioningLocked ||
		(!bForceDecision &&
		 CurrentWorldTime < ActiveRestartLiveNextDefensiveDecisionTime)
	)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	const bool bCornerKick =
		ActiveRestartType == ESoccerRestartType::CornerKick;
	const bool bGoalKick =
		ActiveRestartType == ESoccerRestartType::GoalKick;
	const bool bFreeKick =
		ActiveRestartType == ESoccerRestartType::OffsideFreeKick ||
		ActiveRestartType == ESoccerRestartType::DirectFreeKick;
	const bool bGoalLineKick = bCornerKick || bGoalKick;
	const FVector RestartBallLocation = bFreeKick
		? FreeKickRestart.GetRestartLocation()
		: bGoalLineKick
			? GoalLineRestart.GetBallLocation()
			: ThrowInLocation;
	const FVector DefendingGoalLocation =
		GetOpponentGoalReferenceLocation(ActiveRestartTeam);

	struct FRestartLiveThreat
	{
		ASoccerCharacterBase* Character = nullptr;
		FVector TargetLocation = FVector::ZeroVector;
		float ThreatScore = -BIG_NUMBER;
		bool bCoveredByHuman = false;
	};

	const ESoccerTeam DefendingTeam = GetOppositeTeam(ActiveRestartTeam);
	AThirdPersonCppCharacter* HumanDefender =
		FindHumanCharacterForTeam(DefendingTeam);
	FVector HumanCoverageLocation = FVector::ZeroVector;
	if (IsValid(HumanDefender))
	{
		FVector HumanVelocity = HumanDefender->GetVelocity();
		HumanVelocity.Z = 0.0f;
		HumanCoverageLocation =
			HumanDefender->GetActorLocation() +
			HumanVelocity * FMath::Max(
				0.0f,
				RestartLiveHumanMotionLookAheadTime
			);
	}

	TArray<FRestartLiveThreat> Threats;
	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		ASoccerCharacterBase* CandidateAttacker = *It;
		if (
			!IsValid(CandidateAttacker) ||
			CandidateAttacker->IsHidden() ||
			CandidateAttacker->ActorHasTag(
				FName(TEXT("SubstitutionPresentation"))
			) ||
			CandidateAttacker->GetTeam() != ActiveRestartTeam ||
			CandidateAttacker->GetPlayerRole() ==
				ESoccerPlayerRole::Goalkeeper
		)
		{
			continue;
		}

		if (IsActiveRestartLiveTaker(CandidateAttacker))
		{
			continue;
		}

		FRestartLiveThreat Threat;
		Threat.Character = CandidateAttacker;
		Threat.TargetLocation =
			GetActiveRestartLiveThreatLocation(CandidateAttacker);

		if (bCornerKick)
		{
			const float IdealGoalDistance =
				SoccerFieldDimensions::ScaleAuthoredLongitudinalDistance(
					FMath::Max(100.0f, RestartLiveCornerIdealGoalDistance)
				);
			Threat.ThreatScore =
				1120.0f -
				FMath::Abs(
					FVector::Dist2D(
						Threat.TargetLocation,
						DefendingGoalLocation
					) - IdealGoalDistance
				) * FMath::Max(
					0.0f,
					RestartLiveCornerGoalDistancePenaltyWeight
				);
		}
		else
		{
			const float DistanceFromRestart = FVector::Dist2D(
				RestartBallLocation,
				Threat.TargetLocation
			);
			const float IdealPassDistance =
				SoccerFieldDimensions::ScaleAuthoredLongitudinalDistance(
					bGoalKick
						? FMath::Max(
							100.0f,
							RestartLiveGoalKickIdealPassDistance
						)
						: bFreeKick
							? FMath::Max(
								100.0f,
								RestartLiveFreeKickIdealPassDistance
							)
							: 900.0f
				);
			const float PassDistancePenaltyWeight = bGoalKick
				? RestartLiveGoalKickPassDistancePenaltyWeight
				: bFreeKick
					? RestartLiveFreeKickPassDistancePenaltyWeight
					: 0.16f;
			Threat.ThreatScore =
				1000.0f -
				FMath::Abs(
					DistanceFromRestart - IdealPassDistance
				) * FMath::Max(0.0f, PassDistancePenaltyWeight);
		}

		if (!IsOpponentBlockingLaneBetweenLocations(
			ActiveRestartTeam,
			RestartBallLocation,
			Threat.TargetLocation,
			FMath::Max(0.0f, RestartReceiverAerialLaneHalfWidth)
		))
		{
			Threat.ThreatScore += 150.0f;
		}

		const ESoccerPlayerRole PlayerRole =
			CandidateAttacker->GetPlayerRole();
		if (bGoalKick)
		{
			if (PlayerRole == ESoccerPlayerRole::Defender)
			{
				Threat.ThreatScore += 100.0f;
			}
			else if (PlayerRole == ESoccerPlayerRole::Midfielder)
			{
				Threat.ThreatScore += 70.0f;
			}
			else if (PlayerRole == ESoccerPlayerRole::Forward)
			{
				Threat.ThreatScore += 40.0f;
			}
		}
		else if (PlayerRole == ESoccerPlayerRole::Forward)
		{
			Threat.ThreatScore += 100.0f;
		}
		else if (PlayerRole == ESoccerPlayerRole::Midfielder)
		{
			Threat.ThreatScore += 70.0f;
		}

		const float SafeHumanCoverageRadius = FMath::Max(
			20.0f,
			RestartLiveHumanCoverageRadius
		) * FMath::Clamp(
			RestartLiveHumanCoverageCredit,
			0.0f,
			1.0f
		);
		Threat.bCoveredByHuman =
			IsValid(HumanDefender) &&
			SafeHumanCoverageRadius > 0.0f &&
			FVector::Dist2D(
				HumanCoverageLocation,
				Threat.TargetLocation
			) <= SafeHumanCoverageRadius;

		Threats.Add(Threat);
	}

	Threats.Sort(
		[](const FRestartLiveThreat& A, const FRestartLiveThreat& B)
		{
			if (!FMath::IsNearlyEqual(A.ThreatScore, B.ThreatScore, 0.1f))
			{
				return A.ThreatScore > B.ThreatScore;
			}

			const uint32 AId = IsValid(A.Character)
				? A.Character->GetUniqueID()
				: MAX_uint32;
			const uint32 BId = IsValid(B.Character)
				? B.Character->GetUniqueID()
				: MAX_uint32;
			return AId < BId;
		}
	);

	TArray<const ASoccerAICharacter*> DefendingCharacters;
	ActiveRestartLiveDefensivePlans.GetKeys(DefendingCharacters);
	DefendingCharacters.RemoveAll(
		[](const ASoccerAICharacter* Character)
		{
			return !IsValid(Character);
		}
	);
	DefendingCharacters.Sort(
		[](const ASoccerAICharacter& A, const ASoccerAICharacter& B)
		{
			return A.GetUniqueID() < B.GetUniqueID();
		}
	);

	auto FindThreat = [&Threats](ASoccerCharacterBase* Character)
		-> const FRestartLiveThreat*
	{
		for (const FRestartLiveThreat& Threat : Threats)
		{
			if (Threat.Character == Character)
			{
				return &Threat;
			}
		}
		return nullptr;
	};

	auto BuildMarkTarget = [
		this,
		bCornerKick,
		bGoalKick,
		bFreeKick,
		RestartBallLocation,
		DefendingGoalLocation
	](
		const ASoccerAICharacter* DefendingCharacter,
		const FRestartLivePositioningPlan& Plan,
		const FRestartLiveThreat& Threat
	)
	{
		FVector MarkingReferenceDirection =
			(bCornerKick ? DefendingGoalLocation : RestartBallLocation) -
			Threat.TargetLocation;
		MarkingReferenceDirection.Z = 0.0f;
		MarkingReferenceDirection =
			MarkingReferenceDirection.GetSafeNormal();
		if (MarkingReferenceDirection.IsNearlyZero())
		{
			MarkingReferenceDirection =
				-GetFieldAttackDirectionForTeam(ActiveRestartTeam);
		}
		const float MarkingDistance = bCornerKick
			? RestartLiveCornerDefenderGoalSideDistance
			: bGoalKick
				? RestartLiveGoalKickDefenderBallSideDistance
				: bFreeKick
					? RestartLiveFreeKickDefenderBallSideDistance
					: RestartLiveDefenderMarkingDistance;

		FVector DesiredMarkTarget =
			Threat.TargetLocation +
			MarkingReferenceDirection * FMath::Max(
				20.0f,
				MarkingDistance
			);
		DesiredMarkTarget = FMath::Lerp(
			DesiredMarkTarget,
			Plan.BaseTargetLocation,
			FMath::Clamp(
				RestartLiveDefensiveShapeRetention,
				0.0f,
				1.0f
			)
		);
		DesiredMarkTarget = SanitizeActiveRestartLivePositioningTarget(
			DefendingCharacter,
			DesiredMarkTarget
		);
		if (bGoalKick)
		{
			return BuildPenaltyAreaRestartOpponentMoveLocation(
				DefendingCharacter,
				DesiredMarkTarget
			);
		}
		if (bFreeKick)
		{
			return FreeKickRestart.BuildLiveDefenderMoveLocation(
				*this,
				DefendingCharacter,
				DesiredMarkTarget
			);
		}

		DesiredMarkTarget = BuildCircularRestartOpponentMoveLocation(
			DefendingCharacter,
			DesiredMarkTarget,
			RestartBallLocation,
			bCornerKick
				? CornerKickOpponentRequiredDistance
				: ThrowInOpponentRequiredDistance,
			bCornerKick
				? CornerKickOpponentMoveExtraDistance
				: ThrowInOpponentMoveExtraDistance
		);
		return SanitizeActiveRestartLivePositioningTarget(
			DefendingCharacter,
			DesiredMarkTarget
		);
	};

	TSet<ASoccerCharacterBase*> AssignedThreats;
	TSet<const ASoccerAICharacter*> RetainedDefenders;

	for (const ASoccerAICharacter* DefendingCharacter : DefendingCharacters)
	{
		FRestartLivePositioningPlan* Plan =
			ActiveRestartLiveDefensivePlans.Find(DefendingCharacter);
		if (Plan == nullptr)
		{
			continue;
		}

		ASoccerCharacterBase* PreviousMarkedAttacker =
			Plan->MarkedAttacker.Get();
		const FRestartLiveThreat* PreviousThreat =
			FindThreat(PreviousMarkedAttacker);
		if (
			PreviousThreat != nullptr &&
			!PreviousThreat->bCoveredByHuman &&
			CurrentWorldTime < Plan->MarkCommitUntilWorldTime &&
			!AssignedThreats.Contains(PreviousMarkedAttacker)
		)
		{
			AssignedThreats.Add(PreviousMarkedAttacker);
			RetainedDefenders.Add(DefendingCharacter);
			Plan->CommittedTargetLocation = BuildMarkTarget(
				DefendingCharacter,
				*Plan,
				*PreviousThreat
			);
		}
	}

	const float SafeMinimumMarkHold = FMath::Max(
		0.10f,
		RestartLiveDefenderMarkMinHoldTime
	);
	const float SafeMaximumMarkHold = FMath::Max(
		SafeMinimumMarkHold,
		RestartLiveDefenderMarkMaxHoldTime
	);

	for (const ASoccerAICharacter* DefendingCharacter : DefendingCharacters)
	{
		if (!IsValid(DefendingCharacter))
		{
			ActiveRestartLiveDefensivePlans.Remove(DefendingCharacter);
			continue;
		}

		FRestartLivePositioningPlan* Plan =
			ActiveRestartLiveDefensivePlans.Find(DefendingCharacter);
		if (Plan == nullptr || RetainedDefenders.Contains(DefendingCharacter))
		{
			continue;
		}

		ASoccerCharacterBase* PreviousMarkedAttacker =
			Plan->MarkedAttacker.Get();
		const FRestartLiveThreat* BestThreat = nullptr;
		float BestAssignmentScore = -BIG_NUMBER;

		for (const FRestartLiveThreat& Threat : Threats)
		{
			if (
				!IsValid(Threat.Character) ||
				Threat.bCoveredByHuman ||
				AssignedThreats.Contains(Threat.Character)
			)
			{
				continue;
			}

			float AssignmentScore =
				Threat.ThreatScore -
				FVector::Dist2D(
					DefendingCharacter->GetActorLocation(),
					Threat.TargetLocation
				) * 0.18f;
			if (Threat.Character == PreviousMarkedAttacker)
			{
				AssignmentScore += FMath::Max(
					0.0f,
					RestartLiveDefenderMarkRetentionBonus
				);
			}

			if (AssignmentScore > BestAssignmentScore)
			{
				BestAssignmentScore = AssignmentScore;
				BestThreat = &Threat;
			}
		}

		if (BestThreat == nullptr)
		{
			Plan->MarkedAttacker.Reset();
			Plan->MarkCommitUntilWorldTime = -1000.0f;
			Plan->CommittedTargetLocation = Plan->BaseTargetLocation;
			continue;
		}

		Plan->MarkedAttacker = BestThreat->Character;
		AssignedThreats.Add(BestThreat->Character);
		FRandomStream HoldRandom(BuildActiveRestartLivePositioningSeed(
			DefendingCharacter,
			ActiveRestartLiveDefensiveDecisionIndex,
			3001
		));
		Plan->MarkCommitUntilWorldTime =
			CurrentWorldTime +
			HoldRandom.FRandRange(
				SafeMinimumMarkHold,
				SafeMaximumMarkHold
			);
		Plan->CommittedTargetLocation = BuildMarkTarget(
			DefendingCharacter,
			*Plan,
			*BestThreat
		);
	}

	ActiveRestartLiveDefensiveDecisionIndex++;
	const float SafeMinimumDecisionInterval = FMath::Max(
		0.05f,
		RestartLiveDefenseDecisionMinInterval
	);
	const float SafeMaximumDecisionInterval = FMath::Max(
		SafeMinimumDecisionInterval,
		RestartLiveDefenseDecisionMaxInterval
	);
	FRandomStream IntervalRandom(BuildActiveRestartLivePositioningSeed(
		nullptr,
		ActiveRestartLiveDefensiveDecisionIndex,
		4001
	));
	ActiveRestartLiveNextDefensiveDecisionTime =
		CurrentWorldTime +
		IntervalRandom.FRandRange(
			SafeMinimumDecisionInterval,
			SafeMaximumDecisionInterval
		);
}

void ASoccerMatchManager::UpdateActiveRestartLivePositioning(float DeltaTime)
{
	(void)DeltaTime;

	if (!bActiveRestartLivePositioning)
	{
		return;
	}

	const bool bSupportedRestart =
		(
			ActiveRestartType == ESoccerRestartType::ThrowIn &&
			bEnableThrowInLivePositioning
		) ||
		(
			ActiveRestartType == ESoccerRestartType::CornerKick &&
			bEnableCornerKickLivePositioning
		) ||
		(
			ActiveRestartType == ESoccerRestartType::GoalKick &&
			bEnableGoalKickLivePositioning
		) ||
		(
			ActiveRestartType == ESoccerRestartType::OffsideFreeKick &&
			bEnableOffsideFreeKickLivePositioning
		) ||
		(
			ActiveRestartType == ESoccerRestartType::DirectFreeKick &&
			bEnableDirectFreeKickLivePositioning
		);
	if (
		!bEnableRestartLivePositioning ||
		!bSupportedRestart ||
		!IsRestartContextActive()
	)
	{
		ResetActiveRestartLivePositioning();
		return;
	}

	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	if (!bActiveRestartLivePositioningLocked)
	{
		const float CurrentWorldTime = World->GetTimeSeconds();
		UpdateActiveRestartLiveAttackingPlans(CurrentWorldTime, false);
		UpdateActiveRestartLiveDefensivePlans(CurrentWorldTime, false);
	}

	DrawActiveRestartLivePositioningDebug();
}

void ASoccerMatchManager::CommitBestActiveRestartLiveReceiver()
{
	const bool bCornerKick =
		ActiveRestartType == ESoccerRestartType::CornerKick;
	const bool bGoalKick =
		ActiveRestartType == ESoccerRestartType::GoalKick;
	const bool bFreeKick =
		ActiveRestartType == ESoccerRestartType::OffsideFreeKick ||
		ActiveRestartType == ESoccerRestartType::DirectFreeKick;
	const bool bGoalLineKick = bCornerKick || bGoalKick;
	ASoccerAICharacter* RestartTakerAI = bFreeKick
		? FreeKickRestart.GetTaker()
		: bGoalLineKick
			? GoalLineRestart.GetTaker()
			: ThrowInTakerAI;
	if (
		!IsActiveRestartLivePositioningActive() ||
		!IsValid(RestartTakerAI)
	)
	{
		return;
	}

	const ASoccerAICharacter* BestReceiver = nullptr;
	float BestReceiverScore = -BIG_NUMBER;

	for (const TPair<const ASoccerAICharacter*, FRestartLivePositioningPlan>& Pair :
		ActiveRestartLiveAttackingPlans)
	{
		const ASoccerAICharacter* CandidateReceiver = Pair.Key;
		if (
			!IsValid(CandidateReceiver) ||
			CandidateReceiver == RestartTakerAI ||
			CandidateReceiver->GetTeam() != ActiveRestartTeam ||
			CandidateReceiver->GetPlayerRole() ==
				ESoccerPlayerRole::Goalkeeper
		)
		{
			continue;
		}

		const FVector CandidateTarget =
			Pair.Value.CommittedTargetLocation;
		float CandidateScore = ScoreRestartPassReceiverCandidate(
			ActiveRestartTeam,
			RestartTakerAI,
			CandidateReceiver,
			CandidateTarget,
			true
		);
		if (CandidateScore <= -BIG_NUMBER * 0.5f)
		{
			CandidateScore = Pair.Value.LastEvaluatedScore - 800.0f;
		}
		CandidateScore -= FVector::Dist2D(
			CandidateReceiver->GetActorLocation(),
			CandidateTarget
		) * 0.20f;

		if (
			CandidateScore > BestReceiverScore ||
			(
				FMath::IsNearlyEqual(
					CandidateScore,
					BestReceiverScore,
					0.1f
				) &&
				(
					BestReceiver == nullptr ||
					CandidateReceiver->GetUniqueID() <
						BestReceiver->GetUniqueID()
				)
			)
		)
		{
			BestReceiver = CandidateReceiver;
			BestReceiverScore = CandidateScore;
		}
	}

	if (!IsValid(BestReceiver))
	{
		return;
	}

	ASoccerAICharacter* PreviousReceiver = bFreeKick
		? FreeKickRestart.GetReceiver()
		: bGoalLineKick
			? GoalLineRestart.GetReceiver()
			: ThrowInReceiverAI;
	ASoccerAICharacter* CommittedReceiver =
		const_cast<ASoccerAICharacter*>(BestReceiver);
	const FRestartLivePositioningPlan* ReceiverPlan =
		ActiveRestartLiveAttackingPlans.Find(BestReceiver);
	const FVector CommittedReceiverLocation = ReceiverPlan != nullptr
		? ReceiverPlan->CommittedTargetLocation
		: CommittedReceiver->GetActorLocation();
	if (bFreeKick)
	{
		FreeKickRestart.CommitLiveReceiver(
			CommittedReceiver,
			CommittedReceiverLocation
		);
	}
	else if (bGoalLineKick)
	{
		if (bCornerKick)
		{
			GoalLineRestart.SetCornerParticipants(
				GoalLineRestart.GetTaker(),
				CommittedReceiver
			);
		}
		else
		{
			GoalLineRestart.SetGoalKickParticipants(
				GoalLineRestart.GetTaker(),
				CommittedReceiver
			);
		}
	}
	else
	{
		ThrowInReceiverAI = CommittedReceiver;
	}

	if (ReceiverPlan != nullptr)
	{
		if (bGoalLineKick)
		{
			GoalLineRestart.ReceiverMoveLocation =
				ReceiverPlan->CommittedTargetLocation;
		}
		else if (!bFreeKick)
		{
			ThrowInReceiverMoveLocation =
				ReceiverPlan->CommittedTargetLocation;
		}
	}

	if (PreviousReceiver != CommittedReceiver)
	{
		ASoccerDebugManager::Message(
			this,
			ESoccerDebugCategory::Restarts,
			FString::Printf(
				TEXT("%s: receptor dinamico elegido %s"),
				bCornerKick
					? TEXT("CORNER")
					: bGoalKick
						? TEXT("SAQUE DE ARCO")
						: ActiveRestartType == ESoccerRestartType::DirectFreeKick
							? TEXT("TIRO LIBRE")
							: ActiveRestartType == ESoccerRestartType::OffsideFreeKick
								? TEXT("OFFSIDE")
								: TEXT("LATERAL"),
				*CommittedReceiver->GetName()
			),
			FColor::Green
		);
	}
}

void ASoccerMatchManager::DrawActiveRestartLivePositioningDebug() const
{
	if (
		!bDrawRestartLivePositioningDebug ||
		!IsActiveRestartLivePositioningActive()
	)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	for (const TPair<const ASoccerAICharacter*, FRestartLivePositioningPlan>& Pair :
		ActiveRestartLiveAttackingPlans)
	{
		if (!IsValid(Pair.Key))
		{
			continue;
		}

		DrawDebugLine(
			World,
			Pair.Key->GetActorLocation(),
			Pair.Value.CommittedTargetLocation,
			FColor::Green,
			false,
			0.0f,
			0,
			2.0f
		);
		DrawDebugSphere(
			World,
			Pair.Value.CommittedTargetLocation,
			28.0f,
			8,
			FColor::Green,
			false,
			0.0f,
			0,
			2.0f
		);
	}

	for (const TPair<const ASoccerAICharacter*, FRestartLivePositioningPlan>& Pair :
		ActiveRestartLiveDefensivePlans)
	{
		if (!IsValid(Pair.Key))
		{
			continue;
		}

		DrawDebugLine(
			World,
			Pair.Key->GetActorLocation(),
			Pair.Value.CommittedTargetLocation,
			FColor::Orange,
			false,
			0.0f,
			0,
			2.0f
		);
		DrawDebugSphere(
			World,
			Pair.Value.CommittedTargetLocation,
			28.0f,
			8,
			FColor::Orange,
			false,
			0.0f,
			0,
			2.0f
		);

		ASoccerCharacterBase* MarkedAttacker =
			Pair.Value.MarkedAttacker.Get();
		if (IsValid(MarkedAttacker))
		{
			DrawDebugLine(
				World,
				Pair.Value.CommittedTargetLocation,
				GetActiveRestartLiveThreatLocation(MarkedAttacker),
				FColor::Red,
				false,
				0.0f,
				0,
				1.5f
			);
		}
	}
}

FVector ASoccerMatchManager::GetActiveRestartMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsRestartContextActive() || !IsValid(SoccerAICharacter))
	{
		return FVector::ZeroVector;
	}

	// Final movement phases replace the previously captured tactical target.
	if (IsKickoffFinalRunActiveForCharacter(SoccerAICharacter))
	{
		return GetKickoffMoveLocation(SoccerAICharacter);
	}

	if (IsOffsideRestartFinalRunActiveForCharacter(SoccerAICharacter))
	{
		return GetOffsideRestartMoveLocation(SoccerAICharacter);
	}

	if (IsGoalKickTakerFinalApproach(SoccerAICharacter))
	{
		return GetGoalLineRestartMoveLocation(SoccerAICharacter);
	}

	if (IsActiveRestartLivePositioningActive())
	{
		if (const FRestartLivePositioningPlan* AttackingPlan =
			ActiveRestartLiveAttackingPlans.Find(SoccerAICharacter))
		{
			if (!AttackingPlan->CommittedTargetLocation.IsNearlyZero())
			{
				return AttackingPlan->CommittedTargetLocation;
			}
		}

		if (const FRestartLivePositioningPlan* DefensivePlan =
			ActiveRestartLiveDefensivePlans.Find(SoccerAICharacter))
		{
			if (!DefensivePlan->CommittedTargetLocation.IsNearlyZero())
			{
				return DefensivePlan->CommittedTargetLocation;
			}
		}
	}

	if (!bCapturingActiveRestartAITargetLocations)
	{
		if (const FVector* AssignedLocation =
			ActiveRestartAITargetLocations.Find(SoccerAICharacter))
		{
			return *AssignedLocation;
		}
	}

	return BuildActiveRestartMoveLocation(SoccerAICharacter);
}

FVector ASoccerMatchManager::BuildActiveRestartMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsRestartContextActive() || !IsValid(SoccerAICharacter))
	{
		return FVector::ZeroVector;
	}

	switch (ActiveRestartType)
	{
	case ESoccerRestartType::Kickoff:
		return GetKickoffMoveLocation(SoccerAICharacter);

	case ESoccerRestartType::OffsideFreeKick:
	case ESoccerRestartType::DirectFreeKick:
		return GetOffsideRestartMoveLocation(SoccerAICharacter);

	case ESoccerRestartType::PenaltyKick:
		return BuildPenaltyKickMoveLocation(SoccerAICharacter);

	case ESoccerRestartType::ThrowIn:
		return GetThrowInMoveLocation(SoccerAICharacter);

	case ESoccerRestartType::CornerKick:
	case ESoccerRestartType::GoalKick:
		return GetGoalLineRestartMoveLocation(SoccerAICharacter);

	case ESoccerRestartType::None:
	default:
		return FVector::ZeroVector;
	}
}

void ASoccerMatchManager::CaptureActiveRestartAITargetLocations(
	bool bLegalPhase
)
{
	if (!IsRestartContextActive())
	{
		return;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return;
	}

	if (
		(ActiveRestartType == ESoccerRestartType::OffsideFreeKick ||
		 ActiveRestartType == ESoccerRestartType::DirectFreeKick) &&
		bLegalPhase &&
		!FreeKickRestart.IsFinalRunActive()
		)
	{
		FreeKickRestart.RecalculateRunUpGeometry(*this);
	}

	if (
		ActiveRestartType == ESoccerRestartType::GoalKick &&
		!GoalLineRestart.bGoalKickFinalRunActive
		)
	{
		RecalculateGoalLineRestartGeometry();
	}

	bCapturingActiveRestartAITargetLocations = true;
	ActiveRestartAITargetLocations.Empty();

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		const ASoccerAICharacter* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		const FVector TargetLocation =
			BuildActiveRestartMoveLocation(Candidate);

		if (!TargetLocation.IsNearlyZero())
		{
			ActiveRestartAITargetLocations.Add(
				Candidate,
				TargetLocation
			);
		}
	}

	bCapturingActiveRestartAITargetLocations = false;
	bActiveRestartPreviousLegalConditionsSatisfied = bLegalPhase;
	ActiveRestartLastPositioningRecoveryTime = World->GetTimeSeconds();
	ResetActiveRestartReadyHold();
}

float ASoccerMatchManager::GetActiveRestartAcceptanceRadius(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return RestartDefaultBotAcceptanceRadius;
	}

	switch (ActiveRestartType)
	{
	case ESoccerRestartType::Kickoff:
		return
			MatchPlayState == ESoccerMatchPlayState::KickoffTaking &&
			SoccerAICharacter == KickoffTakerAI
			? KickoffRunUpAcceptanceRadius
			: KickoffHomeAcceptanceRadius;

	case ESoccerRestartType::OffsideFreeKick:
	case ESoccerRestartType::DirectFreeKick:
		if (FreeKickRestart.IsDefensiveWallMember(SoccerAICharacter))
		{
			return FMath::Clamp(
				FreeKickWallReadyAcceptanceRadius,
				1.0f,
				80.0f
			);
		}
		if (SoccerAICharacter == FreeKickRestart.GetTaker())
		{
			return FreeKickRestart.IsHumanTakerClaimed()
				? RestartDefaultBotAcceptanceRadius
				: OffsideRestartRunUpAcceptanceRadius;
		}
		if (SoccerAICharacter == FreeKickRestart.GetReceiver())
		{
			return OffsideRestartReceiverReadyDistance;
		}
		break;

	case ESoccerRestartType::ThrowIn:
		if (SoccerAICharacter == ThrowInTakerAI)
		{
			return
				(bThrowInHumanTakerClaimed || bThrowInHumanTakerCommitted)
				? RestartDefaultBotAcceptanceRadius
				: ThrowInPickupReadyDistance;
		}
		if (SoccerAICharacter == ThrowInReceiverAI)
		{
			return ThrowInReceiverReadyDistance;
		}
		break;

	case ESoccerRestartType::CornerKick:
		if (SoccerAICharacter == GoalLineRestart.TakerAI)
		{
			return IsNonFreeKickHumanTakerClaimedFor(ESoccerRestartType::CornerKick)
				? RestartDefaultBotAcceptanceRadius
				: GoalLineRestartTakerReadyDistance;
		}
		if (SoccerAICharacter == GoalLineRestart.ReceiverAI)
		{
			return GoalLineRestartReceiverReadyDistance;
		}
		break;

	case ESoccerRestartType::GoalKick:
		if (SoccerAICharacter == GoalLineRestart.TakerAI)
		{
			return IsNonFreeKickHumanTakerClaimedFor(ESoccerRestartType::GoalKick)
				? RestartDefaultBotAcceptanceRadius
				: GoalKickRunUpAcceptanceRadius;
		}
		if (SoccerAICharacter == GoalLineRestart.ReceiverAI)
		{
			return GoalLineRestartReceiverReadyDistance;
		}
		break;

	case ESoccerRestartType::PenaltyKick:
		if (PenaltyKickRestart.IsDefendingGoalkeeper(SoccerAICharacter))
		{
			return GetPenaltyKickGoalkeeperMoveAcceptanceRadius();
		}
		if (!PenaltyKickRestart.IsTaker(SoccerAICharacter))
		{
			return FMath::Max(
				5.0f,
				PenaltyKickOtherPlayersMoveAcceptanceRadius
			);
		}
		break;

	case ESoccerRestartType::None:
	default:
		break;
	}

	return RestartDefaultBotAcceptanceRadius;
}

bool ASoccerMatchManager::IsActiveRestartCharacterSettled(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsRestartContextActive() || !IsValid(SoccerAICharacter))
	{
		return false;
	}

	const FVector TargetLocation =
		GetActiveRestartMoveLocation(SoccerAICharacter);

	// Conserva el comportamiento previo de AreAllActiveRestartBotsSettled():
	// un personaje sin destino asignado no bloquea la reanudacion.
	if (TargetLocation.IsNearlyZero())
	{
		return true;
	}

	const float AcceptanceRadius =
		GetActiveRestartAcceptanceRadius(SoccerAICharacter);

	if (
		FVector::Dist2D(
			SoccerAICharacter->GetActorLocation(),
			TargetLocation
		) > AcceptanceRadius
		)
	{
		return false;
	}

	const UCharacterMovementComponent* Movement =
		SoccerAICharacter->GetCharacterMovement();

	return
		Movement == nullptr ||
		Movement->Velocity.Size2D() <= RestartReadyMaximumBotSpeed;
}

bool ASoccerMatchManager::AreAllActiveRestartBotsSettled() const
{
	if (!IsRestartContextActive())
	{
		return false;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		const ASoccerAICharacter* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		if (!IsActiveRestartCharacterSettled(Candidate))
		{
			return false;
		}
	}

	return true;
}

bool ASoccerMatchManager::AreActiveRestartLegalConditionsSatisfied() const
{
	if (!IsRestartContextActive())
	{
		return false;
	}

	switch (ActiveRestartType)
	{
	case ESoccerRestartType::Kickoff:
		return AreKickoffPlayersInLegalPositions();

	case ESoccerRestartType::OffsideFreeKick:
	case ESoccerRestartType::DirectFreeKick:
		// Free kicks use a bot-only clearance buffer to avoid repeatedly
		// toggling legal/illegal as an opponent settles on the circle edge.
		return FreeKickRestart.AreOpponentsClear(*this);

	case ESoccerRestartType::ThrowIn:
	case ESoccerRestartType::CornerKick:
	case ESoccerRestartType::GoalKick:
		return AreActiveRestartOpponentsLegal();

	case ESoccerRestartType::PenaltyKick:
		return PenaltyKickRestart.AreNonParticipantsInLegalPositions(*this);

	case ESoccerRestartType::None:
	default:
		return false;
	}
}

bool ASoccerMatchManager::UpdateActiveRestartReadiness(
	float SetupStartTime,
	float MinimumSetupTime
)
{
	UWorld* World = GetWorld();

	if (!IsRestartContextActive() || World == nullptr)
	{
		ResetActiveRestartReadyHold();
		return false;
	}

	const float CurrentTime = World->GetTimeSeconds();

	if (CurrentTime - SetupStartTime < MinimumSetupTime)
	{
		ResetActiveRestartReadyHold();
		return false;
	}

	// Free-kick defenders first finish one committed escape from the protected
	// circle. After reaching that point they may make at most one tactical
	// reposition, and only if its complete NavMesh path remains legal.
	if (
		(ActiveRestartType == ESoccerRestartType::OffsideFreeKick ||
		 ActiveRestartType == ESoccerRestartType::DirectFreeKick) &&
		FreeKickRestart.UpdateOpponentPositioningAfterEscape(*this)
		)
	{
		const bool bCurrentLegalConditionsSatisfied =
			AreActiveRestartLegalConditionsSatisfied();

		CaptureActiveRestartAITargetLocations(
			bCurrentLegalConditionsSatisfied
		);
		return false;
	}

	const bool bLegalConditionsSatisfied =
		AreActiveRestartLegalConditionsSatisfied();

	if (
		bLegalConditionsSatisfied !=
		bActiveRestartPreviousLegalConditionsSatisfied
		)
	{
		// Al pasar de la fase de despeje a la fase legal se toman destinos
		// nuevos y fijos. Asi el ejecutor avanza a la pelota y los demas
		// dejan de perseguir objetivos que se recalculan mientras caminan.
		CaptureActiveRestartAITargetLocations(
			bLegalConditionsSatisfied
		);
		return false;
	}

	if (!bLegalConditionsSatisfied || !AreAllActiveRestartBotsSettled())
	{
		ResetActiveRestartReadyHold();

		if (
			CurrentTime - ActiveRestartLastPositioningRecoveryTime >=
			RestartPositioningRecoveryInterval
			)
		{
			// Recuperacion sin atajos: vuelve a calcular posiciones y rutas,
			// pero el saque sigue bloqueado hasta que todos realmente lleguen.
			CaptureActiveRestartAITargetLocations(
				bLegalConditionsSatisfied
			);
			ActiveRestartLastPositioningRecoveryTime = CurrentTime;
		}

		return false;
	}

	if (ActiveRestartAllBotsReadySince < 0.0f)
	{
		ActiveRestartAllBotsReadySince = CurrentTime;

		ASoccerDebugManager::Message(
			this, ESoccerDebugCategory::Restarts,
			TEXT("REANUDACION: todos los bots acomodados"),
			FColor(180, 180, 180));
	}

	return CurrentTime - ActiveRestartAllBotsReadySince >=
		RestartReadyHoldTime;
}

bool ASoccerMatchManager::IsImmediateDefensiveDangerForTeam(
	ESoccerTeam Team
) const
{
	if (
		MatchPlayState != ESoccerMatchPlayState::Playing ||
		IsRestartContextActive() ||
		!IsValid(SoccerBall)
		)
	{
		return false;
	}

	if (
		PossessionTeam != ESoccerPossessionTeam::None &&
		DoesTeamHavePossession(Team)
		)
	{
		return false;
	}

	const float BallDepthAlpha = GetAttackDepthAlphaForLocation(
		SoccerBall->GetActorLocation(),
		Team
	);

	return BallDepthAlpha <= FMath::Clamp(
		DefensiveEmergencyReactionDepthAlpha,
		0.0f,
		1.0f
	);
}

bool ASoccerMatchManager::IsDangerousLooseBallEmergencyForTeam(
	ESoccerTeam Team
) const
{
	return
		PossessionTeam == ESoccerPossessionTeam::None &&
		!IsValid(PossessingCharacter) &&
		IsImmediateDefensiveDangerForTeam(Team);
}

bool ASoccerMatchManager::TryGetDangerousLooseBallEmergencyDefendingTeam(
	ESoccerTeam& OutDefendingTeam
) const
{
	const bool bPlayerTeamEmergency =
		IsDangerousLooseBallEmergencyForTeam(ESoccerTeam::PlayerTeam);
	const bool bOpponentTeamEmergency =
		IsDangerousLooseBallEmergencyForTeam(ESoccerTeam::OpponentTeam);

	if (!bPlayerTeamEmergency && !bOpponentTeamEmergency)
	{
		return false;
	}

	if (bPlayerTeamEmergency && !bOpponentTeamEmergency)
	{
		OutDefendingTeam = ESoccerTeam::PlayerTeam;
		return true;
	}

	if (bOpponentTeamEmergency && !bPlayerTeamEmergency)
	{
		OutDefendingTeam = ESoccerTeam::OpponentTeam;
		return true;
	}

	const float PlayerDepth = GetAttackDepthAlphaForLocation(
		SoccerBall->GetActorLocation(),
		ESoccerTeam::PlayerTeam
	);
	const float OpponentDepth = GetAttackDepthAlphaForLocation(
		SoccerBall->GetActorLocation(),
		ESoccerTeam::OpponentTeam
	);

	OutDefendingTeam =
		PlayerDepth <= OpponentDepth
		? ESoccerTeam::PlayerTeam
		: ESoccerTeam::OpponentTeam;

	return true;
}

bool ASoccerMatchManager::IsTeamCurrentlyAttacking(ESoccerTeam Team) const
{
	ESoccerTeam EmergencyDefendingTeam = ESoccerTeam::PlayerTeam;
	if (
		TryGetDangerousLooseBallEmergencyDefendingTeam(
			EmergencyDefendingTeam
		)
		)
	{
		return Team != EmergencyDefendingTeam;
	}

	return HasActiveAttack() && GetCurrentAttackingTeam() == Team;
}

bool ASoccerMatchManager::IsTeamCurrentlyDefending(ESoccerTeam Team) const
{
	ESoccerTeam EmergencyDefendingTeam = ESoccerTeam::PlayerTeam;
	if (
		TryGetDangerousLooseBallEmergencyDefendingTeam(
			EmergencyDefendingTeam
		)
		)
	{
		return Team == EmergencyDefendingTeam;
	}

	return HasActiveAttack() && GetCurrentAttackingTeam() != Team;
}

FVector ASoccerMatchManager::GetGoalkeeperMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (SoccerAICharacter == nullptr)
	{
		return FVector::ZeroVector;
	}

	AActor* HomePositionActor = SoccerAICharacter->GetHomePositionActor();

	if (HomePositionActor == nullptr)
	{
		return SoccerAICharacter->GetActorLocation();
	}

	const ESoccerTeam Team = SoccerAICharacter->GetTeam();
	const FVector OwnGoalCenter = GetOwnGoalReferenceLocation(Team);
	FVector InwardDirection = GetFieldAttackDirectionForTeam(Team);
	FVector LateralDirection = GetFieldRightDirectionForTeam(Team);

	if (InwardDirection.IsNearlyZero())
	{
		InwardDirection = FVector::ForwardVector;
	}
	if (LateralDirection.IsNearlyZero())
	{
		LateralDirection = FVector::RightVector;
	}

	const FVector HomeLocation = GetTeamRebasedFieldReferenceLocation(
		Team,
		HomePositionActor->GetActorLocation()
	);
	const float CharacterZ = SoccerAICharacter->GetActorLocation().Z;
	const float HomeDepthFromGoalLine = FMath::Max(
		0.0f,
		FVector::DotProduct(HomeLocation - OwnGoalCenter, InwardDirection)
	);

	FSoccerGoalkeeperPositioningConfig6AA Config;
	Config.bDynamicDepth = bUseGoalkeeperDynamicDepth;
	Config.MaximumDepth = GoalkeeperDynamicMaximumDepthFromGoal;
	Config.FullDepthDistance = GoalkeeperDynamicDepthFullBallDistance;
	Config.LateralRange = GoalkeeperLateralMoveRange;
	Config.BallFollowAlpha = GoalkeeperBallFollowAlpha;
	Config.PostSafetyMargin = GoalkeeperPostSafetyMargin;
	Config.FullCoverageAngle = GoalkeeperFullLateralCoverageAngleDegrees;
	Config.ResponseExponent = GoalkeeperLateralResponseExponent;
	Config.NearFollowDepth = GoalkeeperNearGoalFullFollowDepth;
	Config.FarFollowDepth = GoalkeeperFarGoalBaseFollowDepth;

	return FSoccerGoalkeeperPositioningShared6AA::Calculate(
		OwnGoalCenter, InwardDirection, LateralDirection,
		HomeDepthFromGoalLine, CharacterZ, SoccerBall, Config,
		MatchPlayState == ESoccerMatchPlayState::Playing);
}

FVector ASoccerMatchManager::GetShotTargetLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (SoccerAICharacter == nullptr)
	{
		return FVector::ZeroVector;
	}

	if (IsValid(SoccerField))
	{
		return SoccerField->GetGoalCenterWorldLocation(
			GetOpponentGoalLineSign(SoccerAICharacter->GetTeam())
		);
	}

	// Compatibility fallback for a malformed level with no ASoccerField.
	// It intentionally does not restore the removed Target Point path.
	FVector FallbackLocation =
		SoccerAICharacter->GetActorLocation() +
		SoccerAICharacter->GetActorForwardVector() *
		AttackFallbackForwardDistance;

	return FallbackLocation;
}

FVector ASoccerMatchManager::GetOpenPlayCarryIntentTargetLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return FVector::ZeroVector;
	}

	const FVector DefaultTarget =
		GetShotTargetLocation(SoccerAICharacter);

	const ESoccerTeam Team = SoccerAICharacter->GetTeam();

	if (
		!ShouldApplyCollectiveTacticsToOpenPlay(Team) ||
		!IsTeamCurrentlyAttacking(Team)
		)
	{
		return DefaultTarget;
	}

	const FSoccerTeamTacticalPlan& TacticalPlan =
		GetTacticalPlanForTeamInternal(Team);

	if (TacticalPlan.AttackChannel == ESoccerAttackChannel::Balanced)
	{
		return DefaultTarget;
	}

	const FVector OwnGoalLocation = GetOwnGoalReferenceLocation(Team);
	const FVector OpponentGoalLocation = GetOpponentGoalReferenceLocation(Team);

	FVector AttackDirection = OpponentGoalLocation - OwnGoalLocation;
	AttackDirection.Z = 0.0f;

	const float FieldLength = AttackDirection.Size2D();

	if (FieldLength <= KINDA_SMALL_NUMBER)
	{
		return DefaultTarget;
	}

	AttackDirection /= FieldLength;

	const FVector RightDirection = GetFieldRightDirectionForTeam(Team);

	if (RightDirection.IsNearlyZero())
	{
		return DefaultTarget;
	}

	const float CurrentDepth = FVector::DotProduct(
		SoccerAICharacter->GetActorLocation() - OwnGoalLocation,
		AttackDirection
	);

	// Once the carrier is already in the finishing zone, the actual goal target
	// must win over a preferred build-up channel so the grid never steers him
	// backward just to return to the selected lane.
	if (CurrentDepth >= FieldLength - 650.0f)
	{
		return DefaultTarget;
	}

	const float DesiredDepth = FMath::Clamp(
		CurrentDepth +
			SoccerFieldDimensions::ScaleAuthoredLongitudinalDistance(
				CollectiveAttackChannelCarryLookAheadDistance
			),
		120.0f,
		FieldLength - 320.0f
	);

	float DesiredLateral = 0.0f;
	const float WidthScale = GetCollectiveAttackWidthScale(Team);

	const float ScaledCarryLateralOffset =
		SoccerFieldDimensions::ScaleAuthoredLateralDistance(
			CollectiveAttackChannelCarryLateralOffset
		);

	if (TacticalPlan.AttackChannel == ESoccerAttackChannel::Left)
	{
		DesiredLateral = -ScaledCarryLateralOffset * WidthScale;
	}
	else if (TacticalPlan.AttackChannel == ESoccerAttackChannel::Right)
	{
		DesiredLateral = ScaledCarryLateralOffset * WidthScale;
	}

	FVector TargetLocation =
		OwnGoalLocation +
		AttackDirection * DesiredDepth +
		RightDirection * DesiredLateral;

	TargetLocation.Z = SoccerAICharacter->GetActorLocation().Z;

	return TargetLocation;
}

FVector ASoccerMatchManager::GetOwnGoalCenterLocation(
	ESoccerTeam Team
) const
{
	return GetOwnGoalReferenceLocation(Team);
}


ESoccerMatchPlayState ASoccerMatchManager::GetMatchPlayState() const
{
	return MatchPlayState;
}

int32 ASoccerMatchManager::GetPlayerTeamScore() const
{
	return PlayerTeamScore;
}

int32 ASoccerMatchManager::GetOpponentTeamScore() const
{
	return OpponentTeamScore;
}

ESoccerFormationSystem ASoccerMatchManager::GetFormationSystemForTeam(
	ESoccerTeam Team
) const
{
	return
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamFormationSystem
		: OpponentTeamFormationSystem;
}

void ASoccerMatchManager::SetFormationSystemForTeam(
	ESoccerTeam Team,
	ESoccerFormationSystem FormationSystem
)
{
	const FSoccerFormationDefinition& Definition =
		SoccerFormationLibrary::GetDefinition(FormationSystem);

	if (!SoccerFormationLibrary::IsValidSevenASideDefinition(Definition))
	{
		return;
	}

	const ESoccerFormationSystem PreviousFormationSystem =
		GetFormationSystemForTeam(Team);

	if (PreviousFormationSystem != FormationSystem)
	{
		BeginLiveTacticalShapeTransitionForTeam(Team);
	}

	if (Team == ESoccerTeam::PlayerTeam)
	{
		PlayerTeamFormationSystem = FormationSystem;
	}
	else
	{
		OpponentTeamFormationSystem = FormationSystem;
	}

	RebuildFormationAssignmentsForTeam(
		Team,
		PreviousFormationSystem,
		true
	);

	EnsureSlotTacticalInstructionsForTeam(Team);

	// Either side may be referenced by slot ID in an explicit marking request.
	// Rebuild on the next tactical update instead of keeping stale slot targets.
	ClearExplicitIndividualMarkingAssignmentsForTeam(ESoccerTeam::PlayerTeam);
	ClearExplicitIndividualMarkingAssignmentsForTeam(ESoccerTeam::OpponentTeam);
}

FSoccerFormationDefinition ASoccerMatchManager::GetFormationDefinitionForTeam(
	ESoccerTeam Team
) const
{
	return SoccerFormationLibrary::GetDefinition(
		GetFormationSystemForTeam(Team)
	);
}

const FSoccerTeamTacticalPlan& ASoccerMatchManager::GetTacticalPlanForTeamInternal(
	ESoccerTeam Team
) const
{
	return
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamTacticalPlan
		: OpponentTeamTacticalPlan;
}

FSoccerTeamTacticalPlan ASoccerMatchManager::GetTacticalPlanForTeam(
	ESoccerTeam Team
) const
{
	return GetTacticalPlanForTeamInternal(Team);
}

void ASoccerMatchManager::SetTacticalPlanForTeam(
	ESoccerTeam Team,
	const FSoccerTeamTacticalPlan& TacticalPlan
)
{
	const FSoccerTeamTacticalPlan PreviousPlan =
		GetTacticalPlanForTeamInternal(Team);

	if (!AreTeamTacticalPlansEqual(PreviousPlan, TacticalPlan))
	{
		BeginLiveTacticalShapeTransitionForTeam(Team);
	}

	if (Team == ESoccerTeam::PlayerTeam)
	{
		PlayerTeamTacticalPlan = TacticalPlan;
	}
	else
	{
		OpponentTeamTacticalPlan = TacticalPlan;
	}

	// A live menu change should be reflected at the next role assignment without
	// disturbing any restart setup currently in progress.
	if (
		MatchPlayState == ESoccerMatchPlayState::Playing &&
		!IsRestartContextActive()
		)
	{
		ClearAssignedAI();
	}
}

bool ASoccerMatchManager::ShouldUseCollectiveTacticsForOpenPlay(
	ESoccerTeam Team
) const
{
	return ShouldApplyCollectiveTacticsToOpenPlay(Team);
}

bool ASoccerMatchManager::ShouldApplyCollectiveTacticsToOpenPlay(
	ESoccerTeam Team
) const
{
	(void)Team;

	return
		bUseCollectiveTacticsInOpenPlay &&
		MatchPlayState == ESoccerMatchPlayState::Playing &&
		!IsRestartContextActive();
}

void ASoccerMatchManager::UpdateCollectiveTacticalTransitionTracking()
{
	if (
		!bUseCollectiveTacticsInOpenPlay ||
		MatchPlayState != ESoccerMatchPlayState::Playing ||
		IsRestartContextActive() ||
		PossessionTeam == ESoccerPossessionTeam::None
		)
	{
		return;
	}

	const ESoccerTeam ControlledTeam =
		PossessionTeam == ESoccerPossessionTeam::PlayerTeam
		? ESoccerTeam::PlayerTeam
		: ESoccerTeam::OpponentTeam;

	if (!bHasCollectiveLastControlledPossessionTeam)
	{
		bHasCollectiveLastControlledPossessionTeam = true;
		CollectiveLastControlledPossessionTeam = ControlledTeam;
		return;
	}

	if (ControlledTeam == CollectiveLastControlledPossessionTeam)
	{
		return;
	}

	const UWorld* World = GetWorld();

	if (World == nullptr)
	{
		CollectiveLastControlledPossessionTeam = ControlledTeam;
		return;
	}

	const float CurrentTime = World->GetTimeSeconds();
	const ESoccerTeam LosingTeam = CollectiveLastControlledPossessionTeam;

	if (ControlledTeam == ESoccerTeam::PlayerTeam)
	{
		PlayerTeamLastCollectivePossessionGainTime = CurrentTime;
	}
	else
	{
		OpponentTeamLastCollectivePossessionGainTime = CurrentTime;
	}

	if (LosingTeam == ESoccerTeam::PlayerTeam)
	{
		PlayerTeamLastCollectivePossessionLossTime = CurrentTime;
	}
	else
	{
		OpponentTeamLastCollectivePossessionLossTime = CurrentTime;
	}

	CollectiveLastControlledPossessionTeam = ControlledTeam;
}

bool ASoccerMatchManager::IsCollectiveAttackingTransitionActiveForTeam(
	ESoccerTeam Team
) const
{
	if (
		!ShouldApplyCollectiveTacticsToOpenPlay(Team) ||
		!IsTeamCurrentlyAttacking(Team)
		)
	{
		return false;
	}

	const UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	const float GainTime =
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamLastCollectivePossessionGainTime
		: OpponentTeamLastCollectivePossessionGainTime;

	return
		World->GetTimeSeconds() - GainTime <=
		FMath::Max(0.0f, CollectiveTransitionDuration);
}

bool ASoccerMatchManager::IsCollectiveDefensiveTransitionActiveForTeam(
	ESoccerTeam Team
) const
{
	if (
		!ShouldApplyCollectiveTacticsToOpenPlay(Team) ||
		!IsTeamCurrentlyDefending(Team)
		)
	{
		return false;
	}

	const UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	const float LossTime =
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamLastCollectivePossessionLossTime
		: OpponentTeamLastCollectivePossessionLossTime;

	return
		World->GetTimeSeconds() - LossTime <=
		FMath::Max(0.0f, CollectiveTransitionDuration);
}

float ASoccerMatchManager::GetCollectiveDefensiveBlockDepthOffsetAlpha(
	ESoccerTeam Team
) const
{
	if (!ShouldApplyCollectiveTacticsToOpenPlay(Team))
	{
		return 0.0f;
	}

	const FSoccerTeamTacticalPlan& TacticalPlan =
		GetTacticalPlanForTeamInternal(Team);

	float OffsetAlpha = 0.0f;

	if (TacticalPlan.DefensiveBlock == ESoccerDefensiveBlock::Low)
	{
		OffsetAlpha -= CollectiveDefensiveBlockDepthShiftAlpha;
	}
	else if (TacticalPlan.DefensiveBlock == ESoccerDefensiveBlock::High)
	{
		OffsetAlpha += CollectiveDefensiveBlockDepthShiftAlpha;
	}

	if (IsCollectiveDefensiveTransitionActiveForTeam(Team))
	{
		if (TacticalPlan.DefensiveTransition == ESoccerDefensiveTransition::Regroup)
		{
			OffsetAlpha -= CollectiveRegroupExtraDepthShiftAlpha;
		}
		else if (TacticalPlan.DefensiveTransition == ESoccerDefensiveTransition::CounterPress)
		{
			OffsetAlpha += CollectiveCounterPressExtraDepthShiftAlpha;
		}
	}

	return OffsetAlpha;
}

float ASoccerMatchManager::GetCollectiveAttackWidthScale(ESoccerTeam Team) const
{
	if (!ShouldApplyCollectiveTacticsToOpenPlay(Team))
	{
		return 1.0f;
	}

	const ESoccerAttackingWidth Width =
		GetTacticalPlanForTeamInternal(Team).AttackingWidth;

	if (Width == ESoccerAttackingWidth::Narrow)
	{
		return FMath::Clamp(CollectiveNarrowAttackWidthScale, 0.4f, 1.0f);
	}

	if (Width == ESoccerAttackingWidth::Wide)
	{
		return FMath::Clamp(CollectiveWideAttackWidthScale, 1.0f, 1.8f);
	}

	return 1.0f;
}

float ASoccerMatchManager::GetCollectiveAttackChannelLateralShift(
	ESoccerTeam Team
) const
{
	if (!ShouldApplyCollectiveTacticsToOpenPlay(Team))
	{
		return 0.0f;
	}

	const ESoccerAttackChannel Channel =
		GetTacticalPlanForTeamInternal(Team).AttackChannel;

	const float ScaledShapeShift =
		SoccerFieldDimensions::ScaleAuthoredLateralDistance(
			CollectiveAttackChannelShapeShift
		);

	if (Channel == ESoccerAttackChannel::Left)
	{
		return -ScaledShapeShift;
	}

	if (Channel == ESoccerAttackChannel::Right)
	{
		return ScaledShapeShift;
	}

	return 0.0f;
}

float ASoccerMatchManager::GetCollectivePassToSpaceLeadDistance(
	ESoccerTeam Team
) const
{
	float LeadDistance = AttackDecisionPassToSpaceLeadDistance;

	if (!ShouldApplyCollectiveTacticsToOpenPlay(Team))
	{
		return LeadDistance;
	}

	const FSoccerTeamTacticalPlan& TacticalPlan =
		GetTacticalPlanForTeamInternal(Team);

	if (TacticalPlan.BuildUpStyle == ESoccerBuildUpStyle::ShortPossession)
	{
		LeadDistance *= 0.84f;
	}
	else if (TacticalPlan.BuildUpStyle == ESoccerBuildUpStyle::Direct)
	{
		LeadDistance *= 1.16f;
	}

	if (TacticalPlan.AttackingTempo == ESoccerAttackingTempo::Patient)
	{
		LeadDistance *= 0.92f;
	}
	else if (TacticalPlan.AttackingTempo == ESoccerAttackingTempo::Fast)
	{
		LeadDistance *= 1.08f;
	}

	if (IsCollectiveAttackingTransitionActiveForTeam(Team))
	{
		if (TacticalPlan.AttackingTransition == ESoccerAttackingTransition::RetainPossession)
		{
			LeadDistance *= 0.90f;
		}
		else if (TacticalPlan.AttackingTransition == ESoccerAttackingTransition::CounterAttack)
		{
			LeadDistance *= 1.18f;
		}
	}

	return FMath::Clamp(LeadDistance, 320.0f, 1100.0f);
}

float ASoccerMatchManager::GetCollectivePassRequiredScoreAdjustment(
	ESoccerTeam Team
) const
{
	if (!ShouldApplyCollectiveTacticsToOpenPlay(Team))
	{
		return 0.0f;
	}

	const FSoccerTeamTacticalPlan& TacticalPlan =
		GetTacticalPlanForTeamInternal(Team);

	float Adjustment = 0.0f;

	if (TacticalPlan.BuildUpStyle == ESoccerBuildUpStyle::ShortPossession)
	{
		Adjustment -= 55.0f;
	}
	else if (TacticalPlan.BuildUpStyle == ESoccerBuildUpStyle::Direct)
	{
		Adjustment += 10.0f;
	}

	if (TacticalPlan.AttackingTempo == ESoccerAttackingTempo::Patient)
	{
		Adjustment -= 35.0f;
	}
	else if (TacticalPlan.AttackingTempo == ESoccerAttackingTempo::Fast)
	{
		Adjustment += 20.0f;
	}

	if (IsCollectiveAttackingTransitionActiveForTeam(Team))
	{
		if (TacticalPlan.AttackingTransition == ESoccerAttackingTransition::RetainPossession)
		{
			Adjustment -= 70.0f;
		}
		else if (TacticalPlan.AttackingTransition == ESoccerAttackingTransition::CounterAttack)
		{
			Adjustment -= 20.0f;
		}
	}

	return Adjustment;
}

bool ASoccerMatchManager::ShouldCollectivePressureEngageBall(
	ESoccerTeam DefendingTeam,
	const ASoccerAICharacter* PressureCharacter
) const
{
	if (
		!IsValid(PressureCharacter) ||
		!ShouldApplyCollectiveTacticsToOpenPlay(DefendingTeam)
		)
	{
		return true;
	}

	const FSoccerTeamTacticalPlan& TacticalPlan =
		GetTacticalPlanForTeamInternal(DefendingTeam);

	const FVector ThreatLocation =
		GetCurrentDefensiveThreatLocation(DefendingTeam);

	if (ThreatLocation.IsNearlyZero())
	{
		return true;
	}

	const float ThreatDepthAlpha =
		GetAttackDepthAlphaForLocation(ThreatLocation, DefendingTeam);

	// Close to goal, team safety overrides a low-press instruction.
	if (ThreatDepthAlpha <= CollectiveLowPressEmergencyThreatDepthAlpha)
	{
		return true;
	}

	float MaxEngagementDistance = CollectiveMediumPressMaxEngagementDistance;

	if (TacticalPlan.PressingIntensity == ESoccerPressingIntensity::Low)
	{
		MaxEngagementDistance = CollectiveLowPressMaxEngagementDistance;
	}
	else if (TacticalPlan.PressingIntensity == ESoccerPressingIntensity::High)
	{
		MaxEngagementDistance = CollectiveHighPressMaxEngagementDistance;
	}

	if (IsCollectiveDefensiveTransitionActiveForTeam(DefendingTeam))
	{
		if (TacticalPlan.DefensiveTransition == ESoccerDefensiveTransition::Regroup)
		{
			MaxEngagementDistance = FMath::Min(
				MaxEngagementDistance,
				CollectiveRegroupPressMaxEngagementDistance
			);
		}
		else if (TacticalPlan.DefensiveTransition == ESoccerDefensiveTransition::CounterPress)
		{
			MaxEngagementDistance = FMath::Max(
				MaxEngagementDistance,
				CollectiveHighPressMaxEngagementDistance
			);
		}
	}

	const float DistanceToThreat = FVector::Dist2D(
		PressureCharacter->GetActorLocation(),
		ThreatLocation
	);

	return DistanceToThreat <= FMath::Max(100.0f, MaxEngagementDistance);
}

FSoccerSlotTacticalInstruction
ASoccerMatchManager::GetSlotTacticalInstructionForTeam(
	ESoccerTeam Team,
	FName SlotId
) const
{
	FSoccerSlotTacticalInstruction Result;
	Result.SlotId = SlotId;

	if (SlotId.IsNone())
	{
		return Result;
	}

	const TArray<FSoccerSlotTacticalInstruction>& Instructions =
		GetSlotTacticalInstructionsForTeamInternal(Team);

	for (const FSoccerSlotTacticalInstruction& Instruction : Instructions)
	{
		if (Instruction.SlotId == SlotId)
		{
			return Instruction;
		}
	}

	return Result;
}

bool ASoccerMatchManager::TryGetOpenPlayIndividualInstructionForCharacter(
	const ASoccerCharacterBase* Character,
	FSoccerSlotTacticalInstruction& OutInstruction
) const
{
	OutInstruction = FSoccerSlotTacticalInstruction();

	if (
		!bUseIndividualTacticalInstructionsInOpenPlay ||
		!IsValid(Character) ||
		MatchPlayState != ESoccerMatchPlayState::Playing ||
		IsRestartContextActive()
		)
	{
		return false;
	}

	const FName SlotId =
		GetAssignedFormationSlotId(
			const_cast<ASoccerCharacterBase*>(Character)
		);

	if (SlotId.IsNone())
	{
		return false;
	}

	OutInstruction =
		GetSlotTacticalInstructionForTeam(
			Character->GetTeam(),
			SlotId
		);

	return !OutInstruction.SlotId.IsNone();
}

ESoccerAIOrder ASoccerMatchManager::ApplyIndividualAttackInstructionToOrder(
	const ASoccerAICharacter* SoccerAICharacter,
	ESoccerAIOrder BaseOrder
) const
{
	FSoccerSlotTacticalInstruction Instruction;

	if (
		!TryGetOpenPlayIndividualInstructionForCharacter(
			SoccerAICharacter,
			Instruction
		)
		)
	{
		return BaseOrder;
	}

	switch (Instruction.AttackInstruction)
	{
	case ESoccerIndividualAttackInstruction::HoldPosition:
		return ESoccerAIOrder::MaintainTeamShape;

	case ESoccerIndividualAttackInstruction::LinkPlay:
	case ESoccerIndividualAttackInstruction::ComeShort:
		return ESoccerAIOrder::AttackSupportShort;

	case ESoccerIndividualAttackInstruction::MakeForwardRuns:
		return ESoccerAIOrder::AttackRunIntoSpace;

	case ESoccerIndividualAttackInstruction::StayWide:
		return ESoccerAIOrder::AttackWideSupport;

	case ESoccerIndividualAttackInstruction::TargetPlayer:
		return ESoccerAIOrder::AttackSupportForward;

	case ESoccerIndividualAttackInstruction::Balanced:
	default:
		return BaseOrder;
	}
}


TMap<ASoccerAICharacter*, ASoccerCharacterBase*>&
ASoccerMatchManager::GetMutableExplicitIndividualMarkingAssignmentsForTeam(
	ESoccerTeam Team
)
{
	return
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamExplicitIndividualMarkingAssignments
		: OpponentTeamExplicitIndividualMarkingAssignments;
}

const TMap<ASoccerAICharacter*, ASoccerCharacterBase*>&
ASoccerMatchManager::GetExplicitIndividualMarkingAssignmentsForTeamInternal(
	ESoccerTeam Team
) const
{
	return
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamExplicitIndividualMarkingAssignments
		: OpponentTeamExplicitIndividualMarkingAssignments;
}

TMap<ASoccerAICharacter*, ASoccerCharacterBase*>&
ASoccerMatchManager::GetMutableCollectiveManMarkingAssignmentsForTeam(
	ESoccerTeam Team
)
{
	return
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamCollectiveManMarkingAssignments
		: OpponentTeamCollectiveManMarkingAssignments;
}

const TMap<ASoccerAICharacter*, ASoccerCharacterBase*>&
ASoccerMatchManager::GetCollectiveManMarkingAssignmentsForTeamInternal(
	ESoccerTeam Team
) const
{
	return
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamCollectiveManMarkingAssignments
		: OpponentTeamCollectiveManMarkingAssignments;
}

void ASoccerMatchManager::ClearExplicitIndividualMarkingAssignmentsForTeam(
	ESoccerTeam Team
)
{
	GetMutableExplicitIndividualMarkingAssignmentsForTeam(Team).Empty();
	GetMutableCollectiveManMarkingAssignmentsForTeam(Team).Empty();
}

ASoccerCharacterBase* ASoccerMatchManager::ResolveRequestedIndividualMarkingTarget(
	const ASoccerAICharacter* Marker
) const
{
	if (
		!bUseExplicitIndividualMarking ||
		!IsValid(Marker) ||
		Marker->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
		!IsTeamCurrentlyDefending(Marker->GetTeam())
		)
	{
		return nullptr;
	}

	FSoccerSlotTacticalInstruction Instruction;
	if (
		!TryGetOpenPlayIndividualInstructionForCharacter(
			Marker,
			Instruction
		) ||
		Instruction.DefensiveInstruction !=
			ESoccerIndividualDefensiveInstruction::MarkTightly ||
		Instruction.MarkingTargetSlotId.IsNone()
		)
	{
		return nullptr;
	}

	const ESoccerTeam AttackingTeam =
		GetOppositeTeam(Marker->GetTeam());

	ASoccerCharacterBase* Target =
		GetFormationSlotAssignedCharacter(
			AttackingTeam,
			Instruction.MarkingTargetSlotId
		);

	if (
		!IsValid(Target) ||
		Target->GetTeam() != AttackingTeam ||
		Target->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
		Target == PossessingCharacter
		)
	{
		return nullptr;
	}

	return Target;
}

ASoccerCharacterBase* ASoccerMatchManager::GetExplicitIndividualMarkingTarget(
	const ASoccerAICharacter* Marker
) const
{
	if (!IsValid(Marker))
	{
		return nullptr;
	}

	if (
		ShouldApplyCollectiveTacticsToOpenPlay(Marker->GetTeam()) &&
		GetTacticalPlanForTeamInternal(Marker->GetTeam()).MarkingStyle ==
			ESoccerMarkingStyle::Zonal
		)
	{
		return nullptr;
	}

	const TMap<ASoccerAICharacter*, ASoccerCharacterBase*>& Assignments =
		GetExplicitIndividualMarkingAssignmentsForTeamInternal(
			Marker->GetTeam()
		);

	ASoccerCharacterBase* const* FoundTarget =
		Assignments.Find(const_cast<ASoccerAICharacter*>(Marker));

	if (FoundTarget == nullptr || !IsValid(*FoundTarget))
	{
		return nullptr;
	}

	// Do not honor a stale runtime map between tactical refreshes if possession,
	// formation or the slot instruction has already changed.
	ASoccerCharacterBase* CurrentRequestedTarget =
		ResolveRequestedIndividualMarkingTarget(Marker);

	if (CurrentRequestedTarget != *FoundTarget)
	{
		return nullptr;
	}

	return *FoundTarget;
}

ASoccerCharacterBase* ASoccerMatchManager::GetCollectiveManMarkingTarget(
	const ASoccerAICharacter* Marker
) const
{
	if (
		!IsValid(Marker) ||
		!ShouldApplyCollectiveTacticsToOpenPlay(Marker->GetTeam()) ||
		!IsTeamCurrentlyDefending(Marker->GetTeam()) ||
		GetTacticalPlanForTeamInternal(Marker->GetTeam()).MarkingStyle !=
			ESoccerMarkingStyle::ManToMan
		)
	{
		return nullptr;
	}

	const TMap<ASoccerAICharacter*, ASoccerCharacterBase*>& Assignments =
		GetCollectiveManMarkingAssignmentsForTeamInternal(Marker->GetTeam());

	ASoccerCharacterBase* const* FoundTarget =
		Assignments.Find(const_cast<ASoccerAICharacter*>(Marker));

	if (
		FoundTarget == nullptr ||
		!IsValid(*FoundTarget) ||
		*FoundTarget == PossessingCharacter
		)
	{
		return nullptr;
	}

	return *FoundTarget;
}

ASoccerCharacterBase* ASoccerMatchManager::GetDefensiveMarkedReceiverForCharacter(
	const ASoccerAICharacter* Marker
) const
{
	if (!IsValid(Marker))
	{
		return nullptr;
	}

	if (ASoccerCharacterBase* ExplicitTarget =
		GetExplicitIndividualMarkingTarget(Marker))
	{
		return ExplicitTarget;
	}

	if (ASoccerCharacterBase* CollectiveTarget =
		GetCollectiveManMarkingTarget(Marker))
	{
		return CollectiveTarget;
	}

	const ESoccerTeam DefendingTeam = Marker->GetTeam();
	const ASoccerAICharacter* AutomaticMarker =
		DefendingTeam == ESoccerTeam::PlayerTeam
		? PlayerTeamDefensiveMarkerAI
		: OpponentTeamDefensiveMarkerAI;

	if (Marker != AutomaticMarker)
	{
		return nullptr;
	}

	ASoccerCharacterBase* AutomaticReceiver =
		DefendingTeam == ESoccerTeam::PlayerTeam
		? PlayerTeamDefensiveMarkedReceiver
		: OpponentTeamDefensiveMarkedReceiver;

	return IsValid(AutomaticReceiver) ? AutomaticReceiver : nullptr;
}

void ASoccerMatchManager::RebuildExplicitIndividualMarkingAssignmentsForTeam(
	ESoccerTeam DefendingTeam,
	const TArray<const ASoccerAICharacter*>& ExcludedCharacters,
    bool bAllowCollectiveExchangeIC52
)
{
	TMap<ASoccerAICharacter*, ASoccerCharacterBase*>& ExplicitAssignments =
		GetMutableExplicitIndividualMarkingAssignmentsForTeam(DefendingTeam);

	TMap<ASoccerAICharacter*, ASoccerCharacterBase*>& CollectiveAssignments =
		GetMutableCollectiveManMarkingAssignmentsForTeam(DefendingTeam);

	const TMap<ASoccerAICharacter*, ASoccerCharacterBase*> PreviousExplicitAssignments =
		ExplicitAssignments;

	const TMap<ASoccerAICharacter*, ASoccerCharacterBase*> PreviousCollectiveAssignments =
		CollectiveAssignments;

	ExplicitAssignments.Empty();
	CollectiveAssignments.Empty();

	if (
		MatchPlayState != ESoccerMatchPlayState::Playing ||
		IsRestartContextActive() ||
		!IsTeamCurrentlyDefending(DefendingTeam)
		)
	{
		return;
	}

	const bool bCollectiveTacticsActive =
		ShouldApplyCollectiveTacticsToOpenPlay(DefendingTeam);

	const ESoccerMarkingStyle CollectiveMarkingStyle =
		bCollectiveTacticsActive
		? GetTacticalPlanForTeamInternal(DefendingTeam).MarkingStyle
		: ESoccerMarkingStyle::Mixed;

    const bool bEnableExchangeIC52 = bEnableCollectiveMarkExchangeIC52 && bCollectiveTacticsActive;
    const bool bLogExchangeIC52 = bEnableExchangeIC52 && bLogCollectiveAI5 && !bCollectiveDefenseFinalIC5;
    const bool bTryExchangeIC52 = bEnableExchangeIC52 && bAllowCollectiveExchangeIC52 &&
        CollectiveMarkingStyle == ESoccerMarkingStyle::ManToMan;
    auto& MarkStatsIC52 = DefendingTeam == ESoccerTeam::PlayerTeam ? PlayerCollectiveDefenseIC5 : OpponentCollectiveDefenseIC5;
    if (bLogExchangeIC52)
    {
        bCollectiveDefenseDirtyIC5 = true;
        if (CollectiveMarkingStyle == ESoccerMarkingStyle::Zonal) ++MarkStatsIC52.MarkZonal;
        else if (CollectiveMarkingStyle == ESoccerMarkingStyle::Mixed) ++MarkStatsIC52.MarkMixed;
        else if (!bAllowCollectiveExchangeIC52) ++MarkStatsIC52.MarkContextRejected;
    }

	// Collective marking style is authoritative over individual requests. In a
	// zonal scheme no defender is pulled into a fixed one-to-one assignment.
	if (CollectiveMarkingStyle == ESoccerMarkingStyle::Zonal)
	{
		return;
	}

	const bool bCollectiveManToMan =
		CollectiveMarkingStyle == ESoccerMarkingStyle::ManToMan;

	if (!bUseExplicitIndividualMarking && !bCollectiveManToMan)
	{
		return;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return;
	}

	struct FExplicitMarkRequest
	{
		ASoccerAICharacter* Marker = nullptr;
		ASoccerCharacterBase* Target = nullptr;
		float Score = -TNumericLimits<float>::Max();
	};

	TArray<FExplicitMarkRequest> Requests;

	if (bUseExplicitIndividualMarking)
	{
		for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
		{
			ASoccerAICharacter* CandidateMarker = *It;

			if (
				!IsValid(CandidateMarker) ||
				CandidateMarker->GetTeam() != DefendingTeam ||
				CandidateMarker->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
				ExcludedCharacters.Contains(CandidateMarker)
				)
			{
				continue;
			}

			ASoccerCharacterBase* RequestedTarget =
				ResolveRequestedIndividualMarkingTarget(CandidateMarker);

			if (!IsValid(RequestedTarget))
			{
				continue;
			}

			float RequestScore =
				ScoreDefensiveMarkerCandidate(
					DefendingTeam,
					CandidateMarker,
					RequestedTarget
				);

			ASoccerCharacterBase* const* PreviousTarget =
				PreviousExplicitAssignments.Find(CandidateMarker);

			if (
				PreviousTarget != nullptr &&
				*PreviousTarget == RequestedTarget
				)
			{
				RequestScore += IndividualMarkingCurrentAssignmentBonus;
			}

			FExplicitMarkRequest Request;
			Request.Marker = CandidateMarker;
			Request.Target = RequestedTarget;
			Request.Score = RequestScore;
			Requests.Add(Request);
		}
	}

	Requests.Sort(
		[](const FExplicitMarkRequest& A, const FExplicitMarkRequest& B)
		{
			if (!FMath::IsNearlyEqual(A.Score, B.Score))
			{
				return A.Score > B.Score;
			}

			const int32 AId = IsValid(A.Marker)
				? A.Marker->GetUniqueID()
				: TNumericLimits<int32>::Max();
			const int32 BId = IsValid(B.Marker)
				? B.Marker->GetUniqueID()
				: TNumericLimits<int32>::Max();

			return AId < BId;
		}
	);

	TSet<ASoccerCharacterBase*> UsedTargets;

	for (const FExplicitMarkRequest& Request : Requests)
	{
		if (
			!IsValid(Request.Marker) ||
			!IsValid(Request.Target) ||
			UsedTargets.Contains(Request.Target)
			)
		{
			continue;
		}

		ExplicitAssignments.Add(Request.Marker, Request.Target);
		UsedTargets.Add(Request.Target);
	}

	if (!bCollectiveManToMan)
	{
		return;
	}

	// Man-to-man fills the remaining safe-to-use defenders against remaining
	// off-ball attackers. Pressure, goal-lane and central-cover players were
	// excluded by the caller and therefore keep those higher-priority duties.
	struct FAutomaticManMarkPair
	{
		ASoccerAICharacter* Marker = nullptr;
		ASoccerCharacterBase* Target = nullptr;
		float Score = -TNumericLimits<float>::Max();
	};

	TArray<ASoccerAICharacter*> AvailableMarkers;
	TArray<ASoccerCharacterBase*> AvailableTargets;

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* CandidateMarker = *It;

		if (
			!IsValid(CandidateMarker) ||
			CandidateMarker->GetTeam() != DefendingTeam ||
			CandidateMarker->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
			ExcludedCharacters.Contains(CandidateMarker) ||
			ExplicitAssignments.Contains(CandidateMarker)
			)
		{
			continue;
		}

		AvailableMarkers.Add(CandidateMarker);
	}

	const ESoccerTeam AttackingTeam = GetOppositeTeam(DefendingTeam);

	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		ASoccerCharacterBase* CandidateTarget = *It;

		if (
			!IsValid(CandidateTarget) ||
			CandidateTarget->GetTeam() != AttackingTeam ||
			CandidateTarget->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
			CandidateTarget == PossessingCharacter ||
			UsedTargets.Contains(CandidateTarget)
			)
		{
			continue;
		}

		AvailableTargets.Add(CandidateTarget);
	}

	TArray<FAutomaticManMarkPair> AutomaticPairs;
	AutomaticPairs.Reserve(AvailableMarkers.Num() * AvailableTargets.Num());

	for (ASoccerAICharacter* CandidateMarker : AvailableMarkers)
	{
		for (ASoccerCharacterBase* CandidateTarget : AvailableTargets)
		{
			FAutomaticManMarkPair Pair;
			Pair.Marker = CandidateMarker;
			Pair.Target = CandidateTarget;
			Pair.Score = ScoreDefensiveMarkerCandidate(
				DefendingTeam,
				CandidateMarker,
				CandidateTarget
			);

			ASoccerCharacterBase* const* PreviousTarget =
				PreviousCollectiveAssignments.Find(CandidateMarker);

			if (
				PreviousTarget != nullptr &&
				*PreviousTarget == CandidateTarget
				)
			{
				Pair.Score += IndividualMarkingCurrentAssignmentBonus;
			}

			AutomaticPairs.Add(Pair);
		}
	}

	AutomaticPairs.Sort(
		[](const FAutomaticManMarkPair& A, const FAutomaticManMarkPair& B)
		{
			if (!FMath::IsNearlyEqual(A.Score, B.Score))
			{
				return A.Score > B.Score;
			}

			const int32 AMarkerId = IsValid(A.Marker)
				? A.Marker->GetUniqueID()
				: TNumericLimits<int32>::Max();
			const int32 BMarkerId = IsValid(B.Marker)
				? B.Marker->GetUniqueID()
				: TNumericLimits<int32>::Max();

			if (AMarkerId != BMarkerId)
			{
				return AMarkerId < BMarkerId;
			}

			const int32 ATargetId = IsValid(A.Target)
				? A.Target->GetUniqueID()
				: TNumericLimits<int32>::Max();
			const int32 BTargetId = IsValid(B.Target)
				? B.Target->GetUniqueID()
				: TNumericLimits<int32>::Max();

			return ATargetId < BTargetId;
		}
	);

	TSet<ASoccerAICharacter*> UsedCollectiveMarkers;
    TArray<FAutomaticManMarkPair, TInlineAllocator<8>> SelectedPairsIC52;

	for (const FAutomaticManMarkPair& Pair : AutomaticPairs)
	{
		if (
			!IsValid(Pair.Marker) ||
			!IsValid(Pair.Target) ||
			UsedCollectiveMarkers.Contains(Pair.Marker) ||
			UsedTargets.Contains(Pair.Target)
			)
		{
			continue;
		}

		CollectiveAssignments.Add(Pair.Marker, Pair.Target);
		UsedCollectiveMarkers.Add(Pair.Marker);
		UsedTargets.Add(Pair.Target);
        if (bTryExchangeIC52) SelectedPairsIC52.Add(Pair);
	}

    // IC5.2 starts from the original greedy matching. Swapping two of its
    // existing automatic targets preserves both the set of assigned players
    // and the set of covered receivers, including the later dangerous-receiver
    // reservation. No change to explicit marks, pressure or coverage.
    if (!bTryExchangeIC52) return;
    const double MarkStartIC52 = bLogExchangeIC52 ? FPlatformTime::Seconds() : 0.0;
    const int32 CountIC52 = SelectedPairsIC52.Num();
    const auto FinishIC52 = [&]()
    {
        if (!bLogExchangeIC52) return;
        const double Ms = (FPlatformTime::Seconds() - MarkStartIC52)*1000.0;
        MarkStatsIC52.MarkMs += Ms; MarkStatsIC52.MarkMaxMs = FMath::Max(MarkStatsIC52.MarkMaxMs, Ms);
    };
    if (bLogExchangeIC52) { ++MarkStatsIC52.MarkSearches; MarkStatsIC52.MarkAssigned += CountIC52; }
    if (CountIC52 < 2)
    {
        if (bLogExchangeIC52) ++MarkStatsIC52.MarkInsufficient;
        FinishIC52(); return;
    }
    const FVector GoalIC52 = GetOwnGoalReferenceLocation(DefendingTeam);
    FVector AttackIC52 = GetOpponentGoalReferenceLocation(DefendingTeam) - GoalIC52;
    AttackIC52.Z = 0.0f;
    const float FieldLengthIC52 = AttackIC52.Size();
    const FVector RightIC52 = GetFieldRightDirectionForTeam(DefendingTeam);
    if (FieldLengthIC52 <= 1.0f || RightIC52.IsNearlyZero() || AttackIC52.ContainsNaN() || RightIC52.ContainsNaN())
    {
        if (bLogExchangeIC52) ++MarkStatsIC52.MarkNoBetter;
        FinishIC52(); return;
    }
    AttackIC52 /= FieldLengthIC52;
    const float LSIC52 = FMath::Max(KINDA_SMALL_NUMBER, SoccerFieldDimensions::GetAuthoredLengthScale());
    const float WSIC52 = FMath::Max(KINDA_SMALL_NUMBER, SoccerFieldDimensions::GetAuthoredWidthScale());
    using namespace SoccerCollectiveShared;
    const auto PointIC52 = [&](const FVector& P)
    {
        const FVector D = P - GoalIC52;
        return FPointIC3(FVector::DotProduct(D, AttackIC52)/LSIC52, FVector::DotProduct(D, RightIC52)/WSIC52);
    };
    const auto FutureIC52 = [&](const FPointIC3& P, const FVector& V)
    {
        return PredictMarkPositionIC52(P, FPointIC3(FVector::DotProduct(V, AttackIC52)/LSIC52, FVector::DotProduct(V, RightIC52)/WSIC52));
    };
    // Ordered, mutually exclusive reasons for protection. Do not confuse a
    // tactical preference for automatic marking with a fixed slot commitment.
    enum class EMarkProtectionIC521
    {
        None, ExplicitTarget, Hold, Center, Press, OtherInstruction,
        MarkerSub, TargetSub, Invalid, CoverSafety
    };
    struct FMarkSnapshotIC52
    {
        FPointIC3 Marker, Target, MarkerFuture, TargetFuture;
        float Reading = 0.5f;
        EMarkProtectionIC521 MarkerProtection = EMarkProtectionIC521::None;
        EMarkProtectionIC521 TargetProtection = EMarkProtectionIC521::None;
        bool bCoverInstruction = false;
    };
    TArray<FMarkSnapshotIC52, TInlineAllocator<8>> SnapshotsIC52;
    for (const FAutomaticManMarkPair& Pair : SelectedPairsIC52)
    {
        FMarkSnapshotIC52 S;
        const FVector MarkerLocation = Pair.Marker->GetActorLocation(), TargetLocation = Pair.Target->GetActorLocation();
        const FVector MarkerVelocity = Pair.Marker->GetVelocity(), TargetVelocity = Pair.Target->GetVelocity();
        FSoccerSlotTacticalInstruction Instruction;
        if (TryGetOpenPlayIndividualInstructionForCharacter(Pair.Marker, Instruction))
        {
            if (!Instruction.MarkingTargetSlotId.IsNone())
            {
                // Protect even an unresolved or temporarily unavailable slot.
                S.MarkerProtection = EMarkProtectionIC521::ExplicitTarget;
            }
            else
            {
                switch (Instruction.DefensiveInstruction)
                {
                case ESoccerIndividualDefensiveInstruction::Balanced:
                    break;
                case ESoccerIndividualDefensiveInstruction::MarkTightly:
                    if (!bEnableCollectiveMarkInstructionCompatibilityIC521)
                        S.MarkerProtection = EMarkProtectionIC521::OtherInstruction;
                    break;
                case ESoccerIndividualDefensiveInstruction::Cover:
                    if (bEnableCollectiveMarkInstructionCompatibilityIC521)
                        S.bCoverInstruction = true;
                    else
                        S.MarkerProtection = EMarkProtectionIC521::OtherInstruction;
                    break;
                case ESoccerIndividualDefensiveInstruction::HoldPosition:
                    S.MarkerProtection = EMarkProtectionIC521::Hold; break;
                case ESoccerIndividualDefensiveInstruction::ProtectCenter:
                    S.MarkerProtection = EMarkProtectionIC521::Center; break;
                case ESoccerIndividualDefensiveInstruction::PressBall:
                    // IC5.2.2: SelectedPairsIC52 only contains automatic
                    // markers. The caller already reserved the actual pressure
                    // player and both covers in ExcludedCharacters. A pressure
                    // preference alone does not bind this marker to a target.
                    if (!bEnableCollectiveMarkInstructionCompatibilityIC521 ||
                        !bEnableCollectiveMarkPressCompatibilityIC522)
                    {
                        S.MarkerProtection = EMarkProtectionIC521::Press;
                    }
                    break;
                default:
                    S.MarkerProtection = EMarkProtectionIC521::OtherInstruction; break;
                }
            }
        }
        if (S.MarkerProtection == EMarkProtectionIC521::None)
        {
            if (IsCharacterInVisualSubstitution(Pair.Marker))
                S.MarkerProtection = EMarkProtectionIC521::MarkerSub;
            else if (MarkerLocation.ContainsNaN() || MarkerVelocity.ContainsNaN())
                S.MarkerProtection = EMarkProtectionIC521::Invalid;
        }
        const auto* TargetAI = Cast<ASoccerAICharacter>(Pair.Target);
        if (IsValid(TargetAI) && IsCharacterInVisualSubstitution(TargetAI))
            S.TargetProtection = EMarkProtectionIC521::TargetSub;
        else if (TargetLocation.ContainsNaN() || TargetVelocity.ContainsNaN())
            S.TargetProtection = EMarkProtectionIC521::Invalid;
        S.Marker = PointIC52(MarkerLocation); S.Target = PointIC52(TargetLocation);
        S.MarkerFuture = FutureIC52(S.Marker, MarkerVelocity); S.TargetFuture = FutureIC52(S.Target, TargetVelocity);
        if (Pair.Marker->HasPlayerProfile()) S.Reading = 0.45f*UnitIC3(Pair.Marker->GetPlayerProfileDefensivePositioningAlpha()) +
            0.35f*UnitIC3(Pair.Marker->GetPlayerProfileAnticipationAlpha()) + 0.20f*UnitIC3(Pair.Marker->GetPlayerProfileDecisionMakingAlpha());
        SnapshotsIC52.Add(S);
    }
    TArray<FMarkPairValueIC52, TInlineAllocator<64>> ValuesIC52;
    ValuesIC52.SetNum(CountIC52*CountIC52);
    TArray<EMarkProtectionIC521, TInlineAllocator<64>> ProtectionIC521;
    // An absent matrix entry is invalid, never a usable exchange.
    for (int32 K = 0; K < CountIC52*CountIC52; ++K)
        ProtectionIC521.Add(EMarkProtectionIC521::Invalid);
    const auto FirstProtectionIC521 = [](EMarkProtectionIC521 A, EMarkProtectionIC521 B)
    {
        if (A == EMarkProtectionIC521::None) return B;
        if (B == EMarkProtectionIC521::None) return A;
        return static_cast<int32>(A) < static_cast<int32>(B) ? A : B;
    };
    // Use the already-computed legacy scores, INCLUDING the previous marking
    // continuity bonus. No second score pass or pathfinding requests.
    for (const FAutomaticManMarkPair& Pair : AutomaticPairs)
    {
        int32 I = INDEX_NONE, J = INDEX_NONE;
        for (int32 K = 0; K < CountIC52; ++K)
        {
            if (SelectedPairsIC52[K].Marker == Pair.Marker) I = K;
            if (SelectedPairsIC52[K].Target == Pair.Target) J = K;
        }
        if (I < 0 || J < 0) continue;
        const auto& A = SnapshotsIC52[I]; const auto& B = SnapshotsIC52[J];
        const int32 K = I*CountIC52+J;
        auto& Protection = ProtectionIC521[K];
        Protection = FirstProtectionIC521(A.MarkerProtection, B.TargetProtection);
        ValuesIC52[K] = BuildMarkPairValueIC52(Pair.Score, Protection == EMarkProtectionIC521::None,
            A.Marker, B.Target, A.MarkerFuture, B.TargetFuture, LSIC52, WSIC52, FieldLengthIC52/LSIC52,
            DefensiveMarkerDistanceWeight, A.Reading);
        if (!ValuesIC52[K].bUsable && Protection == EMarkProtectionIC521::None)
            Protection = EMarkProtectionIC521::Invalid;
    }
    // Cover is already an automatic marker here, not the reserved center
    // cover. Only allow a new target on the goal side now AND in the forecast,
    // without increasing the predicted marking distance. Diagonal untouched.
    for (int32 I = 0; I < CountIC52; ++I)
    {
        if (!SnapshotsIC52[I].bCoverInstruction || !ValuesIC52[I*CountIC52+I].bUsable) continue;
        const auto& Old = ValuesIC52[I*CountIC52+I];
        for (int32 J = 0; J < CountIC52; ++J)
        {
            if (I == J) continue;
            const int32 K = I*CountIC52+J;
            auto& New = ValuesIC52[K];
            if (New.bUsable && (!New.bGoalSide || !New.bFutureGoalSide || New.FutureDistance > Old.FutureDistance))
            {
                New.bUsable = false;
                ProtectionIC521[K] = EMarkProtectionIC521::CoverSafety;
            }
        }
    }
    const FMarkExchangeIC52 Exchange = SelectMarkExchangeIC52(ValuesIC52.GetData(), CountIC52,
        CollectiveMarkExchangeMinGainIC52, CollectiveMarkExchangeMaxIndividualLossIC52);
    if (bLogExchangeIC52)
    {
        MarkStatsIC52.MarkPairs += Exchange.Pairs; MarkStatsIC52.MarkProtected += Exchange.Protected;
        MarkStatsIC52.MarkWrongSide += Exchange.WrongSide; MarkStatsIC52.MarkLegacyLoss += Exchange.LegacyLoss;
        MarkStatsIC52.MarkIndividualLoss += Exchange.IndividualLoss;
        // Classify the exact same four cells that the shared selector checks.
        // A pair may have several reasons; count only the first by priority.
        for (int32 I = 0; I < CountIC52; ++I)
        for (int32 J = I+1; J < CountIC52; ++J)
        {
            const auto Reason = FirstProtectionIC521(
                FirstProtectionIC521(ProtectionIC521[I*CountIC52+I], ProtectionIC521[J*CountIC52+J]),
                FirstProtectionIC521(ProtectionIC521[I*CountIC52+J], ProtectionIC521[J*CountIC52+I]));
            switch (Reason)
            {
            case EMarkProtectionIC521::ExplicitTarget: ++MarkStatsIC52.MarkProtectExplicit; break;
            case EMarkProtectionIC521::Hold: ++MarkStatsIC52.MarkProtectHold; break;
            case EMarkProtectionIC521::Center: ++MarkStatsIC52.MarkProtectCenter; break;
            case EMarkProtectionIC521::Press: ++MarkStatsIC52.MarkProtectPress; break;
            case EMarkProtectionIC521::OtherInstruction: ++MarkStatsIC52.MarkProtectOtherInstruction; break;
            case EMarkProtectionIC521::MarkerSub: ++MarkStatsIC52.MarkProtectMarkerSub; break;
            case EMarkProtectionIC521::TargetSub: ++MarkStatsIC52.MarkProtectTargetSub; break;
            case EMarkProtectionIC521::Invalid: ++MarkStatsIC52.MarkProtectInvalid; break;
            case EMarkProtectionIC521::CoverSafety: ++MarkStatsIC52.MarkProtectCover; break;
            default: break;
            }
        }
    }
    if (Exchange.A < 0 || Exchange.B < 0)
    {
        if (bLogExchangeIC52)
        {
            if (Exchange.bBelowGain) ++MarkStatsIC52.MarkBelowGain;
            else ++MarkStatsIC52.MarkNoBetter;
        }
        FinishIC52(); return;
    }
    const auto& A = SelectedPairsIC52[Exchange.A]; const auto& B = SelectedPairsIC52[Exchange.B];
    // Replace existing map entries. UsedTargets and UsedCollectiveMarkers are
    // unchanged, and the caller sees exactly the same exclusions as before.
    CollectiveAssignments.Add(A.Marker, B.Target);
    CollectiveAssignments.Add(B.Marker, A.Target);
    if (bLogExchangeIC52)
    {
        const bool bHandover = PreviousCollectiveAssignments.FindRef(A.Marker) == A.Target &&
            PreviousCollectiveAssignments.FindRef(B.Marker) == B.Target;
        ++MarkStatsIC52.MarkChanged;
        if (bHandover) ++MarkStatsIC52.MarkActualHandover;
        MarkStatsIC52.MarkLegacyDelta += Exchange.LegacyDelta; MarkStatsIC52.MarkForecastDelta += Exchange.ForecastDelta;
        MarkStatsIC52.MarkGain += Exchange.Gain; MarkStatsIC52.MarkDistanceDelta += Exchange.DistanceDelta;
        MarkStatsIC52.MarkFutureDistanceDelta += Exchange.FutureDistanceDelta;
        FinishIC52();
        const float Now = World->GetTimeSeconds();
        if (Now - MarkStatsIC52.LastMarkLog >= 0.75f)
        {
            MarkStatsIC52.LastMarkLog = Now;
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] EXCHANGE time=%.3f team=%d part=1/9 markerA=%s"),
                Now, DefendingTeam == ESoccerTeam::PlayerTeam ? 0 : 1, *A.Marker->GetName());
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] EXCHANGE time=%.3f team=%d part=2/9 oldA=%s"),
                Now, DefendingTeam == ESoccerTeam::PlayerTeam ? 0 : 1, *A.Target->GetName());
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] EXCHANGE time=%.3f team=%d part=3/9 newA=%s"),
                Now, DefendingTeam == ESoccerTeam::PlayerTeam ? 0 : 1, *B.Target->GetName());
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] EXCHANGE time=%.3f team=%d part=4/9 markerB=%s"),
                Now, DefendingTeam == ESoccerTeam::PlayerTeam ? 0 : 1, *B.Marker->GetName());
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] EXCHANGE time=%.3f team=%d part=5/9 oldB=%s"),
                Now, DefendingTeam == ESoccerTeam::PlayerTeam ? 0 : 1, *B.Target->GetName());
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] EXCHANGE time=%.3f team=%d part=6/9 newB=%s"),
                Now, DefendingTeam == ESoccerTeam::PlayerTeam ? 0 : 1, *A.Target->GetName());
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] EXCHANGE time=%.3f team=%d part=7/9 legacyDelta=%.2f forecastDelta=%.2f gain=%.2f"),
                Now, DefendingTeam == ESoccerTeam::PlayerTeam ? 0 : 1, Exchange.LegacyDelta, Exchange.ForecastDelta, Exchange.Gain);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] EXCHANGE time=%.3f team=%d part=8/9 distanceDelta=%.1f futureDistanceDelta=%.1f"),
                Now, DefendingTeam == ESoccerTeam::PlayerTeam ? 0 : 1, Exchange.DistanceDelta, Exchange.FutureDistanceDelta);
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI5.2.2] EXCHANGE time=%.3f team=%d part=9/9 handover=%d"),
                Now, DefendingTeam == ESoccerTeam::PlayerTeam ? 0 : 1, bHandover ? 1 : 0);
        }
    }
}

void ASoccerMatchManager::SetSlotTacticalInstructionForTeam(
	ESoccerTeam Team,
	const FSoccerSlotTacticalInstruction& Instruction
)
{
	if (Instruction.SlotId.IsNone())
	{
		return;
	}

	const FSoccerFormationDefinition& CurrentDefinition =
		SoccerFormationLibrary::GetDefinition(
			GetFormationSystemForTeam(Team)
		);

	if (FindFormationSlotById(CurrentDefinition, Instruction.SlotId) == nullptr)
	{
		return;
	}

	TArray<FSoccerSlotTacticalInstruction>& Instructions =
		GetMutableSlotTacticalInstructionsForTeam(Team);

	for (FSoccerSlotTacticalInstruction& ExistingInstruction : Instructions)
	{
		if (ExistingInstruction.SlotId == Instruction.SlotId)
		{
			ExistingInstruction = Instruction;
			ClearExplicitIndividualMarkingAssignmentsForTeam(Team);
			return;
		}
	}

	Instructions.Add(Instruction);
	ClearExplicitIndividualMarkingAssignmentsForTeam(Team);
}

void ASoccerMatchManager::SetSlotTacticalInstructionsForTeam(
	ESoccerTeam Team,
	const TArray<FSoccerSlotTacticalInstruction>& Instructions
)
{
	TArray<FSoccerSlotTacticalInstruction>& StoredInstructions =
		GetMutableSlotTacticalInstructionsForTeam(Team);

	StoredInstructions.Empty();
	EnsureSlotTacticalInstructionsForTeam(Team);

	for (const FSoccerSlotTacticalInstruction& Instruction : Instructions)
	{
		SetSlotTacticalInstructionForTeam(Team, Instruction);
	}

	ClearExplicitIndividualMarkingAssignmentsForTeam(Team);
}

TArray<FSoccerSlotTacticalInstruction>
ASoccerMatchManager::GetSlotTacticalInstructionsForTeam(
	ESoccerTeam Team
) const
{
	TArray<FSoccerSlotTacticalInstruction> Result;

	const FSoccerFormationDefinition& CurrentDefinition =
		SoccerFormationLibrary::GetDefinition(
			GetFormationSystemForTeam(Team)
		);

	Result.Reserve(CurrentDefinition.Slots.Num());

	for (const FSoccerFormationSlot& FormationSlot : CurrentDefinition.Slots)
	{
		Result.Add(
			GetSlotTacticalInstructionForTeam(
				Team,
				FormationSlot.SlotId
			)
		);
	}

	return Result;
}

TArray<FSoccerSlotTacticalInstruction>&
ASoccerMatchManager::GetMutableSlotTacticalInstructionsForTeam(
	ESoccerTeam Team
)
{
	return
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamSlotTacticalInstructions
		: OpponentTeamSlotTacticalInstructions;
}

const TArray<FSoccerSlotTacticalInstruction>&
ASoccerMatchManager::GetSlotTacticalInstructionsForTeamInternal(
	ESoccerTeam Team
) const
{
	return
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamSlotTacticalInstructions
		: OpponentTeamSlotTacticalInstructions;
}

void ASoccerMatchManager::EnsureSlotTacticalInstructionsForTeam(
	ESoccerTeam Team
)
{
	TArray<FSoccerSlotTacticalInstruction>& Instructions =
		GetMutableSlotTacticalInstructionsForTeam(Team);

	const FSoccerFormationDefinition& CurrentDefinition =
		SoccerFormationLibrary::GetDefinition(
			GetFormationSystemForTeam(Team)
		);

	for (const FSoccerFormationSlot& FormationSlot : CurrentDefinition.Slots)
	{
		bool bAlreadyExists = false;

		for (const FSoccerSlotTacticalInstruction& Instruction : Instructions)
		{
			if (Instruction.SlotId == FormationSlot.SlotId)
			{
				bAlreadyExists = true;
				break;
			}
		}

		if (!bAlreadyExists)
		{
			FSoccerSlotTacticalInstruction NewInstruction;
			NewInstruction.SlotId = FormationSlot.SlotId;
			Instructions.Add(NewInstruction);
		}
	}
}

bool ASoccerMatchManager::ApplyPersistentDirectorTechnicalSetupToPlayerTeam(
	bool bApplyStartingLineupProfiles
)
{
	if (!bUsePersistentDirectorTechnicalSetupForPlayerTeam)
	{
		return false;
	}

	UWorld* World = GetWorld();
	USoccerGameInstance* SoccerGameInstance =
		World != nullptr
			? Cast<USoccerGameInstance>(World->GetGameInstance())
			: nullptr;

	if (
		!IsValid(SoccerGameInstance) ||
		!SoccerGameInstance->HasLoadedTeamSetup()
	)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[DirectorMatch] Persistent PlayerTeam setup unavailable; keeping match defaults.")
		);
		return false;
	}

	const FSoccerTeamSetup PersistentSetup =
		SoccerGameInstance->GetCurrentTeamSetup();

	const FSoccerFormationDefinition& PersistentFormation =
		SoccerFormationLibrary::GetDefinition(PersistentSetup.FormationSystem);

	if (!SoccerFormationLibrary::IsValidSevenASideDefinition(PersistentFormation))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[DirectorMatch] Saved formation is invalid; keeping match defaults.")
		);
		return false;
	}

	if (bApplyStartingLineupProfiles && TotalMatchElapsedSeconds <= 0.01f)
	{
		InitializeMatchSquadState(
			ESoccerTeam::PlayerTeam,
			SoccerGameInstance->GetCurrentMatchSetup().PlayerTeamClubId,
			PersistentSetup.StartingLineupBySlot,
			PersistentSetup.BenchPlayerIds
		);
	}

	const ESoccerFormationSystem PreviousFormationSystem =
		PlayerTeamFormationSystem;

	PlayerTeamFormationSystem = PersistentSetup.FormationSystem;
	PlayerTeamTacticalPlan = PersistentSetup.TacticalPlan;
	PlayerTeamSlotTacticalInstructions = PersistentSetup.SlotInstructions;

	const bool bPreserveExistingAssignments =
		PlayerTeamFormationAssignments.Num() > 0;

	RebuildFormationAssignmentsForTeam(
		ESoccerTeam::PlayerTeam,
		PreviousFormationSystem,
		bPreserveExistingAssignments
	);
	EnsureSlotTacticalInstructionsForTeam(ESoccerTeam::PlayerTeam);

	int32 AppliedProfileCount = 0;
	int32 MissingProfileCount = 0;
	int32 EmptyLineupSlotCount = 0;

	if (bApplyStartingLineupProfiles)
	{
		for (const FSoccerFormationSlot& FormationSlot : PersistentFormation.Slots)
		{
			const FName* PlayerIdPtr =
				PersistentSetup.StartingLineupBySlot.Find(FormationSlot.SlotId);

			if (PlayerIdPtr == nullptr || PlayerIdPtr->IsNone())
			{
				++EmptyLineupSlotCount;
				continue;
			}

			ASoccerCharacterBase* MatchCharacter =
				GetFormationSlotAssignedCharacter(
					ESoccerTeam::PlayerTeam,
					FormationSlot.SlotId
				);

			if (!IsValid(MatchCharacter))
			{
				++MissingProfileCount;
				UE_LOG(
					LogTemp,
					Warning,
					TEXT("[DirectorMatch] No runtime character found for slot '%s' (PlayerId '%s')."),
					*FormationSlot.SlotId.ToString(),
					*PlayerIdPtr->ToString()
				);
				continue;
			}

			USoccerPlayerProfile* PlayerProfile =
				SoccerGameInstance->FindPlayerProfileById(*PlayerIdPtr);

			if (!IsValid(PlayerProfile))
			{
				++MissingProfileCount;
				UE_LOG(
					LogTemp,
					Warning,
					TEXT("[DirectorMatch] Could not resolve PlayerId '%s' for slot '%s'; existing actor profile is preserved."),
					*PlayerIdPtr->ToString(),
					*FormationSlot.SlotId.ToString()
				);
				continue;
			}

			MatchCharacter->SetPlayerProfileForMatch(PlayerProfile);
			ApplySelectedClubKitToCharacter(MatchCharacter);
			++AppliedProfileCount;

			UE_LOG(
				LogTemp,
				Display,
				TEXT("[DirectorMatch] Slot %s -> %s -> actor %s%s."),
				*FormationSlot.SlotId.ToString(),
				*PlayerProfile->Identity.PlayerId.ToString(),
				*MatchCharacter->GetName(),
				Cast<AThirdPersonCppCharacter>(MatchCharacter) != nullptr
					? TEXT(" [HUMAN]")
					: TEXT("")
			);
		}
	}

	// The start-of-match menu opens after the first kickoff state has already
	// been created. If the coach changed the formation/lineup there, rebuild the
	// kickoff once so taker/receiver and Preparation positions use the new setup.
	if (
		bApplyStartingLineupProfiles &&
		TotalMatchElapsedSeconds <= 0.01f &&
		IsKickoffMatchStateActive()
	)
	{
		const ESoccerTeam KickoffTeamToReconfigure = PendingKickoffTeam;
		StartKickoff(KickoffTeamToReconfigure);
	}

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[DirectorMatch] PlayerTeam setup applied: formation=%d, starters=%d/7, profilesApplied=%d, emptySlots=%d, unresolved=%d, lineupProfiles=%s."),
		static_cast<int32>(PlayerTeamFormationSystem),
		PersistentSetup.StartingLineupBySlot.Num(),
		AppliedProfileCount,
		EmptyLineupSlotCount,
		MissingProfileCount,
		bApplyStartingLineupProfiles ? TEXT("YES") : TEXT("NO")
	);

	return true;
}

bool ASoccerMatchManager::ShouldShowFormationMenuAtMatchStart() const
{
	return bShowFormationMenuAtMatchStart;
}

bool ASoccerMatchManager::ShouldPauseGameWhileFormationMenuOpen() const
{
	return bPauseGameWhileFormationMenuOpen;
}

FVector ASoccerMatchManager::GetFormationSlotWorldLocation(
	ESoccerTeam Team,
	const FSoccerFormationSlot& Slot
) const
{
	// Prefer the authoritative SoccerField conversion so normalized formation
	// coordinates automatically follow pitch size, translation, rotation and
	// the team's current field end.
	if (IsValid(SoccerField))
	{
		FVector ResolvedWorldLocation = FVector::ZeroVector;

		if (
			SoccerFormationLibrary::TryResolveSlotWorldLocation(
				SoccerField,
				GetOwnGoalLineSign(Team),
				Slot,
				ResolvedWorldLocation,
				0.0f
			)
		)
		{
			return ResolvedWorldLocation;
		}
	}

	// Legacy-safe fallback for levels that temporarily have no ASoccerField.
	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(Team);

	const FVector OpponentGoalLocation =
		GetOpponentGoalReferenceLocation(Team);

	FVector AttackVector =
		OpponentGoalLocation - OwnGoalLocation;

	AttackVector.Z = 0.0f;

	const float FieldLength = AttackVector.Size();

	if (FieldLength <= 1.0f)
	{
		return FVector::ZeroVector;
	}

	const FVector AttackDirection =
		AttackVector / FieldLength;

	const FVector RightDirection =
		GetFieldRightDirectionForTeam(Team);

	const float SafeDepthAlpha =
		FMath::Clamp(Slot.DepthAlpha, 0.0f, 1.0f);

	const float SafeLateralAlpha =
		FMath::Clamp(Slot.LateralAlpha, -1.0f, 1.0f);

	FVector FallbackLocation =
		OwnGoalLocation +
		AttackDirection * (SafeDepthAlpha * FieldLength) +
		RightDirection *
			(SafeLateralAlpha * SoccerFieldDimensions::HalfPitchWidthCm);

	FallbackLocation.Z = GetActorLocation().Z;

	return FallbackLocation;
}

FName ASoccerMatchManager::GetAssignedFormationSlotId(
	ASoccerCharacterBase* Character
) const
{
	if (!IsValid(Character))
	{
		return NAME_None;
	}

	const TMap<ASoccerCharacterBase*, FName>& Assignments =
		GetFormationAssignmentsForTeamInternal(Character->GetTeam());

	const FName* SlotId = Assignments.Find(Character);
	return SlotId != nullptr ? *SlotId : NAME_None;
}

bool ASoccerMatchManager::GetAssignedFormationSlotForCharacter(
	ASoccerCharacterBase* Character,
	FSoccerFormationSlot& OutSlot
) const
{
	if (!IsValid(Character))
	{
		return false;
	}

	const FName SlotId = GetAssignedFormationSlotId(Character);
	if (SlotId.IsNone())
	{
		return false;
	}

	const FSoccerFormationDefinition& Definition =
		SoccerFormationLibrary::GetDefinition(
			GetFormationSystemForTeam(Character->GetTeam())
		);

	const FSoccerFormationSlot* Slot =
		FindFormationSlotById(Definition, SlotId);

	if (Slot == nullptr)
	{
		return false;
	}

	OutSlot = *Slot;
	return true;
}

ASoccerCharacterBase* ASoccerMatchManager::GetFormationSlotAssignedCharacter(
	ESoccerTeam Team,
	FName SlotId
) const
{
	if (SlotId.IsNone())
	{
		return nullptr;
	}

	const TMap<ASoccerCharacterBase*, FName>& Assignments =
		GetFormationAssignmentsForTeamInternal(Team);

	for (const TPair<ASoccerCharacterBase*, FName>& Assignment : Assignments)
	{
		if (Assignment.Value == SlotId && IsValid(Assignment.Key))
		{
			return Assignment.Key;
		}
	}

	return nullptr;
}

bool ASoccerMatchManager::ShouldUseFormationForOpenPlayStructure(
	const ASoccerCharacterBase* Character
) const
{
	return
		bUseFormationForOpenPlayStructure &&
		IsValid(Character) &&
		MatchPlayState == ESoccerMatchPlayState::Playing &&
		!IsRestartContextActive();
}

bool ASoccerMatchManager::TryGetFormationStructuralReference(
	const ASoccerCharacterBase* Character,
	FSoccerFormationSlot& OutSlot,
	FVector& OutWorldLocation
) const
{
	OutSlot = FSoccerFormationSlot();
	OutWorldLocation = FVector::ZeroVector;

	if (!ShouldUseFormationForOpenPlayStructure(Character))
	{
		return false;
	}

	const ESoccerTeam Team = Character->GetTeam();
	const TMap<ASoccerCharacterBase*, FName>& Assignments =
		GetFormationAssignmentsForTeamInternal(Team);

	FName SlotId = NAME_None;

	for (const TPair<ASoccerCharacterBase*, FName>& Assignment : Assignments)
	{
		if (Assignment.Key == Character)
		{
			SlotId = Assignment.Value;
			break;
		}
	}

	if (SlotId.IsNone())
	{
		return false;
	}

	const FSoccerFormationDefinition& Definition =
		SoccerFormationLibrary::GetDefinition(GetFormationSystemForTeam(Team));

	const FSoccerFormationSlot* Slot =
		FindFormationSlotById(Definition, SlotId);

	if (Slot == nullptr)
	{
		return false;
	}

	FVector SlotLocation = GetFormationSlotWorldLocation(Team, *Slot);
	if (SlotLocation.IsNearlyZero())
	{
		return false;
	}

	SlotLocation.Z = Character->GetActorLocation().Z;

	OutSlot = *Slot;
	OutWorldLocation = SlotLocation;
	return true;
}

TMap<ASoccerCharacterBase*, FName>& ASoccerMatchManager::GetMutableFormationAssignmentsForTeam(
	ESoccerTeam Team
)
{
	return Team == ESoccerTeam::PlayerTeam
		? PlayerTeamFormationAssignments
		: OpponentTeamFormationAssignments;
}

const TMap<ASoccerCharacterBase*, FName>& ASoccerMatchManager::GetFormationAssignmentsForTeamInternal(
	ESoccerTeam Team
) const
{
	return Team == ESoccerTeam::PlayerTeam
		? PlayerTeamFormationAssignments
		: OpponentTeamFormationAssignments;
}

const FSoccerFormationSlot* ASoccerMatchManager::FindFormationSlotById(
	const FSoccerFormationDefinition& Definition,
	FName SlotId
) const
{
	if (SlotId.IsNone())
	{
		return nullptr;
	}

	for (const FSoccerFormationSlot& Slot : Definition.Slots)
	{
		if (Slot.SlotId == SlotId)
		{
			return &Slot;
		}
	}

	return nullptr;
}

void ASoccerMatchManager::CollectFormationPlayersForTeam(
	ESoccerTeam Team,
	TArray<ASoccerCharacterBase*>& OutPlayers
) const
{
	OutPlayers.Reset();

	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		ASoccerCharacterBase* Candidate = *It;
		if (
			IsValid(Candidate) &&
			!Candidate->ActorHasTag(FName(TEXT("SubstitutionPresentation"))) &&
			Candidate->GetTeam() == Team
		)
		{
			OutPlayers.Add(Candidate);
		}
	}

	OutPlayers.Sort(
		[](const ASoccerCharacterBase& A, const ASoccerCharacterBase& B)
		{
			return A.GetName() < B.GetName();
		}
	);
}

FVector2D ASoccerMatchManager::GetFormationReferenceCoordinatesForCharacter(
	ESoccerTeam Team,
	const ASoccerCharacterBase* Character
) const
{
	if (!IsValid(Character))
	{
		return FVector2D(0.5f, 0.0f);
	}

	FVector ReferenceLocation = Character->GetActorLocation();

	const ASoccerAICharacter* AICharacter =
		Cast<ASoccerAICharacter>(Character);
	if (AICharacter != nullptr && IsValid(AICharacter->GetHomePositionActor()))
	{
		ReferenceLocation = GetTeamRebasedFieldReferenceLocation(
			Team,
			AICharacter->GetHomePositionActor()->GetActorLocation()
		);
	}

	const FVector OwnGoalLocation = GetOwnGoalReferenceLocation(Team);
	const FVector OpponentGoalLocation = GetOpponentGoalReferenceLocation(Team);

	FVector AttackVector = OpponentGoalLocation - OwnGoalLocation;
	AttackVector.Z = 0.0f;

	const float FieldLength = AttackVector.Size();
	if (FieldLength <= 1.0f)
	{
		return FVector2D(0.5f, 0.0f);
	}

	const FVector AttackDirection = AttackVector / FieldLength;
	const FVector RightDirection = GetFieldRightDirectionForTeam(Team);

	FVector FromOwnGoal = ReferenceLocation - OwnGoalLocation;
	FromOwnGoal.Z = 0.0f;

	const float DepthAlpha = FMath::Clamp(
		FVector::DotProduct(FromOwnGoal, AttackDirection) / FieldLength,
		0.0f,
		1.0f
	);

	const float LateralAlpha = FMath::Clamp(
		FVector::DotProduct(FromOwnGoal, RightDirection) /
			FMath::Max(1.0f, SoccerFieldDimensions::HalfPitchWidthCm),
		-1.0f,
		1.0f
	);

	return FVector2D(DepthAlpha, LateralAlpha);
}

float ASoccerMatchManager::CalculateFormationAssignmentCost(
	ESoccerTeam Team,
	const ASoccerCharacterBase* Character,
	const FSoccerFormationSlot& CandidateSlot,
	const FSoccerFormationSlot* PreviousSlot,
	FName PreviousSlotId
) const
{
	if (!IsValid(Character))
	{
		return 1000000.0f;
	}

	const ESoccerPlayerRole PlayerRole = Character->GetPlayerRole();
	const bool bPlayerIsGoalkeeper =
		PlayerRole == ESoccerPlayerRole::Goalkeeper;
	const bool bSlotIsGoalkeeper =
		CandidateSlot.PlayerRole == ESoccerPlayerRole::Goalkeeper;

	// Keep the goalkeeper role isolated. Field-role adaptation is allowed,
	// goalkeeper adaptation is not.
	if (bPlayerIsGoalkeeper != bSlotIsGoalkeeper)
	{
		return 500000.0f;
	}

	float Cost = 0.0f;

	if (!PreviousSlotId.IsNone() && PreviousSlotId == CandidateSlot.SlotId)
	{
		// Strongly preserve identity when the same structural slot exists in the
		// new formation. This prevents unnecessary player swapping at runtime.
		Cost -= 10000.0f;
	}

	if (PlayerRole != CandidateSlot.PlayerRole)
	{
		const bool bAdjacentRole =
			(PlayerRole == ESoccerPlayerRole::Defender && CandidateSlot.PlayerRole == ESoccerPlayerRole::Midfielder) ||
			(PlayerRole == ESoccerPlayerRole::Midfielder && CandidateSlot.PlayerRole == ESoccerPlayerRole::Defender) ||
			(PlayerRole == ESoccerPlayerRole::Midfielder && CandidateSlot.PlayerRole == ESoccerPlayerRole::Forward) ||
			(PlayerRole == ESoccerPlayerRole::Forward && CandidateSlot.PlayerRole == ESoccerPlayerRole::Midfielder);

		Cost += bAdjacentRole ? 600.0f : 1200.0f;
	}

	FVector2D ReferenceCoordinates;
	if (PreviousSlot != nullptr)
	{
		ReferenceCoordinates = FVector2D(
			PreviousSlot->DepthAlpha,
			PreviousSlot->LateralAlpha
		);
	}
	else
	{
		ReferenceCoordinates =
			GetFormationReferenceCoordinatesForCharacter(Team, Character);
	}

	const float DepthDifference = FMath::Abs(
		ReferenceCoordinates.X - CandidateSlot.DepthAlpha
	);
	const float LateralDifference = FMath::Abs(
		ReferenceCoordinates.Y - CandidateSlot.LateralAlpha
	);

	// Lateral continuity is slightly more important for assignment identity:
	// a left-sided player should not swap to the right just because a new line
	// is a few centimeters closer in depth.
	Cost += DepthDifference * 220.0f;
	Cost += LateralDifference * 320.0f;

	return Cost;
}

void ASoccerMatchManager::RebuildFormationAssignmentsForTeam(
	ESoccerTeam Team,
	ESoccerFormationSystem PreviousFormationSystem,
	bool bPreserveExistingAssignments
)
{
	const FSoccerFormationDefinition& NewDefinition =
		SoccerFormationLibrary::GetDefinition(GetFormationSystemForTeam(Team));

	if (!SoccerFormationLibrary::IsValidSevenASideDefinition(NewDefinition))
	{
		return;
	}

	TArray<ASoccerCharacterBase*> Players;
	CollectFormationPlayersForTeam(Team, Players);

	TMap<ASoccerCharacterBase*, FName>& Assignments =
		GetMutableFormationAssignmentsForTeam(Team);

	const TMap<ASoccerCharacterBase*, FName> PreviousAssignments = Assignments;
	Assignments.Reset();

	if (Players.Num() == 0)
	{
		return;
	}

	if (Players.Num() != NewDefinition.Slots.Num())
	{
		ASoccerDebugManager::Message(
			this,
			ESoccerDebugCategory::Formation,
			FString::Printf(
				TEXT("Formation assignment warning: team=%d players=%d slots=%d"),
				static_cast<int32>(Team),
				Players.Num(),
				NewDefinition.Slots.Num()
			),
			FColor::Yellow
		);
	}

	const FSoccerFormationDefinition& PreviousDefinition =
		SoccerFormationLibrary::GetDefinition(PreviousFormationSystem);

	TMap<ASoccerCharacterBase*, FName> PreviousSlotIds;
	if (bPreserveExistingAssignments)
	{
		for (const TPair<ASoccerCharacterBase*, FName>& Assignment : PreviousAssignments)
		{
			if (IsValid(Assignment.Key) && !Assignment.Value.IsNone())
			{
				PreviousSlotIds.Add(Assignment.Key, Assignment.Value);
			}
		}
	}

	const int32 AssignmentCount = FMath::Min(Players.Num(), NewDefinition.Slots.Num());
	if (AssignmentCount <= 0)
	{
		return;
	}

	// Seven-a-side means at most 7! = 5040 permutations. Exhaustive matching
	// gives deterministic globally coherent assignments and runs only on setup
	// or a formation change, never per Tick.
	TArray<int32> SlotPermutation;
	SlotPermutation.Reserve(NewDefinition.Slots.Num());
	for (int32 SlotIndex = 0; SlotIndex < NewDefinition.Slots.Num(); ++SlotIndex)
	{
		SlotPermutation.Add(SlotIndex);
	}

	TArray<int32> BestPermutation;
	float BestCost = TNumericLimits<float>::Max();

	do
	{
		float TotalCost = 0.0f;

		for (int32 PlayerIndex = 0; PlayerIndex < AssignmentCount; ++PlayerIndex)
		{
			ASoccerCharacterBase* Character = Players[PlayerIndex];
			const FSoccerFormationSlot& CandidateSlot =
				NewDefinition.Slots[SlotPermutation[PlayerIndex]];

			const FName* PreviousSlotIdPtr = PreviousSlotIds.Find(Character);
			const FName PreviousSlotId =
				PreviousSlotIdPtr != nullptr ? *PreviousSlotIdPtr : NAME_None;

			const FSoccerFormationSlot* PreviousSlot =
				FindFormationSlotById(PreviousDefinition, PreviousSlotId);

			TotalCost += CalculateFormationAssignmentCost(
				Team,
				Character,
				CandidateSlot,
				PreviousSlot,
				PreviousSlotId
			);
		}

		if (TotalCost < BestCost)
		{
			BestCost = TotalCost;
			BestPermutation = SlotPermutation;
		}
	}
	while (std::next_permutation(SlotPermutation.GetData(), SlotPermutation.GetData() + SlotPermutation.Num()));

	if (BestPermutation.Num() != NewDefinition.Slots.Num())
	{
		return;
	}

	Assignments.Reserve(AssignmentCount);

	for (int32 PlayerIndex = 0; PlayerIndex < AssignmentCount; ++PlayerIndex)
	{
		Assignments.Add(
			Players[PlayerIndex],
			NewDefinition.Slots[BestPermutation[PlayerIndex]].SlotId
		);
	}
}


void ASoccerMatchManager::HandleGoalScored(ESoccerTeam ScoringTeam)
{
	// Defensa extra:
	// SoccerGoalTrigger ya valida Playing, pero esto evita goles duplicados
	// si otro sistema llama directo a HandleGoalScored.
	if (MatchPlayState != ESoccerMatchPlayState::Playing)
	{
		return;
	}

	CancelBallOutOfPlayDelay();
	CancelThrowInRestart();
	CancelGoalLineRestart();

	if (ScoringTeam == ESoccerTeam::PlayerTeam)
	{
		PlayerTeamScore++;
	}
	else
	{
		OpponentTeamScore++;
	}

    // Goals are always on-target. Do not count twice if a goalkeeper already
    // saved/deflected this same shot, and do not attribute an own goal to
    // the shooter of the other team.
    if (IsPendingShotRecent5E() && PendingShotTeam5E == ScoringTeam &&
        !bPendingShotClassifiedOnTarget5E)
    {
        FSoccerMatchTeamStatistics5D& ScorerTotalsForStats =
            ScoringTeam == ESoccerTeam::PlayerTeam
                ? MatchStatistics5D.PlayerTeam : MatchStatistics5D.OpponentTeam;
        ++ScorerTotalsForStats.ShotsOnTarget;
        if (FSoccerPlayerMatchStatistics5G* ShooterStats =
            FindOrAddPlayerStatistics5G(PendingShotShooter5G.Get()))
        {
            ++ShooterStats->ShotsOnTarget;
        }
        bPendingShotClassifiedOnTarget5E = true;
    }

    // Attribute the scorer only when the last confirmed contact agrees with
    // the attacking shot, or when a goalkeeper merely deflected that shot.
    ASoccerCharacterBase* CreditedScorer = nullptr;
    const bool bRecentScoringShot = IsPendingShotRecent5E() &&
        PendingShotTeam5E == ScoringTeam && PendingShotShooter5G.IsValid();
    const bool bKeeperDeflection = IsValid(LastTouchCharacter) &&
        LastTouchCharacter->GetTeam() != ScoringTeam &&
        Cast<ASoccerAICharacter>(LastTouchCharacter) != nullptr &&
        Cast<ASoccerAICharacter>(LastTouchCharacter)->GetPlayerRole() ==
            ESoccerPlayerRole::Goalkeeper;

    if (bRecentScoringShot &&
        (LastTouchCharacter == PendingShotShooter5G.Get() || bKeeperDeflection))
    {
        CreditedScorer = PendingShotShooter5G.Get();
    }
    else if (!bRecentScoringShot && IsValid(LastTouchCharacter) &&
        LastTouchCharacter->GetTeam() == ScoringTeam)
    {
        CreditedScorer = LastTouchCharacter;
    }

    if (IsValid(CreditedScorer))
    {
        if (FSoccerPlayerMatchStatistics5G* ScorerStats =
            FindOrAddPlayerStatistics5G(CreditedScorer))
        {
            ++ScorerStats->Goals;
        }
        if (bRecentScoringShot && CreditedScorer == PendingShotShooter5G.Get() &&
            PendingShotAssister5G.IsValid() &&
            PendingShotAssister5G.Get() != CreditedScorer &&
            PendingShotAssister5G->GetTeam() == ScoringTeam)
        {
            if (FSoccerPlayerMatchStatistics5G* AssistStats =
                FindOrAddPlayerStatistics5G(PendingShotAssister5G.Get()))
            {
                ++AssistStats->Assists;
            }
        }
    }
    else if (IsValid(LastTouchCharacter) &&
        LastTouchCharacter->GetTeam() != ScoringTeam && !bKeeperDeflection)
    {
        // Only display an own goal if the last legal touch is truly opposing;
        // the scoreboard remains the referee's authoritative team result.
        if (FSoccerPlayerMatchStatistics5G* OwnGoalStats =
            FindOrAddPlayerStatistics5G(LastTouchCharacter))
        {
            ++OwnGoalStats->OwnGoals;
        }
    }
    bPendingShot5E = false;
    PendingShotShooter5G.Reset();
    PendingShotAssister5G.Reset();
    ClearAssistCandidate5G();

	PendingKickoffTeam =
		GetOppositeTeam(ScoringTeam);

	// Desde este momento el partido deja de estar en juego.
	// Esto evita que SoccerGoalTrigger vuelva a contar el mismo gol.
    MatchPlayState = ESoccerMatchPlayState::GoalScored;
    FString ScorerTimelineName5I = TEXT("AUTOR NO IDENTIFICADO");
    if (IsValid(CreditedScorer))
    {
        if (const FSoccerPlayerMatchStatistics5G* ScorerRecord5I =
            FindOrAddPlayerStatistics5G(CreditedScorer))
        {
            ScorerTimelineName5I = ScorerRecord5I->DisplayName;
        }
    }
    else if (IsValid(LastTouchCharacter) &&
        LastTouchCharacter->GetTeam() != ScoringTeam && !bKeeperDeflection)
    {
        if (const FSoccerPlayerMatchStatistics5G* OwnGoalRecord5I =
            FindOrAddPlayerStatistics5G(LastTouchCharacter))
        {
            ScorerTimelineName5I = FString::Printf(TEXT("AUTOGOL: %s"),
                *OwnGoalRecord5I->DisplayName);
        }
    }
    AppendMatchTimeline5I(TEXT("¡GOL!"),
        FString::Printf(TEXT("%s  |  %d - %d"),
            *ScorerTimelineName5I, PlayerTeamScore, OpponentTeamScore),
        true, ScoringTeam);
    PublishMatchAnnouncement(
        TEXT("¡GOOOOL!"),
        FString::Printf(TEXT("%s  |  %d - %d"),
            *GetAnnouncementClubName(ScoringTeam), PlayerTeamScore, OpponentTeamScore),
        FLinearColor(0.34f, 0.92f, 0.50f, 1.0f),
        4.0f
    );

	// Only a validated goal reaches this point. Sound before the goal replay;
	// the subsequent kickoff keeps its existing, independent authorization.
	if (bWhistleOnValidatedGoal)
	{
		PlayRefereeWhistle(
			RefereeWhistleGoalSound != nullptr
				? RefereeWhistleGoalSound
				: RefereeWhistleKickoffSound
		);
	}

	// Cortamos la lógica de posesión/juego, pero NO tocamos la física
	// ni la posición de la pelota. Queremos verla seguir dentro del arco.
	PossessionTeam = ESoccerPossessionTeam::None;
	PossessingCharacter = nullptr;

	ClearAttackState();
	ClearAssignedAI();
	ClearNoRetouchRestriction();
	ClearAttackRunRelease();

	ReleaseAllAIBallPossessions();
	ReleaseAllHumanBallPossessions();

	const float GoalReplayPostDelay =
		bEnableInstantReplayAfterGoal && IsValid(InstantReplayManager)
		? FMath::Max(0.0f, InstantReplayGoalPostEventSeconds)
		: 0.0f;
	const float EffectiveGoalResetDelay =
		FMath::Max(0.0f, GoalResetDelay) + GoalReplayPostDelay;

	if (GetWorld() != nullptr)
	{
		GetWorldTimerManager().ClearTimer(
			GoalResetTimerHandle
		);

		GetWorldTimerManager().SetTimer(
			GoalResetTimerHandle,
			this,
			&ASoccerMatchManager::ResetAfterGoal,
			EffectiveGoalResetDelay,
			false
		);
	}
	else
	{
		ResetAfterGoal();
	}

	/*
	 * The replay may wait briefly to record action after the goal. The reset
	 * timer includes that delay and then pauses naturally during playback.
	 */
	TryStartGoalInstantReplay(ScoringTeam);
}

void ASoccerMatchManager::ResetAfterGoal()
{
	if (GetWorld() != nullptr)
	{
		GetWorldTimerManager().ClearTimer(
			GoalResetTimerHandle
		);
		GetWorldTimerManager().ClearTimer(
			GoalReplayStartTimerHandle
		);
	}

	PossessionTeam = ESoccerPossessionTeam::None;
	PossessingCharacter = nullptr;

	ClearAttackState();
	ClearAssignedAI();
	ClearNoRetouchRestriction();
	ClearAttackRunRelease();

	ReleaseAllAIBallPossessions();
	ReleaseAllHumanBallPossessions();

	// StartKickoff ya llama a ResetBallToCenter().
	// Por eso el teletransporte de la pelota ocurre recién ahora,
	// después de GoalResetDelay segundos.
	StartKickoff(PendingKickoffTeam);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			1.5f,
			FColor::Yellow,
			TEXT("Jugadores volviendo a puestos para el saque")
		);
	}
}

void ASoccerMatchManager::ResetBallToCenter()
{
	if (!IsValid(SoccerBall))
	{
		FindSoccerBall();
	}

	if (!IsValid(SoccerBall))
	{
		return;
	}

	const float BallRadius = SoccerBall->GetBallRadiusCm();
	FVector ResetLocation = IsValid(SoccerField)
		? SoccerField->GetPitchCenterWorldLocation(BallRadius)
		: FVector(
			SoccerFieldDimensions::HalfwayLineX,
			SoccerFieldDimensions::CenterY,
			BallRadius
		);

	// Preserve the existing Blueprint tuning as additional vertical clearance.
	ResetLocation.Z += FMath::Max(0.0f, BallResetHeight - BallRadius);

	SoccerBall->SetPossessed(false);

	SoccerBall->SetActorLocation(
		ResetLocation,
		false,
		nullptr,
		ETeleportType::TeleportPhysics
	);

	SoccerBall->StopBallKeepingPhysics();
}

void ASoccerMatchManager::ReleaseAllAIBallPossessions()
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return;
	}

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* SoccerAICharacter = *It;

		if (!IsValid(SoccerAICharacter))
		{
			continue;
		}

		SoccerAICharacter->ReleaseAIBall();
		SoccerAICharacter->SetAIChasingBall(false);
	}
}

void ASoccerMatchManager::ClearAssignedAI()
{
    // Invalidate all previously advertised destinations on possession/phase resets.
    ++CollectiveDestinationGenerationIC2;
	PlayerTeamPressureAI = nullptr;
	OpponentTeamPressureAI = nullptr;

	PlayerTeamSupportAI = nullptr;
	OpponentTeamSupportAI = nullptr;

	PlayerTeamCoverAI = nullptr;
	OpponentTeamCoverAI = nullptr;

	PlayerTeamDefensiveMarkerAI = nullptr;
	OpponentTeamDefensiveMarkerAI = nullptr;

	PlayerTeamDefensiveMarkedReceiver = nullptr;
	OpponentTeamDefensiveMarkedReceiver = nullptr;

	ClearExplicitIndividualMarkingAssignmentsForTeam(
		ESoccerTeam::PlayerTeam
	);
	ClearExplicitIndividualMarkingAssignmentsForTeam(
		ESoccerTeam::OpponentTeam
	);
}

FVector ASoccerMatchManager::GetOwnGoalReferenceLocation(
	ESoccerTeam Team
) const
{
	const float GoalLineSign = GetOwnGoalLineSign(Team);

	if (IsValid(SoccerField))
	{
		return SoccerField->GetGoalCenterWorldLocation(GoalLineSign);
	}

	return SoccerFieldDimensions::GetGoalCenterLocalLocation(GoalLineSign);
}

FVector ASoccerMatchManager::GetOpponentGoalReferenceLocation(
	ESoccerTeam Team
) const
{
	const float GoalLineSign = GetOpponentGoalLineSign(Team);

	if (IsValid(SoccerField))
	{
		return SoccerField->GetGoalCenterWorldLocation(GoalLineSign);
	}

	return SoccerFieldDimensions::GetGoalCenterLocalLocation(GoalLineSign);
}

ESoccerFieldZone ASoccerMatchManager::GetFieldZoneForTeam(
	const FVector& WorldLocation,
	ESoccerTeam Team
) const
{
	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(Team);

	const FVector OpponentGoalLocation =
		GetOpponentGoalReferenceLocation(Team);

	FVector AttackVector =
		OpponentGoalLocation - OwnGoalLocation;

	AttackVector.Z = 0.0f;

	const float FieldLength = AttackVector.Size();

	if (FieldLength <= 1.0f)
	{
		return ESoccerFieldZone::ZoneC;
	}

	const FVector AttackDirection =
		AttackVector / FieldLength;

	FVector FromOwnGoal =
		WorldLocation - OwnGoalLocation;

	FromOwnGoal.Z = 0.0f;

	const float DistanceAlongField =
		FVector::DotProduct(
			FromOwnGoal,
			AttackDirection
		);

	const float FieldAlpha =
		FMath::Clamp(
			DistanceAlongField / FieldLength,
			0.0f,
			0.999f
		);

	const int32 ZoneIndex =
		FMath::Clamp(
			FMath::FloorToInt(FieldAlpha * 6.0f),
			0,
			5
		);

	switch (ZoneIndex)
	{
	case 0:
		return ESoccerFieldZone::ZoneA;

	case 1:
		return ESoccerFieldZone::ZoneB;

	case 2:
		return ESoccerFieldZone::ZoneC;

	case 3:
		return ESoccerFieldZone::ZoneD;

	case 4:
		return ESoccerFieldZone::ZoneE;

	case 5:
	default:
		return ESoccerFieldZone::ZoneF;
	}
}

ESoccerFieldZone ASoccerMatchManager::GetCharacterFieldZone(
	const ASoccerCharacterBase* Character
) const
{
	if (!IsValid(Character))
	{
		return ESoccerFieldZone::ZoneC;
	}

	return GetFieldZoneForTeam(
		Character->GetActorLocation(),
		Character->GetTeam()
	);
}

ESoccerFieldZone ASoccerMatchManager::GetBallFieldZoneForTeam(
	ESoccerTeam Team
) const
{
	if (!IsValid(SoccerBall))
	{
		return ESoccerFieldZone::ZoneC;
	}

	return GetFieldZoneForTeam(
		SoccerBall->GetActorLocation(),
		Team
	);
}

ESoccerBallSituation ASoccerMatchManager::GetBallSituationForCharacter(
	const ASoccerCharacterBase* Character
) const
{
	if (!IsValid(Character))
	{
		return ESoccerBallSituation::FreeBall;
	}

	if (!IsValid(PossessingCharacter))
	{
		return ESoccerBallSituation::FreeBall;
	}

	if (PossessingCharacter == Character)
	{
		return ESoccerBallSituation::SelfPossession;
	}

	if (PossessingCharacter->GetTeam() == Character->GetTeam())
	{
		return ESoccerBallSituation::OwnTeamPossession;
	}

	return ESoccerBallSituation::OpponentTeamPossession;
}

FVector ASoccerMatchManager::ProjectLocationToNavigation(
	const FVector& DesiredLocation,
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return DesiredLocation;
	}

	UNavigationSystemV1* NavigationSystem =
		FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);

	if (NavigationSystem == nullptr)
	{
		return DesiredLocation;
	}

	FNavLocation ProjectedLocation;

	const bool bProjected =
		NavigationSystem->ProjectPointToNavigation(
			DesiredLocation,
			ProjectedLocation,
			FVector(
				NavigationProjectionExtent,
				NavigationProjectionExtent,
				NavigationProjectionExtent
			)
		);

	if (bProjected)
	{
		FVector Result = ProjectedLocation.Location;

		if (SoccerAICharacter != nullptr)
		{
			Result.Z = SoccerAICharacter->GetActorLocation().Z;
		}

		return Result;
	}

	return DesiredLocation;
}

bool ASoccerMatchManager::HasActiveAttack() const
{
	return IsRestartContextActive() || bHasLastTouchTeam;
}

ESoccerTeam ASoccerMatchManager::GetCurrentAttackingTeam() const
{
	if (IsRestartContextActive())
	{
		return ActiveRestartTeam;
	}

	return bHasPassiveDeflectionTacticalAttackTeam
		? PassiveDeflectionTacticalAttackTeam
		: LastTouchTeam;
}

ESoccerTeam ASoccerMatchManager::GetCurrentDefendingTeam() const
{
	return GetOppositeTeam(GetCurrentAttackingTeam());
}

ASoccerCharacterBase* ASoccerMatchManager::GetLastTouchCharacter() const
{
	return LastTouchCharacter;
}

bool ASoccerMatchManager::RegisterPassiveBallDeflection(
	ASoccerCharacterBase* DeflectingCharacter,
	const FVector& ContactLocation
)
{
	if (
		!IsValid(DeflectingCharacter) ||
		!IsValid(SoccerBall) ||
		IsBallOutOfPlayDelayActive() ||
		MatchPlayState != ESoccerMatchPlayState::Playing ||
		IsRestartContextActive() ||
		IsValid(PossessingCharacter) ||
		!CanCharacterTouchBallNow(DeflectingCharacter)
		)
	{
		return false;
	}

	const bool bHadTacticalAttackingTeam = HasActiveAttack();
	const ESoccerTeam TacticalAttackingTeamBeforeDeflection =
		bHadTacticalAttackingTeam
		? GetCurrentAttackingTeam()
		: DeflectingCharacter->GetTeam();

	/*
	 * A legal touch by anybody else releases the taker's no-retouch lock. A
	 * same-player touch was rejected above by CanCharacterTouchBallNow().
	 */
	if (bNoRetouchRestrictionActive)
	{
		if (
			!IsValid(NoRetouchRestrictedCharacter) ||
			DeflectingCharacter != NoRetouchRestrictedCharacter
			)
		{
			ClearNoRetouchRestriction();
		}
	}

	if (
		ActiveHumanPassRequestType != ESoccerHumanPassRequestType::None &&
		DeflectingCharacter == ActiveHumanPassRequestingHuman
		)
	{
		ClearActiveHumanPassRequest(
			TEXT("Pedido de pase desactivado: el humano desvio la pelota"),
			FLinearColor(0.55f, 0.85f, 1.0f, 1.0f),
			true
		);
	}

    ClearAssistCandidate5G();
	ClearOpenPlayPassIntent();

	/*
	 * A rebound from an opponent (for example a defensive wall) does not reset
	 * an already pending offside position. A passive contact by the attacking
	 * side still counts as a new teammate touch and uses the normal evaluator.
	 */
	const bool bPreserveOpponentDeflectionOffsideSnapshot =
		bHasPendingOffsideSnapshot &&
		DeflectingCharacter->GetTeam() != PendingOffsideAttackingTeam;

	if (
		!bPreserveOpponentDeflectionOffsideSnapshot &&
		TryHandlePendingOffsideTouch(DeflectingCharacter)
		)
	{
        ObserveBotPassTouch5(DeflectingCharacter, false, true);
		ObserveHumanRequestedPassTouch(DeflectingCharacter, false, true);
		return true;
	}

    ObserveBotPassTouch5(DeflectingCharacter, false, false);
	ObserveHumanRequestedPassTouch(DeflectingCharacter, false, false);
	bHasLastTouchTeam = true;
	LastTouchTeam = DeflectingCharacter->GetTeam();
	LastTouchCharacter = DeflectingCharacter;
	LastTouchLocation = ContactLocation.ContainsNaN()
		? DeflectingCharacter->GetActorLocation()
		: ContactLocation;

	bHasPassiveDeflectionTacticalAttackTeam =
		bHadTacticalAttackingTeam;
	PassiveDeflectionTacticalAttackTeam =
		TacticalAttackingTeamBeforeDeflection;

	if (!bPreserveOpponentDeflectionOffsideSnapshot)
	{
		RefreshPendingOffsideSnapshotForTouch(DeflectingCharacter);
	}

	ClearFreeBallChaserMemory();
	ClearAssignedAI();
	MatchStateUpdateAccumulator = 0.0f;

	if (HasActiveAttack())
	{
		AssignAttackDefenseRoles();
	}
	else
	{
		AssignFreeBallRoles();
	}

	return true;
}

bool ASoccerMatchManager::RegisterGoalkeeperReboundTouch(
	ASoccerAICharacter* Goalkeeper
)
{
	if (
		!IsValid(Goalkeeper) ||
		Goalkeeper->GetPlayerRole() != ESoccerPlayerRole::Goalkeeper
		)
	{
		return false;
	}

	if (!TryRegisterIntentionalBallTouch(Goalkeeper))
	{
		return false;
	}

	// The save has already touched and released the ball. Make the logical
	// possession state match the physics immediately instead of waiting for the
	// next periodic possession scan.
	PossessingCharacter = nullptr;
	PossessionTeam = ESoccerPossessionTeam::None;

	ClearAssignedAI();
	MatchStateUpdateAccumulator = 0.0f;

	if (
		MatchPlayState == ESoccerMatchPlayState::Playing &&
		!IsRestartContextActive()
		)
	{
		if (HasActiveAttack())
		{
			AssignAttackDefenseRoles();
		}
		else
		{
			AssignFreeBallRoles();
		}
	}

	return true;
}

bool ASoccerMatchManager::BeginIntentionalLooseBallTouch(
	ASoccerCharacterBase* TouchingCharacter
)
{
	if (!IsValid(TouchingCharacter) || !TryRegisterIntentionalBallTouch(TouchingCharacter))
	{
		return false;
	}

	PossessingCharacter = nullptr;
	PossessionTeam = ESoccerPossessionTeam::None;
	const float CurrentTime = GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;
	IntentionalLooseBallClaimUnlockTime =
		CurrentTime + FMath::Max(0.0f, IntentionalLooseBallClaimDelay);

	ClearFreeBallChaserMemory();
	ClearAssignedAI();
	MatchStateUpdateAccumulator = 0.0f;

	if (
		MatchPlayState == ESoccerMatchPlayState::Playing &&
		!IsRestartContextActive()
		)
	{
		if (HasActiveAttack())
		{
			AssignAttackDefenseRoles();
		}
		else
		{
			AssignFreeBallRoles();
		}
	}

	return true;
}

void ASoccerMatchManager::ReleaseControlledBallPossession(
	ASoccerCharacterBase* ReleasingCharacter
)
{
	if (
		!IsValid(ReleasingCharacter) ||
		PossessingCharacter != ReleasingCharacter
		)
	{
		return;
	}

	PossessingCharacter = nullptr;
	PossessionTeam = ESoccerPossessionTeam::None;

	ClearFreeBallChaserMemory();
	ClearAssignedAI();
	MatchStateUpdateAccumulator = 0.0f;

	if (
		MatchPlayState == ESoccerMatchPlayState::Playing &&
		!IsRestartContextActive()
		)
	{
		AssignFreeBallRoles();
	}
}

bool ASoccerMatchManager::CanCharacterClaimLooseBallNow(
	const ASoccerCharacterBase* Character
) const
{
	if (!IsValid(Character))
	{
		return false;
	}

	const float CurrentTime = GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;
	return CurrentTime >= IntentionalLooseBallClaimUnlockTime;
}

void ASoccerMatchManager::RegisterIntentionalBallTouch(
	ASoccerCharacterBase* TouchingCharacter
)
{
	TryRegisterIntentionalBallTouch(TouchingCharacter);
}

bool ASoccerMatchManager::TryRegisterIntentionalBallTouch(
	ASoccerCharacterBase* TouchingCharacter
)
{
	if (!IsValid(TouchingCharacter))
	{
		return false;
	}

	if (IsBallOutOfPlayDelayActive())
	{
		return false;
	}

	const AThirdPersonCppCharacter* TouchingHuman =
		Cast<AThirdPersonCppCharacter>(TouchingCharacter);

	const bool bCompletingHumanThrowInTouch =
		IsValid(TouchingHuman) &&
		CanHumanThrowInTakerExecuteNow(TouchingHuman);

	// Human input must respect the restart phase before a touch is registered.
	// Throw-ins are the one hand-possession exception: ordinary human ball input
	// remains locked, but the execution state may explicitly register the legal
	// release touch once the montage reaches its release frame.
	if (
		IsValid(TouchingHuman) &&
		!CanHumanStartBallActionNow(TouchingHuman) &&
		!bCompletingHumanThrowInTouch
	)
	{
		return false;
	}

	// A penalty first touch must be fully registered before we release the
	// restart and before we install the taker's no-retouch restriction.
	// Previously we enabled the restriction here and then the same first touch
	// immediately failed the generic no-retouch check below. That left the ball
	// untouched while MatchPlayState had already returned to Playing.
	const bool bCompletingPenaltyKickTouch = IsPenaltyKickRestartActive();

	const bool bCompletingHumanFreeKickTouch =
		IsValid(TouchingHuman) &&
		FreeKickRestart.CanHumanTakerExecute(*this, TouchingHuman);

	const bool bCompletingHumanNonFreeKickRestartTouch =
		IsValid(TouchingHuman) &&
		!bCompletingHumanFreeKickTouch &&
		CanHumanFootRestartTakerExecuteNow(TouchingHuman) &&
		(
			ActiveRestartType == ESoccerRestartType::Kickoff ||
			ActiveRestartType == ESoccerRestartType::GoalKick ||
			ActiveRestartType == ESoccerRestartType::CornerKick
		);

	if (
		bCompletingPenaltyKickTouch &&
		!PenaltyKickRestart.CanAcceptFirstTouch(*this, TouchingCharacter)
	)
	{
		return false;
	}

	// Durante un lateral pendiente nadie puede registrar un toque normal.
	// El ejecutor del lateral se registra explícitamente al liberar la pelota.
	if (
		IsThrowInRestartActive() &&
		!bThrowInBallReleased &&
		TouchingCharacter != ThrowInTakerAI &&
		!bCompletingHumanThrowInTouch
		)
	{
		return false;
	}

	// Regla fuerte: ningún otro jugador puede registrar un toque sobre la
	// pelota mientras permanezca asegurada en las manos del arquero.
	if (IsBallProtectedFromCharacter(TouchingCharacter))
	{
		return false;
	}

	if (bNoRetouchRestrictionActive)
	{
		if (!IsValid(NoRetouchRestrictedCharacter))
		{
			ClearNoRetouchRestriction();
		}
		else if (TouchingCharacter == NoRetouchRestrictedCharacter)
		{
			return false;
		}
		else
		{
			ClearNoRetouchRestriction();
		}
	}

	// A persistent pass request ends as soon as the requesting human touches
	// the ball, regardless of whether possession is established afterwards.
	if (
		ActiveHumanPassRequestType != ESoccerHumanPassRequestType::None &&
		TouchingCharacter == ActiveHumanPassRequestingHuman
	)
	{
		ClearActiveHumanPassRequest(
			TEXT("Pedido de pase desactivado: el humano toco la pelota"),
			FLinearColor(0.55f, 0.85f, 1.0f, 1.0f),
			true
		);
	}

    // Stage 5G: only a received intended pass may become an assist.
    // A touch by any other player interrupts an earlier candidate.
    if (AssistReceiver5G.IsValid() && AssistReceiver5G.Get() != TouchingCharacter)
    {
        ClearAssistCandidate5G();
    }
    const bool bLiveOpenPlayTouch5H =
        MatchPlayState == ESoccerMatchPlayState::Playing &&
        !IsRestartContextActive() && IsMatchPeriodGameplayActive();
    ASoccerCharacterBase* OriginPasser5H =
        bLiveOpenPlayTouch5H && IsOpenPlayPassIntentValid()
            ? OpenPlayPasser : nullptr;
    ASoccerCharacterBase* CompletedPasser5G =
        bOpenPlayPassIntentActive &&
        OpenPlayIntendedReceiver == TouchingCharacter &&
        IsValid(OpenPlayPasser) &&
        OpenPlayPasser->GetTeam() == TouchingCharacter->GetTeam()
            ? OpenPlayPasser : nullptr;

	// El primer toque posterior al golpeo termina la reserva del receptor,
	// incluso si ese toque luego deriva en una infraccion de offside.
	ClearOpenPlayPassIntent();

	if (TryHandlePendingOffsideTouch(TouchingCharacter))
	{
        ObserveBotPassTouch5(TouchingCharacter, true, true);
		ObserveHumanRequestedPassTouch(TouchingCharacter, true, true);
		return false;
	}
    ObserveBotPassTouch5(TouchingCharacter, true, false);
	ObserveHumanRequestedPassTouch(TouchingCharacter, true, false);

    // A legal deliberate first contact ends the registered pass exactly once.
    // Opponent contact counts as an interception (even when the ball remains
    // loose); teammate contact counts as a completed pass. Offside was excluded.
    if (IsValid(OriginPasser5H) && OriginPasser5H != TouchingCharacter)
    {
        if (OriginPasser5H->GetTeam() == TouchingCharacter->GetTeam())
        {
            if (FSoccerPlayerMatchStatistics5G* PasserStats =
                FindOrAddPlayerStatistics5G(OriginPasser5H))
            {
                ++PasserStats->PassesCompleted;
            }
        }
        else if (FSoccerPlayerMatchStatistics5G* DefenderStats =
            FindOrAddPlayerStatistics5G(TouchingCharacter))
        {
            ++DefenderStats->Interceptions;
        }
    }

    // Confirm an assist candidate only after the touch passes the referee's
    // legality checks. An offside reception is not a completed pass.
    if (IsValid(CompletedPasser5G))
    {
        AssistPasser5G = CompletedPasser5G;
        AssistReceiver5G = TouchingCharacter;
        AssistPassWorldTime5G = GetWorld() ? GetWorld()->GetTimeSeconds() : -1000.0f;
    }

	bHasPassiveDeflectionTacticalAttackTeam = false;
	bHasLastTouchTeam = true;
	LastTouchTeam = TouchingCharacter->GetTeam();
	LastTouchCharacter = TouchingCharacter;
	LastTouchLocation = TouchingCharacter->GetActorLocation();
	RefreshPendingOffsideSnapshotForTouch(TouchingCharacter);

	if (bCompletingPenaltyKickTouch)
	{
		PenaltyKickRestart.OnFirstTouchRegistered(*this, TouchingCharacter);
	}

	if (bCompletingHumanFreeKickTouch)
	{
		const ESoccerRestartType CompletedRestartType =
			FreeKickRestart.IsSupportedType(ActiveRestartType)
			? ActiveRestartType
			: ESoccerRestartType::DirectFreeKick;

		DestroyActiveRestartHumanRestrictionIndicator();

		// The real first touch is the restart boundary. From this instant the ball
		// is live, the taker receives the normal no-retouch restriction, and the
		// explicit state object is asked to hand control back to Playing.
		MatchPlayState = ESoccerMatchPlayState::Playing;
		EndRestartContext();
		StartNoRetouchRestriction(TouchingCharacter);
		StartAttackRunReleaseForTeam(TouchingCharacter->GetTeam());
		ClearAssignedAI();
		RequestMatchStateTransition(ESoccerMatchStateTransition::Playing);

		ASoccerDebugManager::Message(
			this,
			ESoccerDebugCategory::Restarts,
			CompletedRestartType == ESoccerRestartType::DirectFreeKick
				? TEXT("Tiro libre directo realizado por el humano")
				: TEXT("Tiro libre por offside realizado por el humano"),
			FColor::Green
		);
	}

	if (bCompletingHumanNonFreeKickRestartTouch)
	{
		const ESoccerRestartType CompletedRestartType = ActiveRestartType;

		DestroyActiveRestartHumanRestrictionIndicator();

		// Goal kicks and corners never create an offside offence directly. The
		// generic touch registration above may have prepared a snapshot, so erase
		// it before open play begins.
		if (
			CompletedRestartType == ESoccerRestartType::GoalKick ||
			CompletedRestartType == ESoccerRestartType::CornerKick
		)
		{
			ClearPendingOffsideSnapshot();
		}

		MatchPlayState = ESoccerMatchPlayState::Playing;
		EndRestartContext();

		if (
			CompletedRestartType == ESoccerRestartType::GoalKick ||
			CompletedRestartType == ESoccerRestartType::CornerKick
		)
		{
			GoalLineRestart.ResetRuntime();
		}

		StartNoRetouchRestriction(TouchingCharacter);
		StartAttackRunReleaseForTeam(TouchingCharacter->GetTeam());
		ClearAssignedAI();
		RequestMatchStateTransition(ESoccerMatchStateTransition::Playing);

		const TCHAR* CompletedMessage = TEXT("Reanudacion realizada por el humano");
		if (CompletedRestartType == ESoccerRestartType::Kickoff)
		{
			CompletedMessage = TEXT("Saque del centro realizado por el humano");
		}
		else if (CompletedRestartType == ESoccerRestartType::GoalKick)
		{
			CompletedMessage = TEXT("Saque de arco realizado por el humano");
		}
		else if (CompletedRestartType == ESoccerRestartType::CornerKick)
		{
			CompletedMessage = TEXT("Corner realizado por el humano");
		}

		ASoccerDebugManager::Message(
			this,
			ESoccerDebugCategory::Restarts,
			CompletedMessage,
			FColor::Green
		);
	}

	return true;
}

bool ASoccerMatchManager::CanCharacterTouchBallNow(
	const ASoccerCharacterBase* Character
) const
{
	if (IsBallOutOfPlayDelayActive())
	{
		return false;
	}

	if (
		IsThrowInRestartActive() &&
		!bThrowInBallReleased
		)
	{
		return false;
	}

	if (IsGoalLineRestartActive())
	{
		const AThirdPersonCppCharacter* HumanCharacter =
			Cast<const AThirdPersonCppCharacter>(Character);

		if (
			!IsValid(HumanCharacter) ||
			!CanHumanFootRestartTakerExecuteNow(HumanCharacter)
		)
		{
			return false;
		}
	}

	if (IsBallProtectedFromCharacter(Character))
	{
		return false;
	}

	if (!bNoRetouchRestrictionActive)
	{
		return true;
	}

	if (!IsValid(NoRetouchRestrictedCharacter))
	{
		return true;
	}

	if (!IsValid(Character))
	{
		return false;
	}

	return Character != NoRetouchRestrictedCharacter;
}

bool ASoccerMatchManager::CanHumanStartBallActionNow(
	const AThirdPersonCppCharacter* Character
) const
{
	if (!IsValid(Character))
	{
		return false;
	}

	// Penalty execution already has a dedicated human-taker flow. Preparation
	// stays locked; only the designated human may act once the taking phase has
	// actually begun.
	if (IsPenaltyKickRestartActive())
	{
		return
			IsHumanPenaltyTaker(Character) &&
			MatchPlayState == ESoccerMatchPlayState::PenaltyKickTaking &&
			CanCharacterTouchBallNow(Character);
	}

	// Stationary foot restarts use the same strong input lock during Configuration
	// and Preparation. Once Execution starts, only the human who currently owns
	// that restart receives a temporary exception.
	if (CanHumanFootRestartTakerExecuteNow(Character))
	{
		return CanCharacterTouchBallNow(Character);
	}

	// A human set-piece impact ends the restart context immediately, while the
	// explicit state transition to Playing is applied on the manager tick. Do not
	// clear the just-finished kick animation in that one-frame handoff.
	if (
		PendingMatchStateTransition == ESoccerMatchStateTransition::Playing &&
		MatchPlayState == ESoccerMatchPlayState::Playing &&
		!IsRestartContextActive()
	)
	{
		return CanCharacterTouchBallNow(Character);
	}

	// Configuration states can exist for one tick before their Preparation
	// helper creates the restart context. They must already be locked, otherwise
	// a click in that narrow window can arm a chase/kick against the restart ball.
	if (
		ActiveMatchState &&
		ActiveMatchState->GetStateId() != ESoccerMatchStateId::Playing
		)
	{
		return false;
	}

	// All other direct human ball actions require genuine open play. Checking
	// both bridges is intentional: some restart helpers set MatchPlayState to
	// Playing immediately before their AI taker registers the first touch, while
	// the restart context remains active until that touch is completed.
	if (
		MatchPlayState != ESoccerMatchPlayState::Playing ||
		IsRestartContextActive()
		)
	{
		return false;
	}

	return CanCharacterTouchBallNow(Character);
}

void ASoccerMatchManager::StartNoRetouchRestriction(
	ASoccerCharacterBase* RestrictedCharacter
)
{
	if (!IsValid(RestrictedCharacter))
	{
		ClearNoRetouchRestriction();
		return;
	}

	bNoRetouchRestrictionActive = true;
	NoRetouchRestrictedCharacter = RestrictedCharacter;
}

void ASoccerMatchManager::ClearNoRetouchRestriction()
{
	bNoRetouchRestrictionActive = false;
	NoRetouchRestrictedCharacter = nullptr;
}

ESoccerTeam ASoccerMatchManager::GetOppositeTeam(ESoccerTeam Team) const
{
	return
		Team == ESoccerTeam::PlayerTeam
		? ESoccerTeam::OpponentTeam
		: ESoccerTeam::PlayerTeam;
}

float ASoccerMatchManager::GetFieldLateralOffsetForTeam(
	const FVector& WorldLocation,
	ESoccerTeam Team
) const
{
	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(Team);

	const FVector RightDirection =
		GetFieldRightDirectionForTeam(Team);

	if (RightDirection.IsNearlyZero())
	{
		return 0.0f;
	}

	return FVector::DotProduct(
		WorldLocation - OwnGoalLocation,
		RightDirection
	);
}

FVector ASoccerMatchManager::GetFieldAttackDirectionForTeam(
	ESoccerTeam Team
) const
{
	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(Team);

	const FVector OpponentGoalLocation =
		GetOpponentGoalReferenceLocation(Team);

	FVector AttackDirection =
		OpponentGoalLocation - OwnGoalLocation;

	AttackDirection.Z = 0.0f;

	return AttackDirection.GetSafeNormal();
}

FVector ASoccerMatchManager::GetFieldRightDirectionForTeam(
	ESoccerTeam Team
) const
{
	const FVector AttackDirection =
		GetFieldAttackDirectionForTeam(Team);

	if (AttackDirection.IsNearlyZero())
	{
		return FVector::RightVector;
	}

	FVector RightDirection =
		FVector::CrossProduct(
			FVector::UpVector,
			AttackDirection
		);

	RightDirection.Z = 0.0f;

	return RightDirection.GetSafeNormal();
}

void ASoccerMatchManager::DrawFormationDebug() const
{
	if (!ASoccerDebugManager::IsWorldDrawingEnabled(
		this,
		ESoccerDebugCategory::Formation
	))
	{
		return;
	}

	DrawFormationDebugForTeam(ESoccerTeam::PlayerTeam);
	DrawFormationDebugForTeam(ESoccerTeam::OpponentTeam);
}

void ASoccerMatchManager::DrawIndividualMarkingDebug() const
{
	if (!ASoccerDebugManager::IsWorldDrawingEnabled(
		this,
		ESoccerDebugCategory::IndividualMarking
	))
	{
		return;
	}

	DrawIndividualMarkingDebugForTeam(ESoccerTeam::PlayerTeam);
	DrawIndividualMarkingDebugForTeam(ESoccerTeam::OpponentTeam);
}

void ASoccerMatchManager::DrawIndividualMarkingDebugForTeam(
	ESoccerTeam Team
) const
{
	const TMap<ASoccerAICharacter*, ASoccerCharacterBase*>& ExplicitMarks =
		GetExplicitIndividualMarkingAssignmentsForTeamInternal(Team);

	for (
		const TPair<ASoccerAICharacter*, ASoccerCharacterBase*>& ExplicitMark :
		ExplicitMarks
		)
	{
		if (!IsValid(ExplicitMark.Key) || !IsValid(ExplicitMark.Value))
		{
			continue;
		}

		FVector MarkerLocation = ExplicitMark.Key->GetActorLocation();
		FVector TargetLocation = ExplicitMark.Value->GetActorLocation();
		MarkerLocation.Z += FormationDebugHeight + 25.0f;
		TargetLocation.Z += FormationDebugHeight + 25.0f;

		ASoccerDebugManager::DrawLine(
			this,
			ESoccerDebugCategory::IndividualMarking,
			MarkerLocation,
			TargetLocation,
			FColor::Magenta,
			0.05f,
			2.5f
		);
	}
}

void ASoccerMatchManager::DrawFormationDebugForTeam(
	ESoccerTeam Team
) const
{
	const ESoccerFormationSystem FormationSystem =
		GetFormationSystemForTeam(Team);

	const FSoccerFormationDefinition& Definition =
		SoccerFormationLibrary::GetDefinition(FormationSystem);

	if (!SoccerFormationLibrary::IsValidSevenASideDefinition(Definition))
	{
		return;
	}

	const bool bPlayerTeam = Team == ESoccerTeam::PlayerTeam;
	const FColor TeamColor =
		bPlayerTeam ? FColor::Cyan : FColor(255, 165, 0);
	const FString TeamPrefix = bPlayerTeam ? TEXT("P") : TEXT("O");

	for (const FSoccerFormationSlot& Slot : Definition.Slots)
	{
		FVector SlotLocation = GetFormationSlotWorldLocation(Team, Slot);

		if (SlotLocation.IsNearlyZero())
		{
			continue;
		}

		SlotLocation.Z += FormationDebugHeight;

		ASoccerDebugManager::DrawSphere(
			this,
			ESoccerDebugCategory::Formation,
			SlotLocation,
			FormationDebugSphereRadius,
			TeamColor,
			0.05f,
			12,
			2.0f
		);

		ASoccerCharacterBase* AssignedCharacter =
			GetFormationSlotAssignedCharacter(Team, Slot.SlotId);

		FString AssignedName = TEXT("unassigned");
		if (IsValid(AssignedCharacter))
		{
			AssignedName = AssignedCharacter->GetName();

			FVector CharacterLocation = AssignedCharacter->GetActorLocation();
			CharacterLocation.Z = SlotLocation.Z;

			ASoccerDebugManager::DrawLine(
				this,
				ESoccerDebugCategory::Formation,
				CharacterLocation,
				SlotLocation,
				TeamColor,
				0.05f,
				1.5f
			);
		}

		ASoccerDebugManager::DrawString(
			this,
			ESoccerDebugCategory::Formation,
			SlotLocation + FVector(0.0f, 0.0f, FormationDebugSphereRadius + 18.0f),
			FString::Printf(
				TEXT("%s %s <- %s"),
				*TeamPrefix,
				*Slot.SlotId.ToString(),
				*AssignedName
			),
			TeamColor,
			0.05f
		);
	}

	const TMap<ASoccerAICharacter*, ASoccerCharacterBase*>& ExplicitMarks =
		GetExplicitIndividualMarkingAssignmentsForTeamInternal(Team);

	ASoccerDebugManager::SetPersistentLine(
		this,
		ESoccerDebugCategory::Formation,
		bPlayerTeam ? 0 : 1,
		FString::Printf(
			TEXT("%s formation: %s | assigned %d/%d | explicit marks %d | open-play structure %s"),
			bPlayerTeam ? TEXT("PlayerTeam") : TEXT("OpponentTeam"),
			*Definition.DisplayName.ToString(),
			GetFormationAssignmentsForTeamInternal(Team).Num(),
			Definition.Slots.Num(),
			ExplicitMarks.Num(),
			bUseFormationForOpenPlayStructure ? TEXT("ON") : TEXT("OFF")
		),
		TeamColor
	);
}

bool ASoccerMatchManager::AreTeamTacticalPlansEqual(
	const FSoccerTeamTacticalPlan& A,
	const FSoccerTeamTacticalPlan& B
) const
{
	return
		A.BuildUpStyle == B.BuildUpStyle &&
		A.AttackChannel == B.AttackChannel &&
		A.AttackingWidth == B.AttackingWidth &&
		A.AttackingTempo == B.AttackingTempo &&
		A.AttackingTransition == B.AttackingTransition &&
		A.DefensiveBlock == B.DefensiveBlock &&
		A.PressingIntensity == B.PressingIntensity &&
		A.MarkingStyle == B.MarkingStyle &&
		A.DefensiveTransition == B.DefensiveTransition;
}

void ASoccerMatchManager::BeginLiveTacticalShapeTransitionForTeam(
	ESoccerTeam Team
)
{
	if (
		!bUseLiveTacticalShapeTransition ||
		MatchPlayState != ESoccerMatchPlayState::Playing ||
		IsRestartContextActive()
		)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	TMap<const ASoccerAICharacter*, FVector>& StartLocations =
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamLiveTacticalShapeStartLocations
		: OpponentTeamLiveTacticalShapeStartLocations;

	// Capture into a temporary map first. If a transition is already running,
	// BuildDynamicTeamShapeLocation needs the existing map to evaluate the
	// currently visible intermediate target. Resetting it before the capture
	// would make a rapid second change snap to the first change's endpoint.
	TMap<const ASoccerAICharacter*, FVector> NewStartLocations;

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (
			!IsValid(Candidate) ||
			Candidate->GetTeam() != Team ||
			Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper
			)
		{
			continue;
		}

		// BuildDynamicTeamShapeLocation intentionally includes an already-running
		// transition. If the user changes strategy again mid-transition, the new
		// transition therefore starts from the currently visible/effective shape
		// instead of snapping back to either endpoint.
		const FVector CurrentEffectiveShapeLocation =
			BuildDynamicTeamShapeLocation(Team, Candidate);

		if (!CurrentEffectiveShapeLocation.IsNearlyZero())
		{
			NewStartLocations.Add(Candidate, CurrentEffectiveShapeLocation);
		}
	}

	StartLocations = MoveTemp(NewStartLocations);

	const bool bHasSnapshot = StartLocations.Num() > 0;
	const float CurrentTime = World->GetTimeSeconds();

	if (Team == ESoccerTeam::PlayerTeam)
	{
		bPlayerTeamLiveTacticalShapeTransitionActive = bHasSnapshot;
		PlayerTeamLiveTacticalShapeTransitionStartTime = CurrentTime;
	}
	else
	{
		bOpponentTeamLiveTacticalShapeTransitionActive = bHasSnapshot;
		OpponentTeamLiveTacticalShapeTransitionStartTime = CurrentTime;
	}
}

void ASoccerMatchManager::ClearLiveTacticalShapeTransitionForTeam(
	ESoccerTeam Team
)
{
	if (Team == ESoccerTeam::PlayerTeam)
	{
		bPlayerTeamLiveTacticalShapeTransitionActive = false;
		PlayerTeamLiveTacticalShapeTransitionStartTime = -1000.0f;
		PlayerTeamLiveTacticalShapeStartLocations.Reset();
	}
	else
	{
		bOpponentTeamLiveTacticalShapeTransitionActive = false;
		OpponentTeamLiveTacticalShapeTransitionStartTime = -1000.0f;
		OpponentTeamLiveTacticalShapeStartLocations.Reset();
	}
}

float ASoccerMatchManager::GetLiveTacticalShapeTransitionAlpha(
	ESoccerTeam Team
) const
{
	const bool bTransitionActive =
		Team == ESoccerTeam::PlayerTeam
		? bPlayerTeamLiveTacticalShapeTransitionActive
		: bOpponentTeamLiveTacticalShapeTransitionActive;

	if (!bTransitionActive || !bUseLiveTacticalShapeTransition)
	{
		return 1.0f;
	}

	const UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return 1.0f;
	}

	const float StartTime =
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamLiveTacticalShapeTransitionStartTime
		: OpponentTeamLiveTacticalShapeTransitionStartTime;

	const float SafeDuration =
		FMath::Max(0.10f, LiveTacticalShapeTransitionDuration);

	const float RawAlpha = FMath::Clamp(
		(World->GetTimeSeconds() - StartTime) / SafeDuration,
		0.0f,
		1.0f
	);

	// SmoothStep avoids both a sudden initial acceleration and an abrupt stop
	// when the structural target reaches the new tactic.
	return RawAlpha * RawAlpha * (3.0f - 2.0f * RawAlpha);
}

FVector ASoccerMatchManager::ApplyLiveTacticalShapeTransitionToLocation(
	ESoccerTeam Team,
	const ASoccerAICharacter* SoccerAICharacter,
	const FVector& DesiredLocation
) const
{
	if (
		!bUseLiveTacticalShapeTransition ||
		!IsValid(SoccerAICharacter) ||
		SoccerAICharacter->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
		DesiredLocation.IsNearlyZero()
		)
	{
		return DesiredLocation;
	}

	const bool bTransitionActive =
		Team == ESoccerTeam::PlayerTeam
		? bPlayerTeamLiveTacticalShapeTransitionActive
		: bOpponentTeamLiveTacticalShapeTransitionActive;

	if (!bTransitionActive)
	{
		return DesiredLocation;
	}

	const TMap<const ASoccerAICharacter*, FVector>& StartLocations =
		Team == ESoccerTeam::PlayerTeam
		? PlayerTeamLiveTacticalShapeStartLocations
		: OpponentTeamLiveTacticalShapeStartLocations;

	const FVector* StartLocation = StartLocations.Find(SoccerAICharacter);

	if (StartLocation == nullptr)
	{
		return DesiredLocation;
	}

	const float TransitionAlpha =
		GetLiveTacticalShapeTransitionAlpha(Team);

	FVector BlendedLocation = FMath::Lerp(
		*StartLocation,
		DesiredLocation,
		TransitionAlpha
	);

	BlendedLocation.Z = SoccerAICharacter->GetActorLocation().Z;

	return ProjectLocationToNavigation(
		BlendedLocation,
		SoccerAICharacter
	);
}

void ASoccerMatchManager::UpdateLiveTacticalShapeTransitions()
{
	if (!bUseLiveTacticalShapeTransition)
	{
		ClearLiveTacticalShapeTransitionForTeam(ESoccerTeam::PlayerTeam);
		ClearLiveTacticalShapeTransitionForTeam(ESoccerTeam::OpponentTeam);
		return;
	}

	const UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	const float SafeDuration =
		FMath::Max(0.10f, LiveTacticalShapeTransitionDuration);
	const float CurrentTime = World->GetTimeSeconds();

	if (
		bPlayerTeamLiveTacticalShapeTransitionActive &&
		CurrentTime - PlayerTeamLiveTacticalShapeTransitionStartTime >= SafeDuration
		)
	{
		ClearLiveTacticalShapeTransitionForTeam(ESoccerTeam::PlayerTeam);
	}

	if (
		bOpponentTeamLiveTacticalShapeTransitionActive &&
		CurrentTime - OpponentTeamLiveTacticalShapeTransitionStartTime >= SafeDuration
		)
	{
		ClearLiveTacticalShapeTransitionForTeam(ESoccerTeam::OpponentTeam);
	}
}

FVector ASoccerMatchManager::BuildDynamicTeamShapeLocation(
	ESoccerTeam Team,
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	const FVector DesiredLocation =
		BuildDynamicTeamShapeLocationRaw(Team, SoccerAICharacter);

	return ApplyLiveTacticalShapeTransitionToLocation(
		Team,
		SoccerAICharacter,
		DesiredLocation
	);
}

FVector ASoccerMatchManager::BuildDynamicTeamShapeLocationRaw(
	ESoccerTeam Team,
	const ASoccerAICharacter* SoccerAICharacter, bool bProjectToNav
) const
{
	if (SoccerAICharacter == nullptr)
	{
		return FVector::ZeroVector;
	}

	AActor* HomePositionActor =
		SoccerAICharacter->GetHomePositionActor();

	const FVector LegacyHomeLocation =
		HomePositionActor != nullptr
		? GetTeamRebasedFieldReferenceLocation(
			Team,
			HomePositionActor->GetActorLocation()
		)
		: SoccerAICharacter->GetActorLocation();

	FSoccerFormationSlot FormationSlot;
	FVector FormationSlotLocation = FVector::ZeroVector;

	const bool bHasFormationStructure =
		TryGetFormationStructuralReference(
			SoccerAICharacter,
			FormationSlot,
			FormationSlotLocation
		);

	const FVector StructuralHomeLocation =
		bHasFormationStructure
		? FormationSlotLocation
		: LegacyHomeLocation;

	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(Team);

	const FVector OpponentGoalLocation =
		GetOpponentGoalReferenceLocation(Team);

	FVector AttackDirection =
		OpponentGoalLocation - OwnGoalLocation;

	AttackDirection.Z = 0.0f;

	const float FieldLength =
		AttackDirection.Size();

	if (FieldLength <= 1.0f)
	{
		return StructuralHomeLocation;
	}

	AttackDirection =
		AttackDirection / FieldLength;

	FVector RightDirection =
		FVector::CrossProduct(
			FVector::UpVector,
			AttackDirection
		);

	RightDirection.Z = 0.0f;
	RightDirection = RightDirection.GetSafeNormal();

	if (RightDirection.IsNearlyZero())
	{
		RightDirection = FVector::RightVector;
	}

	const FVector BallLocation =
		IsValid(SoccerBall)
		? SoccerBall->GetActorLocation()
		: StructuralHomeLocation;

	const float BallDepth =
		FVector::DotProduct(
			BallLocation - OwnGoalLocation,
			AttackDirection
		);

	const float BallAlpha =
		FMath::Clamp(
			BallDepth / FieldLength,
			0.0f,
			1.0f
		);

	const float StructuralDepth =
		FVector::DotProduct(
			StructuralHomeLocation - OwnGoalLocation,
			AttackDirection
		);

	const float StructuralDepthAlpha =
		FMath::Clamp(
			StructuralDepth / FieldLength,
			0.0f,
			1.0f
		);

	const ESoccerTeamPhase TeamPhase =
		GetTeamPhase(Team);

	float DesiredDepthAlpha =
		GetDynamicShapeBaseDepthAlpha(
			Team,
			SoccerAICharacter
		);

	if (bHasFormationStructure)
	{
		// Preserve the slot's own depth separation while reusing the old phase
		// compression/advance amounts. This lets DM/AM or five-defender shapes
		// remain distinct without changing the player's legacy PlayerRole.
		const float NeutralRoleDepthAlpha =
			GetFormationNeutralDepthAlphaForRole(FormationSlot.PlayerRole);

		const float PhaseRoleDepthAlpha =
			GetDynamicShapeBaseDepthAlphaForRole(
				TeamPhase,
				FormationSlot.PlayerRole
			);

		DesiredDepthAlpha =
			FormationSlot.DepthAlpha +
			(PhaseRoleDepthAlpha - NeutralRoleDepthAlpha);
	}

	if (TeamPhase == ESoccerTeamPhase::Defending)
	{
		// Formation owns each player's relative slot depth; collective tactics move
		// the whole defensive block higher/lower without destroying that spacing.
		DesiredDepthAlpha +=
			GetCollectiveDefensiveBlockDepthOffsetAlpha(Team);

		DesiredDepthAlpha +=
			BallAlpha *
			DynamicShapeDefensiveBallDepthInfluence;
	}
	else if (TeamPhase == ESoccerTeamPhase::Attacking)
	{
		DesiredDepthAlpha +=
			(BallAlpha - 0.5f) *
			DynamicShapeAttackingBallDepthInfluence;
	}
	else
	{
		const FVector NeutralLocation =
			FMath::Lerp(
				StructuralHomeLocation,
				BallLocation,
				DynamicShapeNeutralHomeToBallAlpha
			);

		FVector Result = NeutralLocation;
		Result.Z = SoccerAICharacter->GetActorLocation().Z;

		return bProjectToNav ? ProjectLocationToNavigation(Result, SoccerAICharacter) : Result;
	}

	DesiredDepthAlpha =
		FMath::Clamp(
			DesiredDepthAlpha,
			0.08f,
			0.90f
		);

	const float FinalDepthAlpha =
		FMath::Lerp(
			StructuralDepthAlpha,
			DesiredDepthAlpha,
			DynamicShapeDepthBlend
		);

	const float FinalDepth =
		FinalDepthAlpha * FieldLength;

	const float StructuralLateralOffset =
		FVector::DotProduct(
			StructuralHomeLocation - OwnGoalLocation,
			RightDirection
		);

	const float BallLateralOffset =
		FVector::DotProduct(
			BallLocation - OwnGoalLocation,
			RightDirection
		);

	float LateralShift =
		BallLateralOffset *
		DynamicShapeBallSideShiftAlpha;

	const float ScaledDynamicShapeMaxLateralShift =
		SoccerFieldDimensions::ScaleAuthoredLateralDistance(
			DynamicShapeMaxLateralShift
		);

	LateralShift =
		FMath::Clamp(
			LateralShift,
			-ScaledDynamicShapeMaxLateralShift,
			ScaledDynamicShapeMaxLateralShift
		);

	const float StructuralLateralKeepAlpha =
		bHasFormationStructure
		? FormationDynamicShapeLateralKeepAlpha
		: DynamicShapeHomeLateralKeepAlpha;

	float TacticalStructuralLateralOffset = StructuralLateralOffset;
	float TacticalChannelShift = 0.0f;

	if (
		TeamPhase == ESoccerTeamPhase::Attacking &&
		SoccerAICharacter->GetPlayerRole() != ESoccerPlayerRole::Goalkeeper &&
		ShouldApplyCollectiveTacticsToOpenPlay(Team)
		)
	{
		const FSoccerTeamTacticalPlan& TacticalPlan =
			GetTacticalPlanForTeamInternal(Team);

		TacticalStructuralLateralOffset *=
			GetCollectiveAttackWidthScale(Team);

		if (TacticalPlan.AttackChannel == ESoccerAttackChannel::Center)
		{
			TacticalStructuralLateralOffset *= 0.72f;
			LateralShift *= 0.82f;
		}
		else
		{
			// The structural block shifts less than an active support/run order.
			TacticalChannelShift =
				GetCollectiveAttackChannelLateralShift(Team) * 0.55f;
		}
	}

	float FinalLateralOffset =
		TacticalStructuralLateralOffset * StructuralLateralKeepAlpha
		+ LateralShift
		+ TacticalChannelShift;

	if (bHasFormationStructure)
	{
		const float MaximumFormationLateralOffset =
			FMath::Max(
				0.0f,
				SoccerFieldDimensions::HalfPitchWidthCm - 120.0f
			);

		FinalLateralOffset =
			FMath::Clamp(
				FinalLateralOffset,
				-MaximumFormationLateralOffset,
				MaximumFormationLateralOffset
			);
	}

	FVector ShapeLocation =
		OwnGoalLocation
		+ AttackDirection * FinalDepth
		+ RightDirection * FinalLateralOffset;

	ShapeLocation.Z =
		SoccerAICharacter->GetActorLocation().Z;

	return bProjectToNav ? ProjectLocationToNavigation(ShapeLocation, SoccerAICharacter) : ShapeLocation;
}

float ASoccerMatchManager::GetDynamicShapeBaseDepthAlpha(
	ESoccerTeam Team,
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (SoccerAICharacter == nullptr)
	{
		return 0.5f;
	}

	return GetDynamicShapeBaseDepthAlphaForRole(
		GetTeamPhase(Team),
		SoccerAICharacter->GetPlayerRole()
	);
}

float ASoccerMatchManager::GetDynamicShapeBaseDepthAlphaForRole(
	ESoccerTeamPhase TeamPhase,
	ESoccerPlayerRole PlayerRole
) const
{
	if (TeamPhase == ESoccerTeamPhase::Defending)
	{
		switch (PlayerRole)
		{
		case ESoccerPlayerRole::Defender:
			return DynamicShapeDefendingDefenderDepthAlpha;

		case ESoccerPlayerRole::Midfielder:
			return DynamicShapeDefendingMidfielderDepthAlpha;

		case ESoccerPlayerRole::Forward:
			return DynamicShapeDefendingForwardDepthAlpha;

		default:
			return 0.35f;
		}
	}

	if (TeamPhase == ESoccerTeamPhase::Attacking)
	{
		switch (PlayerRole)
		{
		case ESoccerPlayerRole::Defender:
			return DynamicShapeAttackingDefenderDepthAlpha;

		case ESoccerPlayerRole::Midfielder:
			return DynamicShapeAttackingMidfielderDepthAlpha;

		case ESoccerPlayerRole::Forward:
			return DynamicShapeAttackingForwardDepthAlpha;

		default:
			return 0.55f;
		}
	}

	return GetFormationNeutralDepthAlphaForRole(PlayerRole);
}

float ASoccerMatchManager::GetFormationNeutralDepthAlphaForRole(
	ESoccerPlayerRole PlayerRole
) const
{
	// These are neutral structural baselines, not tactical instructions. They
	// approximate the common seven-a-side slot depths and are used only to
	// preserve the old attack/defend phase displacement around each formation
	// slot's own depth.
	switch (PlayerRole)
	{
	case ESoccerPlayerRole::Goalkeeper:
		return 0.055f;

	case ESoccerPlayerRole::Defender:
		return 0.25f;

	case ESoccerPlayerRole::Midfielder:
		return 0.49f;

	case ESoccerPlayerRole::Forward:
		return 0.71f;

	default:
		return 0.50f;
	}
}

void ASoccerMatchManager::StartKickoff(ESoccerTeam TeamTakingKickoff)
{
	// Reconfiguring the SAME kickoff does not cause a second whistle.
	if (!IsKickoffMatchStateActive())
	{
		bRefereeKickoffWhistlePlayedForCurrentKickoff = false;
	}
    if (ActivateMatchState(
        MakeUnique<FSoccerKickoffConfigurationState>(TeamTakingKickoff)
    ))
    {
        if (!bCurrentHalfClockStarted &&
            (CurrentMatchPeriod == ESoccerMatchPeriod::FirstHalf ||
             CurrentMatchPeriod == ESoccerMatchPeriod::SecondHalf))
        {
            if (CurrentMatchPeriod == ESoccerMatchPeriod::FirstHalf &&
                MatchTimeline5I.Num() == 0)
            {
                AppendMatchTimeline5I(TEXT("INICIO DEL PARTIDO"),
                    FString::Printf(TEXT("SACA %s"),
                        *GetAnnouncementClubName(TeamTakingKickoff)),
                    true, TeamTakingKickoff);
            }
            PublishMatchAnnouncement(
                CurrentMatchPeriod == ESoccerMatchPeriod::FirstHalf
                    ? TEXT("INICIO DEL PARTIDO") : TEXT("SEGUNDO TIEMPO"),
                FString::Printf(TEXT("SACA %s"), *GetAnnouncementClubName(TeamTakingKickoff)),
                FLinearColor(0.38f, 0.86f, 0.66f, 1.0f), 3.2f
            );
        }
    }
    else
	{
		EndRestartContext();
		MatchPlayState = ESoccerMatchPlayState::Playing;
		ActivateMatchState(MakeUnique<FSoccerPlayingState>());
		StartCurrentHalfClockIfNeeded();
	}
}

FVector ASoccerMatchManager::GetKickoffCenterLocation() const
{
	const float LocalZ = IsValid(SoccerBall)
		? SoccerBall->GetBallRadiusCm()
		: 0.0f;

	if (IsValid(SoccerField))
	{
		return SoccerField->GetPitchCenterWorldLocation(LocalZ);
	}

	return FVector(
		SoccerFieldDimensions::HalfwayLineX,
		SoccerFieldDimensions::CenterY,
		LocalZ
	);
}

bool ASoccerMatchManager::IsCharacterInOwnHalfForKickoff(
	const ASoccerCharacterBase* Character
) const
{
	if (!IsValid(Character))
	{
		return true;
	}

	FVector OwnGoalLocation = FVector::ZeroVector;
	FVector AttackDirection = FVector::ZeroVector;
	float FieldLength = 0.0f;

	if (
		!TryGetAttackFieldFrame(
			Character->GetTeam(),
			OwnGoalLocation,
			AttackDirection,
			FieldLength
		)
		)
	{
		return true;
	}

	const float CharacterProgress =
		FVector::DotProduct(
			Character->GetActorLocation() - OwnGoalLocation,
			AttackDirection
		);

	const float MidfieldProgress =
		FieldLength * 0.5f;

	return CharacterProgress <= MidfieldProgress + KickoffOwnHalfTolerance;
}

bool ASoccerMatchManager::IsCharacterInsideKickoffCenterCircle(
	const ASoccerCharacterBase* Character
) const
{
	if (!IsValid(Character))
	{
		return false;
	}

	const FVector CenterLocation =
		GetKickoffCenterLocation();

	const float DistanceToCenter =
		FVector::Dist2D(
			Character->GetActorLocation(),
			CenterLocation
		);

	return DistanceToCenter <
		SoccerFieldDimensions::CenterCircleRadiusCm +
		KickoffCenterCircleExtraDistance;
}

bool ASoccerMatchManager::IsCharacterInLegalKickoffPosition(
	const ASoccerCharacterBase* Character
) const
{
	if (!IsValid(Character))
	{
		return true;
	}

	// Only the currently selected taker may enter the center circle and approach
	// the ball. If the human claims the kickoff, the fallback AI loses this
	// exception and must return to a normal legal kickoff position.
	if (
		IsValid(KickoffTakerAI) &&
		Character == KickoffTakerAI &&
		!IsNonFreeKickHumanTakerClaimedFor(ESoccerRestartType::Kickoff)
		)
	{
		return true;
	}

	if (
		IsNonFreeKickHumanTakerClaimedFor(ESoccerRestartType::Kickoff) &&
		Character == ActiveNonFreeKickHumanTaker
	)
	{
		return true;
	}

	if (!IsCharacterInOwnHalfForKickoff(Character))
	{
		return false;
	}

	if (IsCharacterInsideKickoffCenterCircle(Character))
	{
		return false;
	}

	return true;
}

bool ASoccerMatchManager::AreKickoffPlayersInLegalPositions() const
{
	if (!bKickoffRequiresLegalPlayerPositions)
	{
		return true;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return true;
	}

	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		const ASoccerCharacterBase* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		if (!IsCharacterInLegalKickoffPosition(Candidate))
		{
			return false;
		}
	}

	return true;
}

ASoccerAICharacter* ASoccerMatchManager::FindKickoffTaker(
	ESoccerTeam TeamTakingKickoff
) const
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	const FVector CenterLocation = GetKickoffCenterLocation();

	ASoccerAICharacter* BestCharacter = nullptr;
	float BestScore = -TNumericLimits<float>::Max();

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		if (Candidate->GetTeam() != TeamTakingKickoff)
		{
			continue;
		}

		if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
		{
			continue;
		}

		const float DistanceToCenter =
			FVector::Dist2D(
				Candidate->GetActorLocation(),
				CenterLocation
			);

		float Score =
			-DistanceToCenter;

		if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Forward)
		{
			Score += 10000.0f;
		}
		else if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Midfielder)
		{
			Score += 1000.0f;
		}

		if (Score > BestScore)
		{
			BestScore = Score;
			BestCharacter = Candidate;
		}
	}

	return BestCharacter;
}

ASoccerAICharacter* ASoccerMatchManager::FindKickoffReceiver(
	ESoccerTeam TeamTakingKickoff,
	const ASoccerAICharacter* KickoffTaker
) const
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	const FVector CenterLocation = GetKickoffCenterLocation();

	ASoccerAICharacter* BestCharacter = nullptr;
	float BestScore = -TNumericLimits<float>::Max();

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		if (Candidate == KickoffTaker)
		{
			continue;
		}

		if (Candidate->GetTeam() != TeamTakingKickoff)
		{
			continue;
		}

		if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
		{
			continue;
		}

		const float DistanceFromCenter =
			FVector::Dist2D(
				Candidate->GetActorLocation(),
				CenterLocation
			);

		if (DistanceFromCenter < KickoffReceiverMinDistanceFromCenter)
		{
			continue;
		}

		float Score =
			-DistanceFromCenter;

		if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Midfielder)
		{
			Score += 3000.0f;
		}
		else if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Forward)
		{
			Score += 1200.0f;
		}

		if (Score > BestScore)
		{
			BestScore = Score;
			BestCharacter = Candidate;
		}
	}

	return BestCharacter;
}

bool ASoccerMatchManager::BuildRestartKickRunGeometryFromCurrentTaker(
	const ASoccerAICharacter* Taker,
	float RunThroughDistance,
	FVector& OutRunDirection,
	FVector& OutRunThroughLocation
) const
{
	OutRunDirection = FVector::ForwardVector;
	OutRunThroughLocation = FVector::ZeroVector;

	if (!IsValid(Taker) || !IsValid(SoccerBall))
	{
		return false;
	}

	const FVector BallLocation = SoccerBall->GetActorLocation();

	OutRunDirection = BallLocation - Taker->GetActorLocation();
	OutRunDirection.Z = 0.0f;

	if (!OutRunDirection.Normalize())
	{
		OutRunDirection = Taker->GetActorForwardVector();
		OutRunDirection.Z = 0.0f;

		if (!OutRunDirection.Normalize())
		{
			OutRunDirection = FVector::ForwardVector;
		}
	}

	// Se conserva el XY exacto de la recta ejecutor-pelota. Proyectar el
	// destino podia desplazarlo lateralmente y hacer que la carrera pasara
	// al costado del balon.
	OutRunThroughLocation =
		BallLocation +
		OutRunDirection * FMath::Max(50.0f, RunThroughDistance);
	OutRunThroughLocation.Z = Taker->GetActorLocation().Z;

	return !OutRunThroughLocation.IsNearlyZero();
}

void ASoccerMatchManager::InitializeRestartKickContactTracking(
	FRestartKickContactTracker& Tracker,
	const ASoccerAICharacter* Taker
) const
{
	ResetRestartKickContactTracking(Tracker);

	if (IsValid(Taker))
	{
		Tracker.bHasPreviousTakerLocation = true;
		Tracker.PreviousTakerLocation = Taker->GetActorLocation();
	}
}

void ASoccerMatchManager::ResetRestartKickContactTracking(
	FRestartKickContactTracker& Tracker
) const
{
	Tracker.bContactConfirmed = false;
	Tracker.bHasPreviousTakerLocation = false;
	Tracker.PreviousTakerLocation = FVector::ZeroVector;
}

ERestartKickContactResult ASoccerMatchManager::EvaluateRestartKickContact(
	const ASoccerAICharacter* Taker,
	const FVector& RunDirection,
	float MaxBallSurfaceGap,
	float MinimumFacingDot,
	FRestartKickContactTracker& Tracker
) const
{
	if (Tracker.bContactConfirmed)
	{
		return ERestartKickContactResult::Contact;
	}

	if (!IsValid(Taker) || !IsValid(SoccerBall))
	{
		ResetRestartKickContactTracking(Tracker);
		return ERestartKickContactResult::None;
	}

	FVector FlatRunDirection = RunDirection;
	FlatRunDirection.Z = 0.0f;

	if (!FlatRunDirection.Normalize())
	{
		return ERestartKickContactResult::None;
	}

	const FVector CurrentTakerLocation = Taker->GetActorLocation();
	const FVector BallLocation = SoccerBall->GetActorLocation();

	const UCapsuleComponent* CapsuleComponent =
		Taker->GetCapsuleComponent();

	const float CapsuleRadius =
		CapsuleComponent != nullptr
		? CapsuleComponent->GetScaledCapsuleRadius()
		: 42.0f;

	const float BallRadius = SoccerBall->GetBallRadiusCm();
	const float SafeSurfaceGap = FMath::Max(0.0f, MaxBallSurfaceGap);
	const float MaximumContactCenterDistance =
		CapsuleRadius + BallRadius + SafeSurfaceGap;

	const float CenterDistance = FVector::Dist2D(
		CurrentTakerLocation,
		BallLocation
	);

	const float SurfaceGap = FMath::Max(
		0.0f,
		CenterDistance - CapsuleRadius - BallRadius
	);

	FVector ForwardDirection = Taker->GetActorForwardVector();
	ForwardDirection.Z = 0.0f;
	ForwardDirection = ForwardDirection.GetSafeNormal();

	FVector ToBall = BallLocation - CurrentTakerLocation;
	ToBall.Z = 0.0f;
	ToBall = ToBall.GetSafeNormal();

	const bool bCurrentContactIsValid =
		SurfaceGap <= SafeSurfaceGap &&
		!ForwardDirection.IsNearlyZero() &&
		FVector::DotProduct(
			ForwardDirection,
			FlatRunDirection
		) >= MinimumFacingDot &&
		!ToBall.IsNearlyZero() &&
		FVector::DotProduct(ForwardDirection, ToBall) > 0.0f;

	bool bSweptContactIsValid = false;

	FVector CurrentFlat = CurrentTakerLocation;
	FVector BallFlat = BallLocation;
	CurrentFlat.Z = 0.0f;
	BallFlat.Z = 0.0f;

	const float CurrentBallForwardDistance = FVector::DotProduct(
		BallFlat - CurrentFlat,
		FlatRunDirection
	);

	if (Tracker.bHasPreviousTakerLocation)
	{
		FVector PreviousFlat = Tracker.PreviousTakerLocation;
		PreviousFlat.Z = 0.0f;

		const FVector TravelVector = CurrentFlat - PreviousFlat;
		const float TravelDistance = TravelVector.Size2D();

		if (TravelDistance > KINDA_SMALL_NUMBER)
		{
			const FVector TravelDirection = TravelVector / TravelDistance;
			const float MinimumTravelDot = FMath::Clamp(
				MinimumFacingDot * 0.75f,
				0.25f,
				0.95f
			);

			const FVector ClosestPointOnTravel =
				FMath::ClosestPointOnSegment(
					BallFlat,
					PreviousFlat,
					CurrentFlat
				);

			const float ClosestCenterDistance = FVector::Dist2D(
				ClosestPointOnTravel,
				BallFlat
			);

			const float PreviousBallForwardDistance = FVector::DotProduct(
				BallFlat - PreviousFlat,
				FlatRunDirection
			);

			const float SegmentMinimumForwardDistance = FMath::Min(
				PreviousBallForwardDistance,
				CurrentBallForwardDistance
			);
			const float SegmentMaximumForwardDistance = FMath::Max(
				PreviousBallForwardDistance,
				CurrentBallForwardDistance
			);

			const bool bSegmentCrossedContactBand =
				SegmentMaximumForwardDistance >=
					-MaximumContactCenterDistance &&
				SegmentMinimumForwardDistance <=
					MaximumContactCenterDistance;

			bSweptContactIsValid =
				FVector::DotProduct(
					TravelDirection,
					FlatRunDirection
				) >= MinimumTravelDot &&
				bSegmentCrossedContactBand &&
				ClosestCenterDistance <= MaximumContactCenterDistance;
		}
	}

	Tracker.PreviousTakerLocation = CurrentTakerLocation;
	Tracker.bHasPreviousTakerLocation = true;

	if (bCurrentContactIsValid || bSweptContactIsValid)
	{
		Tracker.bContactConfirmed = true;
		return ERestartKickContactResult::Contact;
	}

	// Si el centro del jugador ya quedo mas alla de toda la banda de
	// contacto, la condicion normal no puede recuperarse sin volver atras.
	if (CurrentBallForwardDistance < -MaximumContactCenterDistance)
	{
		return ERestartKickContactResult::MissedBall;
	}

	return ERestartKickContactResult::None;
}

void ASoccerMatchManager::RecalculateKickoffRunUpGeometry()
{
	if (
		!IsValid(SoccerBall) ||
		!IsValid(KickoffTakerAI) ||
		!IsValid(KickoffReceiverAI)
		)
	{
		KickoffKickDirection = FVector::ForwardVector;
		KickoffRunDirection = FVector::ForwardVector;
		KickoffRunUpStartLocation = FVector::ZeroVector;
		KickoffRunThroughLocation = FVector::ZeroVector;
		return;
	}

	const FVector BallLocation = SoccerBall->GetActorLocation();

	KickoffKickDirection =
		KickoffReceiverAI->GetActorLocation() - BallLocation;
	KickoffKickDirection.Z = 0.0f;

	if (!KickoffKickDirection.Normalize())
	{
		KickoffKickDirection =
			GetFieldAttackDirectionForTeam(PendingKickoffTeam);
	}

	KickoffRunDirection = KickoffKickDirection;

	KickoffRunUpStartLocation =
		BallLocation -
		KickoffKickDirection * FMath::Max(50.0f, KickoffRunUpDistance);
	KickoffRunUpStartLocation.Z =
		KickoffTakerAI->GetActorLocation().Z;
	KickoffRunUpStartLocation =
		ProjectLocationToNavigation(
			KickoffRunUpStartLocation,
			KickoffTakerAI
		);

	KickoffRunThroughLocation =
		BallLocation +
		KickoffKickDirection * FMath::Max(50.0f, KickoffRunThroughDistance);
	KickoffRunThroughLocation.Z =
		KickoffTakerAI->GetActorLocation().Z;
	KickoffRunThroughLocation =
		ProjectLocationToNavigation(
			KickoffRunThroughLocation,
			KickoffTakerAI
		);
}

void ASoccerMatchManager::ResetKickoffRunUpState()
{
	bKickoffFinalRunActive = false;
	bKickoffAIKickMontageStarted = false;
	KickoffPendingAIKickTargetLocation = FVector::ZeroVector;
	KickoffKickDirection = FVector::ForwardVector;
	KickoffRunDirection = FVector::ForwardVector;
	KickoffRunUpStartLocation = FVector::ZeroVector;
	KickoffRunThroughLocation = FVector::ZeroVector;
	ResetRestartKickContactTracking(KickoffKickContactTracker);
}

bool ASoccerMatchManager::IsKickoffTaker(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return
		!IsNonFreeKickHumanTakerClaimedFor(ESoccerRestartType::Kickoff) &&
		IsValid(SoccerAICharacter) &&
		SoccerAICharacter == KickoffTakerAI;
}

bool ASoccerMatchManager::IsKickoffFinalRunActiveForCharacter(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return
		bKickoffFinalRunActive &&
		MatchPlayState == ESoccerMatchPlayState::KickoffTaking &&
		IsValid(SoccerAICharacter) &&
		SoccerAICharacter == KickoffTakerAI;
}

float ASoccerMatchManager::GetKickoffRunUpMoveAcceptanceRadius() const
{
	return FMath::Max(1.0f, KickoffRunUpMoveAcceptanceRadius);
}

FVector ASoccerMatchManager::BuildLegalKickoffHomeLocation(
	const ASoccerAICharacter* SoccerAICharacter,
	const FVector& DesiredHomeLocation
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return DesiredHomeLocation;
	}

	// El ejecutor AI conserva su ubicación authored; es el único habilitado a
	// entrar al círculo. Si el humano reclama el saque, ese AI deja de estar
	// exento y también recibe un destino legal.
	if (
		SoccerAICharacter == KickoffTakerAI &&
		!IsNonFreeKickHumanTakerClaimedFor(ESoccerRestartType::Kickoff)
	)
	{
		return DesiredHomeLocation;
	}

	const FVector CenterLocation = GetKickoffCenterLocation();
	const float RequiredDistance =
		SoccerFieldDimensions::CenterCircleRadiusCm +
		FMath::Max(0.0f, KickoffCenterCircleExtraDistance) +
		FMath::Max(20.0f, KickoffHomeAcceptanceRadius) +
		20.0f;
	FVector FromCenter = DesiredHomeLocation - CenterLocation;
	FromCenter.Z = 0.0f;

	if (FromCenter.SizeSquared2D() >= RequiredDistance * RequiredDistance)
	{
		return DesiredHomeLocation;
	}

	FVector OwnHalfDirection =
		GetOwnGoalReferenceLocation(SoccerAICharacter->GetTeam()) -
		CenterLocation;
	OwnHalfDirection.Z = 0.0f;
	if (!OwnHalfDirection.Normalize())
	{
		OwnHalfDirection =
			-GetFieldAttackDirectionForTeam(SoccerAICharacter->GetTeam());
		OwnHalfDirection.Z = 0.0f;
		if (!OwnHalfDirection.Normalize())
		{
			OwnHalfDirection = FVector::ForwardVector;
		}
	}

	const FVector TeamRight =
		GetFieldRightDirectionForTeam(SoccerAICharacter->GetTeam());
	const float LateralDistance = FVector::DotProduct(FromCenter, TeamRight);

	if (
		!FromCenter.Normalize() ||
		FVector::DotProduct(FromCenter, OwnHalfDirection) <= 0.0f
	)
	{
		FromCenter =
			OwnHalfDirection +
			TeamRight * FMath::Clamp(
				LateralDistance / RequiredDistance,
				-0.9f,
				0.9f
			);
		if (!FromCenter.Normalize())
		{
			FromCenter = OwnHalfDirection;
		}
	}

	FVector LegalLocation =
		CenterLocation + FromCenter * RequiredDistance;
	LegalLocation.Z = SoccerAICharacter->GetActorLocation().Z;
	return LegalLocation;
}

FVector ASoccerMatchManager::GetKickoffMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (SoccerAICharacter == nullptr)
	{
		return FVector::ZeroVector;
	}

	if (
		SoccerAICharacter == KickoffTakerAI &&
		IsNonFreeKickHumanTakerClaimedFor(ESoccerRestartType::Kickoff)
	)
	{
		if (AActor* HomePositionActor = SoccerAICharacter->GetHomePositionActor())
		{
			FVector HomeLocation = GetTeamRebasedFieldReferenceLocation(
				SoccerAICharacter->GetTeam(),
				HomePositionActor->GetActorLocation()
			);
			HomeLocation.Z = SoccerAICharacter->GetActorLocation().Z;
			return BuildLegalKickoffHomeLocation(
				SoccerAICharacter,
				HomeLocation
			);
		}

		return BuildLegalKickoffHomeLocation(
			SoccerAICharacter,
			SoccerAICharacter->GetActorLocation()
		);
	}

	if (
		MatchPlayState == ESoccerMatchPlayState::KickoffTaking &&
		SoccerAICharacter == KickoffTakerAI
		)
	{
		if (bKickoffFinalRunActive)
		{
			return KickoffRunThroughLocation;
		}

		return KickoffRunUpStartLocation;
	}

	AActor* HomePositionActor =
		SoccerAICharacter->GetHomePositionActor();

	if (HomePositionActor != nullptr)
	{
		FVector HomeLocation = GetTeamRebasedFieldReferenceLocation(
			SoccerAICharacter->GetTeam(),
			HomePositionActor->GetActorLocation()
		);

		HomeLocation.Z =
			SoccerAICharacter->GetActorLocation().Z;

		return BuildLegalKickoffHomeLocation(
			SoccerAICharacter,
			HomeLocation
		);
	}

	return BuildLegalKickoffHomeLocation(
		SoccerAICharacter,
		SoccerAICharacter->GetActorLocation()
	);
}

float ASoccerMatchManager::GetAttackDepthAlphaForLocation(
	const FVector& Location,
	ESoccerTeam Team
) const
{
	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(Team);

	const FVector OpponentGoalLocation =
		GetOpponentGoalReferenceLocation(Team);

	FVector AttackDirection =
		OpponentGoalLocation - OwnGoalLocation;

	AttackDirection.Z = 0.0f;

	const float FieldLength =
		AttackDirection.Size();

	if (FieldLength <= 1.0f)
	{
		return 0.5f;
	}

	AttackDirection =
		AttackDirection / FieldLength;

	const float Depth =
		FVector::DotProduct(
			Location - OwnGoalLocation,
			AttackDirection
		);

	return FMath::Clamp(
		Depth / FieldLength,
		0.0f,
		1.0f
	);
}

int32 ASoccerMatchManager::CountAdvancedTeammatesForCarrier(
	const ASoccerAICharacter* BallCarrier,
	float MinDepthAlpha
) const
{
	if (!IsValid(BallCarrier))
	{
		return 0;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return 0;
	}

	int32 Count = 0;

	const ESoccerTeam Team =
		BallCarrier->GetTeam();

	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		const ASoccerCharacterBase* Teammate = *It;

		if (!IsValid(Teammate))
		{
			continue;
		}

		if (Teammate == BallCarrier)
		{
			continue;
		}

		if (Teammate->GetTeam() != Team)
		{
			continue;
		}

		const float TeammateDepthAlpha =
			GetAttackDepthAlphaForLocation(
				Teammate->GetActorLocation(),
				Team
			);

		if (TeammateDepthAlpha >= MinDepthAlpha)
		{
			Count++;
		}
	}

	return Count;
}

int32 ASoccerMatchManager::CountCoverTeammatesBehindCarrier(
	const ASoccerAICharacter* BallCarrier,
	float MinBehindDepthAlphaGap
) const
{
	if (!IsValid(BallCarrier))
	{
		return 0;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return 0;
	}

	const ESoccerTeam Team =
		BallCarrier->GetTeam();

	const float CarrierDepthAlpha =
		GetAttackDepthAlphaForLocation(
			BallCarrier->GetActorLocation(),
			Team
		);

	int32 Count = 0;

	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		const ASoccerCharacterBase* Teammate = *It;

		if (!IsValid(Teammate))
		{
			continue;
		}

		if (Teammate == BallCarrier)
		{
			continue;
		}

		if (Teammate->GetTeam() != Team)
		{
			continue;
		}

		const float TeammateDepthAlpha =
			GetAttackDepthAlphaForLocation(
				Teammate->GetActorLocation(),
				Team
			);

		if (
			TeammateDepthAlpha <=
			CarrierDepthAlpha - MinBehindDepthAlphaGap
			)
		{
			Count++;
		}
	}

	return Count;
}

int32 ASoccerMatchManager::CountOpponentPressureAroundCarrier(
	const ASoccerAICharacter* BallCarrier,
	float PressureRadius
) const
{
	if (!IsValid(BallCarrier))
	{
		return 0;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return 0;
	}

	int32 Count = 0;

	const FVector CarrierLocation =
		BallCarrier->GetActorLocation();

	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		const ASoccerCharacterBase* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		if (Candidate == BallCarrier)
		{
			continue;
		}

		if (Candidate->GetTeam() == BallCarrier->GetTeam())
		{
			continue;
		}

		const float Distance =
			FVector::Dist2D(
				CarrierLocation,
				Candidate->GetActorLocation()
			);

		if (Distance <= PressureRadius)
		{
			Count++;
		}
	}

	return Count;
}

bool ASoccerMatchManager::HasClearForwardLaneForCarrier(
	const ASoccerAICharacter* BallCarrier,
	float LookAheadDistance,
	float LaneHalfWidth
) const
{
	if (!IsValid(BallCarrier))
	{
		return false;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	const ESoccerTeam Team =
		BallCarrier->GetTeam();

	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(Team);

	const FVector OpponentGoalLocation =
		GetOpponentGoalReferenceLocation(Team);

	FVector AttackDirection =
		OpponentGoalLocation - OwnGoalLocation;

	AttackDirection.Z = 0.0f;

	if (AttackDirection.IsNearlyZero())
	{
		return false;
	}

	AttackDirection =
		AttackDirection.GetSafeNormal();

	FVector RightDirection =
		GetFieldRightDirectionForTeam(Team);

	RightDirection.Z = 0.0f;

	if (RightDirection.IsNearlyZero())
	{
		RightDirection =
			FVector::CrossProduct(
				FVector::UpVector,
				AttackDirection
			).GetSafeNormal();
	}

	const FVector CarrierLocation =
		BallCarrier->GetActorLocation();

	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		const ASoccerCharacterBase* Opponent = *It;

		if (!IsValid(Opponent))
		{
			continue;
		}

		if (Opponent == BallCarrier)
		{
			continue;
		}

		if (Opponent->GetTeam() == Team)
		{
			continue;
		}

		FVector ToOpponent =
			Opponent->GetActorLocation() - CarrierLocation;

		ToOpponent.Z = 0.0f;

		const float ForwardDistance =
			FVector::DotProduct(
				ToOpponent,
				AttackDirection
			);

		if (
			ForwardDistance <= 0.0f ||
			ForwardDistance > LookAheadDistance
			)
		{
			continue;
		}

		const float LateralDistance =
			FMath::Abs(
				FVector::DotProduct(
					ToOpponent,
					RightDirection
				)
			);

		if (LateralDistance <= LaneHalfWidth)
		{
			return false;
		}
	}

	return true;
}

float ASoccerMatchManager::GetBallCarrierForwardFreedomScore(
	const ASoccerAICharacter* BallCarrier
) const
{
	if (!IsValid(BallCarrier))
	{
		return 0.0f;
	}

	const ESoccerPlayerRole PlayerRole =
		BallCarrier->GetPlayerRole();

	if (PlayerRole == ESoccerPlayerRole::Forward)
	{
		return 1.0f;
	}

	if (PlayerRole == ESoccerPlayerRole::Goalkeeper)
	{
		return 0.05f;
	}

	const ESoccerTeam Team =
		BallCarrier->GetTeam();

	const float CarrierDepthAlpha =
		GetAttackDepthAlphaForLocation(
			BallCarrier->GetActorLocation(),
			Team
		);

	float SoftMaxDepthAlpha = 1.0f;
	float HardMaxDepthAlpha = 1.0f;
	float Score = 0.5f;

	if (PlayerRole == ESoccerPlayerRole::Defender)
	{
		SoftMaxDepthAlpha =
			AttackCarrierDefenderSoftMaxDepthAlpha;

		HardMaxDepthAlpha =
			AttackCarrierDefenderHardMaxDepthAlpha;

		Score = 0.42f;
	}
	else if (PlayerRole == ESoccerPlayerRole::Midfielder)
	{
		SoftMaxDepthAlpha =
			AttackCarrierMidfielderSoftMaxDepthAlpha;

		HardMaxDepthAlpha =
			AttackCarrierMidfielderHardMaxDepthAlpha;

		Score = 0.58f;
	}

	const bool bHasClearLane =
		HasClearForwardLaneForCarrier(
			BallCarrier,
			AttackCarrierForwardLaneLookAheadDistance,
			AttackCarrierForwardLaneHalfWidth
		);

	const int32 PressureCount =
		CountOpponentPressureAroundCarrier(
			BallCarrier,
			AttackCarrierPressureRadius
		);

	const int32 AdvancedTeammatesCount =
		CountAdvancedTeammatesForCarrier(
			BallCarrier,
			AttackCarrierCrowdedHighDepthAlpha
		);

	const int32 CoverBehindCount =
		CountCoverTeammatesBehindCarrier(
			BallCarrier,
			AttackCarrierCoverBehindDepthGapAlpha
		);

	if (bHasClearLane)
	{
		Score += 0.24f;
	}
	else
	{
		Score -= 0.18f;
	}

	if (PressureCount == 0)
	{
		Score += 0.12f;
	}
	else if (PressureCount == 1)
	{
		Score -= 0.08f;
	}
	else
	{
		Score -= 0.22f;
	}

	if (CoverBehindCount >= AttackCarrierRequiredCoverBehindCount)
	{
		Score += 0.20f;
	}
	else
	{
		Score -= 0.25f;
	}

	if (AdvancedTeammatesCount >= AttackCarrierCrowdedHighCount)
	{
		Score -= 0.28f;
	}
	else if (AdvancedTeammatesCount <= 1)
	{
		Score += 0.08f;
	}

	if (CarrierDepthAlpha > SoftMaxDepthAlpha)
	{
		const float PastSoftAlpha =
			FMath::Clamp(
				(
					CarrierDepthAlpha - SoftMaxDepthAlpha
					)
				/
				FMath::Max(
					HardMaxDepthAlpha - SoftMaxDepthAlpha,
					0.01f
				),
				0.0f,
				1.0f
			);

		Score -= FMath::Lerp(
			0.12f,
			0.42f,
			PastSoftAlpha
		);
	}

	if (CarrierDepthAlpha > HardMaxDepthAlpha)
	{
		Score -= 0.20f;
	}

	return FMath::Clamp(
		Score,
		0.0f,
		1.0f
	);
}

bool ASoccerMatchManager::CanBallCarrierAdvanceAggressively(
	const ASoccerAICharacter* BallCarrier
) const
{
	if (!IsValid(BallCarrier))
	{
		return false;
	}

	const ESoccerPlayerRole PlayerRole =
		BallCarrier->GetPlayerRole();

	if (PlayerRole == ESoccerPlayerRole::Goalkeeper)
	{
		return false;
	}

	const float FreedomScore =
		GetBallCarrierForwardFreedomScore(BallCarrier);

	const ESoccerTeam Team = BallCarrier->GetTeam();

	// Preserve the historical forward freedom unless the team has explicitly
	// requested a short post-recovery retention phase.
	if (PlayerRole == ESoccerPlayerRole::Forward)
	{
		if (
			ShouldApplyCollectiveTacticsToOpenPlay(Team) &&
			IsCollectiveAttackingTransitionActiveForTeam(Team) &&
			GetTacticalPlanForTeamInternal(Team).AttackingTransition ==
				ESoccerAttackingTransition::RetainPossession
			)
		{
			return FreedomScore >= 0.50f;
		}

		return true;
	}

	float RequiredFreedom = AttackCarrierAdvanceFreedomThreshold;

	if (ShouldApplyCollectiveTacticsToOpenPlay(Team))
	{
		const FSoccerTeamTacticalPlan& TacticalPlan =
			GetTacticalPlanForTeamInternal(Team);

		if (TacticalPlan.BuildUpStyle == ESoccerBuildUpStyle::ShortPossession)
		{
			RequiredFreedom += 0.07f;
		}
		else if (TacticalPlan.BuildUpStyle == ESoccerBuildUpStyle::Direct)
		{
			RequiredFreedom -= 0.07f;
		}

		if (TacticalPlan.AttackingTempo == ESoccerAttackingTempo::Patient)
		{
			RequiredFreedom += 0.04f;
		}
		else if (TacticalPlan.AttackingTempo == ESoccerAttackingTempo::Fast)
		{
			RequiredFreedom -= 0.04f;
		}

		if (IsCollectiveAttackingTransitionActiveForTeam(Team))
		{
			if (TacticalPlan.AttackingTransition == ESoccerAttackingTransition::RetainPossession)
			{
				RequiredFreedom += 0.10f;
			}
			else if (TacticalPlan.AttackingTransition == ESoccerAttackingTransition::CounterAttack)
			{
				RequiredFreedom -= 0.11f;
			}
		}
	}

	RequiredFreedom = FMath::Clamp(RequiredFreedom, 0.34f, 0.82f);

	return FreedomScore >= RequiredFreedom;
}

bool ASoccerMatchManager::ShouldBallCarrierPreferConservativeAction(
	const ASoccerAICharacter* BallCarrier
) const
{
	if (!IsValid(BallCarrier))
	{
		return true;
	}

	const ESoccerPlayerRole PlayerRole =
		BallCarrier->GetPlayerRole();

	if (PlayerRole == ESoccerPlayerRole::Goalkeeper)
	{
		return true;
	}

	return !CanBallCarrierAdvanceAggressively(BallCarrier);
}

ASoccerCharacterBase* ASoccerMatchManager::GetCurrentAttackingBallCarrier(
	ESoccerTeam Team
) const
{
	if (
		IsValid(PossessingCharacter) &&
		PossessingCharacter->GetTeam() == Team
		)
	{
		return PossessingCharacter;
	}

	return nullptr;
}

float ASoccerMatchManager::GetCarrierSoftMaxDepthAlphaForRole(
	ESoccerPlayerRole PlayerRole
) const
{
	if (PlayerRole == ESoccerPlayerRole::Defender)
	{
		return AttackCarrierDefenderSoftMaxDepthAlpha;
	}

	if (PlayerRole == ESoccerPlayerRole::Midfielder)
	{
		return AttackCarrierMidfielderSoftMaxDepthAlpha;
	}

	if (PlayerRole == ESoccerPlayerRole::Forward)
	{
		return 0.94f;
	}

	if (PlayerRole == ESoccerPlayerRole::Goalkeeper)
	{
		return 0.22f;
	}

	return 0.75f;
}

bool ASoccerMatchManager::IsCharacterBreakingAttackingRole(
	const ASoccerCharacterBase* Character
) const
{
	if (!IsValid(Character))
	{
		return false;
	}

	if (!HasActiveAttack())
	{
		return false;
	}

	const ESoccerTeam Team =
		Character->GetTeam();

	if (!IsTeamCurrentlyAttacking(Team))
	{
		return false;
	}

	const ESoccerPlayerRole PlayerRole =
		Character->GetPlayerRole();

	// Por ahora no consideramos que un delantero "rompa" el ataque.
	// Su trabajo natural es atacar profundidad.
	if (
		PlayerRole == ESoccerPlayerRole::Forward ||
		PlayerRole == ESoccerPlayerRole::Goalkeeper
		)
	{
		return false;
	}

	const float CharacterDepthAlpha =
		GetAttackDepthAlphaForLocation(
			Character->GetActorLocation(),
			Team
		);

	const float SoftMaxDepthAlpha =
		GetCarrierSoftMaxDepthAlphaForRole(PlayerRole);

	const float TriggerDepthAlpha =
		FMath::Max(
			AttackCompensationMinCarrierDepthAlpha,
			SoftMaxDepthAlpha + AttackCompensationTriggerExtraDepthAlpha
		);

	return CharacterDepthAlpha >= TriggerDepthAlpha;
}

ASoccerAICharacter* ASoccerMatchManager::FindBestAttackCompensationAI(
	ESoccerTeam Team
) const
{
	ASoccerCharacterBase* AdvancedCarrier =
		GetCurrentAttackingBallCarrier(Team);

	if (!IsCharacterBreakingAttackingRole(AdvancedCarrier))
	{
		return nullptr;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	const ESoccerPlayerRole CarrierRole =
		AdvancedCarrier->GetPlayerRole();

	const float CarrierDepthAlpha =
		GetAttackDepthAlphaForLocation(
			AdvancedCarrier->GetActorLocation(),
			Team
		);

	ASoccerAICharacter* BestCandidate = nullptr;
	float BestScore = -TNumericLimits<float>::Max();

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (!IsValid(Candidate))
		{
			continue;
		}

		if (Candidate == AdvancedCarrier)
		{
			continue;
		}

		if (Candidate->GetTeam() != Team)
		{
			continue;
		}

		if (Candidate->IsAIPossessingBall())
		{
			continue;
		}

		const ESoccerPlayerRole CandidateRole =
			Candidate->GetPlayerRole();

		if (CandidateRole == ESoccerPlayerRole::Goalkeeper)
		{
			continue;
		}

		const float CandidateDepthAlpha =
			GetAttackDepthAlphaForLocation(
				Candidate->GetActorLocation(),
				Team
			);

		float Score = 0.0f;

		// Si el que rompió fue un defensor,
		// preferimos que compense un mediocampista.
		if (CarrierRole == ESoccerPlayerRole::Defender)
		{
			if (CandidateRole == ESoccerPlayerRole::Midfielder)
			{
				Score += 4000.0f;
			}
			else if (CandidateRole == ESoccerPlayerRole::Defender)
			{
				Score += 2500.0f;
			}
			else if (CandidateRole == ESoccerPlayerRole::Forward)
			{
				Score += 500.0f;
			}
		}

		// Si el que rompió fue un mediocampista,
		// preferimos que compense un defensor.
		else if (CarrierRole == ESoccerPlayerRole::Midfielder)
		{
			if (CandidateRole == ESoccerPlayerRole::Defender)
			{
				Score += 4000.0f;
			}
			else if (CandidateRole == ESoccerPlayerRole::Midfielder)
			{
				Score += 2500.0f;
			}
			else if (CandidateRole == ESoccerPlayerRole::Forward)
			{
				Score += 500.0f;
			}
		}

		// Es mejor que compense alguien que todavía está por detrás.
		if (CandidateDepthAlpha <= CarrierDepthAlpha - 0.04f)
		{
			Score += 1200.0f;
		}
		else
		{
			Score -= 1400.0f;
		}

		const FVector CompensationLocation =
			BuildAttackCompensationCoverLocation(
				Candidate,
				AdvancedCarrier
			);

		const float DistanceToCompensationLocation =
			FVector::Dist2D(
				Candidate->GetActorLocation(),
				CompensationLocation
			);

		Score -= DistanceToCompensationLocation * 0.15f;

		if (Score > BestScore)
		{
			BestScore = Score;
			BestCandidate = Candidate;
		}
	}

	return BestCandidate;
}

FVector ASoccerMatchManager::BuildAttackCompensationCoverLocation(
	const ASoccerAICharacter* CompensatingCharacter,
	const ASoccerCharacterBase* AdvancedCarrier
) const
{
	if (!IsValid(CompensatingCharacter) || !IsValid(AdvancedCarrier))
	{
		return FVector::ZeroVector;
	}

	const ESoccerTeam Team =
		CompensatingCharacter->GetTeam();

	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(Team);

	const FVector OpponentGoalLocation =
		GetOpponentGoalReferenceLocation(Team);

	FVector AttackDirection =
		OpponentGoalLocation - OwnGoalLocation;

	AttackDirection.Z = 0.0f;

	const float FieldLength =
		AttackDirection.Size();

	if (FieldLength <= 1.0f)
	{
		return CompensatingCharacter->GetActorLocation();
	}

	AttackDirection =
		AttackDirection / FieldLength;

	const FVector RightDirection =
		GetFieldRightDirectionForTeam(Team);

	if (RightDirection.IsNearlyZero())
	{
		return CompensatingCharacter->GetActorLocation();
	}

	const float CarrierDepthAlpha =
		GetAttackDepthAlphaForLocation(
			AdvancedCarrier->GetActorLocation(),
			Team
		);

	float CoverDepthAlpha =
		CarrierDepthAlpha - AttackCompensationCoverBehindGapAlpha;

	CoverDepthAlpha =
		FMath::Clamp(
			CoverDepthAlpha,
			AttackCompensationMinCoverDepthAlpha,
			AttackCompensationMaxCoverDepthAlpha
		);

	const float CarrierLateralOffset =
		GetFieldLateralOffsetForTeam(
			AdvancedCarrier->GetActorLocation(),
			Team
		);

	AActor* CompensatorHomeActor =
		CompensatingCharacter->GetHomePositionActor();

	const FVector RawCompensatorHomeLocation =
		CompensatorHomeActor != nullptr
		? CompensatorHomeActor->GetActorLocation()
		: CompensatingCharacter->GetActorLocation();

	const FVector CompensatorHomeLocation = GetTeamRebasedFieldReferenceLocation(
		Team,
		RawCompensatorHomeLocation
	);

	const float CompensatorHomeLateralOffset =
		GetFieldLateralOffsetForTeam(
			CompensatorHomeLocation,
			Team
		);

	const float CoverLateralOffset =
		FMath::Lerp(
			CompensatorHomeLateralOffset,
			CarrierLateralOffset,
			AttackCompensationLateralFollowAlpha
		);

	FVector CoverLocation =
		OwnGoalLocation
		+ AttackDirection * CoverDepthAlpha * FieldLength
		+ RightDirection * CoverLateralOffset;

	CoverLocation.Z =
		CompensatingCharacter->GetActorLocation().Z;

	CoverLocation =
		ProjectLocationToNavigation(
			CoverLocation,
			CompensatingCharacter
		);

	return AdjustAttackMoveLocationUsingSpace(
		CompensatingCharacter,
		CoverLocation,
		ESoccerAIOrder::AttackCompensateCover
	);
}

FVector ASoccerMatchManager::GetAttackCompensateCoverMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return FVector::ZeroVector;
	}

	ASoccerCharacterBase* AdvancedCarrier =
		GetCurrentAttackingBallCarrier(
			SoccerAICharacter->GetTeam()
		);

	if (!IsCharacterBreakingAttackingRole(AdvancedCarrier))
	{
		return BuildAttackShapeLocation(
			SoccerAICharacter,
			ESoccerAIOrder::AttackRestDefense
		);
	}

	return BuildAttackCompensationCoverLocation(
		SoccerAICharacter,
		AdvancedCarrier
	);
}

bool ASoccerMatchManager::IsOpponentBlockingLaneToLocation(
	const ASoccerAICharacter* SoccerAICharacter,
	const FVector& TargetLocation,
	float LaneHalfWidth,
    const TArray<const ASoccerCharacterBase*>& Actors,
    const ASoccerCharacterBase* MovingRivalIC44,
    const FVector* FutureRivalIC44
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return false;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	const ESoccerTeam Team =
		SoccerAICharacter->GetTeam();

	const FVector StartLocation =
		GetAttackReferenceLocation(Team);

	FVector ToTarget =
		TargetLocation - StartLocation;

	ToTarget.Z = 0.0f;

	const float SegmentLength =
		ToTarget.Size();

	if (SegmentLength <= 1.0f)
	{
		return false;
	}

	const FVector SegmentDirection =
		ToTarget / SegmentLength;

	for (const ASoccerCharacterBase* Opponent : Actors)
	{

		if (!IsValid(Opponent))
		{
			continue;
		}

		if (Opponent->GetTeam() == Team)
		{
			continue;
		}

        const FVector OpponentLocationIC44 = Opponent == MovingRivalIC44 && FutureRivalIC44
            ? *FutureRivalIC44 : Opponent->GetActorLocation();
		FVector ToOpponent =
			OpponentLocationIC44 - StartLocation;

		ToOpponent.Z = 0.0f;

		const float AlongSegment =
			FVector::DotProduct(
				ToOpponent,
				SegmentDirection
			);

		if (
			AlongSegment <= 0.0f ||
			AlongSegment >= SegmentLength
			)
		{
			continue;
		}

		const FVector ClosestPoint =
			StartLocation + SegmentDirection * AlongSegment;

		const float DistanceToLane =
			FVector::Dist2D(
				OpponentLocationIC44,
				ClosestPoint
			);

		if (DistanceToLane <= LaneHalfWidth)
		{
			return true;
		}
	}

	return false;
}

float ASoccerMatchManager::ScoreAttackSpaceCandidate(
	const ASoccerAICharacter* SoccerAICharacter,
	const FVector& CandidateLocation,
	const FVector& BaseLocation,
	ESoccerAIOrder AttackOrder,
    const TArray<const ASoccerCharacterBase*>& Actors,
    FAttackSpaceBreakdownIC44* BreakdownIC44
) const
{
    if (BreakdownIC44) *BreakdownIC44 = FAttackSpaceBreakdownIC44();
	if (!IsValid(SoccerAICharacter))
	{
		return -TNumericLimits<float>::Max();
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return -TNumericLimits<float>::Max();
	}

	const ESoccerTeam Team =
		SoccerAICharacter->GetTeam();

	const float DistanceFromBase =
		FVector::Dist2D(
			CandidateLocation,
			BaseLocation
		);

	float Score =
		1000.0f -
		DistanceFromBase * AttackSpaceBaseLocationPenaltyWeight;
    if (BreakdownIC44) BreakdownIC44->Anchor = 1000.0f - Score;

	for (const ASoccerCharacterBase* OtherCharacter : Actors)
	{

		if (!IsValid(OtherCharacter))
		{
			continue;
		}

		if (OtherCharacter == SoccerAICharacter)
		{
			continue;
		}

		const float DistanceToCandidate =
			FVector::Dist2D(
				OtherCharacter->GetActorLocation(),
				CandidateLocation
			);

		if (OtherCharacter->GetTeam() == Team)
		{
			if (DistanceToCandidate < AttackSpaceTeammateAvoidRadius)
			{
				const float CrowdingAlpha =
					1.0f -
					DistanceToCandidate / AttackSpaceTeammateAvoidRadius;

                const float BeforeIC44 = Score;
				Score -=
					CrowdingAlpha *
					AttackSpaceTeammateAvoidRadius *
					AttackSpaceTeammatePenaltyWeight;
                if (BreakdownIC44) BreakdownIC44->Mates += BeforeIC44 - Score;
			}
		}
		else
		{
			if (DistanceToCandidate < AttackSpaceOpponentAvoidRadius)
			{
				const float PressureAlpha =
					1.0f -
					DistanceToCandidate / AttackSpaceOpponentAvoidRadius;

                const float BeforeIC44 = Score;
				Score -=
					PressureAlpha *
					AttackSpaceOpponentAvoidRadius *
					AttackSpaceOpponentPenaltyWeight;
                if (BreakdownIC44) BreakdownIC44->Rivals += BeforeIC44 - Score;
			}
		}
	}

	if (
		IsOpponentBlockingLaneToLocation(
			SoccerAICharacter,
			CandidateLocation,
			AttackSpaceLaneBlockHalfWidth,
            Actors
		)
		)
	{
        const float BeforeIC44 = Score;
		Score -= AttackSpaceBlockedLanePenalty;
        if (BreakdownIC44) { BreakdownIC44->Lane = BeforeIC44 - Score; BreakdownIC44->bBlocked = true; }
	}

    const float BeforeRoleIC44 = Score;
	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(Team);

	const FVector OpponentGoalLocation =
		GetOpponentGoalReferenceLocation(Team);

	FVector AttackDirection =
		OpponentGoalLocation - OwnGoalLocation;

	AttackDirection.Z = 0.0f;

	if (!AttackDirection.IsNearlyZero())
	{
		AttackDirection =
			AttackDirection.GetSafeNormal();

		const float CandidateDepth =
			FVector::DotProduct(
				CandidateLocation - OwnGoalLocation,
				AttackDirection
			);

		const float BaseDepth =
			FVector::DotProduct(
				BaseLocation - OwnGoalLocation,
				AttackDirection
			);

		const float DepthDelta =
			CandidateDepth - BaseDepth;

		if (AttackOrder == ESoccerAIOrder::AttackRunIntoSpace)
		{
			Score += FMath::Clamp(
				DepthDelta,
				-200.0f,
				400.0f
			) * 0.35f;
		}
		else if (AttackOrder == ESoccerAIOrder::AttackSupportShort)
		{
			if (DepthDelta > 180.0f)
			{
				Score -= DepthDelta * 0.25f;
			}
		}
		else if (AttackOrder == ESoccerAIOrder::AttackRestDefense)
		{
			if (DepthDelta > 120.0f)
			{
				Score -= DepthDelta * 0.55f;
			}
		}
	}

	if (AttackOrder == ESoccerAIOrder::AttackWideSupport)
	{
		const float CandidateLateral =
			FMath::Abs(
				GetFieldLateralOffsetForTeam(
					CandidateLocation,
					Team
				)
			);

		const float BaseLateral =
			FMath::Abs(
				GetFieldLateralOffsetForTeam(
					BaseLocation,
					Team
				)
			);

		Score +=
			FMath::Clamp(
				CandidateLateral - BaseLateral,
				-200.0f,
				350.0f
			) * 0.25f;
	}

    if (BreakdownIC44) BreakdownIC44->Role = Score - BeforeRoleIC44;
	return Score;
}

FVector ASoccerMatchManager::AdjustAttackMoveLocationUsingSpace(
	const ASoccerAICharacter* SoccerAICharacter,
	const FVector& BaseLocation,
	ESoccerAIOrder AttackOrder,
    bool bUseFutureDestinationsIC2
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return BaseLocation;
	}

    // Timing starts before candidate construction, only with diagnostics enabled.
    const double SpaceStartIC31 = bLogCollectiveAI3 && bEnableCollectiveTrianglesIC3 &&
        bUseFutureDestinationsIC2 ? FPlatformTime::Seconds() : 0.0;
	const ESoccerTeam Team =
		SoccerAICharacter->GetTeam();

	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(Team);

	const FVector OpponentGoalLocation =
		GetOpponentGoalReferenceLocation(Team);

	FVector AttackDirection =
		OpponentGoalLocation - OwnGoalLocation;

	AttackDirection.Z = 0.0f;

	const float FieldLength =
		AttackDirection.Size();

	if (FieldLength <= 1.0f)
	{
		return BaseLocation;
	}

	AttackDirection =
		AttackDirection / FieldLength;

	FVector RightDirection =
		GetFieldRightDirectionForTeam(Team);

	RightDirection.Z = 0.0f;

	if (RightDirection.IsNearlyZero())
	{
		return BaseLocation;
	}

	RightDirection =
		RightDirection.GetSafeNormal();

	const float ScaledAttackSpaceDepthSearchStep =
		SoccerFieldDimensions::ScaleAuthoredLongitudinalDistance(
			AttackSpaceDepthSearchStep
		);
	const float ScaledAttackSpaceLateralSearchStep =
		SoccerFieldDimensions::ScaleAuthoredLateralDistance(
			AttackSpaceLateralSearchStep
		);
	const float ScaledAttackShapeMaxLateralOffset =
		FMath::Min(
			SoccerFieldDimensions::ScaleAuthoredLateralDistance(
				AttackShapeMaxLateralOffset
			),
			FMath::Max(0.0f, SoccerFieldDimensions::HalfPitchWidthCm - 120.0f)
		);

	const float BaseLateral =
		GetFieldLateralOffsetForTeam(
			BaseLocation,
			Team
		);

	float LaneSign = 0.0f;

	if (BaseLateral > 80.0f)
	{
		LaneSign = 1.0f;
	}
	else if (BaseLateral < -80.0f)
	{
		LaneSign = -1.0f;
	}

	if (LaneSign == 0.0f)
	{
		AActor* HomeActor =
			SoccerAICharacter->GetHomePositionActor();

		if (HomeActor != nullptr)
		{
			const float HomeLateral =
				GetFieldLateralOffsetForTeam(
					GetTeamRebasedFieldReferenceLocation(
						Team,
						HomeActor->GetActorLocation()
					),
					Team
				);

			if (HomeLateral > 80.0f)
			{
				LaneSign = 1.0f;
			}
			else if (HomeLateral < -80.0f)
			{
				LaneSign = -1.0f;
			}
		}
	}

	if (LaneSign == 0.0f)
	{
		LaneSign = 1.0f;
	}

	TArray<FVector2D> CandidateOffsets;

	CandidateOffsets.Add(FVector2D(0.0f, 0.0f));

	if (AttackOrder == ESoccerAIOrder::AttackSupportShort)
	{
		CandidateOffsets.Add(FVector2D(-ScaledAttackSpaceDepthSearchStep, 0.0f));
		CandidateOffsets.Add(FVector2D(0.0f, ScaledAttackSpaceLateralSearchStep));
		CandidateOffsets.Add(FVector2D(0.0f, -ScaledAttackSpaceLateralSearchStep));
		CandidateOffsets.Add(FVector2D(-ScaledAttackSpaceDepthSearchStep, ScaledAttackSpaceLateralSearchStep));
		CandidateOffsets.Add(FVector2D(-ScaledAttackSpaceDepthSearchStep, -ScaledAttackSpaceLateralSearchStep));
	}
	else if (AttackOrder == ESoccerAIOrder::AttackSupportForward)
	{
		CandidateOffsets.Add(FVector2D(ScaledAttackSpaceDepthSearchStep, 0.0f));
		CandidateOffsets.Add(FVector2D(0.0f, ScaledAttackSpaceLateralSearchStep));
		CandidateOffsets.Add(FVector2D(0.0f, -ScaledAttackSpaceLateralSearchStep));
		CandidateOffsets.Add(FVector2D(ScaledAttackSpaceDepthSearchStep, ScaledAttackSpaceLateralSearchStep));
		CandidateOffsets.Add(FVector2D(ScaledAttackSpaceDepthSearchStep, -ScaledAttackSpaceLateralSearchStep));
		CandidateOffsets.Add(FVector2D(-ScaledAttackSpaceDepthSearchStep, ScaledAttackSpaceLateralSearchStep));
		CandidateOffsets.Add(FVector2D(-ScaledAttackSpaceDepthSearchStep, -ScaledAttackSpaceLateralSearchStep));
	}
	else if (AttackOrder == ESoccerAIOrder::AttackRunIntoSpace)
	{
		CandidateOffsets.Add(FVector2D(ScaledAttackSpaceDepthSearchStep, 0.0f));
		CandidateOffsets.Add(FVector2D(ScaledAttackSpaceDepthSearchStep, ScaledAttackSpaceLateralSearchStep));
		CandidateOffsets.Add(FVector2D(ScaledAttackSpaceDepthSearchStep, -ScaledAttackSpaceLateralSearchStep));
		CandidateOffsets.Add(FVector2D(ScaledAttackSpaceDepthSearchStep * 1.6f, ScaledAttackSpaceLateralSearchStep * 0.5f));
		CandidateOffsets.Add(FVector2D(ScaledAttackSpaceDepthSearchStep * 1.6f, -ScaledAttackSpaceLateralSearchStep * 0.5f));
	}
	else if (AttackOrder == ESoccerAIOrder::AttackWideSupport)
	{
		CandidateOffsets.Add(FVector2D(0.0f, LaneSign * ScaledAttackSpaceLateralSearchStep));
		CandidateOffsets.Add(FVector2D(ScaledAttackSpaceDepthSearchStep, LaneSign * ScaledAttackSpaceLateralSearchStep));
		CandidateOffsets.Add(FVector2D(-ScaledAttackSpaceDepthSearchStep * 0.5f, LaneSign * ScaledAttackSpaceLateralSearchStep));
		CandidateOffsets.Add(FVector2D(0.0f, LaneSign * ScaledAttackSpaceLateralSearchStep * 1.6f));
	}
	else if (
		AttackOrder == ESoccerAIOrder::AttackRestDefense ||
		AttackOrder == ESoccerAIOrder::AttackCompensateCover
		)
	{
		CandidateOffsets.Add(FVector2D(0.0f, ScaledAttackSpaceLateralSearchStep * 0.5f));
		CandidateOffsets.Add(FVector2D(0.0f, -ScaledAttackSpaceLateralSearchStep * 0.5f));
		CandidateOffsets.Add(FVector2D(-ScaledAttackSpaceDepthSearchStep * 0.5f, 0.0f));
	}
	else
	{
		CandidateOffsets.Add(FVector2D(0.0f, ScaledAttackSpaceLateralSearchStep));
		CandidateOffsets.Add(FVector2D(0.0f, -ScaledAttackSpaceLateralSearchStep));
	}

    // A single actor snapshot for all candidate scores and lane checks. The
    // previous implementation iterated the world twice per candidate.
    TArray<const ASoccerCharacterBase*> Actors;
    UWorld* WorldIC2 = GetWorld();
    if (WorldIC2)
    {
        Actors.Reserve(16);
        for (TActorIterator<ASoccerCharacterBase> It(WorldIC2); It; ++It)
        {
            if (IsValid(*It)) Actors.Add(*It);
        }
    }

    // Snapshot only destinations already issued by teammates. Do not invoke
    // GetAIOrderForCharacter or another position search from this scoring loop.
    struct FDestinationIC2
    {
        const ASoccerCharacterBase* Player = nullptr;
        FVector Current;
        FVector Target;
        float PriorityWeight;
    };
    TArray<FDestinationIC2, TInlineAllocator<8>> DestinationsIC2;
    const bool bSupportOrderIC2 = AttackOrder == ESoccerAIOrder::AttackSupportShort ||
        AttackOrder == ESoccerAIOrder::AttackSupportForward || AttackOrder == ESoccerAIOrder::AttackWideSupport ||
        AttackOrder == ESoccerAIOrder::AttackRunIntoSpace;
    const float RadiusIC2 = FMath::Max(0.0f, CollectiveFutureSpacingRadiusIC2);
    const float CapIC2 = FMath::Max(0.0f, CollectiveFutureSpacingMaxPenaltyIC2);
    const float NowIC2 = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
    ESoccerTeam EmergencyTeamIC2 = Team;
    if (bUseFutureDestinationsIC2 && bEnableCollectiveFutureSpacingIC2 && bSupportOrderIC2 &&
        RadiusIC2 > KINDA_SMALL_NUMBER && CapIC2 > 0.0f && GetWorld() &&
        ShouldApplyCollectiveTacticsToOpenPlay(Team) && IsMatchPeriodGameplayActive() &&
        !TryGetDangerousLooseBallEmergencyDefendingTeam(EmergencyTeamIC2) && IsTeamCurrentlyAttacking(Team))
    {
        const ASoccerAICharacter* Primary = Team == ESoccerTeam::PlayerTeam ? PlayerTeamSupportAI : OpponentTeamSupportAI;
        const ASoccerAICharacter* Secondary = Team == ESoccerTeam::PlayerTeam ? PlayerTeamCoverAI : OpponentTeamCoverAI;
        const int32 OwnPriority = SoccerAICharacter == Primary ? 2 : (SoccerAICharacter == Secondary ? 1 : 0);
        for (const ASoccerCharacterBase* Actor : Actors)
        {
            const ASoccerAICharacter* Mate = Cast<ASoccerAICharacter>(Actor);
            if (!IsValid(Mate) || Mate == SoccerAICharacter || Mate == PossessingCharacter ||
                Mate->GetTeam() != Team || Mate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
                IsCharacterInVisualSubstitution(Mate) || Mate->IsAIPossessingBall())
            {
                continue;
            }
            const ASoccerAIController* MateController = Cast<ASoccerAIController>(Mate->GetController());
            FVector Target;
            if (IsValid(MateController) && MateController->TryGetCollectiveAttackDestinationIC2(Mate, NowIC2, CollectiveDestinationGenerationIC2, Target))
            {
                const int32 MatePriority = Mate == Primary ? 2 : (Mate == Secondary ? 1 : 0);
                FDestinationIC2 Destination;
                Destination.Player = Mate;
                Destination.Current = Mate->GetActorLocation();
                Destination.Target = Target;
                // Structural defenders retain priority over ordinary supports.
                Destination.PriorityWeight = Mate->GetPlayerRole() == ESoccerPlayerRole::Defender ||
                    MatePriority >= OwnPriority ? 1.0f : 0.35f;
                DestinationsIC2.Add(Destination);
            }
        }
    }

    const float ReadingIC2 = DestinationsIC2.Num() > 0 && SoccerAICharacter->HasPlayerProfile()
        ? SoccerCollectiveShared::SupportReading(SoccerAICharacter->GetPlayerProfileAnticipationAlpha(),
            SoccerAICharacter->GetPlayerProfileOffBallPositioningAlpha(), SoccerAICharacter->GetPlayerProfileVisionAlpha())
        : 0.5f;
    const float LengthScaleIC2 = FMath::Max(KINDA_SMALL_NUMBER, SoccerFieldDimensions::GetAuthoredLengthScale());
    const float WidthScaleIC2 = FMath::Max(KINDA_SMALL_NUMBER, SoccerFieldDimensions::GetAuthoredWidthScale());
    const auto AuthoredDistanceIC2 = [&](const FVector& A, const FVector& B)
    {
        const FVector Delta = A - B;
        return FVector2D(FVector::DotProduct(Delta, AttackDirection) / LengthScaleIC2,
            FVector::DotProduct(Delta, RightDirection) / WidthScaleIC2).Size();
    };
    const auto FuturePenaltyIC2 = [&](const FVector& Location)
    {
        if (DestinationsIC2.Num() == 0) return 0.0f;
        float Overlap = 0.0f;
        for (const FDestinationIC2& Destination : DestinationsIC2)
        {
            Overlap += SoccerCollectiveShared::ExtraFutureOverlap(
                AuthoredDistanceIC2(Location, Destination.Current), AuthoredDistanceIC2(Location, Destination.Target),
                RadiusIC2) * Destination.PriorityWeight;
        }
        return SoccerCollectiveShared::SpacingPenalty(Overlap, ReadingIC2, CapIC2);
    };

    // IC3 is a small extra value on existing candidates, never another move
    // order, path query or pass trajectory. Only the live support movement
    // search (not role selection/restarts) may use it, with controlled possession.
    using namespace SoccerCollectiveShared;
    FCollectiveTriangleDiagnosticsIC31* StatsIC31 = nullptr;
    if (SpaceStartIC31 > 0.0 && bSupportOrderIC2 && WorldIC2 &&
        !bCollectiveTriangleDiagnosticsFinalIC31 && IsMatchPeriodGameplayActive() &&
        ShouldApplyCollectiveTacticsToOpenPlay(Team) && IsTeamCurrentlyAttacking(Team))
    {
        const TWeakObjectPtr<ASoccerAICharacter> Key(const_cast<ASoccerAICharacter*>(SoccerAICharacter));
        StatsIC31 = &CollectiveTriangleDiagnosticsIC31.FindOrAdd(Key);
        if (StatsIC31->PlayerName.IsEmpty())
        {
            StatsIC31->PlayerName = SoccerAICharacter->GetName();
            StatsIC31->TeamIndex = static_cast<int32>(Team);
        }
        ++StatsIC31->Searches;
        bCollectiveTriangleDiagnosticsDirtyIC31 = true;
    }
    // Record the first failing original gate without evaluating any condition twice.
    const auto RequireIC31 = [&](bool Condition, int32 FCollectiveTriangleDiagnosticsIC31::*Counter)
    {
        if (StatsIC31 && !Condition) ++(StatsIC31->*Counter);
        return Condition;
    };
    const double GeometryStartIC31 = StatsIC31 ? FPlatformTime::Seconds() : 0.0;
    double GeometryMsIC31 = 0.0;
    enum class ECandidateResultIC31 : uint8 { NoMate, Offside, Range, Valid };
    struct FTriangleMateIC3
    {
        const ASoccerAICharacter* Player = nullptr;
        FPointIC3 Point;
        TArray<float, TInlineAllocator<8>> LaneThreats;
        float MaxThreat = 0.0f;
    };
    struct FTriangleChoiceIC3
    {
        FTriangleQualityIC3 Geometry;
        const ASoccerAICharacter* Mate = nullptr;
        float Bonus = 0.0f;
        ECandidateResultIC31 ResultIC31 = ECandidateResultIC31::NoMate;
        FVector EffectiveLocationIC32 = FVector::ZeroVector;
        bool bProjectedIC32 = false;
        bool bRescuedIC32 = false;
    };
    TArray<FTriangleMateIC3, TInlineAllocator<2>> TriangleMatesIC3;
    TArray<FPointIC3, TInlineAllocator<8>> TriangleRivalsIC3;
    FPointIC3 CarrierPointIC3;
    const float LaneRadiusIC3 = FMath::Max(0.0f, CollectiveTriangleLaneRadiusIC3);
    const float MaxBonusIC3 = FMath::Max(0.0f, CollectiveTriangleMaxBonusIC3);
    const float MinPassIC3 = FMath::Max(0.0f, AttackDecisionMinPassDistance);
    const float MaxPassIC3 = FMath::Max(MinPassIC3, AttackDecisionMaxPassDistance);
    const auto PointIC3 = [&](const FVector& Location)
    {
        const FVector Delta = Location - OwnGoalLocation;
        return FPointIC3(FVector::DotProduct(Delta, AttackDirection) / LengthScaleIC2,
            FVector::DotProduct(Delta, RightDirection) / WidthScaleIC2);
    };
    float ReadingIC3 = 0.5f;
    bool bLimitOffsideIC3 = false;
    float SafeDepthIC3 = 0.0f;
    float SafeProgressIC32 = 0.0f;
    FVector SafeOriginIC32 = FVector::ZeroVector;
    FVector SafeDirectionIC32 = FVector::ZeroVector;
    bool bProjectOffsideIC32 = false;
    const auto IsSafePointIC3 = [&](const FPointIC3& Point)
    {
        return !bLimitOffsideIC3 || Point.X <= SafeDepthIC3;
    };
    const ASoccerCharacterBase* CarrierIC3 = PossessingCharacter;
    ESoccerTeam EmergencyTeamIC3 = Team;
    bool bContextPassedIC31 = false;
    bool bControlPassedIC31 = false;
    if (bUseFutureDestinationsIC2 && bEnableCollectiveTrianglesIC3 && bSupportOrderIC2 &&
        MaxBonusIC3 > 0.0f && LaneRadiusIC3 > KINDA_SMALL_NUMBER && MinPassIC3 > KINDA_SMALL_NUMBER &&
        MaxPassIC3 > MinPassIC3 && WorldIC2 && ShouldApplyCollectiveTacticsToOpenPlay(Team) &&
        IsMatchPeriodGameplayActive() && RequireIC31(DoesTeamHavePossession(Team), &FCollectiveTriangleDiagnosticsIC31::NoPossession) && IsTeamCurrentlyAttacking(Team) &&
        RequireIC31(!TryGetDangerousLooseBallEmergencyDefendingTeam(EmergencyTeamIC3), &FCollectiveTriangleDiagnosticsIC31::Emergency) &&
        RequireIC31(IsValid(CarrierIC3) && CarrierIC3 != SoccerAICharacter && CarrierIC3->GetTeam() == Team, &FCollectiveTriangleDiagnosticsIC31::CarrierRejected) &&
        RequireIC31(!IsCharacterInVisualSubstitution(SoccerAICharacter) &&
        CanCharacterBePassReceiverNow(CarrierIC3, SoccerAICharacter), &FCollectiveTriangleDiagnosticsIC31::SelfRejected))
    {
        bContextPassedIC31 = true;
        const ASoccerAICharacter* CarrierAI = Cast<ASoccerAICharacter>(CarrierIC3);
        const AThirdPersonCppCharacter* CarrierHuman = Cast<AThirdPersonCppCharacter>(CarrierIC3);
        const bool bControlsBall = IsValid(CarrierAI)
            ? CarrierAI->IsAIPossessingBall() && CarrierAI->GetControlledAIBall() == SoccerBall
            : IsValid(CarrierHuman) && CarrierHuman->HasHumanLogicalBallControl();
        if (bControlsBall && IsValid(SoccerBall) &&
            (!IsValid(CarrierAI) || !IsCharacterInVisualSubstitution(CarrierAI)))
        {
            bControlPassedIC31 = true;
            CarrierPointIC3 = PointIC3(CarrierIC3->GetActorLocation());
            if (SoccerAICharacter->HasPlayerProfile())
            {
                ReadingIC3 = TriangleReadingIC3(SoccerAICharacter->GetPlayerProfileVisionAlpha(),
                    SoccerAICharacter->GetPlayerProfileAnticipationAlpha(),
                    SoccerAICharacter->GetPlayerProfileDecisionMakingAlpha(),
                    SoccerAICharacter->GetPlayerProfileCreativityAlpha());
            }
            // Snapshot the existing conservative line once. The preview may
            // clamp only when the real movement correction would also do so.
            if (bEnableOffsideAwareAttackPositioning || bEnableOffsideRule)
            {
                bLimitOffsideIC3 = TryGetOffsideSafeProgressForTeam(Team, SafeProgressIC32, SafeOriginIC32, SafeDirectionIC32);
                if (bLimitOffsideIC3)
                {
                    SafeDepthIC3 = PointIC3(SafeOriginIC32 + SafeDirectionIC32 * SafeProgressIC32).X;
                    bProjectOffsideIC32 = bEnableCollectiveOffsideProjectionIC32 &&
                        ShouldConstrainAttackMoveOffsideIC32(SoccerAICharacter, AttackOrder);
                }
            }
            const ASoccerAICharacter* PrimaryIC3 = Team == ESoccerTeam::PlayerTeam ? PlayerTeamSupportAI : OpponentTeamSupportAI;
            const ASoccerAICharacter* SecondaryIC3 = Team == ESoccerTeam::PlayerTeam ? PlayerTeamCoverAI : OpponentTeamCoverAI;
            const ASoccerAICharacter* SupportPlayersIC3[] = {PrimaryIC3, SecondaryIC3};
            for (const ASoccerAICharacter* Mate : SupportPlayersIC3)
            {
                if (StatsIC31) ++StatsIC31->MateSlots;
                if (!RequireIC31(IsValid(Mate) && Mate != SoccerAICharacter && Mate != CarrierIC3 && Mate->GetTeam() == Team,
                        &FCollectiveTriangleDiagnosticsIC31::MateIdentity) ||
                    !RequireIC31(IsCollectiveSupportCandidateIC2(Mate) && !Mate->IsAIPossessingBall() &&
                        CanCharacterBePassReceiverNow(CarrierIC3, Mate), &FCollectiveTriangleDiagnosticsIC31::MateIneligible) ||
                    !RequireIC31(!(TriangleMatesIC3.Num() > 0 && TriangleMatesIC3[0].Player == Mate),
                        &FCollectiveTriangleDiagnosticsIC31::MateIdentity)) continue;
                FPointIC3 MatePoint = PointIC3(Mate->GetActorLocation());
                if (!RequireIC31(IsSafePointIC3(MatePoint), &FCollectiveTriangleDiagnosticsIC31::MateOffside)) continue;
                const ASoccerAIController* MateController = Cast<ASoccerAIController>(Mate->GetController());
                FVector MateTarget;
                if (IsValid(MateController) && MateController->TryGetCollectiveAttackDestinationIC2(Mate,
                    NowIC2, CollectiveDestinationGenerationIC2, MateTarget))
                {
                    const FPointIC3 Hint = BoundedSupportHintIC3(MatePoint, PointIC3(MateTarget), ReadingIC3,
                        CollectiveTriangleMaxHintAdvanceIC3);
                    if (IsSafePointIC3(Hint)) MatePoint = Hint;
                }
                if (PassRangeQualityIC3((MatePoint - CarrierPointIC3).Size(), MinPassIC3, MaxPassIC3) <= 0.0f)
                {
                    if (StatsIC31) ++StatsIC31->MateRange;
                    continue;
                }
                if (StatsIC31) ++StatsIC31->MateAccepted;
                FTriangleMateIC3 Entry;
                Entry.Player = Mate;
                Entry.Point = MatePoint;
                TriangleMatesIC3.Add(MoveTemp(Entry));
            }
            if (TriangleMatesIC3.Num() > 0)
            {
                for (const ASoccerCharacterBase* Actor : Actors)
                {
                    if (!IsValid(Actor) || Actor->GetTeam() == Team) continue;
                    const ASoccerAICharacter* RivalAI = Cast<ASoccerAICharacter>(Actor);
                    if (IsValid(RivalAI) && IsCharacterInVisualSubstitution(RivalAI)) continue;
                    TriangleRivalsIC3.Add(PointIC3(Actor->GetActorLocation()));
                }
                for (FTriangleMateIC3& Mate : TriangleMatesIC3)
                {
                    for (const FPointIC3& Rival : TriangleRivalsIC3)
                    {
                        const float Threat = LaneThreatIC3(CarrierPointIC3, Mate.Point, Rival, LaneRadiusIC3);
                        Mate.LaneThreats.Add(Threat);
                        Mate.MaxThreat = FMath::Max(Mate.MaxThreat, FMath::Max(Threat,
                            ReceiverPressureIC3(Mate.Point, Rival, LaneRadiusIC3)));
                    }
                }
            }
        }
    }
    if (StatsIC31)
    {
        GeometryMsIC31 = (FPlatformTime::Seconds() - GeometryStartIC31) * 1000.0;
        if (!bContextPassedIC31) ++StatsIC31->ContextRejected;
        else if (!bControlPassedIC31) ++StatsIC31->NoControl;
        else if (TriangleMatesIC3.Num() == 0) ++StatsIC31->NoMates;
        else ++StatsIC31->Evaluated;
    }
    const auto EvaluateCandidateRawIC31 = [&](const FPointIC3& Point)
    {
        FTriangleChoiceIC3 Choice;
        if (TriangleMatesIC3.Num() == 0) return Choice;
        if (!IsSafePointIC3(Point))
        {
            Choice.ResultIC31 = ECandidateResultIC31::Offside;
            return Choice;
        }
        if (PassRangeQualityIC3((Point - CarrierPointIC3).Size(), MinPassIC3, MaxPassIC3) <= 0.0f)
        {
            Choice.ResultIC31 = ECandidateResultIC31::Range;
            return Choice;
        }
        Choice.ResultIC31 = ECandidateResultIC31::Valid;
        TArray<float, TInlineAllocator<8>> OwnThreats;
        float OwnMaxThreat = 0.0f;
        for (const FPointIC3& Rival : TriangleRivalsIC3)
        {
            const float Threat = LaneThreatIC3(CarrierPointIC3, Point, Rival, LaneRadiusIC3);
            OwnThreats.Add(Threat);
            OwnMaxThreat = FMath::Max(OwnMaxThreat, FMath::Max(Threat,
                ReceiverPressureIC3(Point, Rival, LaneRadiusIC3)));
        }
        for (const FTriangleMateIC3& Mate : TriangleMatesIC3)
        {
            float LinkThreat = 0.0f, SharedThreat = 0.0f;
            for (int32 Index = 0; Index < TriangleRivalsIC3.Num(); ++Index)
            {
                LinkThreat = FMath::Max(LinkThreat, LaneThreatIC3(Point, Mate.Point, TriangleRivalsIC3[Index], LaneRadiusIC3));
                SharedThreat = FMath::Max(SharedThreat, FMath::Min(OwnThreats[Index], Mate.LaneThreats[Index]));
            }
            const FTriangleQualityIC3 Geometry = EvaluateTriangleIC3(CarrierPointIC3, Point, Mate.Point,
                MinPassIC3, MaxPassIC3, OwnMaxThreat, Mate.MaxThreat, LinkThreat, SharedThreat);
            const float Bonus = TriangleBonusIC3(Geometry.Quality, ReadingIC3, MaxBonusIC3);
            if (Choice.Mate == nullptr || Bonus > Choice.Bonus)
            {
                Choice.Geometry = Geometry;
                Choice.Mate = Mate.Player;
                Choice.Bonus = Bonus;
            }
        }
        return Choice;
    };
    // Cache within this search only: same carrier, mates, opponents and line.
    // The raw IC2 score is still evaluated independently for every candidate.
    struct FTriangleCacheEntryIC32
    {
        FPointIC3 Point;
        FTriangleChoiceIC3 Choice;
    };
    TArray<FTriangleCacheEntryIC32, TInlineAllocator<12>> TriangleCacheIC32;
    const auto EvaluateCandidateIC3 = [&](const FVector& Location)
    {
        FTriangleChoiceIC3 Choice;
        Choice.EffectiveLocationIC32 = Location;
        if (TriangleMatesIC3.Num() == 0) return Choice;
        const double CandidateStart = StatsIC31 ? FPlatformTime::Seconds() : 0.0;
        const FPointIC3 RawPoint = PointIC3(Location);
        const bool bRawOffside = !IsSafePointIC3(RawPoint);
        FVector EffectiveLocation = Location;
        FPointIC3 Point = RawPoint;
        const bool bProjected = bProjectOffsideIC32 &&
            FVector::DotProduct(Location - SafeOriginIC32, SafeDirectionIC32) > SafeProgressIC32;
        if (bProjected)
        {
            EffectiveLocation = ClampAttackMoveOffsideIC32(Location, SafeProgressIC32, SafeOriginIC32, SafeDirectionIC32);
            Point = PointIC3(EffectiveLocation);
            // The clamp is on the exact safe boundary. Canonicalize only tiny
            // floating-point error in authored coordinates, not a safety margin.
            if (FMath::Abs(Point.X - SafeDepthIC3) <= 0.01f) Point.X = SafeDepthIC3;
        }
        bool bCacheHit = false;
        if (bProjectOffsideIC32)
        {
            for (const FTriangleCacheEntryIC32& Entry : TriangleCacheIC32)
            {
                if (Point.X == Entry.Point.X && Point.Y == Entry.Point.Y)
                {
                    Choice = Entry.Choice;
                    bCacheHit = true;
                    break;
                }
            }
        }
        if (!bCacheHit)
        {
            Choice = EvaluateCandidateRawIC31(Point);
            if (bProjectOffsideIC32)
            {
                FTriangleCacheEntryIC32 Entry;
                Entry.Point = Point;
                Entry.Choice = Choice;
                TriangleCacheIC32.Add(Entry);
            }
        }
        Choice.EffectiveLocationIC32 = EffectiveLocation;
        Choice.bProjectedIC32 = bProjected;
        Choice.bRescuedIC32 = bRawOffside && bProjected && Choice.ResultIC31 == ECandidateResultIC31::Valid;
        if (!StatsIC31) return Choice;
        GeometryMsIC31 += (FPlatformTime::Seconds() - CandidateStart) * 1000.0;
        ++StatsIC31->Candidates;
        if (bRawOffside) ++StatsIC31->RawCandidateOffsideIC32;
        if (bProjected) ++StatsIC31->ProjectedCandidatesIC32;
        if (bCacheHit) ++StatsIC31->GeometryCacheHitsIC32;
        if (Choice.bRescuedIC32)
        {
            ++StatsIC31->RescuedCandidatesIC32;
            if (Choice.Geometry.Quality > 0.0f) ++StatsIC31->RescuedPositiveIC32;
        }
        switch (Choice.ResultIC31)
        {
        case ECandidateResultIC31::Offside: ++StatsIC31->CandidateOffside; break;
        case ECandidateResultIC31::Range: ++StatsIC31->CandidateRange; break;
        case ECandidateResultIC31::Valid:
            ++StatsIC31->CandidateValid;
            if (Choice.Geometry.Quality <= 0.0f)
            {
                ++StatsIC31->CandidateZeroQuality;
                if (Choice.Geometry.Separation <= 0.0f) ++StatsIC31->CandidateZeroAngle;
                if (Choice.Geometry.BothLanes <= 0.0f) ++StatsIC31->CandidateZeroLanes;
            }
            break;
        default: break;
        }
        return Choice;
    };

    // IC4 extends the IC3.2 winner, not its role assignment. Only currently
    // controlled open play and normal midfield/forward support orders qualify.
    struct FReleaseSignalIC4
    {
        FSpaceReleaseIC4 Release;
        const ASoccerAICharacter* Mate = nullptr;
        const ASoccerCharacterBase* Rival = nullptr;
    };
    struct FReleaseChoiceIC4
    {
        FVector RawLocation = FVector::ZeroVector;
        FVector EffectiveLocation = FVector::ZeroVector;
        float BaseScore = 0.0f;
        float Quality = 0.0f;
        float Bonus = 0.0f;
        float CreditIC42 = 0.0f;
        float LegacyCreditIC45 = 0.0f;
        FOccupancyDeltaIC45 DynamicIC45;
        float TriangleBonusIC44 = 0.0f;
        bool bExtraIC42 = false;
        int32 SignalIndex = INDEX_NONE;
    };
    struct FReleaseActorIC4
    {
        const ASoccerCharacterBase* Player = nullptr;
        FPointIC3 Point;
        FPointIC3 Velocity;
        FPointIC3 Target;
        bool bHasTarget = false;
    };
    TArray<FReleaseActorIC4, TInlineAllocator<16>> ReleaseActorsIC4;
    TArray<FReleaseSignalIC4, TInlineAllocator<6>> ReleaseSignalsIC4;
    TArray<FReleaseChoiceIC4, TInlineAllocator<12>> ReleaseChoicesIC4;
    FCollectiveTriangleDiagnosticsIC31* StatsIC4 = bLogCollectiveAI4 ? StatsIC31 : nullptr;
    const bool bAdaptiveIC43 = bEnableCollectiveFutureOccupancyIC42 && bEnableCollectiveAdaptiveReleaseIC43;
    const bool bDynamicIC45 = bAdaptiveIC43 && bEnableCollectiveDynamicOccupancyIC45;
    const bool bUseReleaseIC4 = bEnableCollectiveSpaceReleaseIC4 && bControlPassedIC31 &&
        TriangleMatesIC3.Num() > 0 && IsCollectiveSupportCandidateIC2(SoccerAICharacter) &&
        IsSafePointIC3(PointIC3(SoccerAICharacter->GetActorLocation())) &&
        CollectiveSpaceReleaseMaxBonusIC4 > 0.0f;
    const double ReleaseStartIC4 = bUseReleaseIC4 && StatsIC4 ? FPlatformTime::Seconds() : 0.0;
    double ReleaseMsIC4 = 0.0;
    float ReleaseReadingIC4 = 0.5f;
    const float ReleaseRadiusIC4 = FMath::Max(100.0f, CollectiveSpaceReleaseRadiusIC4);
    const auto VelocityPointIC4 = [&](const FVector& Velocity)
    {
        return FPointIC3(FVector::DotProduct(Velocity, AttackDirection) / LengthScaleIC2,
            FVector::DotProduct(Velocity, RightDirection) / WidthScaleIC2);
    };
    if (bUseReleaseIC4)
    {
        if (StatsIC4) ++StatsIC4->ReleaseSearchesIC4;
        if (SoccerAICharacter->HasPlayerProfile())
            ReleaseReadingIC4 = SpaceReadingIC4(SoccerAICharacter->GetPlayerProfileAnticipationAlpha(),
                SoccerAICharacter->GetPlayerProfileVisionAlpha(), SoccerAICharacter->GetPlayerProfileOffBallPositioningAlpha(),
                SoccerAICharacter->GetPlayerProfileDecisionMakingAlpha());
        for (const ASoccerCharacterBase* Actor : Actors)
        {
            if (!IsValid(Actor) || Actor == SoccerAICharacter) continue;
            const ASoccerAICharacter* ActorAI = Cast<ASoccerAICharacter>(Actor);
            if (IsValid(ActorAI) && IsCharacterInVisualSubstitution(ActorAI)) continue;
            FReleaseActorIC4 Snapshot;
            Snapshot.Player = Actor;
            Snapshot.Point = PointIC3(Actor->GetActorLocation());
            Snapshot.Velocity = VelocityPointIC4(Actor->GetVelocity());
            if (IsValid(ActorAI) && ActorAI->GetTeam() == Team && ActorAI != CarrierIC3)
            {
                const ASoccerAIController* ActorController = Cast<ASoccerAIController>(ActorAI->GetController());
                FVector Target;
                if (IsValid(ActorController) && ActorController->TryGetCollectiveAttackDestinationIC2(ActorAI,
                    NowIC2, CollectiveDestinationGenerationIC2, Target))
                {
                    Snapshot.Target = PointIC3(Target);
                    Snapshot.bHasTarget = true;
                }
            }
            ReleaseActorsIC4.Add(Snapshot);
        }
        for (const FReleaseActorIC4& MateSnapshot : ReleaseActorsIC4)
        {
            const ASoccerAICharacter* Mate = Cast<ASoccerAICharacter>(MateSnapshot.Player);
            if (!IsValid(Mate) || Mate == CarrierIC3 || Mate->GetTeam() != Team ||
                !MateSnapshot.bHasTarget || !IsCollectiveSupportCandidateIC2(Mate) || Mate->IsAIPossessingBall() ||
                !CanCharacterBePassReceiverNow(CarrierIC3, Mate)) continue;
            const FPointIC3& MatePoint = MateSnapshot.Point;
            const FPointIC3& TargetPoint = MateSnapshot.Target;
            const FPointIC3& MateVelocity = MateSnapshot.Velocity;
            if (!IsSafePointIC3(MatePoint) || !IsSafePointIC3(TargetPoint) ||
                (TargetPoint - MatePoint).Size() < 250.0f || MateVelocity.Size() < 120.0f) continue;
            if (StatsIC4) ++StatsIC4->ReleaseMovingMatesIC4;
            FReleaseSignalIC4 BestSignal;
            for (const FReleaseActorIC4& RivalSnapshot : ReleaseActorsIC4)
            {
                const ASoccerCharacterBase* Rival = RivalSnapshot.Player;
                if (Rival->GetTeam() == Team || Rival->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper) continue;
                const FPointIC3& RivalPoint = RivalSnapshot.Point;
                // Do not confuse a rival pressing the ball with a moving marker.
                if ((RivalPoint - CarrierPointIC3).Size() <= (RivalPoint - MatePoint).Size()) continue;
                const FSpaceReleaseIC4 Release = BuildSpaceReleaseIC4(MatePoint, TargetPoint, MateVelocity,
                    RivalPoint, RivalSnapshot.Velocity, FMath::Max(100.0f, CollectiveSpaceReleaseTrackingRadiusIC4),
                    FMath::Clamp(CollectiveSpaceReleaseHorizonIC4, 0.1f, 0.8f), 450.0f, bAdaptiveIC43);
                if (Release.Confidence > BestSignal.Release.Confidence && IsSafePointIC3(Release.MateFuture))
                {
                    BestSignal.Release = Release;
                    BestSignal.Mate = Mate;
                    BestSignal.Rival = Rival;
                }
            }
            if (BestSignal.Mate) ReleaseSignalsIC4.Add(BestSignal);
        }
        if (StatsIC4)
        {
            StatsIC4->ReleaseSignalsIC4 += ReleaseSignalsIC4.Num();
            if (ReleaseSignalsIC4.Num() > 0) ++StatsIC4->ReleaseSearchesWithSignalIC4;
            ReleaseMsIC4 = (FPlatformTime::Seconds() - ReleaseStartIC4) * 1000.0;
        }
    }
    const bool bFutureOccupancyIC42 = bEnableCollectiveFutureOccupancyIC42;
    const auto WorldDeltaIC42 = [&](const FPointIC3& Delta)
    {
        return AttackDirection * (Delta.X * LengthScaleIC2) + RightDirection * (Delta.Y * WidthScaleIC2);
    };
    const UCharacterMovementComponent* ReleaseMovementIC43 = bAdaptiveIC43 && ReleaseSignalsIC4.Num() > 0
        ? SoccerAICharacter->GetCharacterMovement() : nullptr;
    const FVector ReleasePlayerLocationIC43 = SoccerAICharacter->GetActorLocation();
    const FVector ReleasePlayerVelocityIC43 = SoccerAICharacter->GetVelocity();
    const auto ArrivalSecondsIC43 = [&](const FVector& Location)
    {
        FVector Delta = Location - ReleasePlayerLocationIC43;
        Delta.Z = 0.0f;
        const float Distance = Delta.Size();
        return ReleaseArrivalSecondsIC43(Distance, FVector::DotProduct(ReleasePlayerVelocityIC43,
            Delta / FMath::Max(1.0f, Distance)), ReleaseMovementIC43 ? ReleaseMovementIC43->GetMaxSpeed() : 0.0f,
            ReleaseMovementIC43 ? ReleaseMovementIC43->MaxAcceleration : 0.0f);
    };
    const auto ArrivalQualityIC43 = [&](const FVector& Location)
    {
        return ReleaseArrivalQualityIC43(ArrivalSecondsIC43(Location),
            FMath::Clamp(CollectiveSpaceReleaseHorizonIC4, 0.1f, 0.8f),
            FMath::Clamp(CollectiveSpaceReleaseArrivalWindowIC43, 1.0f, 2.5f));
    };
    struct FDynamicActorIC45
    {
        FPointIC3 Current;
        FPointIC3 Travel;
        float ReliefConfidence = 0.0f, RiskConfidence = 0.0f;
        float Radius = 0.0f, Weight = 0.0f;
        int32 SpacingIndex = INDEX_NONE;
    };
    TArray<FDynamicActorIC45, TInlineAllocator<16>> DynamicActorsIC45;
    if (bDynamicIC45 && ReleaseSignalsIC4.Num() > 0)
    {
        for (const FReleaseActorIC4& Snapshot : ReleaseActorsIC4)
        {
            // Keep the carrier and goalkeepers at their current occupancy.
            // Visual substitutions and self are already absent in this snapshot.
            if (Snapshot.Player == CarrierIC3 || Snapshot.Player->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper) continue;
            const FOccupancyMotionIC45 Motion = OccupancyMotionIC45(Snapshot.Velocity,
                Snapshot.Target - Snapshot.Point, Snapshot.bHasTarget, CollectiveSpaceReleaseHorizonIC4);
            if (Motion.Travel.Size() <= KINDA_SMALL_NUMBER) continue;
            const FVector Current = Snapshot.Player->GetActorLocation();
            const FVector Travel = WorldDeltaIC42(Motion.Travel);
            FDynamicActorIC45 Actor;
            Actor.Current = FPointIC3(Current.X, Current.Y);
            Actor.Travel = FPointIC3(Travel.X, Travel.Y);
            Actor.ReliefConfidence = Motion.ReliefConfidence;
            Actor.RiskConfidence = Motion.RiskConfidence;
            const bool bMate = Snapshot.Player->GetTeam() == Team;
            Actor.Radius = bMate ? AttackSpaceTeammateAvoidRadius : AttackSpaceOpponentAvoidRadius;
            Actor.Weight = bMate ? AttackSpaceTeammatePenaltyWeight : AttackSpaceOpponentPenaltyWeight;
            if (bMate)
            {
                for (int32 Index = 0; Index < DestinationsIC2.Num(); ++Index)
                    if (DestinationsIC2[Index].Player == Snapshot.Player) { Actor.SpacingIndex = Index; break; }
            }
            DynamicActorsIC45.Add(Actor);
        }
        if (StatsIC4) ReleaseMsIC4 = (FPlatformTime::Seconds() - ReleaseStartIC4) * 1000.0;
    }
    const auto EvaluateOccupancyIC45 = [&](const FVector& Raw, const FVector& Effective, float Arrival)
    {
        FOccupancyDeltaIC45 Result;
        if (DynamicActorsIC45.Num() == 0 || Arrival <= 0.0f) return Result;
        // The original IC2 penalty is shared among its contributing actors.
        // Only charge the part of a teammate's predicted approach not already
        // covered by that penalty. Never refund IC2 as additional relief.
        const auto OverlapIC45 = [&](const FDestinationIC2& Destination)
        {
            return ExtraFutureOverlap(AuthoredDistanceIC2(Raw, Destination.Current),
                AuthoredDistanceIC2(Raw, Destination.Target), RadiusIC2) * Destination.PriorityWeight;
        };
        float TotalOverlap = 0.0f;
        for (const FDestinationIC2& Destination : DestinationsIC2) TotalOverlap += OverlapIC45(Destination);
        const float ExistingSpacing = SpacingPenalty(TotalOverlap, ReadingIC2, CapIC2);
        for (const FDynamicActorIC45& Actor : DynamicActorsIC45)
        {
            FOccupancyDeltaIC45 Delta = OccupancyDeltaIC45(FPointIC3(Raw.X, Raw.Y), FPointIC3(Effective.X, Effective.Y),
                Actor.Current, Actor.Travel, Actor.Radius, Actor.Weight, Actor.ReliefConfidence, Actor.RiskConfidence,
                ReleaseReadingIC4, Arrival, CollectiveSpaceReleaseOccupancyFractionIC42);
            if (Delta.Risk > 0.0f && TotalOverlap > KINDA_SMALL_NUMBER && DestinationsIC2.IsValidIndex(Actor.SpacingIndex))
                Delta.Risk = UncoveredOccupancyRiskIC45(Delta.Risk,
                    ExistingSpacing * OverlapIC45(DestinationsIC2[Actor.SpacingIndex]) / TotalOverlap);
            Result.Relief += Delta.Relief;
            Result.Risk += Delta.Risk;
        }
        return BoundOccupancyIC45(Result, CollectiveSpaceReleaseMaxCreditIC42);
    };
    const auto AddReleaseChoiceIC4 = [&](const FVector& RawLocation, float Score, const FTriangleChoiceIC3& Triangle,
        bool bExtraIC42 = false) -> int32
    {
        if (ReleaseSignalsIC4.Num() == 0) return INDEX_NONE;
        const double CandidateStartIC4 = StatsIC4 ? FPlatformTime::Seconds() : 0.0;
        FReleaseChoiceIC4 Choice;
        Choice.RawLocation = RawLocation;
        Choice.bExtraIC42 = bExtraIC42;
        Choice.EffectiveLocation = Triangle.EffectiveLocationIC32;
        Choice.BaseScore = Score + Triangle.Bonus;
        Choice.TriangleBonusIC44 = Triangle.Bonus;
        FPointIC3 Point = PointIC3(Choice.EffectiveLocation);
        if (Triangle.bProjectedIC32 && FMath::Abs(Point.X - SafeDepthIC3) <= 0.01f) Point.X = SafeDepthIC3;
        const float PassRange = PassRangeQualityIC3((Point - CarrierPointIC3).Size(), MinPassIC3, MaxPassIC3);
        const bool bValidIC42 = Triangle.ResultIC31 == ECandidateResultIC31::Valid && IsSafePointIC3(Point) && PassRange > 0.0f;
        bool bNearSignalIC42 = false;
        const float ArrivalIC43 = bAdaptiveIC43 ? ArrivalQualityIC43(Choice.EffectiveLocation) : 1.0f;
        if (StatsIC4 && bAdaptiveIC43 && bValidIC42 && ArrivalIC43 <= 0.0f) ++StatsIC4->ReleaseCandidateArrivalIC43;
        if (bValidIC42)
        {
            for (int32 Index = 0; Index < ReleaseSignalsIC4.Num(); ++Index)
            {
                const FReleaseSignalIC4& Signal = ReleaseSignalsIC4[Index];
                if ((Point - Signal.Release.Origin).Size() >= ReleaseRadiusIC4) continue;
                bNearSignalIC42 = true;
                float OtherThreat = 0.0f;
                float LaneThreat = LaneThreatIC3(CarrierPointIC3, Point, Signal.Release.RivalFuture, LaneRadiusIC3);
                for (const FReleaseActorIC4& OtherSnapshot : ReleaseActorsIC4)
                {
                    const ASoccerCharacterBase* Other = OtherSnapshot.Player;
                    if (Other == Signal.Mate || Other == Signal.Rival) continue;
                    const FPointIC3& OtherPoint = OtherSnapshot.Point;
                    if (Other->GetTeam() == Team)
                    {
                        OtherThreat = FMath::Max(OtherThreat, ReceiverPressureIC3(Point, OtherPoint, 300.0f));
                        // Respect another teammate's already accepted destination.
                        if (OtherSnapshot.bHasTarget)
                            OtherThreat = FMath::Max(OtherThreat, ReceiverPressureIC3(Point, OtherSnapshot.Target, 300.0f));
                    }
                    else
                    {
                        OtherThreat = FMath::Max(OtherThreat, ReceiverPressureIC3(Point, OtherPoint, ReleaseRadiusIC4));
                        LaneThreat = FMath::Max(LaneThreat, LaneThreatIC3(CarrierPointIC3, Point, OtherPoint, LaneRadiusIC3));
                    }
                }
                // The departing teammate must also be heading away from this
                // candidate, not just crossing it on the way to a new target.
                const float Quality = bAdaptiveIC43
                    ? SpaceReleaseQualityIC43(Signal.Release, Point, ReleaseRadiusIC4, OtherThreat, LaneThreat, PassRange, ArrivalIC43)
                    : SpaceReleaseQualityIC4(Signal.Release, Point, ReleaseRadiusIC4, OtherThreat, LaneThreat, PassRange);
                // First failing geometry gate per nearby signal, not per candidate.
                if (StatsIC4)
                {
                    const float FutureDistanceIC42 = (Point - Signal.Release.MateFuture).Size();
                    if (Quality > 0.0f) ++StatsIC4->ReleaseSignalPositiveIC42;
                    else if (FutureDistanceIC42 <= 120.0f || FutureDistanceIC42 <= (Point - Signal.Release.Origin).Size())
                        ++StatsIC4->ReleaseSignalNoClearanceIC42;
                    else if (ReceiverPressureIC3(Point, Signal.Release.RivalCurrent, ReleaseRadiusIC4) <=
                        ReceiverPressureIC3(Point, Signal.Release.RivalFuture, ReleaseRadiusIC4))
                        ++StatsIC4->ReleaseSignalNoReliefIC42;
                    else if (OtherThreat >= 1.0f) ++StatsIC4->ReleaseSignalOccupiedIC42;
                    else ++StatsIC4->ReleaseSignalOtherZeroIC42;
                }
                float CreditIC42 = 0.0f;
                // Do not relax the hard quality/clearance gates. Credit only
                // the two actors whose observed motion generated this signal.
                if (bFutureOccupancyIC42 && Quality > 0.0f)
                {
                    const float ConfidenceIC42 = Signal.Release.Confidence *
                        (1.0f - UnitIC3(OtherThreat)) * (1.0f - 0.65f * UnitIC3(LaneThreat)) * UnitIC3(PassRange) * ArrivalIC43;
                    const auto ActorCreditIC42 = [&](const ASoccerCharacterBase* DepartingActor,
                        const FPointIC3& Travel, float AvoidRadius, float PenaltyWeight)
                    {
                        const FVector Current = DepartingActor->GetActorLocation();
                        const FVector Future = Current + WorldDeltaIC42(Travel);
                        return ReleasedOccupancyCreditIC42(FVector::Dist2D(RawLocation, Current),
                            FVector::Dist2D(RawLocation, Future), FVector::Dist2D(Choice.EffectiveLocation, Current),
                            FVector::Dist2D(Choice.EffectiveLocation, Future), AvoidRadius, PenaltyWeight,
                            ConfidenceIC42, ReleaseReadingIC4, CollectiveSpaceReleaseOccupancyFractionIC42);
                    };
                    CreditIC42 = FMath::Min(FMath::Max(0.0f, CollectiveSpaceReleaseMaxCreditIC42),
                        ActorCreditIC42(Signal.Mate, Signal.Release.MateFuture - Signal.Release.Origin,
                            AttackSpaceTeammateAvoidRadius, AttackSpaceTeammatePenaltyWeight) +
                        ActorCreditIC42(Signal.Rival, Signal.Release.RivalFuture - Signal.Release.RivalCurrent,
                            AttackSpaceOpponentAvoidRadius, AttackSpaceOpponentPenaltyWeight));
                }
                const float BonusIC42 = SpaceReleaseBonusIC4(Quality, ReleaseReadingIC4, CollectiveSpaceReleaseMaxBonusIC4);
                // One signal supplies both the quality and credit; never stack
                // credits from different markers for the same candidate.
                if (bFutureOccupancyIC42 ? BonusIC42 + CreditIC42 > Choice.Bonus + Choice.CreditIC42 : Quality > Choice.Quality)
                {
                    Choice.Quality = Quality;
                    Choice.SignalIndex = Index;
                    Choice.Bonus = BonusIC42;
                    Choice.CreditIC42 = CreditIC42;
                }
            }
        }
        Choice.Bonus = SpaceReleaseBonusIC4(Choice.Quality, ReleaseReadingIC4, CollectiveSpaceReleaseMaxBonusIC4);
        Choice.LegacyCreditIC45 = Choice.CreditIC42;
        if (bDynamicIC45)
        {
            // Same correction on ALL choices, including a zero-quality reference.
            // Retain the IC4.4 signal choice and hard eligibility gates; replace
            // its pair credit, never add both credits to the same score.
            Choice.DynamicIC45 = EvaluateOccupancyIC45(RawLocation, Choice.EffectiveLocation, ArrivalIC43);
            Choice.CreditIC42 = Choice.DynamicIC45.Net();
            if (StatsIC4)
            {
                ++StatsIC4->DynamicCandidatesIC45;
                if (Choice.DynamicIC45.Relief > 0.0f) ++StatsIC4->DynamicRelievedIC45;
                if (Choice.DynamicIC45.Risk > 0.0f) ++StatsIC4->DynamicThreatenedIC45;
                StatsIC4->DynamicReliefIC45 += Choice.DynamicIC45.Relief;
                StatsIC4->DynamicRiskIC45 += Choice.DynamicIC45.Risk;
                StatsIC4->DynamicLegacyCreditIC45 += Choice.LegacyCreditIC45;
            }
        }
        if (StatsIC4)
        {
            ++StatsIC4->ReleaseCandidatesIC4;
            if (Choice.Quality > 0.0f)
            {
                ++StatsIC4->ReleasePositiveIC4;
                StatsIC4->ReleasePositiveQualityIC42 += Choice.Quality;
                StatsIC4->ReleasePositiveBonusIC42 += Choice.Bonus;
                StatsIC4->ReleasePositiveCreditIC42 += Choice.CreditIC42;
                if (Choice.CreditIC42 > 0.0f) ++StatsIC4->ReleaseCreditedIC42;
            }
            else if (!bValidIC42)
            {
                ++StatsIC4->ReleaseInvalidIC42;
                if (Triangle.ResultIC31 == ECandidateResultIC31::Offside || !IsSafePointIC3(Point))
                    ++StatsIC4->ReleaseInvalidOffsideIC42;
                else if (Triangle.ResultIC31 == ECandidateResultIC31::Range || PassRange <= 0.0f)
                    ++StatsIC4->ReleaseInvalidRangeIC42;
            }
            else if (!bNearSignalIC42) ++StatsIC4->ReleaseFarIC42;
            else ++StatsIC4->ReleaseZeroIC42;
            ReleaseMsIC4 += (FPlatformTime::Seconds() - CandidateStartIC4) * 1000.0;
        }
        return ReleaseChoicesIC4.Add(Choice);
    };

	FVector BestLocation = BaseLocation;

	float BestScore =
		ScoreAttackSpaceCandidate(
			SoccerAICharacter,
			BaseLocation,
			BaseLocation,
			AttackOrder,
            Actors
		);

    float LegacyBestScoreIC2 = BestScore;
    FVector LegacyBestLocationIC2 = BaseLocation;
    BestScore -= FuturePenaltyIC2(BaseLocation);
    FTriangleChoiceIC3 BaseTriangleIC3 = EvaluateCandidateIC3(BaseLocation);
    FTriangleChoiceIC3 BestTriangleIC3 = BaseTriangleIC3;
    FVector BestTriangleLocationIC3 = BaseLocation;
    float BestTriangleBaseScoreIC3 = BestScore;
    int32 BestIC2IndexIC4 = AddReleaseChoiceIC4(BaseLocation, BestScore, BaseTriangleIC3);
    int32 BestIC3IndexIC4 = BestIC2IndexIC4;


	for (const FVector2D& CandidateOffset : CandidateOffsets)
	{
		FVector CandidateLocation =
			BaseLocation
			+ AttackDirection * CandidateOffset.X
			+ RightDirection * CandidateOffset.Y;

		const float CandidateDepth =
			FVector::DotProduct(
				CandidateLocation - OwnGoalLocation,
				AttackDirection
			);

		const float CandidateLateral =
			FVector::DotProduct(
				CandidateLocation - OwnGoalLocation,
				RightDirection
			);

		const float ClampedDepth =
			FMath::Clamp(
				CandidateDepth,
				120.0f,
				FieldLength - 320.0f
			);

		const float ClampedLateral =
			FMath::Clamp(
				CandidateLateral,
				-ScaledAttackShapeMaxLateralOffset,
				ScaledAttackShapeMaxLateralOffset
			);

		CandidateLocation =
			OwnGoalLocation
			+ AttackDirection * ClampedDepth
			+ RightDirection * ClampedLateral;

		CandidateLocation.Z =
			SoccerAICharacter->GetActorLocation().Z;

		CandidateLocation =
			ProjectLocationToNavigation(
				CandidateLocation,
				SoccerAICharacter
			);

		const float LegacyCandidateScoreIC2 =
			ScoreAttackSpaceCandidate(
				SoccerAICharacter,
				CandidateLocation,
				BaseLocation,
				AttackOrder,
                Actors
			);

        if (LegacyCandidateScoreIC2 > LegacyBestScoreIC2)
        {
            LegacyBestScoreIC2 = LegacyCandidateScoreIC2;
            LegacyBestLocationIC2 = CandidateLocation;
        }
        const float CandidateScore = LegacyCandidateScoreIC2 - FuturePenaltyIC2(CandidateLocation);

        const FTriangleChoiceIC3 Triangle = EvaluateCandidateIC3(CandidateLocation);
        const int32 ReleaseIndexIC4 = AddReleaseChoiceIC4(CandidateLocation, CandidateScore, Triangle);
        if (CandidateScore + Triangle.Bonus > BestTriangleBaseScoreIC3 + BestTriangleIC3.Bonus)
        {
            BestTriangleBaseScoreIC3 = CandidateScore;
            BestTriangleIC3 = Triangle;
            BestTriangleLocationIC3 = CandidateLocation;
            BestIC3IndexIC4 = ReleaseIndexIC4;
        }
		if (CandidateScore > BestScore)
		{
			BestScore = CandidateScore;
			BestLocation = CandidateLocation;
            BaseTriangleIC3 = Triangle;
            BestIC2IndexIC4 = ReleaseIndexIC4;
		}
	}

    if (StatsIC31)
    {
        const double SpaceMsIC31 = (FPlatformTime::Seconds() - SpaceStartIC31) * 1000.0;
        StatsIC31->SumSpaceMs += SpaceMsIC31;
        StatsIC31->MaxSpaceMs = FMath::Max(StatsIC31->MaxSpaceMs, SpaceMsIC31);
        StatsIC31->SumGeometryMs += GeometryMsIC31;
        StatsIC31->MaxGeometryMs = FMath::Max(StatsIC31->MaxGeometryMs, GeometryMsIC31);
    }

    if (bLogCollectiveAI2 && DestinationsIC2.Num() > 0 &&
        FVector::Dist2D(BestLocation, LegacyBestLocationIC2) > 1.0f)
    {
        float& LastLog = Team == ESoccerTeam::PlayerTeam ? LastPlayerCollectiveSpaceLogIC2 : LastOpponentCollectiveSpaceLogIC2;
        if (NowIC2 < LastLog || NowIC2 - LastLog >= 0.5f)
        {
            LastLog = NowIC2;
            UE_LOG(LogTemp, Log, TEXT("[CollectiveAI2] SPACE player=%s order=%d destinations=%d reading=%.2f oldPenalty=%.1f newPenalty=%.1f shift=%.1f"),
                *SoccerAICharacter->GetName(), static_cast<int32>(AttackOrder), DestinationsIC2.Num(), ReadingIC2,
                FuturePenaltyIC2(LegacyBestLocationIC2), FuturePenaltyIC2(BestLocation), FVector::Dist2D(BestLocation, LegacyBestLocationIC2));
        }
    }

    FVector SelectedLocationIC3 = BestLocation;
    int32 SelectedIndexIC4 = BestIC2IndexIC4;
    // IC2 logging above remains an IC2-only comparison. IC3 must provide
    // a meaningful extra gain over that winner, not merely break a near tie.
    if (TriangleMatesIC3.Num() > 0)
    {
        // Compare the destinations that can actually survive the offside clamp.
        // Return the original raw winner: the normal movement path still owns
        // the real clamp, goalkeeper corridor and individual recovery.
        const float ShiftIC3 = bProjectOffsideIC32
            ? FVector::Dist2D(BaseTriangleIC3.EffectiveLocationIC32, BestTriangleIC3.EffectiveLocationIC32)
            : FVector::Dist2D(BestLocation, BestTriangleLocationIC3);
        const bool bChangedIC3 = ShiftIC3 > 1.0f && PreferTriangleCandidateIC3(BestScore,
            BaseTriangleIC3.Bonus, BestTriangleBaseScoreIC3, BestTriangleIC3.Bonus, CollectiveTriangleMinGainIC3);
        const FTriangleChoiceIC3& SelectedIC3 = bChangedIC3 ? BestTriangleIC3 : BaseTriangleIC3;
        if (StatsIC31)
        {
            const float GainIC31 = BestTriangleBaseScoreIC3 + BestTriangleIC3.Bonus - BestScore - BaseTriangleIC3.Bonus;
            if (BaseTriangleIC3.ResultIC31 == ECandidateResultIC31::Offside) ++StatsIC31->BaseOffside;
            else if (BaseTriangleIC3.ResultIC31 == ECandidateResultIC31::Range) ++StatsIC31->BaseRange;
            else if (BaseTriangleIC3.ResultIC31 == ECandidateResultIC31::Valid)
            {
                ++StatsIC31->BaseValid;
                if (BaseTriangleIC3.Geometry.Quality <= 0.0f) ++StatsIC31->BaseZeroQuality;
            }
            if (BaseTriangleIC3.bRescuedIC32) ++StatsIC31->RescuedBaseIC32;
            if (SelectedIC3.bProjectedIC32) ++StatsIC31->SelectedProjectedIC32;
            if (bChangedIC3 && SelectedIC3.bProjectedIC32) ++StatsIC31->ChangedProjectedIC32;
            if (SelectedIC3.Geometry.Quality > 0.0f) ++StatsIC31->SelectedPositive;
            StatsIC31->SumBaseQuality += BaseTriangleIC3.Geometry.Quality;
            StatsIC31->SumSelectedQuality += SelectedIC3.Geometry.Quality;
            if (bChangedIC3)
            {
                ++StatsIC31->Changed;
                StatsIC31->SumGain += GainIC31;
                StatsIC31->SumShift += ShiftIC3;
            }
            else if (ShiftIC3 <= 1.0f) ++StatsIC31->SameTarget;
            else ++StatsIC31->BelowGain;
            // No throttle on effective changes. Optional unchanged samples are
            // independently throttled for each actor, not for the team.
            if (bChangedIC3 || (bLogCollectiveTriangleUnchangedSamplesIC31 &&
                (NowIC2 < StatsIC31->LastSampleTime || NowIC2 - StatsIC31->LastSampleTime >= 5.0f)))
            {
                StatsIC31->LastSampleTime = NowIC2;
                UE_LOG(LogTemp, Log, TEXT("[CollectiveAI3.2] TRIANGLE time=%.2f team=%d player=%s carrier=%s order=%d mates=%d reading=%.2f changed=%d oldMate=%s mate=%s oldQuality=%.3f quality=%.3f oldAngle=%.1f angle=%.1f lanes=%.3f shared=%.3f continuity=%.3f oldBonus=%.1f bonus=%.1f gain=%.1f shift=%.1f bestGain=%.1f proposedShift=%.1f baseProjected=%d selectedProjected=%d rawShift=%.1f"),
                    NowIC2, static_cast<int32>(Team), *SoccerAICharacter->GetName(), *GetNameSafe(CarrierIC3),
                    static_cast<int32>(AttackOrder), TriangleMatesIC3.Num(), ReadingIC3, bChangedIC3 ? 1 : 0,
                    *GetNameSafe(BaseTriangleIC3.Mate), *GetNameSafe(SelectedIC3.Mate),
                    BaseTriangleIC3.Geometry.Quality, SelectedIC3.Geometry.Quality,
                    BaseTriangleIC3.Mate ? FMath::RadiansToDegrees(FMath::Acos(BaseTriangleIC3.Geometry.AngleCos)) : -1.0f,
                    SelectedIC3.Mate ? FMath::RadiansToDegrees(FMath::Acos(SelectedIC3.Geometry.AngleCos)) : -1.0f,
                    SelectedIC3.Geometry.BothLanes, SelectedIC3.Geometry.SharedBlocker, SelectedIC3.Geometry.Continuity,
                    BaseTriangleIC3.Bonus, SelectedIC3.Bonus,
                    bChangedIC3 ? BestTriangleBaseScoreIC3 + BestTriangleIC3.Bonus - BestScore - BaseTriangleIC3.Bonus : 0.0f,
                    bChangedIC3 ? ShiftIC3 : 0.0f, GainIC31, ShiftIC3,
                    BaseTriangleIC3.bProjectedIC32 ? 1 : 0, SelectedIC3.bProjectedIC32 ? 1 : 0,
                    FVector::Dist2D(BestLocation, bChangedIC3 ? BestTriangleLocationIC3 : BestLocation));
            }
        }
        if (bChangedIC3)
        {
            SelectedLocationIC3 = BestTriangleLocationIC3;
            SelectedIndexIC4 = BestIC3IndexIC4;
        }
    }

    // IC4.2: at most two targeted candidates from the strongest observed
    // release, within the existing order's search envelope. A separate nav
    // projection must succeed; never alter the IC2/IC3 reference selection.
    if (bFutureOccupancyIC42 && bEnableCollectiveReleaseExtraCandidatesIC42 &&
        ReleaseChoicesIC4.IsValidIndex(SelectedIndexIC4) && ReleaseSignalsIC4.Num() > 0)
    {
        const double ExtraStartIC42 = StatsIC4 ? FPlatformTime::Seconds() : 0.0;
        const double BeforeExtraMsIC42 = ReleaseMsIC4;
        const FReleaseSignalIC4* StrongestIC42 = &ReleaseSignalsIC4[0];
        for (const FReleaseSignalIC4& Signal : ReleaseSignalsIC4)
            if (Signal.Release.Confidence > StrongestIC42->Release.Confidence) StrongestIC42 = &Signal;
        float MinDepthIC42 = 0.0f, MaxDepthIC42 = 0.0f, MinLateralIC42 = 0.0f, MaxLateralIC42 = 0.0f;
        for (const FVector2D& Offset : CandidateOffsets)
        {
            MinDepthIC42 = FMath::Min(MinDepthIC42, Offset.X);
            MaxDepthIC42 = FMath::Max(MaxDepthIC42, Offset.X);
            MinLateralIC42 = FMath::Min(MinLateralIC42, Offset.Y);
            MaxLateralIC42 = FMath::Max(MaxLateralIC42, Offset.Y);
        }
        FVector AnchorIC43 = BaseLocation;
        if (bAdaptiveIC43 && bProjectOffsideIC32)
            AnchorIC43 = ClampAttackMoveOffsideIC32(BaseLocation, SafeProgressIC32, SafeOriginIC32, SafeDirectionIC32);
        EReleaseOrderIC43 OrderIC43 = EReleaseOrderIC43::Forward;
        if (AttackOrder == ESoccerAIOrder::AttackSupportShort) OrderIC43 = EReleaseOrderIC43::Short;
        else if (AttackOrder == ESoccerAIOrder::AttackRunIntoSpace) OrderIC43 = EReleaseOrderIC43::Run;
        else if (AttackOrder == ESoccerAIOrder::AttackWideSupport) OrderIC43 = EReleaseOrderIC43::Wide;
        const auto InEnvelopeIC42 = [&](const FVector& Location)
        {
            const FVector Delta = Location - BaseLocation;
            const FVector FieldDelta = Location - OwnGoalLocation;
            const float Depth = FVector::DotProduct(FieldDelta, AttackDirection);
            const float Lateral = FVector::DotProduct(FieldDelta, RightDirection);
            if (bAdaptiveIC43)
            {
                const FPointIC3 Anchor = PointIC3(AnchorIC43);
                return InsideAdaptiveReleaseIC43(PointIC3(Location) - Anchor, OrderIC43,
                    MinDepthIC42 / LengthScaleIC2, MaxDepthIC42 / LengthScaleIC2,
                    MinLateralIC42 / WidthScaleIC2, MaxLateralIC42 / WidthScaleIC2,
                    CollectiveSpaceReleaseExtraReachIC43, LaneSign, Anchor.Y) &&
                    Depth >= 120.0f && Depth <= FieldLength - 320.0f && FMath::Abs(Lateral) <= ScaledAttackShapeMaxLateralOffset;
            }
            return InsideReleaseEnvelopeIC42(FPointIC3(FVector::DotProduct(Delta, AttackDirection),
                FVector::DotProduct(Delta, RightDirection)), MinDepthIC42, MaxDepthIC42, MinLateralIC42, MaxLateralIC42) &&
                Depth >= 120.0f && Depth <= FieldLength - 320.0f && FMath::Abs(Lateral) <= ScaledAttackShapeMaxLateralOffset;
        };
        const FSpaceReleaseIC4& Release = StrongestIC42->Release;
        const FPointIC3 Move = Release.MateFuture - Release.Origin;
        const float MoveDistance = Move.Size();
        TArray<FPointIC3, TInlineAllocator<2>> SeedsIC42;
        if (!bAdaptiveIC43)
        {
            SeedsIC42.Add(Release.Origin);
            SeedsIC42.Add(Release.Origin - Move * (FMath::Min(ReleaseRadiusIC4 * 0.35f, MoveDistance) / FMath::Max(KINDA_SMALL_NUMBER, MoveDistance)));
        }
        else
        {
            // Rank ALL observed signals by usable seed, not raw confidence alone.
            // Only the two best distinct seeds proceed to navigation.
            struct FRankedSeedIC43 { FPointIC3 Point; float Rank = 0.0f; };
            TArray<FRankedSeedIC43, TInlineAllocator<12>> Ranked;
            for (const FReleaseSignalIC4& Signal : ReleaseSignalsIC4)
            {
                const FSpaceReleaseIC4& R = Signal.Release;
                const FPointIC3 Travel = R.MateFuture - R.Origin;
                const float TravelDistance = Travel.Size();
                // Include the useful edge of the vacated region, not just its
                // occupied centre. The third probe is on the approach side.
                const float EdgeIC43 = ReleaseRadiusIC4 * 0.72f;
                const FPointIC3 Approach = PointIC3(ReleasePlayerLocationIC43) - R.Origin;
                const FPointIC3 Seeds[] = {R.Origin, R.Origin - Travel *
                    (EdgeIC43 / FMath::Max(KINDA_SMALL_NUMBER, TravelDistance)),
                    R.Origin + Approach * (FMath::Min(EdgeIC43, Approach.Size()) / FMath::Max(KINDA_SMALL_NUMBER, Approach.Size()))};
                for (const FPointIC3& Seed : Seeds)
                {
                    if (StatsIC4) ++StatsIC4->ReleaseSeedProposalsIC43;
                    FVector WorldSeed = OwnGoalLocation + WorldDeltaIC42(Seed);
                    WorldSeed.Z = ReleasePlayerLocationIC43.Z;
                    if (bProjectOffsideIC32) WorldSeed = ClampAttackMoveOffsideIC32(WorldSeed, SafeProgressIC32, SafeOriginIC32, SafeDirectionIC32);
                    if (!InEnvelopeIC42(WorldSeed))
                    {
                        if (StatsIC4) ++StatsIC4->ReleaseSeedEnvelopeIC43;
                        continue;
                    }
                    FPointIC3 Point = PointIC3(WorldSeed);
                    if (bProjectOffsideIC32 && FMath::Abs(Point.X - SafeDepthIC3) <= 0.01f) Point.X = SafeDepthIC3;
                    const float Arrival = ArrivalQualityIC43(WorldSeed);
                    if (Arrival <= 0.0f)
                    {
                        if (StatsIC4) ++StatsIC4->ReleaseSeedArrivalIC43;
                        continue;
                    }
                    const float Range = PassRangeQualityIC3((Point - CarrierPointIC3).Size(), MinPassIC3, MaxPassIC3);
                    const float SeedQuality = IsSafePointIC3(Point) ? SpaceReleaseQualityIC43(R, Point, ReleaseRadiusIC4,
                        0.0f, 0.0f, Range, Arrival) : 0.0f;
                    if (SeedQuality <= 0.0f)
                    {
                        if (StatsIC4) ++StatsIC4->ReleaseSeedQualityIC43;
                        continue;
                    }
                    FRankedSeedIC43 Entry;
                    Entry.Point = Point;
                    // Cheap shortlisting before the two nav projections: include
                    // the original tactical score so that an occupied centre does
                    // not always beat a reachable edge. Full geometry/credit and
                    // the reference comparison are still done after projection.
                    Entry.Rank = ScoreAttackSpaceCandidate(SoccerAICharacter, WorldSeed, BaseLocation, AttackOrder, Actors) -
                        FuturePenaltyIC2(WorldSeed) + SpaceReleaseBonusIC4(SeedQuality, ReleaseReadingIC4, CollectiveSpaceReleaseMaxBonusIC4);
                    Ranked.Add(Entry);
                    if (StatsIC4) ++StatsIC4->ReleaseSeedRankedIC43;
                }
            }
            for (int32 Pick = 0; Pick < 2; ++Pick)
            {
                const FRankedSeedIC43* BestSeed = nullptr;
                for (const FRankedSeedIC43& Entry : Ranked)
                {
                    bool bDuplicate = false;
                    for (const FPointIC3& Previous : SeedsIC42)
                        if ((Entry.Point - Previous).Size() <= 30.0f) { bDuplicate = true; break; }
                    if (!bDuplicate && (!BestSeed || Entry.Rank > BestSeed->Rank)) BestSeed = &Entry;
                }
                if (!BestSeed) break;
                SeedsIC42.Add(BestSeed->Point);
            }
        }
        UNavigationSystemV1* NavIC42 = FNavigationSystem::GetCurrent<UNavigationSystemV1>(WorldIC2);
        for (const FPointIC3& Seed : SeedsIC42)
        {
            if (StatsIC4) ++StatsIC4->ReleaseExtraTriedIC42;
            FVector Raw = OwnGoalLocation + WorldDeltaIC42(Seed);
            Raw.Z = SoccerAICharacter->GetActorLocation().Z;
            if (!InEnvelopeIC42(Raw))
            {
                if (StatsIC4) ++StatsIC4->ReleaseExtraEnvelopeIC42;
                continue;
            }
            FNavLocation NavPointIC42;
            if (!NavIC42 || !NavIC42->ProjectPointToNavigation(Raw, NavPointIC42,
                FVector(NavigationProjectionExtent, NavigationProjectionExtent, NavigationProjectionExtent)))
            {
                if (StatsIC4) ++StatsIC4->ReleaseExtraNavIC42;
                continue;
            }
            Raw = NavPointIC42.Location;
            Raw.Z = SoccerAICharacter->GetActorLocation().Z;
            if (!InEnvelopeIC42(Raw))
            {
                if (StatsIC4) ++StatsIC4->ReleaseExtraEnvelopeIC42;
                continue;
            }
            FVector Effective = Raw;
            const bool bProjected = bProjectOffsideIC32 &&
                FVector::DotProduct(Raw - SafeOriginIC32, SafeDirectionIC32) > SafeProgressIC32;
            if (bProjected) Effective = ClampAttackMoveOffsideIC32(Raw, SafeProgressIC32, SafeOriginIC32, SafeDirectionIC32);
            if (bAdaptiveIC43 && !InEnvelopeIC42(Effective))
            {
                if (StatsIC4) ++StatsIC4->ReleaseExtraEnvelopeIC42;
                continue;
            }
            bool bDuplicate = false;
            for (const FReleaseChoiceIC4& Existing : ReleaseChoicesIC4)
            {
                if (FVector::Dist2D(Existing.EffectiveLocation, Effective) <= 1.0f)
                {
                    bDuplicate = true;
                    break;
                }
            }
            if (bDuplicate)
            {
                if (StatsIC4) ++StatsIC4->ReleaseExtraDuplicateIC42;
                continue;
            }
            FPointIC3 Point = PointIC3(Effective);
            if (bProjected && FMath::Abs(Point.X - SafeDepthIC3) <= 0.01f) Point.X = SafeDepthIC3;
            FTriangleChoiceIC3 Triangle = EvaluateCandidateRawIC31(Point);
            Triangle.EffectiveLocationIC32 = Effective;
            Triangle.bProjectedIC32 = bProjected;
            const float Score = ScoreAttackSpaceCandidate(SoccerAICharacter, Raw, BaseLocation, AttackOrder, Actors) - FuturePenaltyIC2(Raw);
            AddReleaseChoiceIC4(Raw, Score, Triangle, true);
            if (StatsIC4) ++StatsIC4->ReleaseExtraAcceptedIC42;
        }
        // Include all extra work, without counting AddReleaseChoice time twice.
        if (StatsIC4) ReleaseMsIC4 = BeforeExtraMsIC42 + (FPlatformTime::Seconds() - ExtraStartIC42) * 1000.0;
    }

    // IC3.2 logs describe the intermediate decision. IC4 logs only the extra
    // intervention relative to that winner; do not double-count equivalent
    // destinations that collapse onto the same offside-clamped point.
    if (ReleaseChoicesIC4.IsValidIndex(SelectedIndexIC4))
    {
        const double SelectStartIC4 = StatsIC4 ? FPlatformTime::Seconds() : 0.0;
        const FReleaseChoiceIC4& Reference = ReleaseChoicesIC4[SelectedIndexIC4];
        const FReleaseChoiceIC4* BestRelease = &Reference;
        const FReleaseChoiceIC4* BestAlternativeIC42 = nullptr;
        const FReleaseChoiceIC4* LegacyBestIC45 = nullptr;
        const auto LegacyTotalIC45 = [](const FReleaseChoiceIC4& Choice)
        {
            return Choice.BaseScore + Choice.Bonus + Choice.LegacyCreditIC45;
        };
        const auto TotalIC42 = [](const FReleaseChoiceIC4& Choice)
        {
            return Choice.BaseScore + Choice.Bonus + Choice.CreditIC42;
        };
        for (const FReleaseChoiceIC4& Choice : ReleaseChoicesIC4)
        {
            if (Choice.Quality <= Reference.Quality || !ReleaseSignalsIC4.IsValidIndex(Choice.SignalIndex) ||
                FVector::Dist2D(Reference.EffectiveLocation, Choice.EffectiveLocation) <= 1.0f) continue;
            if (!BestAlternativeIC42 || TotalIC42(Choice) > TotalIC42(*BestAlternativeIC42)) BestAlternativeIC42 = &Choice;
            if (TotalIC42(Choice) > TotalIC42(*BestRelease)) BestRelease = &Choice;
            if (bDynamicIC45 && StatsIC4 && (!LegacyBestIC45 || LegacyTotalIC45(Choice) > LegacyTotalIC45(*LegacyBestIC45))) LegacyBestIC45 = &Choice;
        }
        const float Gain = bFutureOccupancyIC42 ? TotalIC42(*BestRelease) - TotalIC42(Reference) :
            BestRelease->BaseScore + BestRelease->Bonus - Reference.BaseScore - Reference.Bonus;
        const bool bChanged = BestRelease != &Reference && Gain > FMath::Max(0.0f, CollectiveSpaceReleaseMinGainIC4);
        const float Shift = FVector::Dist2D(Reference.EffectiveLocation, BestRelease->EffectiveLocation);
        if (StatsIC4)
        {
            if (bDynamicIC45 && BestAlternativeIC42 && LegacyBestIC45)
            {
                const float LegacyGain = LegacyTotalIC45(*LegacyBestIC45) - LegacyTotalIC45(Reference);
                const bool bLegacyChanged = LegacyGain > FMath::Max(0.0f, CollectiveSpaceReleaseMinGainIC4);
                ++StatsIC4->DynamicComparedIC45;
                StatsIC4->DynamicLegacyGainIC45 += LegacyGain;
                StatsIC4->DynamicGainIC45 += TotalIC42(*BestAlternativeIC42) - TotalIC42(Reference);
                if (bChanged && !bLegacyChanged) ++StatsIC4->DynamicNewIC45;
                if (!bChanged && bLegacyChanged) ++StatsIC4->DynamicPreventedIC45;
                if (bChanged && bLegacyChanged && FVector::Dist2D(BestRelease->EffectiveLocation, LegacyBestIC45->EffectiveLocation) > 1.0f)
                    ++StatsIC4->DynamicDifferentIC45;
            }
            ReleaseMsIC4 += (FPlatformTime::Seconds() - SelectStartIC4) * 1000.0;
            if (!BestAlternativeIC42) ++StatsIC4->ReleaseNoBetterIC42;
            else
            {
                ++StatsIC4->ReleaseComparedIC42;
                StatsIC4->ReleaseBestGainIC42 += TotalIC42(*BestAlternativeIC42) - TotalIC42(Reference);
                StatsIC4->ReleaseBestBaseDeltaIC42 += BestAlternativeIC42->BaseScore - Reference.BaseScore;
                if (BestRelease == &Reference) ++StatsIC4->ReleaseOutscoredIC42;
            }
            if (BestRelease != &Reference && !bChanged) ++StatsIC4->ReleaseBelowGainIC4;
            if (bChanged)
            {
                ++StatsIC4->ReleaseChangedIC4;
                if (BestRelease->bExtraIC42) ++StatsIC4->ReleaseExtraChangedIC42;
                StatsIC4->ReleaseSumGainIC4 += Gain;
                StatsIC4->ReleaseSumShiftIC4 += Shift;
                StatsIC4->ReleaseSumQualityIC4 += BestRelease->Quality;
                if (bAdaptiveIC43) StatsIC4->ReleaseSelectedArrivalIC43 += ArrivalSecondsIC43(BestRelease->EffectiveLocation);
                const FReleaseSignalIC4& Signal = ReleaseSignalsIC4[BestRelease->SignalIndex];
                if (bDynamicIC45)
                {
                    UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] DYNAMIC_RELEASE time=%.2f team=%d player=%s refRelief=%.2f refRisk=%.2f altRelief=%.2f altRisk=%.2f refLegacy=%.2f altLegacy=%.2f"),
                        NowIC2, static_cast<int32>(Team), *SoccerAICharacter->GetName(), Reference.DynamicIC45.Relief, Reference.DynamicIC45.Risk,
                        BestRelease->DynamicIC45.Relief, BestRelease->DynamicIC45.Risk, Reference.LegacyCreditIC45, BestRelease->LegacyCreditIC45);
                }
                UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] RELEASE time=%.2f team=%d player=%s carrier=%s mate=%s rival=%s order=%d reading=%.2f confidence=%.3f oldQuality=%.3f quality=%.3f oldBonus=%.1f bonus=%.1f gain=%.1f shift=%.1f oldCredit=%.1f credit=%.1f baseDelta=%.1f extra=%d"),
                    NowIC2, static_cast<int32>(Team), *SoccerAICharacter->GetName(), *GetNameSafe(CarrierIC3),
                    *GetNameSafe(Signal.Mate), *GetNameSafe(Signal.Rival), static_cast<int32>(AttackOrder),
                    ReleaseReadingIC4, Signal.Release.Confidence, Reference.Quality, BestRelease->Quality,
                    Reference.Bonus, BestRelease->Bonus, Gain, Shift, Reference.CreditIC42, BestRelease->CreditIC42,
                    BestRelease->BaseScore - Reference.BaseScore, BestRelease->bExtraIC42 ? 1 : 0);
            }
        }
        if (bChanged) SelectedLocationIC3 = BestRelease->RawLocation;
        // IC4.4: observational comparison AFTER the actual decision. Neither
        // score nor location computed here is passed back to the selector.
        if (StatsIC4 && bLogCollectiveCausalIC44 && BestAlternativeIC42)
        {
            const double DiagStartIC44 = FPlatformTime::Seconds();
            const FReleaseChoiceIC4& AlternativeIC44 = *BestAlternativeIC42;
            struct FObservedScoreIC44
            {
                FAttackSpaceBreakdownIC44 Raw, Effective;
                float RawSpacing = 0.0f, EffectiveSpacing = 0.0f;
                float RawBase = 0.0f, EffectiveBase = 0.0f;
                float RawCredit = 0.0f, EffectiveCredit = 0.0f;
                bool bRawOpen = false, bEffectiveOpen = false;
            };
            const auto ObserveIC44 = [&](const FReleaseChoiceIC4& Choice)
            {
                FObservedScoreIC44 Observed;
                Observed.RawSpacing = FuturePenaltyIC2(Choice.RawLocation);
                Observed.EffectiveSpacing = FuturePenaltyIC2(Choice.EffectiveLocation);
                Observed.RawBase = ScoreAttackSpaceCandidate(SoccerAICharacter, Choice.RawLocation, BaseLocation, AttackOrder, Actors, &Observed.Raw)
                    - Observed.RawSpacing + Choice.TriangleBonusIC44;
                Observed.EffectiveBase = ScoreAttackSpaceCandidate(SoccerAICharacter, Choice.EffectiveLocation, BaseLocation, AttackOrder, Actors, &Observed.Effective)
                    - Observed.EffectiveSpacing + Choice.TriangleBonusIC44;
                if (ReleaseSignalsIC4.IsValidIndex(Choice.SignalIndex))
                {
                    const FReleaseSignalIC4& Signal = ReleaseSignalsIC4[Choice.SignalIndex];
                    const FVector Future = Signal.Rival->GetActorLocation() + WorldDeltaIC42(Signal.Release.RivalFuture - Signal.Release.RivalCurrent);
                    const float Confidence = UnitIC3(Signal.Release.Confidence) * (0.25f + 0.75f * UnitIC3(ReleaseReadingIC4)) * (bAdaptiveIC43 ? ArrivalQualityIC43(Choice.EffectiveLocation) : 1.0f);
                    Observed.bRawOpen = Observed.Raw.bBlocked && !IsOpponentBlockingLaneToLocation(SoccerAICharacter, Choice.RawLocation, AttackSpaceLaneBlockHalfWidth, Actors, Signal.Rival, &Future);
                    Observed.bEffectiveOpen = Observed.Effective.bBlocked && !IsOpponentBlockingLaneToLocation(SoccerAICharacter, Choice.EffectiveLocation, AttackSpaceLaneBlockHalfWidth, Actors, Signal.Rival, &Future);
                    if (Observed.bRawOpen) Observed.RawCredit = 0.5f * FMath::Max(0.0f, Observed.Raw.Lane) * Confidence;
                    if (Observed.bEffectiveOpen) Observed.EffectiveCredit = 0.5f * FMath::Max(0.0f, Observed.Effective.Lane) * Confidence;
                }
                return Observed;
            };
            const FObservedScoreIC44 Ref = ObserveIC44(Reference);
            const FObservedScoreIC44 Alt = ObserveIC44(AlternativeIC44);
            const float Actual = TotalIC42(AlternativeIC44) - TotalIC42(Reference);
            const float Effective = Actual + (Alt.EffectiveBase - Alt.RawBase) - (Ref.EffectiveBase - Ref.RawBase);
            const float RawFuture = Actual + Alt.RawCredit - Ref.RawCredit;
            const float EffectiveFuture = Effective + Alt.EffectiveCredit - Ref.EffectiveCredit;
            const float Threshold = FMath::Max(0.0f, CollectiveSpaceReleaseMinGainIC4);
            ++StatsIC4->CausalCountIC44;
            if (FMath::Abs(Alt.RawBase - AlternativeIC44.BaseScore) > 0.05f || FMath::Abs(Ref.RawBase - Reference.BaseScore) > 0.05f) ++StatsIC4->CausalMismatchIC44;
            StatsIC4->CausalAnchorIC44 += Ref.Raw.Anchor - Alt.Raw.Anchor;
            StatsIC4->CausalMatesIC44 += Ref.Raw.Mates - Alt.Raw.Mates;
            StatsIC4->CausalRivalsIC44 += Ref.Raw.Rivals - Alt.Raw.Rivals;
            StatsIC4->CausalLaneIC44 += Ref.Raw.Lane - Alt.Raw.Lane;
            StatsIC4->CausalRoleIC44 += Alt.Raw.Role - Ref.Raw.Role;
            StatsIC4->CausalSpacingIC44 += Ref.RawSpacing - Alt.RawSpacing;
            StatsIC4->CausalTriangleIC44 += AlternativeIC44.TriangleBonusIC44 - Reference.TriangleBonusIC44;
            StatsIC4->CausalActualIC44 += Actual;
            StatsIC4->CausalEffectiveIC44 += Effective;
            StatsIC4->CausalRawFutureIC44 += RawFuture;
            StatsIC4->CausalEffectiveFutureIC44 += EffectiveFuture;
            if (Alt.Raw.Lane > Ref.Raw.Lane) ++StatsIC4->CausalLaneLossIC44;
            if (Alt.bRawOpen) ++StatsIC4->CausalRawOpenIC44;
            if (Alt.bEffectiveOpen) ++StatsIC4->CausalEffectiveOpenIC44;
            if (!bChanged && RawFuture > Threshold) ++StatsIC4->CausalRawNewIC44;
            if (!bChanged && Effective > Threshold) ++StatsIC4->CausalEffectiveNewIC44;
            if (!bChanged && EffectiveFuture > Threshold) ++StatsIC4->CausalFutureNewIC44;
            if (StatsIC4->CausalSamplesIC44 < FMath::Clamp(CollectiveCausalMaxSamplesPerPlayerIC44, 0, 40) &&
                (NowIC2 < StatsIC4->CausalLastSampleIC44 || NowIC2 - StatsIC4->CausalLastSampleIC44 >= 0.75f))
            {
                StatsIC4->CausalLastSampleIC44 = NowIC2;
                const int32 SampleIC44 = ++StatsIC4->CausalSamplesIC44;
                UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] CASE player=%s id=%d time=%.3f team=%d order=%d changed=%d carrier=%s"), *SoccerAICharacter->GetName(), SampleIC44, NowIC2, static_cast<int32>(Team), static_cast<int32>(AttackOrder), bChanged ? 1 : 0, *GetNameSafe(CarrierIC3));
                UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] CONTEXT player=%s id=%d reading=%.4f safe=%d depth=%.2f scaleX=%.4f scaleY=%.4f"), *SoccerAICharacter->GetName(), SampleIC44, ReleaseReadingIC4, bLimitOffsideIC3 ? 1 : 0, SafeDepthIC3, LengthScaleIC2, WidthScaleIC2);
                UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] PARAM player=%s id=%d mateR=%.2f mateW=%.3f rivalR=%.2f rivalW=%.3f laneW=%.2f laneP=%.2f anchorW=%.3f"), *SoccerAICharacter->GetName(), SampleIC44, AttackSpaceTeammateAvoidRadius, AttackSpaceTeammatePenaltyWeight, AttackSpaceOpponentAvoidRadius, AttackSpaceOpponentPenaltyWeight, AttackSpaceLaneBlockHalfWidth, AttackSpaceBlockedLanePenalty, AttackSpaceBaseLocationPenaltyWeight);
                const auto LogPointIC44 = [&](const TCHAR* Label, const FVector& P)
                {
                    UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] POINT player=%s id=%d type=%s x=%.3f y=%.3f z=%.3f"), *SoccerAICharacter->GetName(), SampleIC44, Label, P.X, P.Y, P.Z);
                };
                LogPointIC44(TEXT("anchor"), BaseLocation);
                LogPointIC44(TEXT("ownGoal"), OwnGoalLocation);
                LogPointIC44(TEXT("attackDirection"), AttackDirection);
                LogPointIC44(TEXT("rightDirection"), RightDirection);
                LogPointIC44(TEXT("laneStart"), GetAttackReferenceLocation(Team));
                LogPointIC44(TEXT("self"), ReleasePlayerLocationIC43);
                LogPointIC44(TEXT("selfVelocity"), ReleasePlayerVelocityIC43);
                UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] MOTION player=%s id=%d speed=%.2f accel=%.2f horizon=%.3f window=%.3f"), *SoccerAICharacter->GetName(), SampleIC44, ReleaseMovementIC43 ? ReleaseMovementIC43->GetMaxSpeed() : 0.0f, ReleaseMovementIC43 ? ReleaseMovementIC43->MaxAcceleration : 0.0f, CollectiveSpaceReleaseHorizonIC4, CollectiveSpaceReleaseArrivalWindowIC43);
                const auto LogChoiceIC44 = [&](const TCHAR* Label, const FReleaseChoiceIC4& Choice, const FObservedScoreIC44& Obs)
                {
                    UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] TARGET player=%s id=%d type=%s raw=(%.2f,%.2f,%.2f) effective=(%.2f,%.2f,%.2f)"), *SoccerAICharacter->GetName(), SampleIC44, Label, Choice.RawLocation.X, Choice.RawLocation.Y, Choice.RawLocation.Z, Choice.EffectiveLocation.X, Choice.EffectiveLocation.Y, Choice.EffectiveLocation.Z);
                    UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] TERMS player=%s id=%d type=%s anchor=%.3f mates=%.3f rivals=%.3f lane=%.3f role=%.3f spacing=%.3f tri=%.3f"), *SoccerAICharacter->GetName(), SampleIC44, Label, Obs.Raw.Anchor, Obs.Raw.Mates, Obs.Raw.Rivals, Obs.Raw.Lane, Obs.Raw.Role, Obs.RawSpacing, Choice.TriangleBonusIC44);
                    UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] VALUE player=%s id=%d type=%s base=%.3f effBase=%.3f quality=%.5f bonus=%.3f credit=%.3f rawLaneCredit=%.3f effLaneCredit=%.3f"), *SoccerAICharacter->GetName(), SampleIC44, Label, Choice.BaseScore, Obs.EffectiveBase, Choice.Quality, Choice.Bonus, Choice.CreditIC42, Obs.RawCredit, Obs.EffectiveCredit);
                    if (bDynamicIC45)
                    {
                        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] OCCUPANCY player=%s id=%d type=%s relief=%.3f risk=%.3f net=%.3f legacy=%.3f"),
                            *SoccerAICharacter->GetName(), SampleIC44, Label, Choice.DynamicIC45.Relief, Choice.DynamicIC45.Risk, Choice.CreditIC42, Choice.LegacyCreditIC45);
                    }
                    UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] EFFTERMS player=%s id=%d type=%s anchor=%.3f mates=%.3f rivals=%.3f lane=%.3f role=%.3f spacing=%.3f"), *SoccerAICharacter->GetName(), SampleIC44, Label, Obs.Effective.Anchor, Obs.Effective.Mates, Obs.Effective.Rivals, Obs.Effective.Lane, Obs.Effective.Role, Obs.EffectiveSpacing);
                    if (ReleaseSignalsIC4.IsValidIndex(Choice.SignalIndex))
                    {
                        const FReleaseSignalIC4& S = ReleaseSignalsIC4[Choice.SignalIndex];
                        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] SIGNAL player=%s id=%d type=%s mate=%s rival=%s confidence=%.5f arrival=%.3f"), *SoccerAICharacter->GetName(), SampleIC44, Label, *GetNameSafe(S.Mate), *GetNameSafe(S.Rival), S.Release.Confidence, ArrivalSecondsIC43(Choice.EffectiveLocation));
                        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] FUTURE player=%s id=%d type=%s mate=(%.2f,%.2f) rival=(%.2f,%.2f)"), *SoccerAICharacter->GetName(), SampleIC44, Label, S.Release.MateFuture.X, S.Release.MateFuture.Y, S.Release.RivalFuture.X, S.Release.RivalFuture.Y);
                    }
                };
                LogChoiceIC44(TEXT("ref"), Reference, Ref);
                LogChoiceIC44(TEXT("alt"), AlternativeIC44, Alt);
                for (const ASoccerCharacterBase* ActorIC44 : Actors)
                {
                    if (!IsValid(ActorIC44)) continue;
                    const FVector P = ActorIC44->GetActorLocation(), V = ActorIC44->GetVelocity();
                    UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] ACTOR player=%s id=%d name=%s team=%d p=(%.2f,%.2f,%.2f) v=(%.2f,%.2f,%.2f)"), *SoccerAICharacter->GetName(), SampleIC44, *GetNameSafe(ActorIC44), static_cast<int32>(ActorIC44->GetTeam()), P.X, P.Y, P.Z, V.X, V.Y, V.Z);
                }
                for (const FReleaseActorIC4& A : ReleaseActorsIC4)
                {
                    if (A.bHasTarget)
                        UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] INTENT player=%s id=%d name=%s target=(%.2f,%.2f)"), *SoccerAICharacter->GetName(), SampleIC44, *GetNameSafe(A.Player), A.Target.X, A.Target.Y);
                }
                UE_LOG(LogTemp, Log, TEXT("[CollectiveAI4.5] RESULT player=%s id=%d actual=%.3f effective=%.3f rawFuture=%.3f effectiveFuture=%.3f threshold=%.3f"), *SoccerAICharacter->GetName(), SampleIC44, Actual, Effective, RawFuture, EffectiveFuture, Threshold);
            }
            const double DiagMsIC44 = (FPlatformTime::Seconds() - DiagStartIC44) * 1000.0;
            StatsIC4->CausalMsIC44 += DiagMsIC44;
            StatsIC4->CausalMaxMsIC44 = FMath::Max(StatsIC4->CausalMaxMsIC44, DiagMsIC44);
        }

    }
    if (bUseReleaseIC4 && StatsIC4)
    {
        StatsIC4->ReleaseSumMsIC4 += ReleaseMsIC4;
        StatsIC4->ReleaseMaxMsIC4 = FMath::Max(StatsIC4->ReleaseMaxMsIC4, ReleaseMsIC4);
    }
    return SelectedLocationIC3;
}

int32 ASoccerMatchManager::CountOpponentsAroundLocation(
	ESoccerTeam Team,
	const FVector& Location,
	float Radius
) const
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return 0;
	}

	int32 Count = 0;

	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		const ASoccerCharacterBase* Character = *It;

		if (!IsValid(Character))
		{
			continue;
		}

		if (Character->GetTeam() == Team)
		{
			continue;
		}

		const float Distance =
			FVector::Dist2D(
				Character->GetActorLocation(),
				Location
			);

		if (Distance <= Radius)
		{
			Count++;
		}
	}

	return Count;
}

int32 ASoccerMatchManager::CountTeammatesAroundLocation(
	ESoccerTeam Team,
	const FVector& Location,
	float Radius,
	const ASoccerCharacterBase* IgnoreA,
	const ASoccerCharacterBase* IgnoreB
) const
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return 0;
	}

	int32 Count = 0;

	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		const ASoccerCharacterBase* Character = *It;

		if (!IsValid(Character))
		{
			continue;
		}

		if (Character == IgnoreA || Character == IgnoreB)
		{
			continue;
		}

		if (Character->GetTeam() != Team)
		{
			continue;
		}

		const float Distance =
			FVector::Dist2D(
				Character->GetActorLocation(),
				Location
			);

		if (Distance <= Radius)
		{
			Count++;
		}
	}

	return Count;
}

bool ASoccerMatchManager::IsOpponentBlockingLaneBetweenLocations(
	ESoccerTeam Team,
	const FVector& StartLocation,
	const FVector& TargetLocation,
	float LaneHalfWidth
) const
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	FVector ToTarget =
		TargetLocation - StartLocation;

	ToTarget.Z = 0.0f;

	const float SegmentLength =
		ToTarget.Size();

	if (SegmentLength <= 1.0f)
	{
		return false;
	}

	const FVector SegmentDirection =
		ToTarget / SegmentLength;

	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		const ASoccerCharacterBase* Opponent = *It;

		if (!IsValid(Opponent))
		{
			continue;
		}

		if (Opponent->GetTeam() == Team)
		{
			continue;
		}

		FVector ToOpponent =
			Opponent->GetActorLocation() - StartLocation;

		ToOpponent.Z = 0.0f;

		const float AlongSegment =
			FVector::DotProduct(
				ToOpponent,
				SegmentDirection
			);

		if (AlongSegment <= 0.0f || AlongSegment >= SegmentLength)
		{
			continue;
		}

		const FVector ClosestPoint =
			StartLocation + SegmentDirection * AlongSegment;

		const float DistanceToLane =
			FVector::Dist2D(
				Opponent->GetActorLocation(),
				ClosestPoint
			);

		if (DistanceToLane <= LaneHalfWidth)
		{
			return true;
		}
	}

	return false;
}

bool ASoccerMatchManager::BuildAttackPassTargetLocation(
	const ASoccerAICharacter* BallCarrier,
	const ASoccerCharacterBase* Receiver,
	ESoccerAIOrder ReceiverOrder,
	ESoccerAttackPassType PassType,
	FVector& OutTargetLocation,
	bool bCheckForwardArrival
) const
{
	OutTargetLocation = FVector::ZeroVector;

	if (!IsValid(BallCarrier) || !IsValid(Receiver))
	{
		return false;
	}

	const ESoccerTeam Team =
		BallCarrier->GetTeam();

	FVector TargetLocation =
		Receiver->GetActorLocation();

	const FVector OwnGoalLocation =
		GetOwnGoalReferenceLocation(Team);

	const FVector OpponentGoalLocation =
		GetOpponentGoalReferenceLocation(Team);

	FVector AttackDirection =
		OpponentGoalLocation - OwnGoalLocation;

	AttackDirection.Z = 0.0f;

	if (!AttackDirection.IsNearlyZero())
	{
		AttackDirection =
			AttackDirection.GetSafeNormal();
	}

	const float CarrierDepthAlpha =
		GetAttackDepthAlphaForLocation(
			BallCarrier->GetActorLocation(),
			Team
		);

	const float ReceiverDepthAlpha =
		GetAttackDepthAlphaForLocation(
			Receiver->GetActorLocation(),
			Team
		);

	FVector ReceiverVelocity = Receiver->GetVelocity();
	ReceiverVelocity.Z = 0.0f;

	const float ReceiverSpeed = ReceiverVelocity.Size2D();
	const float ForwardRunDot = ReceiverSpeed > KINDA_SMALL_NUMBER
		? FVector::DotProduct(ReceiverVelocity / ReceiverSpeed, AttackDirection)
		: 0.0f;

	const bool bReceiverHasForwardOrder =
		ReceiverOrder == ESoccerAIOrder::AttackRunIntoSpace ||
		ReceiverOrder == ESoccerAIOrder::AttackWideSupport;

	if (PassType == ESoccerAttackPassType::ForwardSpace)
	{
		const bool bMovingForward =
			ReceiverSpeed >= FMath::Max(0.0f, AttackPassForwardRunMinSpeed) &&
			ForwardRunDot >= AttackPassForwardRunMinDot;

		const bool bReceiverIsAhead =
			ReceiverDepthAlpha > CarrierDepthAlpha + 0.02f;

		if (
			!bEnableAttackForwardSpacePass ||
			AttackDirection.IsNearlyZero() ||
			(!bMovingForward && !(bReceiverHasForwardOrder && bReceiverIsAhead))
		)
		{
			return false;
		}

		FVector LeadOffset = ReceiverVelocity * FMath::Max(0.0f, AttackPassForwardLeadTime);
		float ForwardLead = FVector::DotProduct(LeadOffset, AttackDirection);
		ForwardLead = FMath::Clamp(
			FMath::Max(ForwardLead, AttackPassForwardMinLeadDistance),
			0.0f,
			FMath::Max(AttackPassForwardMinLeadDistance, AttackPassForwardMaxLeadDistance)
		);

		const FVector LateralLead = LeadOffset - AttackDirection * FVector::DotProduct(LeadOffset, AttackDirection);
		TargetLocation = Receiver->GetActorLocation() + AttackDirection * ForwardLead + LateralLead;
	}
	else if (PassType == ESoccerAttackPassType::RetentionSpace)
	{
		if (
			AttackDirection.IsNearlyZero() ||
			ReceiverDepthAlpha > CarrierDepthAlpha + AttackPassRetentionMaxDepthAdvantage
		)
		{
			return false;
		}

		TargetLocation = Receiver->GetActorLocation()
			- AttackDirection * FMath::Max(0.0f, AttackPassRetentionLeadDistance);
	}
	else
	{
		FVector LeadOffset = ReceiverVelocity * FMath::Max(0.0f, AttackPassToFeetLeadTime);
		const float MaxLead = FMath::Max(0.0f, AttackPassToFeetMaxLeadDistance);
		if (MaxLead > 0.0f && LeadOffset.Size2D() > MaxLead)
		{
			LeadOffset = LeadOffset.GetSafeNormal2D() * MaxLead;
		}
		TargetLocation += LeadOffset;
	}

	const float FieldInset = FMath::Max(0.0f, AttackPassTargetFieldInset);
	if (IsValid(SoccerField))
	{
		TargetLocation = SoccerField->ClampWorldLocationInsidePitch(TargetLocation, FieldInset);
	}
	else
	{
		TargetLocation = SoccerFieldDimensions::ClampLocationInsidePitch(TargetLocation, FieldInset);
	}

	TargetLocation.Z =
		IsValid(SoccerBall)
		? SoccerBall->GetActorLocation().Z
		: BallCarrier->GetActorLocation().Z;

	if (bCheckForwardArrival && PassType == ESoccerAttackPassType::ForwardSpace)
	{
		const float ReceiverArrival = Receiver->EstimateArrivalTimeToLocation(TargetLocation);
		const float OpponentArrival = GetEarliestOpponentArrivalTimeToLocation(Team, TargetLocation);
		if (
			FMath::IsFinite(OpponentArrival) &&
			OpponentArrival - ReceiverArrival < AttackPassForwardMinArrivalMargin
		)
		{
			return false;
		}
	}

	OutTargetLocation = TargetLocation;
	return true;
}

float ASoccerMatchManager::GetEarliestOpponentArrivalTimeToLocation(
	ESoccerTeam Team,
	const FVector& TargetLocation
) const
{
	float EarliestArrival = TNumericLimits<float>::Max();
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return EarliestArrival;
	}

	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		const ASoccerCharacterBase* Candidate = *It;
		if (!IsValid(Candidate) || Candidate->GetTeam() == Team)
		{
			continue;
		}

		EarliestArrival = FMath::Min(
			EarliestArrival,
			Candidate->EstimateArrivalTimeToLocation(TargetLocation)
		);
	}

	return EarliestArrival;
}

float ASoccerMatchManager::ScoreAttackPassOption(
	const ASoccerAICharacter* BallCarrier,
	const ASoccerCharacterBase* Receiver,
	const FVector& PassTargetLocation,
	ESoccerAttackPassType PassType, bool* OutLaneBlocked
) const
{
	if (OutLaneBlocked) *OutLaneBlocked = false;
	if (!IsValid(BallCarrier) || !IsValid(Receiver))
	{
		return -TNumericLimits<float>::Max();
	}

	if (!CanCharacterBePassReceiverNow(BallCarrier, Receiver))
	{
		return -TNumericLimits<float>::Max();
	}

	if (BallCarrier == Receiver)
	{
		return -TNumericLimits<float>::Max();
	}

	const ESoccerTeam Team =
		BallCarrier->GetTeam();

	if (Receiver->GetTeam() != Team)
	{
		return -TNumericLimits<float>::Max();
	}

	const FVector CarrierLocation =
		BallCarrier->GetActorLocation();

	const float PassDistance =
		FVector::Dist2D(
			CarrierLocation,
			PassTargetLocation
		);

	if (
		PassDistance < AttackDecisionMinPassDistance ||
		PassDistance > AttackDecisionMaxPassDistance
		)
	{
		return -TNumericLimits<float>::Max();
	}

	float Score = 500.0f;

	const float CarrierDepthAlpha =
		GetAttackDepthAlphaForLocation(
			CarrierLocation,
			Team
		);

	const float TargetDepthAlpha =
		GetAttackDepthAlphaForLocation(
			PassTargetLocation,
			Team
		);

	const float ProgressAlpha =
		TargetDepthAlpha - CarrierDepthAlpha;

	// Progresar suma, pero tampoco obligamos siempre a pasar hacia adelante.
	Score += ProgressAlpha * 900.0f;

	if (PassType == ESoccerAttackPassType::ForwardSpace)
	{
		Score += 260.0f;
	}
	else if (PassType == ESoccerAttackPassType::RetentionSpace)
	{
		Score += AttackPassRetentionSafetyBonus;
	}

	const ESoccerPlayerRole ReceiverRole =
		Receiver->GetPlayerRole();

	if (ReceiverRole == ESoccerPlayerRole::Forward)
	{
		Score += 220.0f;
	}
	else if (ReceiverRole == ESoccerPlayerRole::Midfielder)
	{
		Score += 130.0f;
	}
	else if (ReceiverRole == ESoccerPlayerRole::Defender)
	{
		Score += 30.0f;
	}

	const int32 OpponentsNearTarget =
		CountOpponentsAroundLocation(
			Team,
			PassTargetLocation,
			AttackDecisionPassTargetOpponentRadius
		);

	Score -= OpponentsNearTarget * 260.0f;

	if (
		PassType == ESoccerAttackPassType::ToFeet &&
		CountOpponentsAroundLocation(
			Team,
			Receiver->GetActorLocation(),
			FMath::Max(0.0f, AttackPassToFeetCriticalOpponentRadius)
		) > 0
	)
	{
		Score -= FMath::Max(0.0f, AttackPassToFeetCriticalPressurePenalty);
	}

	const int32 TeammatesNearTarget =
		CountTeammatesAroundLocation(
			Team,
			PassTargetLocation,
			AttackDecisionPassTargetTeammateRadius,
			BallCarrier,
			Receiver
		);

	Score -= TeammatesNearTarget * 130.0f;

	const bool bLaneBlocked =
		IsOpponentBlockingLaneBetweenLocations(
			Team,
			CarrierLocation,
			PassTargetLocation,
			AttackDecisionPassLaneHalfWidth
		);

	if (OutLaneBlocked) *OutLaneBlocked = bLaneBlocked;
	if (bLaneBlocked)
	{
		Score -= 520.0f;
	}

	// Pase hacia atrás seguro: útil cuando el portador debe conservar.
	const bool bCarrierShouldBeConservative =
		ShouldBallCarrierPreferConservativeAction(BallCarrier);

	if (bCarrierShouldBeConservative && ProgressAlpha < 0.02f)
	{
		Score += 180.0f;
	}

	// Defensor/mediocampista con equipo roto: mejor pase que autopase.
	if (bCarrierShouldBeConservative && ReceiverRole != ESoccerPlayerRole::Forward)
	{
		Score += 90.0f;
	}

	// Si el target está muy alto y lleno, bajamos riesgo.
	if (TargetDepthAlpha > 0.82f && OpponentsNearTarget >= 2)
	{
		Score -= 260.0f;
	}

	if (ShouldApplyCollectiveTacticsToOpenPlay(Team))
	{
		const FSoccerTeamTacticalPlan& TacticalPlan =
			GetTacticalPlanForTeamInternal(Team);

		const float StyleStrength =
			FMath::Max(0.0f, CollectivePassStyleScoreStrength);

		const float TransitionStrength =
			FMath::Max(0.0f, CollectiveTransitionPassScoreStrength);

		const float PassDistanceAlpha = FMath::Clamp(
			(PassDistance - AttackDecisionMinPassDistance) /
			FMath::Max(
				AttackDecisionMaxPassDistance - AttackDecisionMinPassDistance,
				1.0f
			),
			0.0f,
			1.0f
		);

		if (TacticalPlan.BuildUpStyle == ESoccerBuildUpStyle::ShortPossession)
		{
			Score += (1.0f - PassDistanceAlpha) * StyleStrength;

			if (ProgressAlpha <= 0.15f)
			{
				Score += StyleStrength * 0.45f;
			}

			if (PassType == ESoccerAttackPassType::ForwardSpace)
			{
				Score -= StyleStrength * 0.55f;
			}
		}
		else if (TacticalPlan.BuildUpStyle == ESoccerBuildUpStyle::Direct)
		{
			Score += FMath::Max(0.0f, ProgressAlpha) * StyleStrength * 2.8f;
			Score += PassDistanceAlpha * StyleStrength * 0.55f;

			if (PassType == ESoccerAttackPassType::ForwardSpace)
			{
				Score += StyleStrength;
			}
		}

		if (TacticalPlan.AttackingTempo == ESoccerAttackingTempo::Patient)
		{
			if (!bLaneBlocked && ProgressAlpha <= 0.18f)
			{
				Score += StyleStrength * 0.55f;
			}
		}
		else if (TacticalPlan.AttackingTempo == ESoccerAttackingTempo::Fast)
		{
			Score += FMath::Max(0.0f, ProgressAlpha) * StyleStrength * 1.8f;

			if (PassType == ESoccerAttackPassType::ForwardSpace)
			{
				Score += StyleStrength * 0.55f;
			}
		}

		const float TargetLateralOffset =
			GetFieldLateralOffsetForTeam(PassTargetLocation, Team);

		const float AbsoluteLateralAlpha = FMath::Clamp(
			FMath::Abs(TargetLateralOffset) /
			FMath::Max(SoccerFieldDimensions::HalfPitchWidthCm, 1.0f),
			0.0f,
			1.0f
		);

		if (TacticalPlan.AttackChannel == ESoccerAttackChannel::Left)
		{
			Score += TargetLateralOffset < -180.0f
				? StyleStrength * 0.90f
				: -StyleStrength * 0.45f;
		}
		else if (TacticalPlan.AttackChannel == ESoccerAttackChannel::Right)
		{
			Score += TargetLateralOffset > 180.0f
				? StyleStrength * 0.90f
				: -StyleStrength * 0.45f;
		}
		else if (TacticalPlan.AttackChannel == ESoccerAttackChannel::Center)
		{
			Score += (1.0f - AbsoluteLateralAlpha) * StyleStrength * 0.70f;
			Score -= AbsoluteLateralAlpha * StyleStrength * 0.35f;
		}

		if (TacticalPlan.AttackingWidth == ESoccerAttackingWidth::Narrow)
		{
			Score += (1.0f - AbsoluteLateralAlpha) * StyleStrength * 0.35f;
		}
		else if (TacticalPlan.AttackingWidth == ESoccerAttackingWidth::Wide)
		{
			Score += AbsoluteLateralAlpha * StyleStrength * 0.35f;
		}

		if (IsCollectiveAttackingTransitionActiveForTeam(Team))
		{
			if (TacticalPlan.AttackingTransition == ESoccerAttackingTransition::RetainPossession)
			{
				if (ProgressAlpha <= 0.12f && !bLaneBlocked)
				{
					Score += TransitionStrength;
				}

				if (PassType == ESoccerAttackPassType::ForwardSpace)
				{
					Score -= TransitionStrength * 0.55f;
				}
			}
			else if (TacticalPlan.AttackingTransition == ESoccerAttackingTransition::CounterAttack)
			{
				Score += FMath::Max(0.0f, ProgressAlpha) * TransitionStrength * 2.8f;

				if (PassType == ESoccerAttackPassType::ForwardSpace)
				{
					Score += TransitionStrength;
				}
			}
		}
	}

	return Score;
}

float ASoccerMatchManager::ScoreRestartPassReceiverCandidate(
	ESoccerTeam RestartTeam,
	const ASoccerAICharacter* TakerAI,
	const ASoccerCharacterBase* Receiver,
	const FVector& TargetLocation,
	bool bAerialPass
) const
{
	if (
		!IsValid(TakerAI) ||
		!IsValid(Receiver) ||
		Receiver == TakerAI ||
		Receiver->GetTeam() != RestartTeam ||
		Receiver->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
		!CanCharacterBePassReceiverNow(TakerAI, Receiver)
	)
	{
		return -TNumericLimits<float>::Max();
	}

	const FVector PassStartLocation = IsValid(SoccerBall)
		? SoccerBall->GetActorLocation()
		: TakerAI->GetActorLocation();

	const float PassDistance = FVector::Dist2D(
		PassStartLocation,
		TargetLocation
	);

	const float MinimumDistance =
		FMath::Max(0.0f, RestartReceiverMinimumPassDistance);
	const float MaximumDistance =
		FMath::Max(MinimumDistance + 1.0f, RestartReceiverMaximumPassDistance);

	if (PassDistance < MinimumDistance || PassDistance > MaximumDistance)
	{
		return -TNumericLimits<float>::Max();
	}

	const int32 CriticalOpponents = CountOpponentsAroundLocation(
		RestartTeam,
		TargetLocation,
		FMath::Max(0.0f, RestartReceiverCriticalOpponentRadius)
	);

	if (CriticalOpponents > 0)
	{
		return -TNumericLimits<float>::Max();
	}

	const int32 OpponentsNearReceiver = CountOpponentsAroundLocation(
		RestartTeam,
		TargetLocation,
		FMath::Max(0.0f, RestartReceiverOpponentPressureRadius)
	);

	const float LaneHalfWidth = bAerialPass
		? RestartReceiverAerialLaneHalfWidth
		: RestartReceiverGroundLaneHalfWidth;

	const bool bLaneBlocked = IsOpponentBlockingLaneBetweenLocations(
		RestartTeam,
		PassStartLocation,
		TargetLocation,
		FMath::Max(0.0f, LaneHalfWidth)
	);

	// A clearly occupied ground lane is not an acceptable autonomous restart
	// pass. Aerial restarts can clear a narrow blocker, but still pay a penalty.
	if (bLaneBlocked && !bAerialPass)
	{
		return -TNumericLimits<float>::Max();
	}

	const float DistanceAlpha = FMath::Clamp(
		(PassDistance - MinimumDistance) /
		FMath::Max(1.0f, MaximumDistance - MinimumDistance),
		0.0f,
		1.0f
	);

	const float StartDepthAlpha = GetAttackDepthAlphaForLocation(
		PassStartLocation,
		RestartTeam
	);
	const float TargetDepthAlpha = GetAttackDepthAlphaForLocation(
		TargetLocation,
		RestartTeam
	);
	const float ProgressAlpha = TargetDepthAlpha - StartDepthAlpha;

	float Score = 1000.0f;
	Score += ProgressAlpha * 350.0f;
	Score -= DistanceAlpha * 180.0f;
	Score -= OpponentsNearReceiver * 240.0f;

	if (bLaneBlocked)
	{
		Score -= 140.0f;
	}

	const int32 NearbyTeammates = CountTeammatesAroundLocation(
		RestartTeam,
		TargetLocation,
		520.0f,
		TakerAI,
		Receiver
	);
	Score -= NearbyTeammates * 55.0f;

	switch (Receiver->GetPlayerRole())
	{
	case ESoccerPlayerRole::Forward:
		Score += 70.0f;
		break;
	case ESoccerPlayerRole::Midfielder:
		Score += 50.0f;
		break;
	case ESoccerPlayerRole::Defender:
		Score += 20.0f;
		break;
	default:
		break;
	}

	return Score;
}

void ASoccerMatchManager::SelectActiveRestartExecutionReceiver(
	ESoccerTeam RestartTeam,
	ASoccerAICharacter* TakerAI,
	ASoccerAICharacter* PlannedReceiverAI,
	bool bAerialPass
)
{
	// The decision is frozen for the whole execution, including a missed run-up
	// retry. A new restart clears this runtime selection in BeginRestartContext.
	if (IsValid(ActiveRestartExecutionReceiver))
	{
		return;
	}

	ActiveRestartExecutionReceiver = PlannedReceiverAI;
	bActiveRestartExecutionReceiverIsHuman = false;

	if (
		!bEnableRestartHumanReceiverSelection ||
		!IsValid(TakerAI) ||
		!IsValid(PlannedReceiverAI)
	)
	{
		return;
	}

	AThirdPersonCppCharacter* HumanReceiver =
		FindHumanCharacterForTeam(RestartTeam);

	if (
		!IsValid(HumanReceiver) ||
		HumanReceiver->GetTeam() != RestartTeam ||
		HumanReceiver->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
		!CanCharacterBePassReceiverNow(TakerAI, HumanReceiver)
	)
	{
		return;
	}

	const FVector PlannedTargetLocation = PlannedReceiverAI->GetActorLocation();
	const FVector HumanTargetLocation = HumanReceiver->GetActorLocation();

	const float PlannedScore = ScoreRestartPassReceiverCandidate(
		RestartTeam,
		TakerAI,
		PlannedReceiverAI,
		PlannedTargetLocation,
		bAerialPass
	);
	const float HumanScore = ScoreRestartPassReceiverCandidate(
		RestartTeam,
		TakerAI,
		HumanReceiver,
		HumanTargetLocation,
		bAerialPass
	);

	const float MinimumCandidateScore = RestartReceiverMinimumCandidateScore;
	if (!FMath::IsFinite(HumanScore) || HumanScore < MinimumCandidateScore)
	{
		return;
	}

	const float HumanAdjustedScore =
		HumanScore + FMath::Max(0.0f, RestartHumanReceiverPreferenceBonus);

	if (FMath::IsFinite(PlannedScore) && HumanAdjustedScore < PlannedScore)
	{
		return;
	}

	const float SelectionChance = FMath::Clamp(
		RestartHumanReceiverSelectionChance,
		0.0f,
		1.0f
	);

	if (FMath::FRand() > SelectionChance)
	{
		return;
	}

	ActiveRestartExecutionReceiver = HumanReceiver;
	bActiveRestartExecutionReceiverIsHuman = true;

	ASoccerDebugManager::Message(
		this,
		ESoccerDebugCategory::Restarts,
		TEXT("RESTART: humano elegido como receptor"),
		FColor::Cyan
	);
}

FVector ASoccerMatchManager::GetActiveRestartExecutionTargetLocation(
	const FVector& FallbackLocation
) const
{
	if (!IsValid(ActiveRestartExecutionReceiver))
	{
		return FallbackLocation;
	}

	FVector TargetLocation = ActiveRestartExecutionReceiver->GetActorLocation();
	TargetLocation.Z = FallbackLocation.Z;
	return TargetLocation;
}

void ASoccerMatchManager::ClearActiveRestartExecutionReceiver()
{
	ActiveRestartExecutionReceiver = nullptr;
	bActiveRestartExecutionReceiverIsHuman = false;
}

// PasesBots4: autonomous open-play ground and aerial passes from a carrier with possession.
// Individual intelligence belongs to the AI carrier, not the receiving player.
// The profile limits perceived opportunities; legality and physics stay common.
bool ASoccerMatchManager::FindBestSpatialAttackPassOption(
	const ASoccerAICharacter* BallCarrier, ASoccerCharacterBase*& OutReceiver,
	FVector& OutTargetLocation, ESoccerAttackPassType& OutPassType, float& OutScore,
	bool bUsePossessionRetentionThreshold, bool* OutAerial, FBotPassPlan5* OutPlan5) const
{
	const ASoccerAIController* Controller = Cast<ASoccerAIController>(BallCarrier->GetController());
	if (!IsValid(Controller) || !IsValid(SoccerBall) || !GetWorld()) return false;
	const double StartSeconds = FPlatformTime::Seconds();
	const ESoccerTeam Team = BallCarrier->GetTeam();
	const FVector BallOrigin = SoccerBall->GetActorLocation();
	const FVector AttackDirection = GetFieldAttackDirectionForTeam(Team).GetSafeNormal2D();
	const float Horizon = FMath::Clamp(AttackPassSpatialPredictionHorizon, 0.5f, 4.0f);
	const float SampleInterval = FMath::Clamp(AttackPassSpatialSampleInterval, 0.05f, 0.25f);
	const float MaxLead = FMath::Clamp(AttackPassSpatialMaxLeadDistance, 0.0f, 3000.0f);
	const float HalfAngle = FMath::Clamp(AttackPassSpatialCandidateHalfAngle, 0.0f, 60.0f);
	const float Radius = FMath::Clamp(AttackPassSpatialReceptionRadius, 50.0f, 500.0f);
	const float Weight = FMath::Max(0.0f, AttackPassSpatialQualityWeight);
	const float MinimumContinuity = FMath::Clamp(AttackPassSpatialMinForwardContinuity, 0.0f, 1.0f);
	const float ReceiverTolerance = FMath::Clamp(AttackPassSpatialReceiverTolerance, 0.0f, 0.5f);
	const float MinMargin = FMath::Clamp(AttackPassSpatialMinOpponentMargin, -0.15f, 0.5f);
	const float OpponentTolerance = FMath::Max(0.0f, -MinMargin);
	TArray<ASoccerCharacterBase*> Receivers;
	TArray<const ASoccerCharacterBase*> Opponents;
	for (TActorIterator<ASoccerCharacterBase> It(GetWorld()); It; ++It)
	{
		ASoccerCharacterBase* Player = *It;
		if (!IsValid(Player) || Player == BallCarrier) continue;
		if (Player->GetTeam() != Team) Opponents.Add(Player);
		else if (Player->GetPlayerRole() != ESoccerPlayerRole::Goalkeeper &&
			CanCharacterBePassReceiverNow(BallCarrier, Player)) Receivers.Add(Player);
	}
	// Read the current profile on each decision, including after substitutions.
	const float Vision = BallCarrier->GetPlayerProfileVisionAlpha();
	const float Creativity = BallCarrier->GetPlayerProfileCreativityAlpha();
	const float Anticipation = BallCarrier->GetPlayerProfileAnticipationAlpha();
	const float Decision = BallCarrier->GetPlayerProfileDecisionMakingAlpha();
	const float Composure = BallCarrier->GetPlayerProfileComposureAlpha();
	const FVector CarrierLocation = BallCarrier->GetActorLocation();
	const FVector CarrierFacing = BallCarrier->GetActorForwardVector().GetSafeNormal2D();
	float Pressure = 0.0f;
	if (bEnableAttackPassProfileIntelligence)
	{
		const float PressureRadius = FMath::Max(50.0f, AttackCarrierPressureRadius);
		for (const ASoccerCharacterBase* Opponent : Opponents)
		{
			Pressure = FMath::Max(Pressure, 1.0f - FMath::Clamp(
				FVector::Dist2D(CarrierLocation, Opponent->GetActorLocation()) / PressureRadius, 0.0f, 1.0f));
		}
	}
	const SoccerPassShared::FAutonomousPassSearchPolicy Policy = SoccerPassShared::BuildAutonomousPassSearchPolicy(
		bEnableAttackPassProfileIntelligence, AttackPassSpatialTrajectoryBudget, Vision, Creativity,
		Anticipation, Decision, Composure, Pressure, AttackPassProfileMinimumBudgetFraction,
		AttackPassProfilePressureSearchPenalty, AttackPassProfilePerceptionPenalty);
	const bool bUseAerial = OutAerial && bEnableAttackPassAerialPrediction && AttackPassAerialBudgetFraction > 0.0f;
	float AirSpeed = 0.0f, AirMinTime = 0.0f, AirMaxTime = 0.0f;
	GetAttackPassAerialKickSettings(AirSpeed, AirMinTime, AirMaxTime);
	const float AirHeight = FMath::Clamp(AttackPassAerialArrivalHeight, 100.0f, 260.0f);
	const float AirMinMargin = FMath::Max(MinMargin, FMath::Clamp(AttackPassAerialMinOpponentMargin, 0.0f, 0.5f));
	struct FSpatialCandidate
	{
		ASoccerCharacterBase* Receiver = nullptr;
		ESoccerAttackPassType Type = ESoccerAttackPassType::ToFeet;
		FVector Target = FVector::ZeroVector;
		FVector RunDirection = FVector::ZeroVector;
		float RunSpeed = 0.0f;
		float DesiredSpeed = 0.0f;
		float Acceleration = 1.0f;
		float GroundZ = 0.0f;
		float TacticalScore = 0.0f;
		float Rank = 0.0f;
		float Contact = 0.0f;
		float KickSpeed = 0.0f;
		float MinTravel = 0.0f;
		float MaxTravel = 0.0f;
		bool bAerial = false;
		float ReceiverAbility = 1.0f;
	};
	TArray<FSpatialCandidate> Candidates;
	int32 Generated = 0, AirGenerated = 0;
	int32 OffsideReceivers = 0, OffsideCandidates = 0;
	const ESoccerAttackPassType Types[] = { ESoccerAttackPassType::ForwardSpace,
		ESoccerAttackPassType::ToFeet, ESoccerAttackPassType::RetentionSpace };
	const int32 TypeCount = bUsePossessionRetentionThreshold ? 3 : 2;
	for (ASoccerCharacterBase* Receiver : Receivers)
	{
        if (IsAIPassReceiverOffside(BallCarrier, Receiver)) { ++OffsideReceivers; continue; }
        TMap<float, bool> PredictedOffsideByDelay;
		const FVector ReceiverLocation = Receiver->GetActorLocation();
		// Short passes and teammates in front of the carrier are easier to notice.
		// No receiver is hidden by a hard cutoff; this only changes shortlist rank.
		const FVector ToReceiver = ReceiverLocation - CarrierLocation;
		const float DistanceComplexity = FMath::Clamp(ToReceiver.Size2D() /
			FMath::Max(1.0f, AttackDecisionMaxPassDistance), 0.0f, 1.0f);
		const float BehindComplexity = FMath::Max(0.0f, -FVector::DotProduct(
			CarrierFacing, ToReceiver.GetSafeNormal2D()));
		const float PerceptionCost = Policy.PerceptionPenalty * (0.65f * DistanceComplexity + 0.35f * BehindComplexity);
		const FVector Velocity = Receiver->GetVelocity();
		const float Speed = Velocity.Size2D();
		const bool bRunning = Speed >= FMath::Max(1.0f, AttackPassForwardRunMinSpeed);
		const FVector RunDirection = bRunning ? Velocity.GetSafeNormal2D() : FVector::ZeroVector;
		const ASoccerAICharacter* ReceiverAI = Cast<ASoccerAICharacter>(Receiver);
		// The user's tactical reading is not limited by the profile when receiving.
		const float AirAbility = SoccerPassShared::ScoreAerialReceiverAbility(
			Receiver->GetPlayerProfileAerialAbilityAlpha(), Receiver->GetPlayerProfileBallControlAlpha(),
			Receiver->IsPlayerControlled() ? 0.5f : Receiver->GetPlayerProfileAnticipationAlpha());
		const ESoccerAIOrder Order = ReceiverAI ? GetAIOrderForCharacter(ReceiverAI) : ESoccerAIOrder::MaintainTeamShape;
		const bool bForwardOrder = Order == ESoccerAIOrder::AttackRunIntoSpace || Order == ESoccerAIOrder::AttackWideSupport;
		const UCharacterMovementComponent* Movement = Receiver->GetCharacterMovement();
		const float DesiredSpeed = bRunning && bForwardOrder && Movement
			? FMath::Max(Speed, Movement->GetMaxSpeed()) : Speed;
		const float Acceleration = Movement ? FMath::Max(1.0f, Movement->MaxAcceleration) : 1.0f;
		const UCapsuleComponent* Capsule = Receiver->GetCapsuleComponent();
		const float GroundZ = ReceiverLocation.Z - (Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 96.0f);
		for (int32 TypeIndex = 0; TypeIndex < TypeCount; ++TypeIndex)
		{
			const ESoccerAttackPassType Type = Types[TypeIndex];
			FVector Seed;
			// Do not reject an entire forward search just because its nominal seed loses
			// the arrival race. Every new target is checked with its own trajectory.
			if (!BuildAttackPassTargetLocation(BallCarrier, Receiver, Order, Type, Seed, false)) continue;
			float RequestedSpeed = 0.0f, MinTravel = 0.0f, MaxTravel = 0.0f;
			Controller->GetSmartAttackPassKickSettings(Type, RequestedSpeed, MinTravel, MaxTravel);
			MinTravel = FMath::Max(0.05f, MinTravel);
			MaxTravel = FMath::Max(MinTravel, MaxTravel);
			if (RequestedSpeed <= KINDA_SMALL_NUMBER) continue;
			TArray<FVector> Seen;
			auto AddTarget = [&](FVector Target)
			{
				const float Inset = FMath::Max(0.0f, AttackPassTargetFieldInset);
				Target = IsValid(SoccerField) ? SoccerField->ClampWorldLocationInsidePitch(Target, Inset)
					: SoccerFieldDimensions::ClampLocationInsidePitch(Target, Inset);
				Target.Z = BallOrigin.Z;
				const FVector Offset = Target - ReceiverLocation;
				if (Type != ESoccerAttackPassType::ToFeet)
				{
					if (Offset.Size2D() > MaxLead + 1.0f) return;
					const float Along = FVector::DotProduct(Offset, AttackDirection);
					if (Type == ESoccerAttackPassType::ForwardSpace ? Along < 20.0f : Along > -20.0f) return;
				}
				for (const FVector& Old : Seen) if (FVector::Dist2D(Old, Target) < 20.0f) return;
				Seen.Add(Target);
				++Generated;
				if (FVector::Dist2D(BallOrigin, Target) <= KINDA_SMALL_NUMBER || Target.IsNearlyZero()) return;
				bool bLaneBlocked = false;
				const float Tactical = ScoreAttackPassOption(BallCarrier, Receiver, Target, Type, &bLaneBlocked);
				if (Tactical <= -TNumericLimits<float>::Max() * 0.5f) return;
				// One geometry/tactical evaluation for both launch modes. An aerial pass
				// may clear a blocked lane, but must prove it in the physical preview.
				auto AddMode = [&](bool bAir)
				{
					FSpatialCandidate C;
					C.Receiver = Receiver; C.Type = Type; C.Target = Target; C.bAerial = bAir;
					C.RunDirection = RunDirection; C.RunSpeed = Speed; C.DesiredSpeed = DesiredSpeed;
					C.Acceleration = Acceleration; C.GroundZ = GroundZ; C.TacticalScore = Tactical;
					C.MinTravel = bAir ? AirMinTime : MinTravel; C.MaxTravel = bAir ? AirMaxTime : MaxTravel;
					if (bAir)
					{
						C.Target.Z = GroundZ + AirHeight;
						C.ReceiverAbility = AirAbility;
						C.TacticalScore += (bLaneBlocked ? 520.0f : 0.0f) - FMath::Max(0.0f, AttackPassAerialBasePenalty)
							- FMath::Max(0.0f, AttackPassAerialReceiverPenalty) * (1.0f - AirAbility);
					}
					BallCarrier->EstimateOpenPlayKickPreparation(C.Target, bAir ? AirSpeed : RequestedSpeed, C.Contact, C.KickSpeed);
                    if (C.Contact > KINDA_SMALL_NUMBER)
                    {
                        const bool* Cached = PredictedOffsideByDelay.Find(C.Contact);
                        const bool bOffside = Cached ? *Cached : IsAIPassReceiverOffside(BallCarrier, Receiver, C.Contact);
                        if (!Cached) PredictedOffsideByDelay.Add(C.Contact, bOffside);
                        if (bOffside) { ++OffsideCandidates; return; }
                    }
					float NominalTime = 0.0f;
					if (!SoccerBall->EstimateTargetKickTravelTime(C.Target, C.KickSpeed, C.MinTravel, C.MaxTravel, bAir, NominalTime)) return;
					const float RunDistance = SoccerPassShared::PredictAcceleratingRunDistance(Speed, DesiredSpeed, Acceleration, C.Contact + NominalTime);
					const float Continuity = SoccerPassShared::ScoreRunningContinuity(ReceiverLocation, RunDirection, DesiredSpeed, RunDistance, C.Target);
					C.Rank = C.TacticalScore + (bRunning ? Weight * Policy.ContinuityWeight * (Continuity - 0.5f) : 0.0f) - PerceptionCost;
					Candidates.Add(C);
				};
				if (Type != ESoccerAttackPassType::RetentionSpace || !bLaneBlocked) AddMode(false);
				if (bUseAerial && FVector::Dist2D(BallOrigin, Target) >= FMath::Max(100.0f, AttackPassAerialMinimumDistance))
				{
					++AirGenerated;
					AddMode(true);
				}
			};
			AddTarget(Seed);
			if (Type == ESoccerAttackPassType::ToFeet)
			{
				AddTarget(ReceiverLocation);
				continue;
			}
			const FVector SeedDirection = (Seed - ReceiverLocation).GetSafeNormal2D();
			const FVector TypeDirection = Type == ESoccerAttackPassType::ForwardSpace ? AttackDirection : -AttackDirection;
			if (TypeDirection.IsNearlyZero()) continue;
			FVector SearchDirection = SeedDirection.IsNearlyZero() ? TypeDirection : SeedDirection;
			if (bRunning && FVector::DotProduct(RunDirection, TypeDirection) >= 0.35f)
				SearchDirection = (RunDirection * 0.8f + TypeDirection * 0.2f).GetSafeNormal2D();
			const float BaseLead = FVector::Dist2D(Seed, ReceiverLocation);
			float Contact = 0.0f, NominalSpeed = RequestedSpeed, NominalTime = 0.0f;
			BallCarrier->EstimateOpenPlayKickPreparation(Seed, RequestedSpeed, Contact, NominalSpeed);
			SoccerBall->EstimateTargetKickTravelTime(Seed, NominalSpeed, MinTravel, MaxTravel, false, NominalTime);
			const bool bAligned = bRunning && FVector::DotProduct(RunDirection, TypeDirection) >= 0.35f;
			const float PhysicalLead = bAligned ? SoccerPassShared::PredictAcceleratingRunDistance(
				Speed, DesiredSpeed, Acceleration, Contact + NominalTime) * Policy.PhysicalLeadScale : BaseLead;
			const float Distances[] = {BaseLead, BaseLead * 0.65f, FMath::Max(BaseLead * 1.35f, PhysicalLead),
				FMath::Max(BaseLead * 1.75f, PhysicalLead * 1.60f)};
			const float EffectiveHalfAngle = HalfAngle * Policy.HalfAngleScale;
			const float Angles[] = {0.0f, -EffectiveHalfAngle, EffectiveHalfAngle,
				-EffectiveHalfAngle * 0.5f, EffectiveHalfAngle * 0.5f};
			const int32 AngleCount = Policy.bUseIntermediateAngles ? 5 : Policy.bUseSideAngles ? 3 : 1;
			for (int32 AngleIndex = 0; AngleIndex < AngleCount; ++AngleIndex)
			{
				const FVector Direction = SearchDirection.RotateAngleAxis(Angles[AngleIndex], FVector::UpVector).GetSafeNormal2D();
				// Extra intermediate angles cost at most two additional targets per type.
				const int32 DistanceCount = AngleIndex >= 3 ? 1 : Policy.DistanceCount;
				for (int32 DistanceIndex = 0; DistanceIndex < DistanceCount; ++DistanceIndex)
				{
					AddTarget(ReceiverLocation + Direction * FMath::Min(MaxLead, Distances[DistanceIndex]));
				}
			}
		}
	}
	Candidates.Sort([](const FSpatialCandidate& A, const FSpatialCandidate& B) { return A.Rank > B.Rank; });
	const int32 Budget = FMath::Min(Candidates.Num(), Policy.Budget);
	TArray<int32> GroundIndices, AirIndices;
	for (int32 I = 0; I < Candidates.Num(); ++I)
	{
		if (Candidates[I].bAerial) AirIndices.Add(I);
		else GroundIndices.Add(I);
	}
	const int32 AirBudget = SoccerPassShared::GetAutonomousAerialPreviewBudget(Budget,
		AttackPassAerialBudgetFraction, GroundIndices.Num(), AirIndices.Num());
	const int32 GroundBudget = FMath::Min(GroundIndices.Num(), Budget - AirBudget);
	TArray<int32> PreviewIndices;
	auto AppendShortlist = [&](const TArray<int32>& ModeIndices, int32 ModeBudget)
	{
		TArray<int32> Selected;
		TSet<ASoccerCharacterBase*> PreviewReceivers;
		for (int32 I : ModeIndices)
		{
			if (Selected.Num() >= ModeBudget) break;
			if (PreviewReceivers.Contains(Candidates[I].Receiver)) continue;
			PreviewReceivers.Add(Candidates[I].Receiver);
			Selected.Add(I);
		}
		const int32 TypeDiversityLimit = FMath::Min(ModeBudget, Selected.Num() + FMath::Min(2, (ModeBudget - Selected.Num()) / 2));
		for (int32 I : ModeIndices)
		{
			if (Selected.Num() >= TypeDiversityLimit) break;
			bool bSameType = false;
			for (int32 J : Selected)
				if (Candidates[J].Receiver == Candidates[I].Receiver && Candidates[J].Type == Candidates[I].Type) { bSameType = true; break; }
			if (!bSameType) Selected.Add(I);
		}
		for (int32 I : ModeIndices)
		{
			if (Selected.Num() >= ModeBudget) break;
			if (!Selected.Contains(I)) Selected.Add(I);
		}
		PreviewIndices.Append(Selected);
	};
	AppendShortlist(GroundIndices, GroundBudget);
	AppendShortlist(AirIndices, AirBudget);
	int32 Valid = 0, Intercepted = 0, NoReception = 0, GroundValid = 0, AirValid = 0;
    int32 EarlyRejected51 = 0, EarlyChecks51 = 0;
    int32 AerialPrepChecks52 = 0, AerialPrepPenalized52 = 0;
    float BestAerialPrepDeficit52 = 0.0f;
    int32 GeometryPreviews53 = 0, GeometryWithPlan53 = 0, GeometryMatchedSamples53 = 0;
    int32 BestGeometryAction53 = 0, BestGeometrySurface53 = 0;
    float BestGeometryTime53 = -1.0f;
    TArray<FSoccerAerialInterceptionPlan> GeometryPlans53;
    TArray<FSoccerBallTrajectorySample> GeometryFlight53;
	bool bBestAerial = false;
	float BestAirAbility = 0.0f, BestHeight = 0.0f;
	float BestContinuity = 0.0f, BestMargin = 0.0f, BestBallTime = 0.0f, BestReceiverETA = 0.0f, BestReceiveTime = 0.0f, BestContact = 0.0f;
	FVector BestReception = FVector::ZeroVector;
    TArray<FSoccerBallTrajectorySample> Samples;
	for (int32 I : PreviewIndices)
	{
		const FSpatialCandidate& C = Candidates[I];
		if (C.Contact >= Horizon || !SoccerBall->BuildPredictedTargetKickTrajectory(C.Target, C.KickSpeed,
			C.MinTravel, C.MaxTravel, C.bAerial, Horizon - C.Contact, SampleInterval, Samples))
		{ ++NoReception; continue; }
		const FVector ReceiverLocation = C.Receiver->GetActorLocation();
		const bool bRunning = !C.RunDirection.IsNearlyZero();
		bool bValid = false, bIntercepted = false;
		float PathMargin = 2.0f;
        bool bGeometryBuilt53 = false;
        GeometryPlans53.Reset();
        // Check the first continuous segment at three intermediate points. Do not
        // use a fabricated point across a bounce or an obstacle. Keep the original
        // 100 cm exclusion for reception, not for the risk of an opponent touching.
        if (bEnableAttackPassEarlyInterception51 && Samples.Num() >= 2)
        {
            const FSoccerBallTrajectorySample& Start51 = Samples[0];
            const FSoccerBallTrajectorySample& End51 = Samples[1];
            const float SegmentTime51 = End51.TimeFromNow - Start51.TimeFromNow;
            if (SegmentTime51 > KINDA_SMALL_NUMBER && !End51.bHitObstacle && !End51.bTrajectoryTerminated &&
                Start51.BounceCount == End51.BounceCount && !Start51.bBallStopped)
            {
                const float Duration51 = FMath::Min(0.12f, SegmentTime51);
                for (int32 Step51 = 1; Step51 <= 3; ++Step51)
                {
                    const float Time51 = Duration51 * (static_cast<float>(Step51) / 4.0f);
                    const FVector Point51 = FMath::Lerp(Start51.Location, End51.Location, Time51 / SegmentTime51);
                    const float Height51 = Point51.Z - C.GroundZ;
                    if (Height51 < 0.0f || Height51 > 260.0f) continue;
                    ++EarlyChecks51;
                    for (const ASoccerCharacterBase* Opponent : Opponents)
                    {
                        if (SoccerPassShared::OpponentArrivalMargin(Opponent->EstimateArrivalTimeToLocation(Point51),
                            C.Contact + Start51.TimeFromNow + Time51) < MinMargin)
                        { bIntercepted = true; break; }
                    }
                    if (bIntercepted) break;
                }
            }
            if (bIntercepted) { ++Intercepted; ++EarlyRejected51; continue; }
        }
		for (const FSoccerBallTrajectorySample& Sample : Samples)
		{
			if (Sample.TimeFromNow <= KINDA_SMALL_NUMBER) continue;
			const FVector Inside = IsValid(SoccerField) ? SoccerField->ClampWorldLocationInsidePitch(Sample.Location, 0.0f)
				: SoccerFieldDimensions::ClampLocationInsidePitch(Sample.Location, 0.0f);
			if (Sample.bHitObstacle || Sample.bTrajectoryTerminated || FVector::Dist2D(Inside, Sample.Location) > 5.0f) break;
			const float Height = Sample.Location.Z - C.GroundZ;
            const bool bNearOrigin51 = FVector::Dist2D(BallOrigin, Sample.Location) < 100.0f;
            if (Height < 0.0f || Height > 260.0f || (bNearOrigin51 && !bEnableAttackPassEarlyInterception51)) continue;
			const float BallTime = C.Contact + Sample.TimeFromNow;
			float OpponentArrival = TNumericLimits<float>::Max();
			for (const ASoccerCharacterBase* Opponent : Opponents)
				OpponentArrival = FMath::Min(OpponentArrival, Opponent->EstimateArrivalTimeToLocation(Sample.Location));
			const float Margin = SoccerPassShared::OpponentArrivalMargin(OpponentArrival, BallTime);
            if (bNearOrigin51)
            {
                ++EarlyChecks51;
                if (Margin < MinMargin) { bIntercepted = true; ++EarlyRejected51; break; }
                // Near-origin samples never qualify for reception or affect the
                // aerial minimum reception margin when no interception is predicted.
                continue;
            }
			PathMargin = FMath::Min(PathMargin, Margin);
			if (Margin < MinMargin) { bIntercepted = true; break; }
			const float DistanceToAim = FVector::Dist2D(C.Target, Sample.Location);
			if ((C.bAerial ? (Height < 82.0f || Sample.Velocity.Z > 30.0f || Sample.bBallStopped) : Height > 155.0f) || DistanceToAim > Radius) continue;
			const FVector Offset = Sample.Location - ReceiverLocation;
			const float Along = FVector::DotProduct(Offset, AttackDirection);
			if (C.Type == ESoccerAttackPassType::ForwardSpace && (Along < 20.0f || Offset.Size2D() > MaxLead + 1.0f)) continue;
			if (C.Type == ESoccerAttackPassType::RetentionSpace && (Along > -20.0f || Offset.Size2D() > MaxLead + 1.0f)) continue;
			if (C.Type == ESoccerAttackPassType::ToFeet && !bRunning && Offset.Size2D() > 150.0f) continue;
			const float ReceiverETA = C.Receiver->EstimateArrivalTimeToLocation(Sample.Location);
			SoccerPassShared::FReceptionTiming Timing;
			const float ModeTolerance = C.bAerial ? ReceiverTolerance * (0.5f + 0.5f * C.ReceiverAbility) : ReceiverTolerance;
			if (!SoccerPassShared::EvaluateReceptionTiming(BallTime, ReceiverETA, OpponentArrival, Sample.bBallStopped,
				Horizon, ModeTolerance, OpponentTolerance, PathMargin, Timing) || Timing.EffectiveMargin < (C.bAerial ? AirMinMargin : MinMargin)) continue;
			const float RunDistance = SoccerPassShared::PredictAcceleratingRunDistance(C.RunSpeed, C.DesiredSpeed, C.Acceleration, Timing.ReceptionTime);
			const float Continuity = SoccerPassShared::ScoreRunningContinuity(ReceiverLocation, C.RunDirection, C.DesiredSpeed, RunDistance, Sample.Location);
			if (bRunning && C.Type == ESoccerAttackPassType::ForwardSpace && Continuity < MinimumContinuity) continue;
			const float Proximity = 1.0f - FMath::Clamp(DistanceToAim / Radius, 0.0f, 1.0f);
			const float Alignment = bRunning ? FVector::DotProduct(Offset.GetSafeNormal2D(), C.RunDirection) : 1.0f;
			const float ContinuityWeight = bRunning ? Policy.ContinuityWeight : 0.0f;
			const float Quality = SoccerPassShared::ScorePassReception(0.0f, ContinuityWeight,
				Continuity, Timing.EffectiveMargin, Proximity, Alignment, Timing.ReceptionTime) - 0.5f * ContinuityWeight
				+ 0.15f * (Policy.MarginWeight - 1.0f) * FMath::Clamp(Timing.EffectiveMargin, -0.5f, 1.0f);
            int32 GeometryAction53 = 0, GeometrySurface53 = 0;
            float GeometryTime53 = -1.0f;
            float PreparationDeficit52 = 0.0f;
            if (bEnableAttackPassAerialPreparation52 && C.bAerial &&
                Cast<ASoccerAICharacter>(C.Receiver) && !C.Receiver->IsPlayerControlled())
            {
                ++AerialPrepChecks52;
                PreparationDeficit52 = C.Receiver->EstimateAerialPassPreparationDeficit52(
                    Sample.Location, Sample.Velocity, Sample.TimeFromNow, C.Contact);
                if (bEnableAttackPassSharedAerialGeometry53)
                {
                    // Lazy once per simulated aerial candidate, never per reception sample.
                    // The prefix stops at the first out-of-play/obstacle/bounce sample.
                    if (!bGeometryBuilt53)
                    {
                        bGeometryBuilt53 = true;
                        ++GeometryPreviews53;
                        GeometryFlight53.Reset();
                        for (const FSoccerBallTrajectorySample& FlightSample : Samples)
                        {
                            const FVector FlightInside = IsValid(SoccerField) ? SoccerField->ClampWorldLocationInsidePitch(FlightSample.Location, 0.0f)
                                : SoccerFieldDimensions::ClampLocationInsidePitch(FlightSample.Location, 0.0f);
                            if (FlightSample.bHitObstacle || FlightSample.bTrajectoryTerminated || FlightSample.bAfterBounce ||
                                FVector::Dist2D(FlightInside, FlightSample.Location) > 5.0f) break;
                            GeometryFlight53.Add(FlightSample);
                        }
                        C.Receiver->BuildAerialPassGeometryPreview53(SoccerBall, GeometryFlight53, C.Contact, C.Target, Radius, GeometryPlans53);
                        if (GeometryPlans53.Num() > 0) ++GeometryWithPlan53;
                    }
                    float BestMatchCost53 = TNumericLimits<float>::Max();
                    for (const FSoccerAerialInterceptionPlan& Plan53 : GeometryPlans53)
                    {
                        const float Distance53 = FVector::Dist2D(Plan53.ContactLocation, Sample.Location);
                        if (!SoccerPassShared::IsAerialGeometryMatch53(Plan53.BallArrivalTime, BallTime, Distance53, Radius)) continue;
                        const float Cost53 = FMath::Abs(Plan53.BallArrivalTime - BallTime) + Distance53 / 720.0f;
                        if (Cost53 >= BestMatchCost53) continue;
                        BestMatchCost53 = Cost53;
                        GeometryAction53 = static_cast<int32>(Plan53.ActionType);
                        GeometrySurface53 = static_cast<int32>(Plan53.PlannedContactSurface);
                        GeometryTime53 = Plan53.BallArrivalTime;
                    }
                    if (GeometryAction53 != 0) ++GeometryMatchedSamples53;
                    PreparationDeficit52 = SoccerPassShared::AerialGeometryDeficit53(PreparationDeficit52, GeometryAction53 != 0);
                }
                if (PreparationDeficit52 > KINDA_SMALL_NUMBER) ++AerialPrepPenalized52;
            }
            const float Score = C.TacticalScore + Weight * Quality -
                FMath::Max(0.0f, AttackPassAerialPreparationPenalty52) * FMath::Clamp(PreparationDeficit52 / 0.35f, 0.0f, 1.0f);
			bValid = true;
			if (Score > OutScore)
			{
				OutScore = Score; OutReceiver = C.Receiver; OutTargetLocation = C.Target; OutPassType = C.Type;
				bBestAerial = C.bAerial; BestAirAbility = C.ReceiverAbility; BestHeight = Height;
                BestAerialPrepDeficit52 = PreparationDeficit52;
                BestGeometryAction53 = GeometryAction53;
                BestGeometrySurface53 = GeometrySurface53;
                BestGeometryTime53 = GeometryTime53;
				BestReception = Sample.Location; BestContinuity = Continuity; BestMargin = Timing.EffectiveMargin;
				BestBallTime = Sample.TimeFromNow; BestReceiverETA = ReceiverETA; BestReceiveTime = Timing.ReceptionTime; BestContact = C.Contact;
			}
		}
		if (bValid) { ++Valid; if (C.bAerial) ++AirValid; else ++GroundValid; }
		else if (bIntercepted) ++Intercepted; else ++NoReception;
	}
    if (bLogAIPassOffside && bEnableAIPassOffsideAwareness && bEnableOffsideRule && (OffsideReceivers > 0 || OffsideCandidates > 0))
    {
        UE_LOG(LogTemp, Log, TEXT("[BotPass41] FILTER passer=%s receivers=%d contactCandidates=%d"),
            *BallCarrier->GetName(), OffsideReceivers, OffsideCandidates);
    }
    if (bLogBotPassDiagnostics51 && bLogAttackPassSpatialEvaluation && bEnableAttackPassEarlyInterception51)
    {
        UE_LOG(LogTemp, Log, TEXT("[BotPass51] EARLY_SEARCH passer=%s checks=%d rejected=%d previews=%d"),
            *BallCarrier->GetName(), EarlyChecks51, EarlyRejected51, PreviewIndices.Num());
    }
    if (bLogBotPassDiagnostics51 && bLogAttackPassSpatialEvaluation && bEnableAttackPassAerialPreparation52)
    {
        UE_LOG(LogTemp, Log, TEXT("[BotPass52] AERIAL_SEARCH passer=%s samples=%d penalized=%d selectedDeficit=%.3f"),
            *BallCarrier->GetName(), AerialPrepChecks52, AerialPrepPenalized52, BestAerialPrepDeficit52);
    }
    if (bLogBotPassDiagnostics51 && bLogAttackPassSpatialEvaluation && bEnableAttackPassAerialPreparation52 && bEnableAttackPassSharedAerialGeometry53)
    {
        UE_LOG(LogTemp, Log, TEXT("[BotPass53] GEOMETRY_SEARCH passer=%s previews=%d withPlan=%d matchedSamples=%d selectedAction=%d selectedSurface=%d selectedTime=%.3f"),
            *BallCarrier->GetName(), GeometryPreviews53, GeometryWithPlan53, GeometryMatchedSamples53,
            BestGeometryAction53, BestGeometrySurface53, BestGeometryTime53);
    }
    if (OutPlan5 && IsValid(OutReceiver))
    {
        OutPlan5->bValid = true;
        OutPlan5->Reception = BestReception;
        OutPlan5->ReceptionTime = BestReceiveTime;
        OutPlan5->ContactDelay = BestContact;
        OutPlan5->Continuity = BestContinuity;
        OutPlan5->Margin = BestMargin;
    }
	if (OutAerial) *OutAerial = bBestAerial;
	if (bLogAttackPassSpatialEvaluation)
	{
		const double ElapsedMs = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
		UE_LOG(LogTemp, Log, TEXT("[BotPass4] SEARCH passer=%s airEnabled=%d groundGenerated=%d airGenerated=%d groundStatic=%d airStatic=%d budget=%d groundPredicted=%d airPredicted=%d groundValid=%d airValid=%d selected=%s receiverAbility=%.2f height=%.0f ms=%.2f"),
			*BallCarrier->GetName(), bUseAerial ? 1 : 0, Generated, AirGenerated, GroundIndices.Num(), AirIndices.Num(),
			Policy.Budget, GroundBudget, AirBudget, GroundValid, AirValid,
			IsValid(OutReceiver) ? (bBestAerial ? TEXT("AEREO") : TEXT("NORMAL")) : TEXT("NONE"), BestAirAbility, BestHeight, ElapsedMs);
		// Keep the original BotPass2 PLAN/NO_RECEPTION format for comparisons.
		UE_LOG(LogTemp, Log, TEXT("[BotPass3] PROFILE passer=%s enabled=%d profile=%d vision=%.0f creativity=%.0f anticipation=%.0f decision=%.0f composure=%.0f pressure=%.2f focus=%.2f effectiveVision=%.2f budget=%d simulated=%d angles=%d halfAngle=%.1f distances=%d leadScale=%.2f qualityWeight=%.2f ms=%.2f"),
			*BallCarrier->GetName(), bEnableAttackPassProfileIntelligence ? 1 : 0, BallCarrier->HasPlayerProfile() ? 1 : 0,
			Vision * 100.0f, Creativity * 100.0f, Anticipation * 100.0f, Decision * 100.0f, Composure * 100.0f,
			Pressure, Policy.Focus, Policy.EffectiveVision, Policy.Budget, PreviewIndices.Num(),
			Policy.bUseIntermediateAngles ? 5 : Policy.bUseSideAngles ? 3 : 1, HalfAngle * Policy.HalfAngleScale,
			Policy.DistanceCount, Policy.PhysicalLeadScale, Policy.ContinuityWeight, ElapsedMs);
		const TCHAR* Type = OutPassType == ESoccerAttackPassType::ForwardSpace ? TEXT("FORWARD_SPACE") :
			OutPassType == ESoccerAttackPassType::RetentionSpace ? TEXT("RETENTION_SPACE") : TEXT("TO_FEET");
		if (IsValid(OutReceiver))
		{
			UE_LOG(LogTemp, Log, TEXT("[BotPass2] PLAN passer=%s receiver=%s type=%s generated=%d static=%d predicted=%d valid=%d intercepted=%d noReception=%d target=%s receiveAt=%s continuity=%.2f margin=%.2f contact=%.2f ballTime=%.2f receiverETA=%.2f receiveTime=%.2f score=%.1f ms=%.2f"),
				*BallCarrier->GetName(), *OutReceiver->GetName(), Type, Generated + AirGenerated, Candidates.Num(), PreviewIndices.Num(), Valid, Intercepted, NoReception,
				*OutTargetLocation.ToCompactString(), *BestReception.ToCompactString(), BestContinuity, BestMargin, BestContact, BestBallTime, BestReceiverETA, BestReceiveTime, OutScore, ElapsedMs);
		}
		else
		{
			UE_LOG(LogTemp, Log, TEXT("[BotPass2] NO_RECEPTION passer=%s generated=%d static=%d predicted=%d valid=%d intercepted=%d noReception=%d ms=%.2f"),
				*BallCarrier->GetName(), Generated + AirGenerated, Candidates.Num(), PreviewIndices.Num(), Valid, Intercepted, NoReception, ElapsedMs);
		}
	}
	return IsValid(OutReceiver);
}

bool ASoccerMatchManager::FindBestAttackPassOption(
	const ASoccerAICharacter* BallCarrier,
	ASoccerCharacterBase*& OutReceiver,
	FVector& OutTargetLocation,
	ESoccerAttackPassType& OutPassType,
	float& OutScore,
	bool bUsePossessionRetentionThreshold,
	bool bRequireCurrentPossession, bool* OutAerial, FBotPassPlan5* OutPlan5
) const
{
	if (OutAerial) *OutAerial = false;
    if (OutPlan5) *OutPlan5 = FBotPassPlan5();
	OutReceiver = nullptr;
	OutTargetLocation = FVector::ZeroVector;
	OutPassType = ESoccerAttackPassType::ToFeet;
	OutScore = -TNumericLimits<float>::Max();

	if (!IsValid(BallCarrier))
	{
		return false;
	}

	if (bRequireCurrentPossession && !BallCarrier->IsAIPossessingBall())
	{
		return false;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	const ESoccerTeam Team =
		BallCarrier->GetTeam();

	// Recovery intent plans made before possession still use the original geometric
	// planner: the ball's current position is not the future kick origin.
	const bool bUseSpatial = bEnableAttackPassSpatialPrediction && bRequireCurrentPossession &&
		MatchPlayState == ESoccerMatchPlayState::Playing && IsValid(SoccerBall) &&
		IsValid(Cast<ASoccerAIController>(BallCarrier->GetController()));
	if (bUseSpatial)
	{
		if (!FindBestSpatialAttackPassOption(BallCarrier, OutReceiver, OutTargetLocation, OutPassType,
			OutScore, bUsePossessionRetentionThreshold, OutAerial, OutPlan5)) return false;
	}
	else
	{
		for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
		{
			ASoccerCharacterBase* Candidate = *It;

			if (!IsValid(Candidate))
			{
				continue;
			}

			if (Candidate == BallCarrier)
			{
				continue;
			}

			if (Candidate->GetTeam() != Team)
			{
				continue;
			}

			if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
			{
				continue;
			}

            if (bRequireCurrentPossession && IsAIPassReceiverOffside(BallCarrier, Candidate)) continue;
			ESoccerAIOrder CandidateOrder =
				ESoccerAIOrder::MaintainTeamShape;

			if (const ASoccerAICharacter* CandidateAI =
				Cast<ASoccerAICharacter>(Candidate))
			{
				CandidateOrder =
					GetAIOrderForCharacter(CandidateAI);
			}

			const int32 PassTypeCount = bUsePossessionRetentionThreshold ? 3 : 2;
			const ESoccerAttackPassType PassTypes[3] =
			{
				ESoccerAttackPassType::ForwardSpace,
				ESoccerAttackPassType::ToFeet,
				ESoccerAttackPassType::RetentionSpace
			};

			for (int32 PassTypeIndex = 0; PassTypeIndex < PassTypeCount; ++PassTypeIndex)
			{
				const ESoccerAttackPassType CandidatePassType = PassTypes[PassTypeIndex];
				FVector CandidateTargetLocation = FVector::ZeroVector;
				if (!BuildAttackPassTargetLocation(
					BallCarrier,
					Candidate,
					CandidateOrder,
					CandidatePassType,
					CandidateTargetLocation
				))
				{
					continue;
				}

				if (
					CandidatePassType == ESoccerAttackPassType::RetentionSpace &&
					IsOpponentBlockingLaneBetweenLocations(
						Team,
						BallCarrier->GetActorLocation(),
						CandidateTargetLocation,
						AttackDecisionPassLaneHalfWidth
					)
				)
				{
					continue;
				}

				const float CandidateScore = ScoreAttackPassOption(
					BallCarrier,
					Candidate,
					CandidateTargetLocation,
					CandidatePassType
				);

				if (CandidateScore > OutScore)
				{
					OutScore = CandidateScore;
					OutReceiver = Candidate;
					OutTargetLocation = CandidateTargetLocation;
					OutPassType = CandidatePassType;
				}
			}
		}
	}

	const bool bCarrierShouldBeConservative =
		ShouldBallCarrierPreferConservativeAction(BallCarrier);

	const float NormalRequiredScore =
		bCarrierShouldBeConservative
		? AttackDecisionMinForcedPassScore
		: AttackDecisionMinPassScore;

	float RequiredScore =
		bUsePossessionRetentionThreshold
		? FMath::Min(
			NormalRequiredScore,
			AttackDecisionMinRetentionPassScore
		)
		: NormalRequiredScore;

	RequiredScore += GetCollectivePassRequiredScoreAdjustment(Team);
	RequiredScore = FMath::Max(100.0f, RequiredScore);

	if (bUseSpatial && bLogAttackPassSpatialEvaluation && IsValid(OutReceiver) && OutScore < RequiredScore)
	{
		UE_LOG(LogTemp, Log, TEXT("[BotPass2] REJECT_TACTICAL_SCORE passer=%s score=%.1f required=%.1f"),
			*BallCarrier->GetName(), OutScore, RequiredScore);
	}
	return IsValid(OutReceiver) && OutScore >= RequiredScore;
}

void ASoccerMatchManager::BeginBotPassTrace5(ASoccerAICharacter* Passer, ASoccerCharacterBase* Receiver,
    const FVector& Target, ESoccerAttackPassType Type, bool bAerial, const FBotPassPlan5& Plan)
{
    FinishBotPassTrace5(TEXT("SUPERSEDED"));
    if ((!bEnableBotPassReceptionCoordination5 && !bLogBotPassResults5) || !Plan.bValid ||
        !GetWorld() || !IsValid(Passer) || !IsValid(Receiver) || !IsValid(SoccerBall) ||
        MatchPlayState != ESoccerMatchPlayState::Playing || IsRestartContextActive() || !IsMatchPeriodGameplayActive()) return;
    FBotPassTrace5& Trace = BotPassTrace5;
    Trace.Id = ++NextBotPassTraceId5;
    BotPassHintReasons51.Reset();
    Trace.Passer = Passer;
    Trace.Receiver = Receiver;
    Trace.Target = Target;
    Trace.Plan = Plan;
    Trace.Type = Type;
    Trace.bAerial = bAerial;
    Trace.DecisionTime = GetWorld()->GetTimeSeconds();
    if (bLogBotPassResults5)
    {
        const TCHAR* TypeText = Type == ESoccerAttackPassType::ForwardSpace ? TEXT("FORWARD_SPACE") :
            Type == ESoccerAttackPassType::RetentionSpace ? TEXT("RETENTION_SPACE") : TEXT("TO_FEET");
        UE_LOG(LogTemp, Log, TEXT("[BotPass5] Id=%d PLAN passer=%s receiver=%s type=%s mode=%s predTime=%.2f predContact=%.2f continuity=%.2f margin=%.2f receiveAt=%s"),
            Trace.Id, *Passer->GetName(), *Receiver->GetName(), TypeText, bAerial ? TEXT("AEREO") : TEXT("NORMAL"),
            Plan.ReceptionTime, Plan.ContactDelay, Plan.Continuity, Plan.Margin, *Plan.Reception.ToCompactString());
    }
}

void ASoccerMatchManager::NotifyBotPassKick5(ASoccerAICharacter* Passer, ASoccerBall* Ball,
    const FVector& Target, bool bAerial, const FVector& ExecutedTarget, float SpeedBeforeError, float SpeedAfterError)
{
    FBotPassTrace5& Trace = BotPassTrace5;
    // Called only after the target-kick launch serial changes. Works with immediate and deferred kicks.
    if (!Trace.Id || Trace.KickTime >= 0.0f || Trace.Passer.Get() != Passer ||
        !Trace.Receiver.IsValid() || !IsValid(Ball) || Ball != SoccerBall || !GetWorld() ||
        Trace.bAerial != bAerial || !Trace.Target.Equals(Target, 1.0f)) return;
    Trace.KickTime = GetWorld()->GetTimeSeconds();
    Trace.LaunchSerial = Ball->GetTargetKickLaunchSerial();
    Trace.LaunchRevision = Ball->GetTrajectoryRevision();
    Trace.SpeedAtKick = Trace.Receiver->GetVelocity().Size2D();
    Trace.MinimumSpeed = Trace.SpeedAtKick;
    if (bLogBotPassResults5)
    {
        UE_LOG(LogTemp, Log, TEXT("[BotPass5] Id=%d KICK delay=%.3f receiverSpeed=%.0f ballSpeedXY=%.0f"),
            Trace.Id, Trace.KickTime - Trace.DecisionTime, Trace.SpeedAtKick, Ball->GetBallPhysicsVelocity().Size2D());
    }
    if (bLogBotPassDiagnostics51)
    {
        UE_LOG(LogTemp, Log, TEXT("[BotPass51] Id=%d LAUNCH targetErrorXY=%.1f targetErrorZ=%.1f speedBefore=%.1f speedAfter=%.1f velocity=%s serial=%u revision=%d"),
            Trace.Id, FVector::Dist2D(Target, ExecutedTarget), ExecutedTarget.Z - Target.Z, SpeedBeforeError, SpeedAfterError,
            *Ball->GetBallPhysicsVelocity().ToCompactString(), Trace.LaunchSerial, Trace.LaunchRevision);
    }
}

void ASoccerMatchManager::LogBotPassKickIssue51(const ASoccerAICharacter* Passer, const FVector& Target,
    bool bAerial, const TCHAR* Reason, const ASoccerBall* Ball) const
{
    const FBotPassTrace5& Trace = BotPassTrace5;
    if (!bLogBotPassDiagnostics51 || !Trace.Id || Trace.KickTime >= 0.0f || !IsValid(Passer) ||
        Trace.Passer.Get() != Passer || Trace.bAerial != bAerial || !Trace.Target.Equals(Target, 1.0f)) return;
    UE_LOG(LogTemp, Log, TEXT("[BotPass51] Id=%d KICK_ISSUE passer=%s reason=%s distanceXY=%.1f"),
        Trace.Id, *Passer->GetName(), Reason, IsValid(Ball) ? FVector::Dist2D(Passer->GetActorLocation(), Ball->GetActorLocation()) : -1.0f);
}

int32 ASoccerMatchManager::GetBotPassAerialDiagnosticId51(const ASoccerCharacterBase* Receiver, const ASoccerBall* Ball) const
{
    const FBotPassTrace5& Trace = BotPassTrace5;
    return bLogBotPassDiagnostics51 && Trace.Id && Trace.KickTime >= 0.0f && Trace.Receiver.Get() == Receiver &&
        IsValid(Ball) && Ball == SoccerBall && Ball->GetTargetKickLaunchSerial() == Trace.LaunchSerial ? Trace.Id : 0;
}

void ASoccerMatchManager::LogBotPassHintGate51(const ASoccerCharacterBase* Receiver, const TCHAR* Reason) const
{
    const FBotPassTrace5& Trace = BotPassTrace5;
    if (!bLogBotPassDiagnostics51 || !Trace.Id || !IsValid(Receiver) || Trace.Receiver.Get() != Receiver) return;
    const FName Key(Reason);
    if (BotPassHintReasons51.Contains(Key)) return;
    BotPassHintReasons51.Add(Key);
    UE_LOG(LogTemp, Log, TEXT("[BotPass51] Id=%d HINT receiver=%s reason=%s"), Trace.Id, *Receiver->GetName(), Reason);
}

bool ASoccerMatchManager::HasBotPassReceiverControl5() const
{
    const ASoccerCharacterBase* Receiver = BotPassTrace5.Receiver.Get();
    if (!IsValid(Receiver)) return false;
    if (const ASoccerAICharacter* AI = Cast<ASoccerAICharacter>(Receiver)) return AI->IsAIPossessingBall() && AI->GetControlledAIBall() == SoccerBall;
    if (const AThirdPersonCppCharacter* Human = Cast<AThirdPersonCppCharacter>(Receiver)) return Human->HasHumanLogicalBallControl();
    return false;
}

void ASoccerMatchManager::NotifyBotPassAerialContact52(const ASoccerCharacterBase* Receiver, const ASoccerBall* Ball,
    int32 Surface, float RecoveryDelay)
{
    FBotPassTrace5& Trace = BotPassTrace5;
    if (!Trace.Id || Trace.KickTime < 0.0f || Trace.TouchTime < 0.0f || Trace.Receiver.Get() != Receiver ||
        !IsValid(Receiver) || !IsValid(Ball) || Ball != SoccerBall || Ball->GetTargetKickLaunchSerial() != Trace.LaunchSerial ||
        LastTouchCharacter != Receiver || !GetWorld() || GetWorld()->GetTimeSeconds() - Trace.TouchTime > 0.10f) return;
    Trace.bAerialContactConfirmed52 = true;
    Trace.ControlWait52 = FMath::Clamp(RecoveryDelay + 1.0f, 1.0f, 2.5f);
    if (bLogBotPassDiagnostics51)
    {
        UE_LOG(LogTemp, Log, TEXT("[BotPass52] Id=%d AERIAL_FOLLOWUP receiver=%s surface=%d recovery=%.3f wait=%.3f"),
            Trace.Id, *Receiver->GetName(), Surface, RecoveryDelay, Trace.ControlWait52);
    }
}

void ASoccerMatchManager::FinishBotPassTrace5(const TCHAR* Outcome, bool bControlled)
{
    FBotPassTrace5& Trace = BotPassTrace5;
    if (!Trace.Id) return;
    // A first intentional receiver touch is a completed contact even if control is not subsequently observed.
    const bool bTouched = Trace.TouchTime >= 0.0f;
    if (bTouched && !bControlled) bControlled = HasBotPassReceiverControl5();
    if (bLogBotPassResults5)
    {
        UE_LOG(LogTemp, Log, TEXT("[BotPass5] Id=%d END passer=%s receiver=%s mode=%s outcome=%s reason=%s kicked=%d receiverTouch=%d control=%d predTime=%.2f actualTime=%.2f errorXY=%.0f speedKick=%.0f minSpeed=%.0f speedTouch=%.0f"),
            Trace.Id, *GetNameSafe(Trace.Passer.Get()), *GetNameSafe(Trace.Receiver.Get()), Trace.bAerial ? TEXT("AEREO") : TEXT("NORMAL"),
            bTouched ? TEXT("RECEIVER_TOUCH") : Outcome, Outcome, Trace.KickTime >= 0.0f ? 1 : 0, bTouched ? 1 : 0,
            bControlled ? 1 : 0, Trace.Plan.ReceptionTime,
            bTouched ? Trace.TouchTime - Trace.DecisionTime : -1.0f,
            bTouched ? FVector::Dist2D(Trace.TouchLocation, Trace.Plan.Reception) : -1.0f,
            Trace.SpeedAtKick, Trace.MinimumSpeed, Trace.SpeedAtTouch);
    }
    Trace = FBotPassTrace5();
}

void ASoccerMatchManager::ObserveBotPassTouch5(ASoccerCharacterBase* Toucher, bool bIntentional, bool bOffside)
{
    FBotPassTrace5& Trace = BotPassTrace5;
    if (!Trace.Id || !IsValid(Toucher) || !Trace.Receiver.IsValid() || !Trace.Passer.IsValid() || !GetWorld()) return;
    if (Trace.KickTime < 0.0f) { FinishBotPassTrace5(TEXT("TOUCH_BEFORE_KICK")); return; }
    if (Trace.TouchTime >= 0.0f)
    {
        if (Trace.bAerialContactConfirmed52 && bIntentional && !bOffside && Trace.Receiver.Get() == Toucher)
        {
            // The regular possession path registers the second legal touch BEFORE
            // setting logical control. Observe that result on the following update.
            if (bLogBotPassDiagnostics51)
            {
                UE_LOG(LogTemp, Log, TEXT("[BotPass52] Id=%d FOLLOWUP_TOUCH receiver=%s"), Trace.Id, *Toucher->GetName());
            }
            return;
        }
        FinishBotPassTrace5(bOffside ? TEXT("FOLLOWUP_OFFSIDE") : TEXT("NEXT_TOUCH"));
        return;
    }
    if (bOffside) { FinishBotPassTrace5(TEXT("OFFSIDE")); return; }
    const bool bIntended = Trace.Receiver.Get() == Toucher;
    const bool bOpponent = Toucher->GetTeam() != Trace.Passer->GetTeam();
    if (bLogBotPassResults5)
    {
        UE_LOG(LogTemp, Log, TEXT("[BotPass5] Id=%d TOUCH actor=%s kind=%s intended=%d opponent=%d kickToTouch=%.3f"),
            Trace.Id, *Toucher->GetName(), bIntentional ? TEXT("INTENTIONAL") : TEXT("PASSIVE"),
            bIntended ? 1 : 0, bOpponent ? 1 : 0, GetWorld()->GetTimeSeconds() - Trace.KickTime);
    }
    if (!bIntentional)
    {
        if (bLogBotPassDiagnostics51 && bIntended)
        {
            FSoccerAerialDebugSnapshot Snapshot51;
            const bool bSnapshot51 = Toucher->GetAerialDebugSnapshot(Snapshot51);
            UE_LOG(LogTemp, Log, TEXT("[BotPass51] Id=%d PASSIVE_RECEIVER actor=%s phase=%d action=%d snapshot=%d montage=%.3f window=%d headDist=%.1f chestDist=%.1f ball=%s revision=%d"),
                Trace.Id, *Toucher->GetName(), static_cast<int32>(Toucher->GetAerialActionPhase()),
                static_cast<int32>(Toucher->GetActiveAerialActionType()), bSnapshot51 ? 1 : 0,
                bSnapshot51 ? Snapshot51.MontagePosition : -1.0f, bSnapshot51 && Snapshot51.bContactWindowActive ? 1 : 0,
                bSnapshot51 ? Snapshot51.BallToHeadDistance : -1.0f, bSnapshot51 ? Snapshot51.BallToChestDistance : -1.0f,
                *(IsValid(SoccerBall) ? SoccerBall->GetActorLocation() : Toucher->GetActorLocation()).ToCompactString(),
                IsValid(SoccerBall) ? SoccerBall->GetTrajectoryRevision() : -1);
        }
        FinishBotPassTrace5(bOpponent ? TEXT("OPPONENT_DEFLECTION") : bIntended ? TEXT("RECEIVER_DEFLECTION") : TEXT("TEAM_DEFLECTION"));
        return;
    }
    if (!bIntended)
    {
        FinishBotPassTrace5(Toucher == Trace.Passer.Get() ? TEXT("PASSER_RETOUCH") :
            bOpponent ? TEXT("OPPONENT_INTERCEPTION") : TEXT("OTHER_TEAMMATE_TOUCH"));
        return;
    }
    Trace.TouchTime = GetWorld()->GetTimeSeconds();
    Trace.TouchLocation = IsValid(SoccerBall) ? SoccerBall->GetActorLocation() : Toucher->GetActorLocation();
    Trace.SpeedAtTouch = Toucher->GetVelocity().Size2D();
    Trace.MinimumSpeed = FMath::Min(Trace.MinimumSpeed, Trace.SpeedAtTouch);
    if (HasBotPassReceiverControl5()) FinishBotPassTrace5(TEXT("RECEIVER_TOUCH"), true);
}

void ASoccerMatchManager::UpdateBotPassTrace5()
{
    FBotPassTrace5& Trace = BotPassTrace5;
    if (!Trace.Id) return;
    if (!bEnableBotPassReceptionCoordination5 && !bLogBotPassResults5) { Trace = FBotPassTrace5(); return; }
    if (!Trace.Receiver.IsValid() || !Trace.Passer.IsValid() || !IsValid(SoccerBall) || !GetWorld())
    { FinishBotPassTrace5(TEXT("INVALID_ACTOR")); return; }
    const float Now = GetWorld()->GetTimeSeconds();
    if (MatchPlayState != ESoccerMatchPlayState::Playing || IsRestartContextActive() ||
        IsBallOutOfPlayDelayActive() || !IsMatchPeriodGameplayActive())
    { FinishBotPassTrace5(TEXT("PLAY_INTERRUPTED")); return; }
    if (Trace.KickTime < 0.0f)
    {
        if ((!Trace.Passer->IsAIKickMontageActive() && Now - Trace.DecisionTime > 0.10f) ||
            Now - Trace.DecisionTime > FMath::Max(5.0f, Trace.Plan.ContactDelay + 2.0f))
        { FinishBotPassTrace5(TEXT("KICK_NOT_OBSERVED")); }
        return;
    }
    if (Trace.TouchTime >= 0.0f)
    {
        if (HasBotPassReceiverControl5()) FinishBotPassTrace5(TEXT("RECEIVER_TOUCH"), true);
        else if (Trace.bAerialContactConfirmed52 && SoccerBall->GetTargetKickLaunchSerial() != Trace.LaunchSerial)
            FinishBotPassTrace5(TEXT("FOLLOWUP_LAUNCH"));
        else if (Now - Trace.TouchTime >= Trace.ControlWait52) FinishBotPassTrace5(TEXT("CONTROL_NOT_OBSERVED"));
        return;
    }
    if (SoccerBall->GetTargetKickLaunchSerial() != Trace.LaunchSerial)
    { FinishBotPassTrace5(TEXT("OTHER_LAUNCH")); return; }
    Trace.MinimumSpeed = FMath::Min(Trace.MinimumSpeed, Trace.Receiver->GetVelocity().Size2D());
    if (Now - Trace.KickTime > FMath::Clamp(Trace.Plan.ReceptionTime - Trace.Plan.ContactDelay + 1.0f, 2.25f, 5.0f))
    { FinishBotPassTrace5(TEXT("NO_TOUCH_TIMEOUT")); }
}

bool ASoccerMatchManager::TryGetBotPassReceptionHint5(const ASoccerCharacterBase* Receiver,
    const ASoccerBall* Ball, FBotPassReceptionHint5& OutHint) const
{
    OutHint = FBotPassReceptionHint5();
    const FBotPassTrace5& Trace = BotPassTrace5;
    // Never steer the human, a defender chasing a loose ball, or an aerial animation.
    // Aerial passes use the established aerial interception logic; the optional ground hint
    // is restricted to normal forward-space passes with a predicted safety surplus.
    if (!Trace.Id || Trace.Receiver.Get() != Receiver || !IsValid(Receiver)) return false;
    auto Reject51 = [&](const TCHAR* Reason) { LogBotPassHintGate51(Receiver, Reason); return false; };
    if (!bEnableBotPassReceptionCoordination5) return Reject51(TEXT("DISABLED"));
    if (Trace.KickTime < 0.0f || Trace.TouchTime >= 0.0f) return Reject51(TEXT("NOT_IN_FLIGHT"));
    if (Trace.bAerial || Trace.Type != ESoccerAttackPassType::ForwardSpace) return Reject51(TEXT("MODE_OR_TYPE"));
    if (Trace.Plan.Margin < 0.25f) return Reject51(TEXT("PLAN_MARGIN"));
    if (!Cast<ASoccerAICharacter>(Receiver) || Receiver->IsPlayerControlled()) return Reject51(TEXT("NOT_BOT"));
    if (!IsValid(Ball) || Ball != SoccerBall || !GetWorld()) return Reject51(TEXT("INVALID_BALL"));
    if (Ball->GetTargetKickLaunchSerial() != Trace.LaunchSerial || Ball->GetTrajectoryRevision() != Trace.LaunchRevision)
        return Reject51(TEXT("TRAJECTORY_CHANGED"));
    if (OpenPlayPasser != Trace.Passer.Get() || OpenPlayIntendedReceiver != Receiver || !IsOpenPlayPassIntentValid())
        return Reject51(TEXT("INTENT_NOT_VALID"));
    if (PendingOffsideRestrictedPlayers.Contains(const_cast<ASoccerCharacterBase*>(Receiver))) return Reject51(TEXT("OFFSIDE"));
    const SoccerPassShared::FBotReceptionPolicy5 Policy = SoccerPassShared::BuildBotReceptionPolicy5(
        Receiver->GetPlayerProfileAnticipationAlpha(), Receiver->GetPlayerProfileOffBallPositioningAlpha(),
        Receiver->GetPlayerProfileDecisionMakingAlpha());
    if (GetWorld()->GetTimeSeconds() - Trace.KickTime < Policy.ReactionTime) return Reject51(TEXT("REACTION"));
    LogBotPassHintGate51(Receiver, TEXT("READY"));
    OutHint.Id = Trace.Id;
    OutHint.Reception = Trace.Plan.Reception;
    OutHint.MaxExtraTime = Policy.ExtraTravelTime;
    OutHint.ContinuityWeight = Policy.ContinuityWeight;
    OutHint.Manager = this;
    return true;
}

void ASoccerMatchManager::LogBotPassReceptionChoice5(int32 Id, const FVector& First, const FVector& Selected,
    float ExtraTime, float QualityGain) const
{
    if (!bLogBotPassResults5 || BotPassTrace5.Id != Id || LastBotPassChoiceLogId5 == Id) return;
    LastBotPassChoiceLogId5 = Id;
    UE_LOG(LogTemp, Log, TEXT("[BotPass5] Id=%d CHOICE receiver=%s first=%s selected=%s extra=%.3f gain=%.3f"),
        Id, *GetNameSafe(BotPassTrace5.Receiver.Get()), *First.ToCompactString(), *Selected.ToCompactString(), ExtraTime, QualityGain);
}

bool ASoccerMatchManager::IsBotPassReceptionSampleSafe5(const ASoccerCharacterBase* Receiver,
    const FVector& Location, float BallTime) const
{
    if (!IsValid(Receiver) || Location.ContainsNaN() || !FMath::IsFinite(BallTime)) return false;
    const FVector Inside = IsValid(SoccerField) ? SoccerField->ClampWorldLocationInsidePitch(Location, 0.0f)
        : SoccerFieldDimensions::ClampLocationInsidePitch(Location, 0.0f);
    return FVector::Dist2D(Inside, Location) <= 5.0f &&
        GetEarliestOpponentArrivalTimeToLocation(Receiver->GetTeam(), Location) - BallTime >= 0.20f;
}

void ASoccerMatchManager::BeginHumanRequestedPassTrace(ASoccerAICharacter* Passer,
	AThirdPersonCppCharacter* Human, const FHumanRequestedPassSelection& Selection, bool bAerial)
{
	FinishHumanRequestedPassTrace(TEXT("SUPERSEDED"));
	if (!bLogHumanPassRequestResults || !GetWorld() || !IsValid(Passer) || !IsValid(Human)) return;
	HumanRequestedPassTrace = FHumanRequestedPassTrace();
	FHumanRequestedPassTrace& Trace = HumanRequestedPassTrace;
	Trace.Id = ++NextHumanRequestedPassTraceId;
	Trace.Passer = Passer;
	Trace.Human = Human;
	Trace.Prediction = Selection;
	Trace.bAerial = bAerial;
	Trace.DecisionTime = GetWorld()->GetTimeSeconds();
	Trace.PreviousSpeed = Human->GetVelocity().Size2D();
	UE_LOG(LogTemp, Log, TEXT("[HumanPassResult] Id=%d PLAN Type=%s Intent=%s PredContinuity=%.2f PredReceiveTime=%.2f PredReceiveAt=%s"),
		Trace.Id, bAerial ? TEXT("AEREO") : TEXT("TERRESTRE"), *Selection.Intent, Selection.Continuity,
		Selection.ReceptionTime, *Selection.Reception.ToCompactString());
}

void ASoccerMatchManager::NotifyHumanRequestedPassKick(ASoccerAICharacter* Passer, ASoccerBall* Ball,
	const FVector& PlannedTarget, bool bAerial)
{
	FHumanRequestedPassTrace& Trace = HumanRequestedPassTrace;
	if (!Trace.Id || Trace.KickTime >= 0.0f || Trace.Passer.Get() != Passer || Ball != SoccerBall ||
		Trace.bAerial != bAerial || !Trace.Human.IsValid() || !GetWorld() ||
		!Trace.Prediction.Target.Equals(PlannedTarget, 1.0f)) return;
	Trace.KickTime = GetWorld()->GetTimeSeconds();
	Trace.SpeedAtKick = Trace.Human->GetVelocity().Size2D();
	Trace.PreviousSpeed = Trace.SpeedAtKick;
	Trace.MinimumSpeed = Trace.SpeedAtKick;
	UE_LOG(LogTemp, Log, TEXT("[HumanPassResult] Id=%d KICK ActualContact=%.3f PredContact=%.3f HumanSpeed=%.0f BallSpeedXY=%.0f"),
		Trace.Id, Trace.KickTime - Trace.DecisionTime, Trace.Prediction.ContactDelay, Trace.SpeedAtKick,
		Ball->GetBallPhysicsVelocity().Size2D());
}

void ASoccerMatchManager::ObserveHumanRequestedPassTouch(ASoccerCharacterBase* Character,
	bool bIntentional, bool bOffside)
{
	FHumanRequestedPassTrace& Trace = HumanRequestedPassTrace;
	if (!Trace.Id || !IsValid(Character) || !Trace.Human.IsValid() || !GetWorld()) return;
	if (bOffside)
	{
		FinishHumanRequestedPassTrace(TEXT("OFFSIDE"));
		return;
	}
	if (Trace.KickTime < 0.0f)
	{
		FinishHumanRequestedPassTrace(TEXT("TOUCH_BEFORE_KICK"));
		return;
	}
	if (Character != Trace.Human.Get())
	{
		const bool bSameTeam = Character->GetTeam() == Trace.Human->GetTeam();
		FinishHumanRequestedPassTrace(Trace.FirstTouchTime >= 0.0f ? TEXT("OTHER_TOUCH_AFTER_HUMAN") :
			(Character == Trace.Passer.Get() ? TEXT("PASSER_RETOUCH") :
			(bSameTeam ? TEXT("OTHER_TEAMMATE_TOUCH") : TEXT("OPPONENT_TOUCH"))));
		return;
	}
	if (Trace.FirstTouchTime >= 0.0f) return;
	Trace.FirstTouchTime = GetWorld()->GetTimeSeconds();
	Trace.bIntentionalTouch = bIntentional;
	Trace.SpeedBeforeTouch = Trace.PreviousSpeed;
	Trace.SpeedAtTouch = Trace.Human->GetVelocity().Size2D();
	Trace.MinimumSpeed = FMath::Min(Trace.MinimumSpeed, Trace.SpeedAtTouch);
	Trace.TouchBallLocation = IsValid(SoccerBall) ? SoccerBall->GetActorLocation() : Character->GetActorLocation();
	UE_LOG(LogTemp, Log, TEXT("[HumanPassResult] Id=%d HUMAN_TOUCH Kind=%s DecisionToTouch=%.3f KickToTouch=%.3f SpeedBefore=%.0f SpeedAt=%.0f ActualAt=%s"),
		Trace.Id, bIntentional ? TEXT("INTENTIONAL") : TEXT("PASSIVE"), Trace.FirstTouchTime - Trace.DecisionTime,
		Trace.FirstTouchTime - Trace.KickTime, Trace.SpeedBeforeTouch, Trace.SpeedAtTouch, *Trace.TouchBallLocation.ToCompactString());
}

void ASoccerMatchManager::UpdateHumanRequestedPassTrace()
{
	FHumanRequestedPassTrace& Trace = HumanRequestedPassTrace;
	if (!Trace.Id) return;
	if (!bLogHumanPassRequestResults) { Trace = FHumanRequestedPassTrace(); return; }
	if (!Trace.Human.IsValid() || !Trace.Passer.IsValid() || !IsValid(SoccerBall) || !GetWorld())
	{
		FinishHumanRequestedPassTrace(TEXT("INVALID_ACTOR"));
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (MatchPlayState != ESoccerMatchPlayState::Playing || IsRestartContextActive() ||
		IsBallOutOfPlayDelayActive() || !IsMatchPeriodGameplayActive())
	{
		FinishHumanRequestedPassTrace(TEXT("PLAY_INTERRUPTED"));
		return;
	}
	if (Trace.KickTime < 0.0f)
	{
		if (!Trace.Passer->IsAIKickMontageActive() && Now - Trace.DecisionTime > 0.10f)
			FinishHumanRequestedPassTrace(TEXT("KICK_NOT_OBSERVED"));
		else if (Now - Trace.DecisionTime > FMath::Max(5.0f, Trace.Prediction.ContactDelay + 2.0f))
			FinishHumanRequestedPassTrace(TEXT("KICK_TIMEOUT"));
		return;
	}
	if (Trace.FirstTouchTime >= 0.0f)
	{
		if (Trace.Human->HasHumanLogicalBallControl()) FinishHumanRequestedPassTrace(TEXT("HUMAN_CONTROL"), true);
		else if (Now - Trace.FirstTouchTime >= 0.50f) FinishHumanRequestedPassTrace(TEXT("HUMAN_TOUCH_NO_CONTROL"));
		return;
	}
	if (Trace.Human->HasHumanLogicalBallControl())
	{
		// Do not invent a contact timestamp for a control transition that was not registered.
		FinishHumanRequestedPassTrace(TEXT("HUMAN_CONTROL_NO_REGISTERED_TOUCH"), true);
		return;
	}
	Trace.PreviousSpeed = Trace.Human->GetVelocity().Size2D();
	Trace.MinimumSpeed = FMath::Min(Trace.MinimumSpeed, Trace.PreviousSpeed);
	if (Now - Trace.KickTime > FMath::Clamp(HumanPassRequestPredictionHorizon, 0.5f, 5.0f) + 1.0f)
		FinishHumanRequestedPassTrace(TEXT("NO_TOUCH_TIMEOUT"));
}

void ASoccerMatchManager::FinishHumanRequestedPassTrace(const TCHAR* Outcome, bool bControlled)
{
	FHumanRequestedPassTrace& Trace = HumanRequestedPassTrace;
	if (!Trace.Id) return;
	if (bLogHumanPassRequestResults)
	{
		const bool bTouched = Trace.FirstTouchTime >= 0.0f;
		const float ActualTime = bTouched ? Trace.FirstTouchTime - Trace.DecisionTime : -1.0f;
		const float ErrorXY = bTouched ? FVector::Dist2D(Trace.TouchBallLocation, Trace.Prediction.Reception) : -1.0f;
		UE_LOG(LogTemp, Log, TEXT("[HumanPassResult] Id=%d END Outcome=%s HumanTouch=%d ControlConfirmed=%d PredTime=%.2f ActualTime=%.2f ErrorXY=%.0f SpeedKick=%.0f MinSpeed=%.0f SpeedTouch=%.0f"),
			Trace.Id, Outcome, bTouched ? 1 : 0, bControlled ? 1 : 0, Trace.Prediction.ReceptionTime, ActualTime, ErrorXY,
			Trace.KickTime >= 0.0f ? Trace.SpeedAtKick : -1.0f,
			Trace.KickTime >= 0.0f ? Trace.MinimumSpeed : -1.0f, bTouched ? Trace.SpeedAtTouch : -1.0f);
	}
	Trace = FHumanRequestedPassTrace();
}

void ASoccerMatchManager::UpdateHumanPassRequestState()
{
	if (ActiveHumanPassRequestType == ESoccerHumanPassRequestType::None)
	{
		return;
	}

	if (!bEnableHumanPassRequests || !IsValid(ActiveHumanPassRequestingHuman))
	{
		ClearActiveHumanPassRequest(
			TEXT("Pedido de pase desactivado"),
			FLinearColor(0.68f, 0.68f, 0.68f, 1.0f),
			false
		);
		return;
	}

	if (ActiveHumanPassRequestingHuman->HasHumanLogicalBallControl())
	{
		ClearActiveHumanPassRequest(
			TEXT("Pedido de pase desactivado: el humano recibio la pelota"),
			FLinearColor(0.55f, 0.85f, 1.0f, 1.0f),
			true
		);
		return;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return;
	}

	const float AutoCancelTime =
		FMath::Max(0.0f, HumanPassRequestAutoCancelTime);

	if (
		AutoCancelTime > 0.0f &&
		World->GetTimeSeconds() - LastHumanPassRequestInputTime >= AutoCancelTime
	)
	{
		ClearActiveHumanPassRequest(
			TEXT("Pedido de pase vencido"),
			FLinearColor(1.0f, 0.65f, 0.15f, 1.0f),
			true
		);
	}
}

void ASoccerMatchManager::ClearActiveHumanPassRequest(
	const FString& FeedbackMessage,
	const FLinearColor& FeedbackColor,
	bool bShowFeedback
)
{
	ActiveHumanPassRequestType = ESoccerHumanPassRequestType::None;
	ActiveHumanPassRequestingHuman = nullptr;
	LastHumanPassRequestInputTime = -1000.0f;
	LastHumanPassRequestEvaluationTime = -1000.0f;
	LastHumanPassRequestEvaluatedPasser = nullptr;

	if (bShowFeedback && !FeedbackMessage.IsEmpty())
	{
		SetHumanPassRequestHUDBrief(
			FeedbackMessage,
			FeedbackColor
		);
	}
}

void ASoccerMatchManager::SetHumanPassRequestHUDBrief(
	const FString& Message,
	const FLinearColor& Color
)
{
	HumanPassRequestHUDBriefText = Message;
	HumanPassRequestHUDBriefColor = Color;

	const UWorld* World = GetWorld();
	const float CurrentTime =
		World != nullptr
		? World->GetTimeSeconds()
		: 0.0f;

	HumanPassRequestHUDBriefExpireTime =
		CurrentTime +
		FMath::Max(0.1f, HumanPassRequestHUDBriefDuration);
}

bool ASoccerMatchManager::ShouldShowHumanPassRequestHUD() const
{
	return bShowHumanPassRequestHUD;
}

bool ASoccerMatchManager::HasActiveHumanPassRequest() const
{
	return
		ActiveHumanPassRequestType != ESoccerHumanPassRequestType::None &&
		IsValid(ActiveHumanPassRequestingHuman);
}

ESoccerHumanPassRequestType
ASoccerMatchManager::GetActiveHumanPassRequestType() const
{
	return
		HasActiveHumanPassRequest()
		? ActiveHumanPassRequestType
		: ESoccerHumanPassRequestType::None;
}

float ASoccerMatchManager::GetActiveHumanPassRequestRemainingTime() const
{
	if (!HasActiveHumanPassRequest())
	{
		return 0.0f;
	}

	const float AutoCancelTime =
		FMath::Max(0.0f, HumanPassRequestAutoCancelTime);

	if (AutoCancelTime <= 0.0f)
	{
		return -1.0f;
	}

	const UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return AutoCancelTime;
	}

	return FMath::Max(
		0.0f,
		AutoCancelTime -
		(World->GetTimeSeconds() - LastHumanPassRequestInputTime)
	);
}

bool ASoccerMatchManager::GetHumanPassRequestHUDBrief(
	FString& OutMessage,
	FLinearColor& OutColor
) const
{
	OutMessage.Reset();
	OutColor = FLinearColor::White;

	if (!bShowHumanPassRequestHUD || HumanPassRequestHUDBriefText.IsEmpty())
	{
		return false;
	}

	const UWorld* World = GetWorld();

	if (
		World != nullptr &&
		World->GetTimeSeconds() > HumanPassRequestHUDBriefExpireTime
	)
	{
		return false;
	}

	OutMessage = HumanPassRequestHUDBriefText;
	OutColor = HumanPassRequestHUDBriefColor;
	return true;
}

ASoccerAICharacter* ASoccerMatchManager::FindCurrentHumanPassRequestPasser(
	const AThirdPersonCppCharacter* RequestingHuman
) const
{
	if (!IsValid(RequestingHuman))
	{
		return nullptr;
	}

	ASoccerAICharacter* Passer =
		Cast<ASoccerAICharacter>(PossessingCharacter);

	if (
		IsValid(Passer) &&
		Passer->IsAIPossessingBall() &&
		Passer->GetTeam() == RequestingHuman->GetTeam()
	)
	{
		return Passer;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return nullptr;
	}

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (
			IsValid(Candidate) &&
			Candidate->GetTeam() == RequestingHuman->GetTeam() &&
			Candidate->IsAIPossessingBall()
		)
		{
			return Candidate;
		}
	}

	return nullptr;
}

void ASoccerMatchManager::ShowHumanPassRequestDebugMessage(
	const FString& Message,
	const FColor& Color
)
{
	SetHumanPassRequestHUDBrief(
		Message,
		FLinearColor(Color)
	);

	ASoccerDebugManager::Message(
		this, ESoccerDebugCategory::MatchRules,
		Message, Color);
}

bool ASoccerMatchManager::IsHumanPassRequestIntentWindowOpen() const
{
	const UWorld* World = GetWorld();
	return HasActiveHumanPassRequest() && World != nullptr &&
		World->GetTimeSeconds() - LastHumanPassRequestInputTime <
		FMath::Max(0.0f, HumanPassRequestInitialDecisionDelay);
}

bool ASoccerMatchManager::ShouldWaitForHumanPassRequestIntent(
	const ASoccerAICharacter* Passer
) const
{
	if (!bEnableHumanPassRequests || !IsHumanPassRequestIntentWindowOpen() ||
		!IsValid(Passer) || !IsValid(SoccerBall) ||
		MatchPlayState != ESoccerMatchPlayState::Playing || IsRestartContextActive() ||
		!Passer->IsAIPossessingBall() || Passer->IsAIKickMontageActive() ||
		Passer->GetTeam() != ActiveHumanPassRequestingHuman->GetTeam() ||
		Passer->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
		Passer->IsGoalkeeperHoldingBall() || Passer->IsGoalkeeperActionActive() ||
		Passer->IsAIDribbleTurnAutoPassActive() || Passer->IsAerialActionLocked())
	{
		return false;
	}

	if (IsAIPassReceiverOffside(Passer, ActiveHumanPassRequestingHuman, 0.0f, false)) return false;

	// Do not reserve the ball for an out-of-range request or a pressured carrier.
	const float MaxReach = FMath::Max(HumanPassRequestMinDistance + 1.0f,
		HumanPassRequestMaxDistance) + FMath::Max(0.0f, HumanPassRequestMaximumLeadDistance);
	return FVector::Dist2D(Passer->GetActorLocation(), ActiveHumanPassRequestingHuman->GetActorLocation()) <= MaxReach &&
		CountOpponentsAroundLocation(Passer->GetTeam(), Passer->GetActorLocation(),
			FMath::Max(0.0f, HumanPassRequestPasserPressureRadius)) == 0;
}

namespace
{
	// Project the manual runner's continued movement, accelerating toward the current input speed.
	// Shared actual arrival estimator is still used independently as a reachability test.
	float PredictRequestedPassRunDistance(const AThirdPersonCppCharacter* Human,
		const FVector& RunDirection, float IntentSpeed, float Time)
	{
		Time = FMath::Max(0.0f, Time);
		const UCharacterMovementComponent* Movement = Human->GetCharacterMovement();
		const FVector Input = Human->GetRequestedPassMovementInputWorld();
		if (Movement == nullptr || Input.IsNearlyZero() || RunDirection.IsNearlyZero())
		{
			return FMath::Max(0.0f, IntentSpeed) * Time;
		}
		const float DesiredSpeed = FMath::Max(0.0f, Movement->GetMaxSpeed() * Input.Size2D());
		const float InitialSpeed = FMath::Clamp(FVector::DotProduct(Human->GetVelocity(), RunDirection), 0.0f, DesiredSpeed);
		const float Acceleration = FMath::Max(1.0f, Movement->MaxAcceleration);
		return SoccerPassShared::PredictAcceleratingRunDistance(InitialSpeed, DesiredSpeed, Acceleration, Time);
	}

	float RequestedPassContinuity(const AThirdPersonCppCharacter* Human, const FVector& RunDirection,
		float IntentSpeed, const FVector& Location, float Time)
	{
		if (RunDirection.IsNearlyZero())
		{
			return 1.0f;
		}
		const float Expected = PredictRequestedPassRunDistance(Human, RunDirection, IntentSpeed, Time);
		return SoccerPassShared::ScoreRunningContinuity(Human->GetActorLocation(), RunDirection,
			IntentSpeed, Expected, Location);
	}
}

FVector ASoccerMatchManager::BuildHumanRequestedPassTargetLocation(
	const ASoccerAICharacter* Passer,
	const AThirdPersonCppCharacter* RequestingHuman,
	ESoccerHumanPassRequestType RequestType,
	FString& OutIntent,
	float& OutIntentSpeed,
	FVector& OutRunDirection,
	FVector& OutSearchDirection,
	float& OutUnclampedLead
) const
{
	OutIntent = TEXT("TO_FEET");
	OutIntentSpeed = 0.0f;
	OutRunDirection = FVector::ZeroVector;
	OutSearchDirection = FVector::ZeroVector;
	OutUnclampedLead = 0.0f;
	if (!IsValid(Passer) || !IsValid(RequestingHuman))
	{
		return FVector::ZeroVector;
	}

	const FVector HumanLocation = RequestingHuman->GetActorLocation();
	FVector HumanVelocity = RequestingHuman->GetVelocity();
	HumanVelocity.Z = 0.0f;
	const FVector WorldInput = RequestingHuman->GetRequestedPassMovementInputWorld();
	const bool bHasInput = !WorldInput.IsNearlyZero();
	const float ActualSpeed = HumanVelocity.Size2D();
	FVector Direction = FVector::ZeroVector;
	float IntentSpeed = 0.0f;

	if (bHasInput)
	{
		// Prefer new input to residual velocity when the player starts or changes direction.
		Direction = WorldInput.GetSafeNormal2D();
		const UCharacterMovementComponent* Movement = RequestingHuman->GetCharacterMovement();
		const float DesiredSpeed = Movement != nullptr
			? Movement->GetMaxSpeed() * WorldInput.Size2D() : ActualSpeed;
		IntentSpeed = FMath::Max(FVector::DotProduct(HumanVelocity, Direction),
			DesiredSpeed * FMath::Clamp(HumanPassRequestInputSpeedFraction, 0.0f, 1.0f));
	}
	else if (ActualSpeed > FMath::Max(0.0f, HumanPassRequestStationarySpeed))
	{
		Direction = HumanVelocity.GetSafeNormal2D();
		IntentSpeed = ActualSpeed;
	}

	FVector TargetLocation = HumanLocation;
	if (!Direction.IsNearlyZero() && IntentSpeed > FMath::Max(KINDA_SMALL_NUMBER, HumanPassRequestStationarySpeed))
	{
		OutRunDirection = Direction;
		const FVector AttackDirection = GetFieldAttackDirectionForTeam(Passer->GetTeam()).GetSafeNormal2D();
		const float LongitudinalDot = FVector::DotProduct(Direction, AttackDirection);
		const float IntentDot = FMath::Clamp(HumanPassRequestLongitudinalIntentDot, 0.01f, 1.0f);
		const float Bias = FMath::Clamp(HumanPassRequestLongitudinalBias, 0.0f, 0.5f);
		if (LongitudinalDot >= IntentDot)
		{
			OutIntent = TEXT("FORWARD_SPACE");
			Direction = (Direction * (1.0f - Bias) + AttackDirection * Bias).GetSafeNormal2D();
		}
		else if (LongitudinalDot <= -IntentDot)
		{
			OutIntent = TEXT("BACKWARD_SPACE");
			Direction = (Direction * (1.0f - Bias) - AttackDirection * Bias).GetSafeNormal2D();
		}
		else
		{
			OutIntent = TEXT("LATERAL_SPACE");
		}

		OutSearchDirection = Direction;
		const bool bAerial = RequestType == ESoccerHumanPassRequestType::AerialHeader;
		const float LeadTimeFloor = FMath::Max(0.0f, bAerial
			? HumanPassRequestAerialLeadTime : HumanPassRequestNormalLeadTime);
		const float RequestedSpeed = bAerial ? HumanPassRequestAerialHorizontalSpeed : HumanPassRequestNormalHorizontalSpeed;
		const float MinTravel = FMath::Max(0.05f, bAerial ? HumanPassRequestAerialMinTravelTime : HumanPassRequestNormalMinTravelTime);
		const float MaxTravel = FMath::Max(MinTravel, bAerial ? HumanPassRequestAerialMaxTravelTime : HumanPassRequestNormalMaxTravelTime);
		const float MaxLead = FMath::Max(0.0f, HumanPassRequestMaximumLeadDistance);
		const float Horizon = FMath::Clamp(HumanPassRequestPredictionHorizon, 0.5f, 5.0f);
		const FVector PassOrigin = IsValid(SoccerBall) ? SoccerBall->GetActorLocation() : Passer->GetActorLocation();

		// Solve the coupled distance/time approximately; physical previews validate the result later.
		// Initial request delay already elapsed. Only the estimated contact delay is added here.
		for (int32 Iteration = 0; Iteration < 4; ++Iteration)
		{
			const FVector Aim = ClampHumanRequestedPassTarget(TargetLocation, RequestingHuman, RequestType);
			float ContactDelay = 0.0f;
			float NominalSpeed = RequestedSpeed;
			Passer->EstimateOpenPlayKickPreparation(Aim, RequestedSpeed, ContactDelay, NominalSpeed);
			float TravelTime = FMath::Clamp(FVector::Dist2D(PassOrigin, Aim) / FMath::Max(100.0f, NominalSpeed), MinTravel, MaxTravel);
			if (IsValid(SoccerBall))
			{
				float EstimatedTravel = 0.0f;
				if (SoccerBall->EstimateTargetKickTravelTime(Aim, NominalSpeed, MinTravel, MaxTravel, bAerial, EstimatedTravel))
				{
					TravelTime = EstimatedTravel;
				}
			}
			const float TotalTime = FMath::Min(Horizon, FMath::Max(LeadTimeFloor, ContactDelay + TravelTime));
			OutUnclampedLead = FMath::Min(MaxLead, PredictRequestedPassRunDistance(RequestingHuman, OutRunDirection, IntentSpeed, TotalTime));
			TargetLocation = HumanLocation + Direction * OutUnclampedLead;
		}
	}
	OutIntentSpeed = IntentSpeed;

	return ClampHumanRequestedPassTarget(TargetLocation, RequestingHuman, RequestType);
}

FVector ASoccerMatchManager::ClampHumanRequestedPassTarget(
	const FVector& Target, const AThirdPersonCppCharacter* RequestingHuman,
	ESoccerHumanPassRequestType RequestType) const
{
	FVector TargetLocation = Target;

	const float SafeFieldInset =
		FMath::Max(0.0f, HumanPassRequestFieldInset);

	if (IsValid(SoccerField))
	{
		TargetLocation =
			SoccerField->ClampWorldLocationInsidePitch(TargetLocation, SafeFieldInset);
	}
	else
	{
		TargetLocation = SoccerFieldDimensions::ClampLocationInsidePitch(
			TargetLocation,
			SafeFieldInset
		);
	}

	if (RequestType == ESoccerHumanPassRequestType::AerialHeader)
	{
		float GroundZ = RequestingHuman->GetActorLocation().Z - 96.0f;

		if (const UCapsuleComponent* Capsule =
			RequestingHuman->GetCapsuleComponent())
		{
			GroundZ =
				RequestingHuman->GetActorLocation().Z -
				Capsule->GetScaledCapsuleHalfHeight();
		}

		TargetLocation.Z =
			GroundZ +
			FMath::Clamp(
				HumanPassRequestAerialArrivalHeight,
				100.0f,
				260.0f
			);
	}
	else if (IsValid(SoccerBall))
	{
		TargetLocation.Z = SoccerBall->GetActorLocation().Z;
	}

	return TargetLocation;
}

bool ASoccerMatchManager::IsHumanRequestedPassSafe(
	const ASoccerAICharacter* Passer,
	const AThirdPersonCppCharacter* RequestingHuman,
	ESoccerHumanPassRequestType RequestType,
	const FVector& PassTargetLocation,
	float& OutSafetyScore,
	FString& OutRejectReason
) const
{
	OutSafetyScore = 0.0f;
	OutRejectReason.Reset();

	if (!IsValid(Passer) || !IsValid(RequestingHuman))
	{
		OutRejectReason = TEXT("solicitud invalida");
		return false;
	}

	if (PassTargetLocation.IsNearlyZero())
	{
		OutRejectReason = TEXT("no se pudo calcular el destino");
		return false;
	}

	if (!CanCharacterBePassReceiverNow(Passer, RequestingHuman))
	{
		OutRejectReason = TEXT("el humano no puede recibir ahora");
		return false;
	}

	const float PassDistance = FVector::Dist2D(
		Passer->GetActorLocation(),
		PassTargetLocation
	);

	const float MinimumDistance =
		FMath::Max(0.0f, HumanPassRequestMinDistance);

	const float MaximumDistance =
		FMath::Max(MinimumDistance + 1.0f, HumanPassRequestMaxDistance);

	if (PassDistance < MinimumDistance)
	{
		OutRejectReason = TEXT("el humano esta demasiado cerca");
		return false;
	}

	if (PassDistance > MaximumDistance)
	{
		OutRejectReason = TEXT("el humano esta demasiado lejos");
		return false;
	}

	const ESoccerTeam Team = Passer->GetTeam();

	const int32 OpponentsPressuringPasser =
		CountOpponentsAroundLocation(
			Team,
			Passer->GetActorLocation(),
			FMath::Max(0.0f, HumanPassRequestPasserPressureRadius)
		);

	const int32 OpponentsAtCriticalReceiverDistance =
		CountOpponentsAroundLocation(
			Team,
			PassTargetLocation,
			FMath::Max(
				0.0f,
				HumanPassRequestCriticalReceiverPressureRadius
			)
		);

	if (OpponentsAtCriticalReceiverDistance > 0)
	{
		OutRejectReason =
			TEXT("un rival llegaria pegado al receptor");
		return false;
	}

	const int32 OpponentsNearReceiver =
		CountOpponentsAroundLocation(
			Team,
			PassTargetLocation,
			FMath::Max(0.0f, HumanPassRequestReceiverPressureRadius)
		);

	const float LaneHalfWidth =
		RequestType == ESoccerHumanPassRequestType::AerialHeader
		? HumanPassRequestAerialLaneHalfWidth
		: HumanPassRequestNormalLaneHalfWidth;

	const bool bLaneBlocked =
		IsOpponentBlockingLaneBetweenLocations(
			Team,
			IsValid(SoccerBall) ? SoccerBall->GetActorLocation() : Passer->GetActorLocation(),
			PassTargetLocation,
			FMath::Max(0.0f, LaneHalfWidth)
		);

	/*
	 * A normal pass cannot safely cross a clearly occupied ground lane.
	 * An aerial request may still clear a narrow blocker, so it receives a
	 * penalty instead of an automatic rejection.
	 */
	if (
		bLaneBlocked &&
		RequestType == ESoccerHumanPassRequestType::Normal
	)
	{
		OutRejectReason = TEXT("la linea del pase esta bloqueada");
		return false;
	}

	const float DistanceAlpha = FMath::Clamp(
		(PassDistance - MinimumDistance) /
		FMath::Max(1.0f, MaximumDistance - MinimumDistance),
		0.0f,
		1.0f
	);

	float SafetyScore = 1.0f;
	SafetyScore -= OpponentsNearReceiver * 0.22f;
	SafetyScore -= DistanceAlpha * 0.12f;
	SafetyScore -= OpponentsPressuringPasser * FMath::Clamp(HumanPassRequestPasserPressurePenalty, 0.0f, 1.0f);

	if (bLaneBlocked)
	{
		SafetyScore -= 0.22f;
	}

	SafetyScore = FMath::Clamp(SafetyScore, 0.0f, 1.0f);
	OutSafetyScore = SafetyScore;

	const float RequiredSafetyScore =
		RequestType == ESoccerHumanPassRequestType::AerialHeader
		? HumanPassRequestAerialMinimumSafetyScore
		: HumanPassRequestNormalMinimumSafetyScore;

	if (SafetyScore < FMath::Clamp(RequiredSafetyScore, 0.0f, 1.0f))
	{
		OutRejectReason = TEXT("el riesgo de intercepcion es demasiado alto");
		return false;
	}

	return true;
}

bool ASoccerMatchManager::FindBestHumanRequestedPassTarget(
	const ASoccerAICharacter* Passer, const AThirdPersonCppCharacter* RequestingHuman,
	ESoccerHumanPassRequestType RequestType, FHumanRequestedPassSelection& OutSelection) const
{
	OutSelection = FHumanRequestedPassSelection();
	if (!IsValid(Passer) || !IsValid(RequestingHuman) || !IsValid(SoccerBall))
	{
		OutSelection.RejectReason = TEXT("solicitud invalida");
		return false;
	}
	if (IsAIPassReceiverOffside(Passer, RequestingHuman))
    {
        OutSelection.RejectReason = TEXT("receptor en posicion adelantada");
        return false;
    }
    TMap<float, bool> PredictedOffsideByDelay;
    const FVector HumanLocation = RequestingHuman->GetActorLocation();
	const FVector BallOrigin = SoccerBall->GetActorLocation();
	const ESoccerTeam Team = Passer->GetTeam();
	const FVector AttackDirection = GetFieldAttackDirectionForTeam(Team).GetSafeNormal2D();
	FVector RunDirection, SearchDirection;
	float BaseLead = 0.0f;
	const FVector BaseTarget = BuildHumanRequestedPassTargetLocation(Passer, RequestingHuman, RequestType,
		OutSelection.Intent, OutSelection.IntentSpeed, RunDirection, SearchDirection, BaseLead);
	OutSelection.Target = BaseTarget;
	OutSelection.LeadDistance = FVector::Dist2D(HumanLocation, BaseTarget);
	const bool bSpace = !RunDirection.IsNearlyZero();
	const bool bAerial = RequestType == ESoccerHumanPassRequestType::AerialHeader;
	const float RequestedSpeed = bAerial ? HumanPassRequestAerialHorizontalSpeed : HumanPassRequestNormalHorizontalSpeed;
	const float MinTravel = FMath::Max(0.05f, bAerial ? HumanPassRequestAerialMinTravelTime : HumanPassRequestNormalMinTravelTime);
	const float MaxTravel = FMath::Max(MinTravel, bAerial ? HumanPassRequestAerialMaxTravelTime : HumanPassRequestNormalMaxTravelTime);
	const float Horizon = FMath::Clamp(HumanPassRequestPredictionHorizon, 0.5f, 5.0f);
	const float Angle = FMath::Clamp(HumanPassRequestCandidateHalfAngle, 0.0f, 60.0f);
	const float MaxLead = FMath::Max(0.0f, HumanPassRequestMaximumLeadDistance);
	const float ContinuityWeight = FMath::Clamp(HumanPassRequestContinuityWeight, 0.0f, 2.0f);
	const float MinimumContinuity = FMath::Clamp(HumanPassRequestMinimumRunningContinuity, 0.0f, 1.0f);
	const float DesiredContinuity = FMath::Clamp(HumanPassRequestDesiredRunningContinuity, MinimumContinuity, 1.0f);
	const bool bPressureFallback = bSpace && bHumanPassRequestAllowPressureFallback &&
		CountOpponentsAroundLocation(Team, Passer->GetActorLocation(),
			FMath::Max(0.0f, HumanPassRequestPasserPressureRadius)) > 0;
	const float ReceptionRadius = FMath::Clamp(HumanPassRequestReceptionSearchRadius, 50.0f, 500.0f);
	const float ReceiverTolerance = FMath::Clamp(HumanPassRequestReceiverArrivalTolerance, 0.0f, 0.5f);
	const float OpponentTolerance = FMath::Clamp(HumanPassRequestOpponentArrivalTolerance, 0.0f, 0.5f);
	const UCapsuleComponent* HumanCapsule = RequestingHuman->GetCapsuleComponent();
	const float GroundZ = HumanLocation.Z - (HumanCapsule ? HumanCapsule->GetScaledCapsuleHalfHeight() : 96.0f);

	// Recheck after pitch clamping: do not turn a forward/backward request into its opposite.
	auto RespectsRun = [&](const FVector& Location)
	{
		if (!bSpace) return true;
		const FVector Offset = Location - HumanLocation;
		const FVector Direction = Offset.GetSafeNormal2D();
		if (FVector::DotProduct(Offset, RunDirection) < 20.0f ||
			FVector::DotProduct(Direction, RunDirection) < 0.50f ||
			Offset.Size2D() > MaxLead + 1.0f) return false;
		const float AttackDot = FVector::DotProduct(Direction, AttackDirection);
		return (OutSelection.Intent != TEXT("FORWARD_SPACE") || AttackDot > 0.0f) &&
			(OutSelection.Intent != TEXT("BACKWARD_SPACE") || AttackDot < 0.0f);
	};

	struct FCandidate
	{
		FVector Target = FVector::ZeroVector;
		float Safety = 0.0f;
		float ContactDelay = 0.0f;
		float NominalSpeed = 0.0f;
		float Rank = 0.0f;
	};
	TArray<FCandidate> Candidates;
	TArray<FVector> SeenTargets;
	auto AddCandidate = [&](const FVector& Target)
	{
		if (!RespectsRun(Target)) return;
		for (const FVector& Seen : SeenTargets)
		{
			if (FVector::Dist2D(Seen, Target) < 20.0f) return;
		}
		SeenTargets.Add(Target);
		++OutSelection.Generated;
		FCandidate Candidate;
		Candidate.Target = Target;
		FString RejectReason;
		if (!IsHumanRequestedPassSafe(Passer, RequestingHuman, RequestType, Target, Candidate.Safety, RejectReason))
		{
			if (RejectReason == TEXT("la linea del pase esta bloqueada")) ++OutSelection.BlockedLanes;
			if (OutSelection.RejectReason.IsEmpty()) OutSelection.RejectReason = RejectReason;
			return;
		}
		Passer->EstimateOpenPlayKickPreparation(Target, RequestedSpeed, Candidate.ContactDelay, Candidate.NominalSpeed);
        if (Candidate.ContactDelay > KINDA_SMALL_NUMBER)
        {
            const bool* Cached = PredictedOffsideByDelay.Find(Candidate.ContactDelay);
            const bool bOffside = Cached ? *Cached : IsAIPassReceiverOffside(Passer, RequestingHuman, Candidate.ContactDelay);
            if (!Cached) PredictedOffsideByDelay.Add(Candidate.ContactDelay, bOffside);
            if (bOffside)
            {
                if (OutSelection.RejectReason.IsEmpty()) OutSelection.RejectReason = TEXT("riesgo de fuera de juego al golpear");
                return;
            }
        }
		float NominalTravel = 0.0f;
		if (!SoccerBall->EstimateTargetKickTravelTime(Target, Candidate.NominalSpeed, MinTravel, MaxTravel, bAerial, NominalTravel))
		{
			if (OutSelection.RejectReason.IsEmpty()) OutSelection.RejectReason = TEXT("no se pudo estimar el golpeo");
			return;
		}
		const float NominalContinuity = RequestedPassContinuity(RequestingHuman, RunDirection, OutSelection.IntentSpeed,
			Target, Candidate.ContactDelay + NominalTravel);
		const float TacticalAlignment = bSpace ? FVector::DotProduct((Target - HumanLocation).GetSafeNormal2D(), SearchDirection) : 1.0f;
		Candidate.Rank = Candidate.Safety + ContinuityWeight * NominalContinuity + 0.08f * TacticalAlignment;
		Candidates.Add(Candidate);
		++OutSelection.StaticValid;
	};

	AddCandidate(BaseTarget);
	if (bSpace && BaseLead > KINDA_SMALL_NUMBER)
	{
		const float Angles[] = {0.0f, -0.5f * Angle, 0.5f * Angle, -Angle, Angle};
		const float Scales[] = {1.0f, 0.75f, 0.50f, 1.25f, 1.50f};
		for (float OffsetAngle : Angles)
		{
			const FVector Direction = SearchDirection.RotateAngleAxis(OffsetAngle, FVector::UpVector).GetSafeNormal2D();
			for (float Scale : Scales)
			{
				const FVector Target = ClampHumanRequestedPassTarget(HumanLocation + Direction * FMath::Min(MaxLead, BaseLead * Scale),
					RequestingHuman, RequestType);
				AddCandidate(Target);
			}
		}
	}
	if (Candidates.Num() == 0)
	{
		if (OutSelection.RejectReason.IsEmpty()) OutSelection.RejectReason = TEXT("no hay un espacio compatible con la carrera");
		return false;
	}
	Candidates.Sort([](const FCandidate& A, const FCandidate& B) { return A.Rank > B.Rank; });
	const int32 InitialBudget = FMath::Min(Candidates.Num(), FMath::Clamp(HumanPassRequestMaxTrajectoryCandidates, 1, 25));
	const int32 ExpandedBudget = FMath::Max(InitialBudget, FMath::Clamp(HumanPassRequestExpandedTrajectoryBudget, 1, 29));
	const int32 RefinementLimit = FMath::Clamp(HumanPassRequestMaxPhysicalRefinements, 0, 4);
	TArray<FVector> PhysicalSuggestions;
	bool bFound = false;
	int32 BestTier = -1;
	// Use the existing nominal ranking for the first batch; only then spend more
	// prediction work if none of those trajectories follows the sustained run well.
	for (int32 CandidateIndex = 0; CandidateIndex < ExpandedBudget; ++CandidateIndex)
	{
		if (CandidateIndex == InitialBudget)
		{
			if (!bSpace || (bFound && !OutSelection.bEmergency && OutSelection.Continuity >= DesiredContinuity)) break;
			// The first batch has measured playable flight times. Re-project the
			// runner using those times rather than the capped nominal kick time.
			const int32 OldCount = Candidates.Num();
			for (const FVector& Suggestion : PhysicalSuggestions)
			{
				if (OutSelection.RefinedGenerated >= RefinementLimit) break;
				const int32 Before = OutSelection.Generated;
				AddCandidate(Suggestion);
				OutSelection.RefinedGenerated += OutSelection.Generated - Before;
			}
			// Reserve the next previews for novel physical refinements, then resume
			// the remaining nominal ranking. No candidate is simulated twice.
			if (Candidates.Num() > OldCount)
			{
				TArray<FCandidate> Tail;
				for (int32 I = OldCount; I < Candidates.Num(); ++I) Tail.Add(Candidates[I]);
				Tail.Sort([](const FCandidate& A, const FCandidate& B) { return A.Rank > B.Rank; });
				for (int32 I = InitialBudget; I < OldCount; ++I) Tail.Add(Candidates[I]);
				Candidates.SetNum(InitialBudget);
				Candidates.Append(Tail);
			}
		}
		if (CandidateIndex >= Candidates.Num()) break;
		const FCandidate& Candidate = Candidates[CandidateIndex];
		++OutSelection.Predicted;
		TArray<FSoccerBallTrajectorySample> Samples;
		if (Candidate.ContactDelay >= Horizon || !SoccerBall->BuildPredictedTargetKickTrajectory(Candidate.Target,
			Candidate.NominalSpeed, MinTravel, MaxTravel, bAerial, Horizon - Candidate.ContactDelay,
			FMath::Clamp(HumanPassRequestPredictionSampleInterval, 0.05f, 0.25f), Samples))
		{
			++OutSelection.NoReception;
			continue;
		}
		bool bCandidateValid = false;
		bool bIntercepted = false;
		float PathMargin = 2.0f;
		float ClosestPlayableDistance = BIG_NUMBER;
		float MeasuredTime = -1.0f;
		for (const FSoccerBallTrajectorySample& Sample : Samples)
		{
			if (Sample.TimeFromNow <= KINDA_SMALL_NUMBER) continue;
			const FVector Inside = IsValid(SoccerField) ? SoccerField->ClampWorldLocationInsidePitch(Sample.Location, 0.0f)
				: SoccerFieldDimensions::ClampLocationInsidePitch(Sample.Location, 0.0f);
			if (Sample.bHitObstacle || Sample.bTrajectoryTerminated || FVector::Dist2D(Inside, Sample.Location) > 5.0f) break;
			const float BallTime = Candidate.ContactDelay + Sample.TimeFromNow;
			const float Height = Sample.Location.Z - GroundZ;
			if (Height < 0.0f || Height > 260.0f) continue;
			// Check the timed, playable portion of the route, not the airborne apex.
			// Ignore the launch origin itself; the existing physical kick contact checks still apply.
			if (FVector::Dist2D(BallOrigin, Sample.Location) < 100.0f) continue;
			const float OpponentArrival = GetEarliestOpponentArrivalTimeToLocation(Team, Sample.Location);
			const float Margin = SoccerPassShared::OpponentArrivalMargin(OpponentArrival, BallTime);
			PathMargin = FMath::Min(PathMargin, Margin);
			if (Margin < -OpponentTolerance)
			{
				bIntercepted = true;
				break; // later samples cannot undo a previous interception
			}
			// For aerial requests require body/head height; do not silently turn them into a ground reception.
			if (bAerial ? (Height < 82.0f || Sample.Velocity.Z > 30.0f) : Height > 155.0f) continue;
			const float DistanceToAim = FVector::Dist2D(Candidate.Target, Sample.Location);
			if (bSpace && CandidateIndex < InitialBudget && DistanceToAim <= 2.0f * ReceptionRadius &&
				DistanceToAim < ClosestPlayableDistance)
			{
				ClosestPlayableDistance = DistanceToAim;
				MeasuredTime = BallTime;
			}
			if (DistanceToAim > ReceptionRadius || !RespectsRun(Sample.Location)) continue;
			if (!bSpace && FVector::Dist2D(HumanLocation, Sample.Location) > 150.0f) continue;
			const float ReceiverArrival = RequestingHuman->EstimateArrivalTimeToLocation(Sample.Location);
			SoccerPassShared::FReceptionTiming Timing;
			if (!SoccerPassShared::EvaluateReceptionTiming(BallTime, ReceiverArrival, OpponentArrival,
				Sample.bBallStopped, Horizon, ReceiverTolerance, OpponentTolerance, PathMargin, Timing)) continue;
			const float ReceptionTime = Timing.ReceptionTime;
			const float Continuity = RequestedPassContinuity(RequestingHuman, RunDirection, OutSelection.IntentSpeed, Sample.Location, ReceptionTime);
			const float Safety = Candidate.Safety;
			const float EffectiveMargin = Timing.EffectiveMargin;
			const float AimProximity = 1.0f - FMath::Clamp(FVector::Dist2D(Candidate.Target, Sample.Location) / ReceptionRadius, 0.0f, 1.0f);
			const float TacticalAlignment = bSpace ? FVector::DotProduct((Sample.Location - HumanLocation).GetSafeNormal2D(), SearchDirection) : 1.0f;
			const float Score = SoccerPassShared::ScorePassReception(Safety, ContinuityWeight, Continuity,
				EffectiveMargin, AimProximity, TacticalAlignment, ReceptionTime);
			bCandidateValid = true; // physical viability, independent of tactical quality
			if (bSpace && Continuity < MinimumContinuity) ++OutSelection.LowContinuitySamples;
			if (EffectiveMargin < 0.0f) ++OutSelection.NegativeMarginSamples;
			// Keep stationary receptions unchanged. A running pass must normally
			// preserve continuity and not concede the arrival race. Pressure allows
			// a low-continuity escape, never a negative temporal margin.
			const bool bRegular = !bSpace || (Continuity >= MinimumContinuity && EffectiveMargin >= 0.0f);
			const bool bEmergency = !bRegular && bPressureFallback && EffectiveMargin >= 0.0f;
			if (!bRegular && !bEmergency) continue;
			const int32 Tier = bRegular ? (bSpace && Continuity >= DesiredContinuity ? 2 : 1) : 0;
			if (!bFound || Tier > BestTier || (Tier == BestTier && Score > OutSelection.Score))
			{
				bFound = true;
				BestTier = Tier;
				OutSelection.bEmergency = bEmergency;
				OutSelection.Target = Candidate.Target;
				OutSelection.Reception = Sample.Location;
				OutSelection.LeadDistance = FVector::Dist2D(HumanLocation, Candidate.Target);
				OutSelection.SafetyScore = Safety;
				OutSelection.Score = Score;
				OutSelection.ContactDelay = Candidate.ContactDelay;
				OutSelection.BallTravelTime = Sample.TimeFromNow;
				OutSelection.ReceiverArrivalTime = ReceiverArrival;
				OutSelection.ReceptionTime = ReceptionTime;
				OutSelection.OpponentMargin = EffectiveMargin;
				OutSelection.Continuity = Continuity;
			}
			// Keep looking for a better running encounter, but a rival after an already
			// valid reception cannot retroactively invalidate that reception.
		}
		if (bSpace && CandidateIndex < InitialBudget && MeasuredTime > 0.0f && RefinementLimit > 0)
		{
			const float PhysicalLead = FMath::Min(MaxLead, PredictRequestedPassRunDistance(
				RequestingHuman, RunDirection, OutSelection.IntentSpeed, MeasuredTime));
			// A direct running projection and a projection in the candidate's safe direction.
			// AddCandidate will recheck distance, direction, pitch, lane and duplicates.
			PhysicalSuggestions.Add(ClampHumanRequestedPassTarget(HumanLocation + RunDirection * PhysicalLead,
				RequestingHuman, RequestType));
			PhysicalSuggestions.Add(ClampHumanRequestedPassTarget(HumanLocation +
				(Candidate.Target - HumanLocation).GetSafeNormal2D() * PhysicalLead, RequestingHuman, RequestType));
		}
		if (bCandidateValid) ++OutSelection.Valid;
		else if (bIntercepted) ++OutSelection.Intercepted;
		else ++OutSelection.NoReception;
	}
	if (bFound)
	{
		OutSelection.RejectReason.Reset();
		return true;
	}
	if (OutSelection.Valid > 0)
	{
		OutSelection.RejectReason = TEXT("sin recepcion al espacio con continuidad y margen suficientes");
	}
	else
	{
		OutSelection.RejectReason = OutSelection.Intercepted > 0 && OutSelection.NoReception == 0
			? TEXT("los rivales alcanzarian la trayectoria antes de recibir") : TEXT("sin encuentro seguro previsto entre pelota y humano");
	}
	return false;
}

bool ASoccerMatchManager::ToggleHumanPassRequest(
	AThirdPersonCppCharacter* RequestingHuman,
	ESoccerHumanPassRequestType RequestType
)
{
	if (!bEnableHumanPassRequests || !IsValid(RequestingHuman))
	{
		return false;
	}

	if (
		RequestType != ESoccerHumanPassRequestType::Normal &&
		RequestType != ESoccerHumanPassRequestType::AerialHeader
	)
	{
		return false;
	}

	// Pressing the already active key toggles the request off.
	if (
		ActiveHumanPassRequestingHuman == RequestingHuman &&
		ActiveHumanPassRequestType == RequestType
	)
	{
		const TCHAR* TypeText =
			RequestType == ESoccerHumanPassRequestType::AerialHeader
			? TEXT("aereo")
			: TEXT("terrestre");

		ClearActiveHumanPassRequest(
			FString::Printf(
				TEXT("Pedido %s desactivado"),
				TypeText
			),
			FLinearColor(0.68f, 0.68f, 0.68f, 1.0f),
			true
		);
		return true;
	}

	if (RequestingHuman->HasHumanLogicalBallControl())
	{
		ClearActiveHumanPassRequest(
			TEXT("No puedes pedir un pase mientras posees la pelota"),
			FLinearColor(1.0f, 0.65f, 0.15f, 1.0f),
			true
		);
		return false;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	ActiveHumanPassRequestType = RequestType;
	ActiveHumanPassRequestingHuman = RequestingHuman;
	LastHumanPassRequestInputTime = World->GetTimeSeconds();
	LastHumanPassRequestEvaluationTime = -1000.0f;
	LastHumanPassRequestEvaluatedPasser = nullptr;

	const TCHAR* TypeText =
		RequestType == ESoccerHumanPassRequestType::AerialHeader
		? TEXT("AEREO")
		: TEXT("TERRESTRE");

	ShowHumanPassRequestDebugMessage(
		FString::Printf(
			TEXT("Pedido %s activo"),
			TypeText
		),
		RequestType == ESoccerHumanPassRequestType::AerialHeader
		? FColor(255, 205, 75)
		: FColor(80, 210, 255)
	);

	if (bLogHumanPassRequestIntent)
	{
		UE_LOG(LogTemp, Log, TEXT("[HumanPass] Requested=%s Delay=%.2f"),
			TypeText, FMath::Max(0.0f, HumanPassRequestInitialDecisionDelay));
	}

	// The common execution gate below enforces the delay even for this direct call.
	if (ASoccerAICharacter* Passer =
		FindCurrentHumanPassRequestPasser(RequestingHuman))
	{
		TryExecuteActiveHumanPassRequest(Passer);
	}
	else
	{
		ShowHumanPassRequestDebugMessage(
			FString::Printf(
				TEXT("Pedido %s activo: esperando posesion de un companero"),
				TypeText
			),
			FColor(180, 210, 255)
		);
	}

	return true;
}

bool ASoccerMatchManager::TryExecuteActiveHumanPassRequest(
	ASoccerAICharacter* Passer
)
{
	if (!HasActiveHumanPassRequest() || !IsValid(Passer))
	{
		return false;
	}

	AThirdPersonCppCharacter* RequestingHuman =
		ActiveHumanPassRequestingHuman;

	if (!IsValid(RequestingHuman))
	{
		ClearActiveHumanPassRequest(
			TEXT("Pedido de pase desactivado"),
			FLinearColor(0.68f, 0.68f, 0.68f, 1.0f),
			false
		);
		return false;
	}

	if (
		MatchPlayState != ESoccerMatchPlayState::Playing ||
		IsRestartContextActive() ||
		!IsValid(SoccerBall) ||
		!Passer->IsAIPossessingBall() ||
		Passer->GetTeam() != RequestingHuman->GetTeam()
	)
	{
		return false;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	// Never consume an evaluation cooldown during the initial intent window.
	if (IsHumanPassRequestIntentWindowOpen())
	{
		return false;
	}

	const float CurrentTime = World->GetTimeSeconds();
	const float EvaluationCooldown =
		FMath::Max(0.0f, HumanPassRequestCooldown);

	if (
		LastHumanPassRequestEvaluatedPasser == Passer &&
		CurrentTime - LastHumanPassRequestEvaluationTime < EvaluationCooldown
	)
	{
		return false;
	}

	LastHumanPassRequestEvaluatedPasser = Passer;
	LastHumanPassRequestEvaluationTime = CurrentTime;

	if (
		Passer->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
		Passer->IsGoalkeeperHoldingBall() ||
		Passer->IsGoalkeeperActionActive() ||
		Passer->IsAIKickMontageActive() ||
		Passer->IsAIDribbleTurnAutoPassActive() ||
		Passer->IsAerialActionLocked()
	)
	{
		ShowHumanPassRequestDebugMessage(
			TEXT("Pedido activo: el companero no puede pasar ahora"),
			FColor::Orange
		);
		return false;
	}

    // Keep the request alive: the normal possession approach brings the bot
    // into physical range before another attempt. Never register a phantom touch.
    if (bEnableOpenPlayPassContactPreparation52 && !Passer->IsReadyForOpenPlayPass52(SoccerBall)) return false;
	const ESoccerHumanPassRequestType RequestType =
		ActiveHumanPassRequestType;

	FHumanRequestedPassSelection Selection;
	if (!FindBestHumanRequestedPassTarget(Passer, RequestingHuman, RequestType, Selection))
	{
		if (bLogHumanPassRequestIntent)
		{
			UE_LOG(LogTemp, Log, TEXT("[HumanPass] Intent=%s Speed=%.0f Lead=%.0f Target=%s Candidates=%d Static=%d Predicted=%d Valid=%d Blocked=%d Intercepted=%d NoReception=%d Rejected=%s"),
				*Selection.Intent, Selection.IntentSpeed, Selection.LeadDistance, *Selection.Target.ToCompactString(),
				Selection.Generated, Selection.StaticValid, Selection.Predicted, Selection.Valid, Selection.BlockedLanes,
				Selection.Intercepted, Selection.NoReception, *Selection.RejectReason);
		}
		if (bLogHumanPassRequestIntent)
		{
			UE_LOG(LogTemp, Log, TEXT("[HumanPassSearch3] Refined=%d LowContinuitySamples=%d NegativeMarginSamples=%d Rejected"),
				Selection.RefinedGenerated, Selection.LowContinuitySamples, Selection.NegativeMarginSamples);
		}
		ShowHumanPassRequestDebugMessage(FString::Printf(TEXT("Pedido activo, esperando: %s"), *Selection.RejectReason), FColor::Orange);
		return false;
	}
	const FVector PassTargetLocation = Selection.Target;
	const FString& PassIntent = Selection.Intent;
	const float SafetyScore = Selection.SafetyScore;

	if (!TryRegisterIntentionalBallTouch(Passer))
	{
		ShowHumanPassRequestDebugMessage(
			TEXT("Pedido activo: una regla del partido impide el pase"),
			FColor::Red
		);
		return false;
	}

	StartAttackRunReleaseForTeam(Passer->GetTeam());

	const bool bAerial = RequestType == ESoccerHumanPassRequestType::AerialHeader;
	BeginHumanRequestedPassTrace(Passer, RequestingHuman, Selection, bAerial);
	const float MinTravel = FMath::Max(0.05f, bAerial ? HumanPassRequestAerialMinTravelTime : HumanPassRequestNormalMinTravelTime);
	const float MaxTravel = FMath::Max(MinTravel, bAerial ? HumanPassRequestAerialMaxTravelTime : HumanPassRequestNormalMaxTravelTime);
	if (bAerial)
	{
		Passer->KickAIBallToAirTarget(
			PassTargetLocation,
			HumanPassRequestAerialHorizontalSpeed,
			MinTravel,
			MaxTravel
		);
	}
	else
	{
		Passer->KickAIBallToTarget(
			PassTargetLocation,
			HumanPassRequestNormalHorizontalSpeed,
			MinTravel,
			MaxTravel
		);
	}

	RegisterOpenPlayPassIntent(
		Passer,
		RequestingHuman,
		PassTargetLocation
	);


	if (ASoccerAIController* PasserController =
		Cast<ASoccerAIController>(Passer->GetController()))
	{
		PasserController->StopMovement();
	}

	const TCHAR* PassTypeText =
		RequestType == ESoccerHumanPassRequestType::AerialHeader
		? TEXT("aereo")
		: TEXT("terrestre");

	const TCHAR* IntentText = PassIntent == TEXT("FORWARD_SPACE") ? TEXT("espacio adelante")
		: PassIntent == TEXT("BACKWARD_SPACE") ? TEXT("espacio atras")
		: PassIntent == TEXT("LATERAL_SPACE") ? TEXT("espacio lateral") : TEXT("a los pies");
	if (bLogHumanPassRequestIntent)
	{
		UE_LOG(LogTemp, Log, TEXT("[HumanPass] Type=%s Intent=%s Speed=%.0f Lead=%.0f Target=%s ReceiveAt=%s Safety=%.2f Candidates=%d Static=%d Predicted=%d Valid=%d Blocked=%d Intercepted=%d NoReception=%d Contact=%.2f BallTime=%.2f HumanETA=%.2f ReceiveTime=%.2f OppMargin=%.2f Continuity=%.2f Score=%.2f Accepted"),
			PassTypeText, *PassIntent, Selection.IntentSpeed, Selection.LeadDistance, *PassTargetLocation.ToCompactString(),
			*Selection.Reception.ToCompactString(), SafetyScore, Selection.Generated, Selection.StaticValid, Selection.Predicted,
			Selection.Valid, Selection.BlockedLanes, Selection.Intercepted, Selection.NoReception, Selection.ContactDelay,
			Selection.BallTravelTime, Selection.ReceiverArrivalTime, Selection.ReceptionTime, Selection.OpponentMargin,
			Selection.Continuity, Selection.Score);
		UE_LOG(LogTemp, Log, TEXT("[HumanPassSearch3] Id=%d Refined=%d LowContinuitySamples=%d NegativeMarginSamples=%d Emergency=%d"),
			HumanRequestedPassTrace.Id, Selection.RefinedGenerated, Selection.LowContinuitySamples,
			Selection.NegativeMarginSamples, Selection.bEmergency ? 1 : 0);
	}
	ShowHumanPassRequestDebugMessage(
		FString::Printf(TEXT("Pase %s: %s | seguridad %.2f"), PassTypeText, IntentText, SafetyScore),
		FColor::Green);

	return true;
}

	bool ASoccerMatchManager::ShouldBallCarrierPreferShot(
		const ASoccerAICharacter* BallCarrier
	) const
	{
		if (!IsValid(BallCarrier))
		{
			return false;
		}

		const ESoccerTeam Team =
			BallCarrier->GetTeam();

		const float CarrierDepthAlpha =
			GetAttackDepthAlphaForLocation(
				BallCarrier->GetActorLocation(),
				Team
			);

		if (CarrierDepthAlpha < AttackDecisionShotMinDepthAlpha)
		{
			return false;
		}

		const FVector CarrierLocation =
			BallCarrier->GetActorLocation();

		const FVector ShotTarget =
			GetOpponentGoalReferenceLocation(Team);

		const bool bShotLaneBlocked =
			IsOpponentBlockingLaneBetweenLocations(
				Team,
				CarrierLocation,
				ShotTarget,
				AttackDecisionShotLaneHalfWidth
			);

		if (bShotLaneBlocked)
		{
			return false;
		}

		const int32 PressureCount =
			CountOpponentPressureAroundCarrier(
				BallCarrier,
				AttackCarrierPressureRadius
			);

		if (PressureCount >= 2)
		{
			return false;
		}

		return true;
	}

void ASoccerMatchManager::StartAttackRunReleaseForTeam(
	ESoccerTeam Team
)
{
	bAttackRunReleaseActive = true;
	AttackRunReleaseTeam = Team;

	AttackRunReleaseStartTime =
		GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;
}

void ASoccerMatchManager::ClearAttackRunRelease()
{
	bAttackRunReleaseActive = false;
	AttackRunReleaseStartTime = -1000.0f;
}

bool ASoccerMatchManager::IsAttackRunReleaseActiveForTeam(
	ESoccerTeam Team
) const
{
	if (!bAttackRunReleaseActive)
	{
		return false;
	}

	if (AttackRunReleaseTeam != Team)
	{
		return false;
	}

	const UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	const float CurrentTime =
		World->GetTimeSeconds();

	return CurrentTime - AttackRunReleaseStartTime <= AttackRunReleaseDuration;
}

bool ASoccerMatchManager::ShouldApplyOffsideSafetyToAttackOrder(
	ESoccerAIOrder CurrentOrder
) const
{
	return
		CurrentOrder == ESoccerAIOrder::AttackSupportShort ||
		CurrentOrder == ESoccerAIOrder::AttackSupportForward ||
		CurrentOrder == ESoccerAIOrder::AttackRunIntoSpace ||
		CurrentOrder == ESoccerAIOrder::AttackWideSupport;
}

bool ASoccerMatchManager::TryGetAttackFieldFrame(
	ESoccerTeam AttackingTeam,
	FVector& OutOwnGoalLocation,
	FVector& OutAttackDirection,
	float& OutFieldLength
) const
{
	OutOwnGoalLocation =
		GetOwnGoalReferenceLocation(AttackingTeam);

	const FVector OpponentGoalLocation =
		GetOwnGoalReferenceLocation(GetOppositeTeam(AttackingTeam));

	OutAttackDirection =
		OpponentGoalLocation - OutOwnGoalLocation;

	OutAttackDirection.Z = 0.0f;

	OutFieldLength =
		OutAttackDirection.Size2D();

	if (OutFieldLength <= KINDA_SMALL_NUMBER)
	{
		OutAttackDirection = FVector::ZeroVector;
		OutFieldLength = 0.0f;
		return false;
	}

	OutAttackDirection /= OutFieldLength;

	return true;
}

bool ASoccerMatchManager::TryGetOffsideSafeProgressForTeam(
	ESoccerTeam AttackingTeam,
	float& OutSafeProgress,
	FVector& OutOwnGoalLocation,
	FVector& OutAttackDirection
) const
{
	float FieldLength = 0.0f;

	if (
		!TryGetAttackFieldFrame(
			AttackingTeam,
			OutOwnGoalLocation,
			OutAttackDirection,
			FieldLength
		)
		)
	{
		return false;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	float LastFieldDefenderProgress = 0.0f;
	if (!TryGetOffsideDefenderProgress(AttackingTeam, OutOwnGoalLocation, OutAttackDirection, 0.0f, LastFieldDefenderProgress))
	{
		return false;
	}

	const float MidfieldProgress =
		FieldLength * 0.5f;

	const float SafeProgressBehindDefender =
		LastFieldDefenderProgress -
		OffsideSafetyDistanceBehindLastFieldPlayer;

	// Nunca obligamos a los bots a bajar más allá de mitad de cancha
	// por una línea defensiva demasiado alta. En mitad propia no hay offside.
	OutSafeProgress =
		FMath::Max(
			MidfieldProgress,
			SafeProgressBehindDefender
		);

	return true;
}

bool ASoccerMatchManager::ShouldConstrainAttackMoveOffsideIC32(
	const ASoccerAICharacter* SoccerAICharacter,
	ESoccerAIOrder CurrentOrder
) const
{
	if (!bEnableOffsideAwareAttackPositioning)
	{
		return false;
	}

	if (!IsValid(SoccerAICharacter))
	{
		return false;
	}

	if (!ShouldApplyOffsideSafetyToAttackOrder(CurrentOrder))
	{
		return false;
	}

	const ESoccerTeam AttackingTeam =
		SoccerAICharacter->GetTeam();

	// Cuando la pelota ya fue jugada, permitimos que los atacantes
	// rompan la línea durante una ventana corta.
	if (
		IsAttackRunReleaseActiveForTeam(AttackingTeam) &&
		(
			CurrentOrder == ESoccerAIOrder::AttackRunIntoSpace ||
			CurrentOrder == ESoccerAIOrder::AttackSupportForward ||
			CurrentOrder == ESoccerAIOrder::AttackWideSupport
			)
		)
	{
        if (!bRestrictAttackRunReleaseToPassReceiver || !bEnableOffsideRule ||
            MatchPlayState != ESoccerMatchPlayState::Playing || IsRestartContextActive())
        {
            return false;
        }
        // No team-wide permission survives a new possession. When a known
        // pass is in flight, only its intended and originally eligible receiver
        // may run beyond the defensive line.
        if (!IsValid(PossessingCharacter))
        {
            if (!bOpenPlayPassIntentActive ||
                (IsValid(OpenPlayPasser) && OpenPlayPasser->GetTeam() == AttackingTeam &&
                 OpenPlayIntendedReceiver == SoccerAICharacter && IsOpenPlayPassIntentValid() &&
                 !bOpenPlayPassAwaitingOffsideContact &&
                 !PendingOffsideRestrictedPlayers.Contains(OpenPlayIntendedReceiver)))
            {
                return false;
            }
        }
	}

    return true;
}

FVector ASoccerMatchManager::ClampAttackMoveOffsideIC32(
    const FVector& DesiredLocation, float SafeProgress,
    const FVector& OwnGoalLocation, const FVector& AttackDirection)
{
	const float DesiredProgress =
		FVector::DotProduct(
			DesiredLocation - OwnGoalLocation,
			AttackDirection
		);

	if (DesiredProgress <= SafeProgress)
	{
		return DesiredLocation;
	}

	FVector CorrectedLocation =
		DesiredLocation -
		AttackDirection * (DesiredProgress - SafeProgress);

	CorrectedLocation.Z =
		DesiredLocation.Z;

	return CorrectedLocation;
}

FVector ASoccerMatchManager::ApplyOffsideSafetyToAttackMoveLocation(
	const ASoccerAICharacter* SoccerAICharacter,
	const FVector& DesiredLocation,
	ESoccerAIOrder CurrentOrder
) const
{
    if (!ShouldConstrainAttackMoveOffsideIC32(SoccerAICharacter, CurrentOrder))
        return DesiredLocation;
    const ESoccerTeam AttackingTeam = SoccerAICharacter->GetTeam();

	float SafeProgress = 0.0f;
	FVector OwnGoalLocation = FVector::ZeroVector;
	FVector AttackDirection = FVector::ZeroVector;

	if (
		!TryGetOffsideSafeProgressForTeam(
			AttackingTeam,
			SafeProgress,
			OwnGoalLocation,
			AttackDirection
		)
		)
	{
		return DesiredLocation;
	}

    return ClampAttackMoveOffsideIC32(DesiredLocation, SafeProgress, OwnGoalLocation, AttackDirection);
}

bool ASoccerMatchManager::ShouldDebugFreezeAICharacter(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return false;
	}

	const bool bIsGoalkeeper =
		SoccerAICharacter->GetPlayerRole() ==
		ESoccerPlayerRole::Goalkeeper;

	const bool bShouldFreezeByTeam =
		(
			bDebugFreezeOpponentTeam &&
			SoccerAICharacter->GetTeam() == ESoccerTeam::OpponentTeam
			)
		||
		(
			bDebugFreezePlayerTeam &&
			SoccerAICharacter->GetTeam() == ESoccerTeam::PlayerTeam
			);

	const bool bShouldFreezeByFieldPlayerDebug =
		bDebugFreezeAllFieldPlayers &&
		!bIsGoalkeeper;

	const bool bShouldFreezeThisAI =
		bShouldFreezeByFieldPlayerDebug ||
		(
			bShouldFreezeByTeam &&
			(
				!bIsGoalkeeper ||
				!bDebugKeepGoalkeepersActiveWhenFreezing
				)
			);

	return bShouldFreezeThisAI;
}

bool ASoccerMatchManager::ShouldDebugFrozenAIReleaseBall() const
{
	return bDebugFrozenTeamReleaseBall;
}
