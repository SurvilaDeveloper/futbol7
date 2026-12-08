#include "SoccerFreeKickRestart.h"

#include "SoccerMatchManager.h"
#include "SoccerAICharacter.h"
#include "SoccerAIController.h"
#include "SoccerCharacterBase.h"
#include "ThirdPersonCppCharacter.h"
#include "SoccerBall.h"
#include "SoccerField.h"
#include "SoccerFieldDimensions.h"
#include "SoccerDebugManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

bool FSoccerFreeKickRestart::IsSupportedType(ESoccerRestartType InRestartType) const
{
	return
		InRestartType == ESoccerRestartType::OffsideFreeKick ||
		InRestartType == ESoccerRestartType::DirectFreeKick;
}

bool FSoccerFreeKickRestart::IsActive(const ASoccerMatchManager& Manager) const
{
	return
		IsSupportedType(RestartType) &&
		(
			Manager.MatchPlayState == ESoccerMatchPlayState::OffsideRestartSetup ||
			Manager.MatchPlayState == ESoccerMatchPlayState::OffsideRestartTaking
		);
}

bool FSoccerFreeKickRestart::IsTaker(
	const ASoccerMatchManager& Manager,
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return
		IsActive(Manager) &&
		!bHumanTakerClaimed &&
		IsValid(SoccerAICharacter) &&
		SoccerAICharacter == TakerAI;
}

bool FSoccerFreeKickRestart::IsHumanTaker(
	const ASoccerMatchManager& Manager,
	const AThirdPersonCppCharacter* HumanCharacter
) const
{
	return
		IsActive(Manager) &&
		bHumanTakerClaimed &&
		IsValid(HumanTaker) &&
		IsValid(HumanCharacter) &&
		HumanCharacter == HumanTaker;
}

bool FSoccerFreeKickRestart::CanHumanTakerExecute(
	const ASoccerMatchManager& Manager,
	const AThirdPersonCppCharacter* HumanCharacter
) const
{
	return
		IsHumanTaker(Manager, HumanCharacter) &&
		bHumanExecutionAuthorized &&
		!bFinalRunActive &&
		Manager.MatchPlayState == ESoccerMatchPlayState::OffsideRestartTaking;
}

bool FSoccerFreeKickRestart::IsFinalRunActiveForCharacter(
	const ASoccerMatchManager& Manager,
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return
		bFinalRunActive &&
		Manager.MatchPlayState == ESoccerMatchPlayState::OffsideRestartTaking &&
		IsValid(SoccerAICharacter) &&
		SoccerAICharacter == TakerAI;
}

ASoccerAICharacter* FSoccerFreeKickRestart::FindClosestTakerForTeam(
	ASoccerMatchManager& Manager,
	ESoccerTeam Team,
	const FVector& InRestartLocation
) const
{
	UWorld* World = Manager.GetWorld();
	if (World == nullptr)
	{
		return nullptr;
	}

	ASoccerAICharacter* BestCharacter = nullptr;
	float BestDistance = TNumericLimits<float>::Max();

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;
		if (!IsValid(Candidate) || Candidate->GetTeam() != Team)
		{
			continue;
		}

		const ESoccerPlayerRole PlayerRole = Candidate->GetPlayerRole();
		if (PlayerRole == ESoccerPlayerRole::Goalkeeper)
		{
			continue;
		}

		const float Distance = FVector::Dist2D(
			Candidate->GetActorLocation(),
			InRestartLocation
		);

		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			BestCharacter = Candidate;
		}
	}

	return BestCharacter;
}

ASoccerAICharacter* FSoccerFreeKickRestart::FindBestReceiverForTeam(
	ASoccerMatchManager& Manager,
	ESoccerTeam Team,
	const ASoccerAICharacter* RestartTaker,
	const FVector& InRestartLocation
) const
{
	UWorld* World = Manager.GetWorld();
	if (World == nullptr)
	{
		return nullptr;
	}

	ASoccerAICharacter* BestCharacter = nullptr;
	float BestScore = -TNumericLimits<float>::Max();

	const FVector OpponentGoalLocation =
		Manager.GetOwnGoalReferenceLocation(Manager.GetOppositeTeam(Team));

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;
		if (
			!IsValid(Candidate) ||
			Candidate->GetTeam() != Team ||
			Candidate == RestartTaker
		)
		{
			continue;
		}

		const ESoccerPlayerRole PlayerRole = Candidate->GetPlayerRole();
		if (PlayerRole == ESoccerPlayerRole::Goalkeeper)
		{
			continue;
		}

		const float DistanceToRestart = FVector::Dist2D(
			Candidate->GetActorLocation(),
			InRestartLocation
		);

		const float DistanceToOpponentGoal = FVector::Dist2D(
			Candidate->GetActorLocation(),
			OpponentGoalLocation
		);

		float Score =
			3000.0f -
			DistanceToRestart * 0.45f -
			DistanceToOpponentGoal * 0.12f;

		if (PlayerRole == ESoccerPlayerRole::Midfielder)
		{
			Score += 450.0f;
		}
		else if (PlayerRole == ESoccerPlayerRole::Forward)
		{
			Score += 280.0f;
		}

		if (Score > BestScore)
		{
			BestScore = Score;
			BestCharacter = Candidate;
		}
	}

	return BestCharacter;
}

bool FSoccerFreeKickRestart::IsRuntimeValid() const
{
	return IsValid(TakerAI) && IsValid(ReceiverAI);
}

bool FSoccerFreeKickRestart::Configure(
	ASoccerMatchManager& Manager,
	ESoccerRestartType InRestartType,
	ESoccerTeam InRestartTeam,
	const FVector& InRestartLocation
)
{
	if (!IsSupportedType(InRestartType))
	{
		return false;
	}

	UWorld* World = Manager.GetWorld();
	if (World == nullptr)
	{
		return false;
	}

	ResetRuntime(Manager);

	RestartType = InRestartType;
	RestartTeam = InRestartTeam;

	// The reported infringement point may be a body-contact point or inherit
	// the height of an airborne ball.  A restart only keeps its horizontal
	// position: the ball centre must rest one ball radius above the pitch.
	RestartLocation = InRestartLocation;
	const float BallRadius = IsValid(Manager.SoccerBall)
		? Manager.SoccerBall->GetBallRadiusCm()
		: 11.0f;

	if (IsValid(Manager.SoccerField))
	{
		FVector LocalRestartLocation =
			Manager.SoccerField->WorldToPitchLocal(RestartLocation);
		LocalRestartLocation.Z = BallRadius;
		RestartLocation =
			Manager.SoccerField->PitchLocalToWorld(LocalRestartLocation);
	}
	else
	{
		RestartLocation.Z = BallRadius;
	}
	SetupStartTime = World->GetTimeSeconds();

	TakerAI = FindClosestTakerForTeam(Manager, RestartTeam, RestartLocation);
	HumanTaker = Manager.FindHumanCharacterForTeam(RestartTeam);
	ReceiverAI = FindBestReceiverForTeam(
		Manager,
		RestartTeam,
		TakerAI,
		RestartLocation
	);

	if (!IsRuntimeValid())
	{
		ResetRuntime(Manager);
		return false;
	}

	return true;
}

bool FSoccerFreeKickRestart::EnterPreparation(ASoccerMatchManager& Manager)
{
	if (!IsRuntimeValid() || !IsValid(Manager.SoccerBall))
	{
		return false;
	}

	UWorld* World = Manager.GetWorld();
	if (World == nullptr)
	{
		return false;
	}

	SetupStartTime = World->GetTimeSeconds();
	Manager.PossessingCharacter = nullptr;
	Manager.PossessionTeam = ESoccerPossessionTeam::None;

	Manager.BeginRestartContext(RestartType, RestartTeam, RestartLocation);

	Manager.SoccerBall->SetPossessed(false);
	Manager.SoccerBall->StopBallKeepingPhysics();
	Manager.SoccerBall->SetActorLocation(
		RestartLocation,
		false,
		nullptr,
		ETeleportType::TeleportPhysics
	);

	// Freeze the attacking plan once for this restart. The receiver identity was
	// already selected in Configure(); here we also snapshot where it waits and
	// where the taker waits while opponents complete the required clearance.
	ReceiverHoldLocation = BuildReceiverDesiredMoveLocation(Manager);
	InitializeOpponentPositioningPlan(Manager);

	Manager.MatchPlayState = ESoccerMatchPlayState::OffsideRestartSetup;
	UpdateHumanTakerClaimDuringPreparation(Manager);
	RecalculateRunUpGeometry(Manager);

	TakerWaitingLocation = BuildTakerWaitingLocation(Manager, TakerAI);
	Manager.CaptureActiveRestartAITargetLocations(false);
	return true;
}

bool FSoccerFreeKickRestart::IsPreparationReady(ASoccerMatchManager& Manager)
{
	if (!IsRuntimeValid())
	{
		return false;
	}

    // KickDiag3.2.1: observe a stalled restart, not a new readiness rule.
    // This function is called once by the active preparation state's Tick.
    // Bucket crossings are per restart/world; no static state survives PIE.
    auto LogBlocked321 = [this, &Manager](const TCHAR* Reason)
    {
        UWorld* World = Manager.GetWorld();
        if (!World || !IsValid(Manager.SoccerBall) ||
            !Manager.SoccerBall->IsKickDiag1Enabled()) return;
        const float Now = World->GetTimeSeconds();
        const float Elapsed = Now - SetupStartTime;
        const float Dt = World->GetDeltaSeconds();
        if (!FMath::IsFinite(Elapsed) || !FMath::IsFinite(Dt) ||
            Elapsed < 15.f || Dt <= 0.f ||
            FMath::FloorToInt(Elapsed / 5.f) ==
                FMath::FloorToInt(FMath::Max(0.f, Elapsed - Dt) / 5.f)) return;

        const float RuleRadius = Manager.GetActiveRestartRestrictionRadius();
        const float BotRadius = FMath::Max(0.f, Manager.OffsideRestartOpponentRequiredDistance) +
            FMath::Max(0.f, Manager.OffsideRestartOpponentLegalBuffer);
        const bool bLive = Manager.IsActiveRestartLivePositioningActive();
        UE_LOG(LogTemp, Warning, TEXT("[Restart321] WAIT k=%d sec=%.1f why=%s"),
            static_cast<int32>(RestartType), Elapsed, Reason);
        UE_LOG(LogTemp, Display, TEXT("[Restart321] TIME now=%.2f start=%.2f"), Now, SetupStartTime);
        UE_LOG(LogTemp, Display, TEXT("[Restart321] RAD rule=%.1f bot=%.1f"), RuleRadius, BotRadius);
        UE_LOG(LogTemp, Display, TEXT("[Restart321] SPOT x=%.1f y=%.1f"), RestartLocation.X, RestartLocation.Y);
        UE_LOG(LogTemp, Display, TEXT("[Restart321] STAGE live=%d clear=%d human=%d"),
            bLive ? 1 : 0, AreOpponentsClear(Manager) ? 1 : 0, bHumanTakerClaimed ? 1 : 0);
        UE_LOG(LogTemp, Display, TEXT("[Restart321] HOLD since=%.2f need=%.2f"),
            Manager.ActiveRestartAllBotsReadySince, Manager.RestartReadyHoldTime);
        UE_LOG(LogTemp, Display, TEXT("[Restart321] REC delay=%.2f since=%.2f"),
            Manager.RestartIllegalBotEmergencyDelay, Manager.ActiveRestartLastPositioningRecoveryTime);
        UE_LOG(LogTemp, Display, TEXT("[Restart321] ESC pending=%d"), OpponentsCompletingMandatoryEscape.Num());

        int32 Illegal = 0, BufferOnly = 0, Unsettled = 0, EscapePending = 0;
        for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
        {
            ASoccerCharacterBase* Candidate = *It;
            if (!IsValid(Candidate)) continue;
            ASoccerAICharacter* Bot = Cast<ASoccerAICharacter>(Candidate);
            // Use the actual predicates, including the GK exception and bot-only buffer.
            const bool bTooClose = IsCharacterTooClose(Manager, Candidate);
            const bool bRecoveryIllegal = Manager.IsCharacterIllegalForActiveRestart(Candidate);
            const bool bBufferOnly = bTooClose && !bRecoveryIllegal;
            const bool bUnsettled = Bot && !Manager.IsActiveRestartCharacterSettled(Bot);
            const bool bEscape = Bot && OpponentsCompletingMandatoryEscape.Contains(Bot);
            Illegal += bTooClose ? 1 : 0;
            BufferOnly += bBufferOnly ? 1 : 0;
            Unsettled += bUnsettled ? 1 : 0;
            EscapePending += bEscape ? 1 : 0;
            if (!bTooClose && !bRecoveryIllegal && !bUnsettled && !bEscape) continue;

            const uint32 Id = Candidate->GetUniqueID();
            const FVector P = Candidate->GetActorLocation();
            const float Radial = FVector::Dist2D(P, RestartLocation);
            UE_LOG(LogTemp, Display, TEXT("[Restart321] BOT id=%u %s"), Id, *Candidate->GetName());
            UE_LOG(LogTemp, Display, TEXT("[Restart321] FLAGS id=%u close=%d illegal=%d band=%d"),
                Id, bTooClose ? 1 : 0, bRecoveryIllegal ? 1 : 0, bBufferOnly ? 1 : 0);
            UE_LOG(LogTemp, Display, TEXT("[Restart321] ROLE id=%u team=%d role=%d ai=%d"),
                Id, static_cast<int32>(Candidate->GetTeam()),
                static_cast<int32>(Candidate->GetPlayerRole()), Bot ? 1 : 0);
            UE_LOG(LogTemp, Display, TEXT("[Restart321] POS id=%u x=%.1f y=%.1f"), Id, P.X, P.Y);
            UE_LOG(LogTemp, Display, TEXT("[Restart321] DIST id=%u ball=%.1f z=%.1f"), Id, Radial, P.Z);
            if (!Bot) continue;

            const FVector Target = Manager.GetActiveRestartMoveLocation(Bot);
            const bool bTarget = !Target.IsNearlyZero();
            const float Acceptance = Manager.GetActiveRestartAcceptanceRadius(Bot);
            const float TargetDistance = bTarget ? FVector::Dist2D(P, Target) : -1.f;
            const UCharacterMovementComponent* Movement = Bot->GetCharacterMovement();
            const float Speed = Movement ? Movement->Velocity.Size2D() : 0.f;
            UE_LOG(LogTemp, Display, TEXT("[Restart321] SETTLE id=%u bad=%d escape=%d"),
                Id, bUnsettled ? 1 : 0, bEscape ? 1 : 0);
            UE_LOG(LogTemp, Display, TEXT("[Restart321] DEST id=%u has=%d d=%.1f r=%.1f"),
                Id, bTarget ? 1 : 0, TargetDistance, Acceptance);
            UE_LOG(LogTemp, Display, TEXT("[Restart321] TARGET id=%u x=%.1f y=%.1f"), Id, Target.X, Target.Y);
            UE_LOG(LogTemp, Display, TEXT("[Restart321] TRAD id=%u ball=%.1f illegal=%d"), Id,
                bTarget ? FVector::Dist2D(Target, RestartLocation) : -1.f,
                bTarget && Manager.IsLocationIllegalForActiveRestart(Target, Bot->GetTeam()) ? 1 : 0);
            UE_LOG(LogTemp, Display, TEXT("[Restart321] SPEED id=%u v=%.1f max=%.1f"),
                Id, Speed, Manager.RestartReadyMaximumBotSpeed);
            UE_LOG(LogTemp, Display, TEXT("[Restart321] MOVE id=%u mode=%d tick=%d hide=%d"), Id,
                Movement ? static_cast<int32>(Movement->MovementMode) : -1,
                Bot->IsActorTickEnabled() ? 1 : 0, Bot->IsHidden() ? 1 : 0);
            const float* Since = Manager.ActiveRestartIllegalBotSinceTimes.Find(Bot);
            const FVector* Emergency = Manager.ActiveRestartEmergencyTargetLocations.Find(Bot);
            const FVector* Hold = OpponentHoldLocations.Find(Bot);
            UE_LOG(LogTemp, Display, TEXT("[Restart321] HELP id=%u age=%.1f assist=%d"), Id,
                Since ? Now - *Since : -1.f, Manager.ActiveRestartEmergencyAssistedBots.Contains(Bot) ? 1 : 0);
            UE_LOG(LogTemp, Display, TEXT("[Restart321] ERAD id=%u emergency=%.1f hold=%.1f"), Id,
                Emergency ? FVector::Dist2D(*Emergency, RestartLocation) : -1.f,
                Hold ? FVector::Dist2D(*Hold, RestartLocation) : -1.f);
            UE_LOG(LogTemp, Display, TEXT("[Restart321] WALL id=%u member=%d taker=%d"), Id,
                IsDefensiveWallMember(Bot) ? 1 : 0, Bot == TakerAI ? 1 : 0);
            AAIController* Controller = Cast<AAIController>(Bot->GetController());
            UE_LOG(LogTemp, Display, TEXT("[Restart321] NAV id=%u status=%d partial=%d"), Id,
                Controller ? static_cast<int32>(Controller->GetMoveStatus()) : -1,
                Controller && Controller->HasPartialPath() ? 1 : 0);
            if (Controller && Controller->GetMoveStatus() == EPathFollowingStatus::Moving)
            {
                const FVector Next = Controller->GetImmediateMoveDestination();
                UE_LOG(LogTemp, Display, TEXT("[Restart321] NEXT id=%u x=%.1f y=%.1f"), Id, Next.X, Next.Y);
            }
            UE_LOG(LogTemp, Display, TEXT("[Restart321] ACT id=%u fall=%d tackle=%d evade=%d"), Id,
                Bot->IsTackleFallReactionActive() ? 1 : 0, Bot->IsTackleActive() ? 1 : 0,
                Bot->IsTackleEvasionActive() ? 1 : 0);
            UE_LOG(LogTemp, Display, TEXT("[Restart321] LOCK id=%u air=%d kick=%d lock=%d"), Id,
                Bot->IsAerialActionQueuedOrPlaying() ? 1 : 0, Bot->IsAIKickMontageActive() ? 1 : 0,
                Bot->ShouldAIKickMontageLockController() ? 1 : 0);
            UE_LOG(LogTemp, Display, TEXT("[Restart321] TURN id=%u prep=%d turn=%d own=%d"), Id,
                Bot->IsTurnPreparation31Active() ? 1 : 0, Bot->IsAIDribbleTurnAutoPassActive() ? 1 : 0,
                Bot->IsAIPossessingBall() ? 1 : 0);
            UAnimInstance* Anim = Bot->GetMesh() ? Bot->GetMesh()->GetAnimInstance() : nullptr;
            UE_LOG(LogTemp, Display, TEXT("[Restart321] ANIM id=%u %s"), Id,
                *GetNameSafe(Anim ? Anim->GetCurrentActiveMontage() : nullptr));

            // Geometric proximity only, not a claim that physics actually hit.
            // Inspect the first 120 cm toward the assigned target in the XY plane.
            if (!bTarget || TargetDistance <= KINDA_SMALL_NUMBER) continue;
            const FVector Dir = (Target - P).GetSafeNormal2D();
            const float Length = FMath::Min(120.f, TargetDistance);
            const UCapsuleComponent* SelfCapsule = Bot->GetCapsuleComponent();
            const float SelfRadius = SelfCapsule ? SelfCapsule->GetScaledCapsuleRadius() : 0.f;
            const ASoccerCharacterBase* Nearest = nullptr;
            float BestGap = TNumericLimits<float>::Max();
            float BestAlong = 0.f;
            for (TActorIterator<ASoccerCharacterBase> OtherIt(World); OtherIt; ++OtherIt)
            {
                const ASoccerCharacterBase* Other = *OtherIt;
                if (!IsValid(Other) || Other == Bot || Other->IsHidden()) continue;
                const FVector Offset = Other->GetActorLocation() - P;
                const float Along = FVector::DotProduct(Offset, Dir);
                const UCapsuleComponent* OtherCapsule = Other->GetCapsuleComponent();
                const float OtherRadius = OtherCapsule ? OtherCapsule->GetScaledCapsuleRadius() : 0.f;
                if (Along < -(SelfRadius + OtherRadius) || Along > Length + SelfRadius + OtherRadius) continue;
                const float Gap = FVector::Dist2D(Other->GetActorLocation(),
                    P + Dir * FMath::Clamp(Along, 0.f, Length)) - SelfRadius - OtherRadius;
                if (Gap < BestGap) { BestGap = Gap; BestAlong = Along; Nearest = Other; }
            }
            if (Nearest)
            {
                UE_LOG(LogTemp, Display, TEXT("[Restart321] NEAR id=%u %s"), Id, *Nearest->GetName());
                UE_LOG(LogTemp, Display, TEXT("[Restart321] GAP id=%u gap=%.1f along=%.1f"), Id, BestGap, BestAlong);
            }
        }
        UE_LOG(LogTemp, Display, TEXT("[Restart321] COUNT close=%d band=%d"), Illegal, BufferOnly);
        UE_LOG(LogTemp, Display, TEXT("[Restart321] COUNT2 unsettled=%d escape=%d"), Unsettled, EscapePending);
        UE_LOG(LogTemp, Display, TEXT("[Restart321] END sec=%.1f"), Elapsed);
    };

	// The human may claim or release the restart while everybody is positioning.
	// Any change invalidates the current ready hold because the fallback taker
	// receives a different target.
	if (UpdateHumanTakerClaimDuringPreparation(Manager))
	{
        if (UWorld* World = Manager.GetWorld())
            for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
                if (ASoccerAIController* C = Cast<ASoccerAIController>(It->GetController()))
                    C->FixedFreeKickRecovery331 = ASoccerAIController::FFixedFreeKickRecovery331();
		Manager.ResetActiveRestartLivePositioning();
		RecalculateRunUpGeometry(Manager);
		Manager.CaptureActiveRestartAITargetLocations(
			AreOpponentsClear(Manager)
		);
        LogBlocked321(TEXT("HUMAN_CHANGE"));
		return false;
	}

	// First complete the fixed regulatory setup: opponents clear the protected
	// circle and the wall, goalkeeper and taker all settle at stable positions.
	if (!Manager.IsActiveRestartLivePositioningActive())
	{
		if (!Manager.UpdateActiveRestartReadiness(
			SetupStartTime,
			Manager.OffsideRestartMinSetupTime
		))
		{
            // Restart331: fixed preparation only. Run from the match state so a
            // controller's early return cannot hide a stalled player. Never
            // satisfy readiness artificially or move actors by teleport.
            UWorld* World = Manager.GetWorld();
            if (World && Manager.MatchPlayState == ESoccerMatchPlayState::OffsideRestartSetup &&
                !Manager.IsHalfTimeFieldTransitionActive() && Manager.IsMatchPeriodGameplayActive())
            {
                const float Now = World->GetTimeSeconds();
                UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
                const float LegalRadius = FMath::Max(0.f, Manager.OffsideRestartOpponentRequiredDistance) +
                    FMath::Max(0.f, Manager.OffsideRestartOpponentLegalBuffer);
                const float PathRadius = LegalRadius + FMath::Max(0.f, Manager.FreeKickOpponentPathSafetyMargin);
                const bool bLog = IsValid(Manager.SoccerBall) && Manager.SoccerBall->IsKickDiag1Enabled();
                bool bRecoverySearchThisTick = false;
                for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
                {
                    ASoccerAICharacter* Bot = *It;
                    if (!IsValid(Bot)) continue;
                    ASoccerAIController* C = Cast<ASoccerAIController>(Bot->GetController());
                    if (!IsValid(C) || C->GetPawn() != Bot) continue;
                    auto& R = C->FixedFreeKickRecovery331;
                    const FVector Pos = Bot->GetActorLocation();
                    if (R.Manager.Get() != &Manager || R.Pawn.Get() != Bot || R.Setup != SetupStartTime ||
                        Now < R.LastWatch || Now - R.LastWatch > 1.f)
                    {
                        R = ASoccerAIController::FFixedFreeKickRecovery331();
                        R.Manager = &Manager; R.Pawn = Bot; R.Setup = SetupStartTime;
                        R.ProgressAt = Now; R.ProgressLocation = Pos;
                    }
                    R.LastWatch = Now;
                    const FVector Target = Manager.GetActiveRestartMoveLocation(Bot);
                    const float Radius = Manager.GetActiveRestartAcceptanceRadius(Bot);
                    const float Dist = FVector::Dist2D(Pos, Target);
                    const bool bDefender = Bot->GetTeam() != RestartTeam;
                    const bool bOrdinary = Bot != TakerAI && Bot != ReceiverAI &&
                        Bot->GetPlayerRole() != ESoccerPlayerRole::Goalkeeper &&
                        !IsDefensiveWallMember(Bot) && !OpponentsCompletingMandatoryEscape.Contains(Bot) &&
                        !Manager.ActiveRestartEmergencyAssistedBots.Contains(Bot);
                    const bool bReceiver332 = Bot == ReceiverAI && Bot != TakerAI && !bDefender &&
                        Bot->GetPlayerRole() != ESoccerPlayerRole::Goalkeeper &&
                        !IsDefensiveWallMember(Bot) && !OpponentsCompletingMandatoryEscape.Contains(Bot) &&
                        !Manager.ActiveRestartEmergencyAssistedBots.Contains(Bot);
                    const bool bCanReplace332 = bOrdinary || bReceiver332;
                    const bool bLocked = Bot->IsTackleActive() || Bot->IsTackleFallReactionActive() ||
                        Bot->IsTackleEvasionActive() || Bot->IsAerialActionQueuedOrPlaying() ||
                        Bot->ShouldAIKickMontageLockController() || Bot->IsAIDribbleTurnAutoPassActive() ||
                        Bot->IsTurnPreparation31Active() || Bot->IsGoalkeeperActionActive() ||
                        Bot->IsAIPossessingBall() || C->bAerialDebugIsolationEnabled ||
                        Manager.IsCharacterInVisualSubstitution(Bot) || Manager.ShouldDebugFreezeAICharacter(Bot) || Bot->IsHidden();
                    if (!C->bUseFixedFreeKickRecovery331 || !Nav || bLocked || Target.IsNearlyZero() ||
                        Target.ContainsNaN() || Pos.ContainsNaN() || !FMath::IsFinite(Radius) || Radius <= 0.f)
                    {
                        R.bManaged = false; R.bArrived = false; R.ProgressAt = Now; R.ProgressLocation = Pos;
                        continue;
                    }
                    const uint32 Id = Bot->GetUniqueID();
                    // A materially changed target must be revalidated. Keep the
                    // stall clock: periodic recaptures must not hide a stationary bot.
                    if (FVector::DistSquared2D(R.ObservedTarget, Target) > FMath::Square(2.f))
                    {
                        R.bManaged = false; R.bArrived = false;
                        R.ObservedTarget = Target;
                    }
                    const float ArrivalRadius = OpponentsCompletingMandatoryEscape.Contains(Bot) ?
                        FMath::Min(Radius, FMath::Max(1.f, Manager.FreeKickOpponentEscapeArrivalDistance)) : Radius;
                    if (Dist <= ArrivalRadius && !IsCharacterTooClose(Manager, Bot))
                    {
                        // A recovery reaches the SAME official acceptance test.
                        // Stop only our own move, then the manager checks velocity/hold.
                        if (R.bManaged && !R.bArrived)
                        {
                            C->StopMovement(); R.bArrived = true;
                            if (bLog) UE_LOG(LogTemp, Display, TEXT("[Restart331] ARRIVE id=%u d=%.1f r=%.1f"), Id, Dist, Radius);
                        }
                        // Keep the lease while settled; otherwise the next Tick
                        // could restart movement with a different acceptance radius.
                        R.ProgressAt = Now; R.ProgressLocation = Pos; R.Attempts = 0;
                        continue;
                    }
                    if (R.bArrived)
                    {
                        R.bArrived = false; R.bManaged = false;
                        R.ProgressAt = Now; R.ProgressLocation = Pos;
                    }
                    if (FVector::DistSquared2D(Pos, R.ProgressLocation) >= FMath::Square(30.f))
                    {
                        if (R.bManaged && !R.bProgressLogged)
                        {
                            R.bProgressLogged = true;
                            if (bLog) UE_LOG(LogTemp, Display, TEXT("[Restart331] PROGRESS id=%u move=%.1f"),
                                Id, FVector::Dist2D(Pos, R.ProgressLocation));
                        }
                        R.ProgressLocation = Pos; R.ProgressAt = Now;
                    }
                    const float StallSeconds = FMath::IsFinite(C->FixedFreeKickStallSeconds331) ?
                        FMath::Clamp(C->FixedFreeKickStallSeconds331, 1.f, 15.f) : 3.f;
                    const float Stalled = Now - R.ProgressAt;
                    if (Stalled < StallSeconds || Now < R.NextRequest || bRecoverySearchThisTick) continue;
                    // Limit synchronous path search to one blocked player per state Tick.
                    bRecoverySearchThisTick = true;
                    R.NextRequest = Now + 1.f;
                    ++R.Attempts;
                    if (bLog)
                    {
                        UE_LOG(LogTemp, Display, TEXT("[Restart331] STALL id=%u n=%d sec=%.1f"), Id, R.Attempts, Stalled);
                        UE_LOG(LogTemp, Display, TEXT("[Restart331] BOT id=%u %s"), Id, *Bot->GetName());
                        UE_LOG(LogTemp, Display, TEXT("[Restart331] NAV id=%u st=%d tick=%d"), Id,
                            static_cast<int32>(C->GetMoveStatus()), C->IsActorTickEnabled() ? 1 : 0);
                        UE_LOG(LogTemp, Display, TEXT("[Restart331] DIST id=%u d=%.1f r=%.1f"), Id, Dist, Radius);
                    }
                    // Existing off-NavMesh reentry still owns genuinely off-mesh
                    // players. This watchdog addresses reachable fixed targets.
                    FNavLocation StartNav;
                    if (!Nav->ProjectPointToNavigation(Pos, StartNav, FVector(80.f,80.f,250.f)) ||
                        FVector::Dist2D(Pos, StartNav.Location) > 25.f)
                    {
                        R.bManaged = false;
                        if (bLog) UE_LOG(LogTemp, Display, TEXT("[Restart331] OFFMESH id=%u"), Id);
                        continue;
                    }
                    auto InsidePitch = [&Manager](const FVector& P)
                    {
                        if (IsValid(Manager.SoccerField)) return Manager.SoccerField->IsWorldLocationInsidePitch(P);
                        return FVector::DistSquared2D(P, SoccerFieldDimensions::ClampLocationInsidePitch(P, 0.f)) <= 1.f;
                    };
                    // Keep a legal defender outside the protected circle. A bot
                    // already inside may escape along a non-inward initial path.
                    auto PathIsLegal = [&](UNavigationPath* Path)
                    {
                        if (!IsValid(Path) || !Path->IsValid() || Path->IsPartial() || Path->PathPoints.Num() < 2) return false;
                        const float StartRad = FVector::Dist2D(Pos, RestartLocation);
                        const float SafeRad = FMath::Min(FMath::Max(StartRad, LegalRadius), PathRadius);
                        bool bEscaped = StartRad >= LegalRadius;
                        FVector Prev = Pos;
                        for (const FVector& P : Path->PathPoints)
                        {
                            if (!InsidePitch(P)) return false;
                            if (bDefender && Bot->GetPlayerRole() != ESoccerPlayerRole::Goalkeeper)
                            {
                                FVector Segment = P - Prev; Segment.Z = 0.f;
                                FVector ToCenter = RestartLocation - Prev; ToCenter.Z = 0.f;
                                const float Alpha = Segment.SizeSquared() > KINDA_SMALL_NUMBER ?
                                    FMath::Clamp(FVector::DotProduct(ToCenter, Segment) / Segment.SizeSquared(), 0.f, 1.f) : 0.f;
                                const float Minimum = FVector::Dist2D(RestartLocation, Prev + Segment * Alpha);
                                const float EndRad = FVector::Dist2D(P, RestartLocation);
                                if (bEscaped && Minimum + 1.f < SafeRad) return false;
                                if (!bEscaped && (Minimum + 1.f < FVector::Dist2D(Prev, RestartLocation) ||
                                    EndRad + 1.f < FVector::Dist2D(Prev, RestartLocation))) return false;
                                if (EndRad >= LegalRadius) bEscaped = true;
                            }
                            Prev = P;
                        }
                        return true;
                    };
                    // Probe a reachable point near the captured destination.
                    // A small goal acceptance ensures actual arrival, not overlap.
                    const float GoalAcceptance = FMath::Clamp(ArrivalRadius * 0.15f, 1.f, 10.f);
                    const float Within = FMath::Max(0.f, ArrivalRadius - GoalAcceptance - 5.f);
                    const FVector PreviousGoal = R.RequestGoal;
                    bool bAllowPreviousGoal = false;
                    const ESoccerAIOrder AttackOrder = Manager.GetDefaultRestartAttackOrderForCharacter(Bot);
                    int32 Probes = 0;
                    auto TryCandidate = [&](FVector Desired, bool bMayReplace)
                    {
                        ++Probes;
                        if (!bDefender && bMayReplace)
                            Desired = Manager.ApplyOffsideSafetyToAttackMoveLocation(Bot, Desired, AttackOrder);
                        const UCapsuleComponent* ReceiverCapsule332 = bReceiver332 ? Bot->GetCapsuleComponent() : nullptr;
                        const float CandidateInset332 = FMath::Max(45.f, ReceiverCapsule332 ? ReceiverCapsule332->GetScaledCapsuleRadius() + 10.f : 45.f);
                        if (IsValid(Manager.SoccerField)) Desired = Manager.SoccerField->ClampWorldLocationInsidePitch(Desired, CandidateInset332);
                        else if (bReceiver332) Desired = SoccerFieldDimensions::ClampLocationInsidePitch(Desired, CandidateInset332);
                        FNavLocation Projected;
                        if (!Nav->ProjectPointToNavigation(Desired, Projected, FVector(100.f,100.f,250.f))) return false;
                        const FVector Goal = Projected.Location;
                        if (Goal.ContainsNaN() || Goal.IsNearlyZero() || !InsidePitch(Goal)) return false;
                        if (!bAllowPreviousGoal && !PreviousGoal.IsNearlyZero() &&
                            FVector::DistSquared2D(PreviousGoal, Goal) <= FMath::Square(20.f)) return false;
                        // Tiny acceptance radii (e.g. wall) can still retry the
                        // original point even if the conservative inset is zero.
                        const bool bReplace = FVector::Dist2D(Goal, Target) > FMath::Max(Within, 1.f);
                        if (bReplace && (!bMayReplace || !bCanReplace332 ||
                            FVector::Dist2D(Goal, R.bAlternate ? R.OriginalTarget : Target) > 900.f ||
                            FVector::Dist2D(Pos, Goal) <= FMath::Max(80.f, Radius + 20.f))) return false;
                        if (bReceiver332)
                        {
                            const bool bInsideReceiver332 = IsValid(Manager.SoccerField)
                                ? Manager.SoccerField->IsWorldLocationInsidePitch(Goal, CandidateInset332 - 1.f)
                                : FVector::DistSquared2D(Goal, SoccerFieldDimensions::ClampLocationInsidePitch(Goal, CandidateInset332 - 1.f)) <= 1.f;
                            if (!bInsideReceiver332 || FVector::Dist2D(Goal, RestartLocation) < 150.f ||
                                FVector::Dist2D(Goal, Manager.ApplyOffsideSafetyToAttackMoveLocation(Bot, Goal, AttackOrder)) > 5.f) return false;
                        }
                        if (bDefender && Bot->GetPlayerRole() != ESoccerPlayerRole::Goalkeeper &&
                            FVector::Dist2D(Goal, RestartLocation) < LegalRadius + GoalAcceptance + 5.f) return false;
                        if (Manager.IsLocationIllegalForActiveRestart(Goal, Bot->GetTeam()) &&
                            Bot->GetPlayerRole() != ESoccerPlayerRole::Goalkeeper) return false;
                        if (!bDefender && bReplace)
                        {
                            const FVector Safe = Manager.ApplyOffsideSafetyToAttackMoveLocation(Bot, Goal, AttackOrder);
                            if (FVector::Dist2D(Safe, Goal) > 5.f) return false;
                        }
                        // Avoid occupied endpoints, including the other fixed targets.
                        const UCapsuleComponent* SelfCapsule = Bot->GetCapsuleComponent();
                        for (TActorIterator<ASoccerCharacterBase> OtherIt(World); OtherIt; ++OtherIt)
                        {
                            const ASoccerCharacterBase* Other = *OtherIt;
                            if (!IsValid(Other) || Other == Bot || Other->IsHidden()) continue;
                            const UCapsuleComponent* OtherCapsule = Other->GetCapsuleComponent();
                            const float Clearance = (SelfCapsule ? SelfCapsule->GetScaledCapsuleRadius() : 24.f) +
                                (OtherCapsule ? OtherCapsule->GetScaledCapsuleRadius() : 24.f) + 2.f;
                            if (FVector::Dist2D(Other->GetActorLocation(), Goal) < Clearance) return false;
                            if (bReplace)
                            {
                                if (const ASoccerAICharacter* OtherBot = Cast<ASoccerAICharacter>(Other))
                                {
                                    const FVector OtherTarget = Manager.GetActiveRestartMoveLocation(OtherBot);
                                    if (!OtherTarget.IsNearlyZero() && FVector::Dist2D(OtherTarget, Goal) < FMath::Max(100.f, Clearance)) return false;
                                }
                            }
                        }
                        UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, Pos, Goal, Bot);
                        if (!PathIsLegal(Path) || FVector::Dist2D(Path->PathPoints.Last(), Goal) > 15.f) return false;
                        C->ClearNavigationRecoveryState();
                        C->UpdateAIMovementForMove(ESoccerAIOrder::ReturnHome, Goal, true);
                        R.RequestGoal = Goal;
                        // bStopOnOverlap=false, bProjectDestination=false, bAllowPartialPath=false.
                        const auto Result = C->MoveToLocation(Goal, GoalAcceptance, false, true, false, true, nullptr, false);
                        if (bLog) UE_LOG(LogTemp, Display, TEXT("[Restart331] REQ id=%u result=%d alt=%d"), Id,
                            static_cast<int32>(Result), bReplace ? 1 : 0);
                        if (Result != EPathFollowingRequestResult::RequestSuccessful) return false;
                        if (bReplace)
                        {
                            if (!R.bAlternate) R.OriginalTarget = Target;
                            R.bAlternate = true; R.AlternateTarget = Goal; R.AlternateTarget.Z = Pos.Z;
                            R.ObservedTarget = R.AlternateTarget;
                            if (bReceiver332)
                            {
                                // Update the actual receiver plan, not just a controller
                                // override. Recaptures must preserve it and the taker
                                // must orient the run-up to the same new receiver point.
                                ReceiverHoldLocation = R.AlternateTarget;
                                RecalculateRunUpGeometry(Manager);
                                Manager.CaptureActiveRestartAITargetLocations(AreOpponentsClear(Manager));
                                if (bLog) UE_LOG(LogTemp, Display, TEXT("[Restart332] RETARGET id=%u x=%.1f y=%.1f"), Id, Goal.X, Goal.Y);
                            }
                            Manager.ActiveRestartAITargetLocations.Add(Bot, R.AlternateTarget);
                            Manager.ResetActiveRestartReadyHold();
                            if (bLog) UE_LOG(LogTemp, Display, TEXT("[Restart331] ALT id=%u x=%.1f y=%.1f"), Id, Goal.X, Goal.Y);
                        }
                        R.RequestGoal = Goal; R.bManaged = true; R.bArrived = false; R.bProgressLogged = false;
                        R.ProgressAt = Now; R.ProgressLocation = Pos;
                        if (bLog) UE_LOG(LogTemp, Display, TEXT("[Restart331] ROUTE id=%u points=%d"), Id, Path->PathPoints.Num());
                        return true;
                    };
                    bool bSent = TryCandidate(Target, false);
                    // Rotate the search order on each retry; do not repeatedly
                    // choose the same blocked endpoint once movement fails.
                    const FVector Forward = (Target - Pos).GetSafeNormal2D();
                    const FVector Axis = Forward.IsNearlyZero() ? FVector::ForwardVector : Forward;
                    for (int32 j = 0; !bSent && j < 8 && Within >= 10.f; ++j)
                    {
                        const float Angle = 45.f * static_cast<float>((j + R.Attempts - 1) % 8);
                        bSent = TryCandidate(Target + Axis.RotateAngleAxis(Angle, FVector::UpVector) * (Within * 0.75f), false);
                    }
                    // Ordinary players and the fixed receiver may be reassigned
                    // a verified target; preserve the taker, wall and escape roles.
                    if (!bSent && bCanReplace332 && R.Attempts >= 2)
                    {
                        const FVector Base = R.bAlternate ? R.OriginalTarget : Target;
                        for (int32 Ring = 0; !bSent && Ring < 2; ++Ring)
                        {
                            for (int32 j = 0; !bSent && j < 8; ++j)
                            {
                                const float Angle = 45.f * static_cast<float>((j + R.Attempts - 1) % 8);
                                bSent = TryCandidate(Base + Axis.RotateAngleAxis(Angle, FVector::UpVector) * (Ring == 0 ? 450.f : 750.f), true);
                            }
                        }
                    }
                    // If nothing else is available, a fresh request to the
                    // original point may still succeed after a transient block.
                    if (!bSent && !PreviousGoal.IsNearlyZero())
                    {
                        bAllowPreviousGoal = true;
                        bSent = TryCandidate(Target, false);
                    }
                    if (!bSent)
                    {
                        R.bManaged = false; // leave the existing movement/recovery available
                        if (bLog) UE_LOG(LogTemp, Display, TEXT("[Restart331] NO_ROUTE id=%u tries=%d"), Id, Probes);
                    }
                }
            }
            LogBlocked321(TEXT("FIXED_WAIT"));
			return false;
		}

		RecalculateRunUpGeometry(Manager);
		Manager.BeginActiveRestartLivePositioning();
	}

	// A human taker remains manual. The live plans stay open until a valid click
	// commits the human action through StoreKickTarget.
	if (bHumanTakerClaimed && IsValid(HumanTaker))
	{
		return true;
	}

	if (!Manager.IsActiveRestartAILivePositioningWaitComplete())
	{
        LogBlocked321(TEXT("LIVE_WAIT"));
		return false;
	}

	if (!AreOpponentsClear(Manager))
	{
        LogBlocked321(TEXT("LIVE_CLEAR"));
		return false;
	}

	// Freeze only the receiver identity for the run. Offers and marks continue,
	// and the physical target/direction will be sampled at ball contact.
	Manager.CommitBestActiveRestartLiveReceiver();
	return true;
}

bool FSoccerFreeKickRestart::EnterExecution(ASoccerMatchManager& Manager)
{
	if (!IsRuntimeValid() || !IsValid(Manager.SoccerBall))
	{
		return false;
	}

	// If the human still owns the restart when Preparation finishes, the whistle
	// opens a genuine human execution window. The fallback AI stays parked until
	// the human either kicks or leaves the release radius.
	if (
		bHumanTakerClaimed &&
		IsValid(HumanTaker)
	)
	{
		bFinalRunActive = false;
		bHumanExecutionAuthorized = true;
		Manager.ResetRestartKickContactTracking(ContactTracker);
		Manager.MatchPlayState = ESoccerMatchPlayState::OffsideRestartTaking;
		Manager.ResetActiveRestartReadyHold();

		ASoccerDebugManager::Message(
			&Manager,
			ESoccerDebugCategory::Restarts,
			TEXT("TIRO LIBRE: humano habilitado para ejecutar"),
			FColor::Cyan
		);

		return true;
	}

	bHumanExecutionAuthorized = false;
	BeginFinalRun(Manager);
	return bFinalRunActive;
}

bool FSoccerFreeKickRestart::ShouldKeepBallFixedDuringExecution() const
{
	if (
		bAIKickMontageStarted &&
		IsValid(TakerAI) &&
		TakerAI->HasAIKickMontageImpactedBall()
		)
	{
		return false;
	}

	return true;
}

bool FSoccerFreeKickRestart::TickExecutionAndCompleteIfNeeded(ASoccerMatchManager& Manager)
{
	if (!IsRuntimeValid())
	{
		return true;
	}

	if (bHumanExecutionAuthorized)
	{
		if (ShouldHumanKeepExecutionClaim(Manager))
		{
			return false;
		}

		bHumanTakerClaimed = false;
		bHumanExecutionAuthorized = false;
		Manager.ResetActiveRestartLivePositioning();
		RecalculateRunUpGeometry(Manager);
		Manager.CaptureActiveRestartAITargetLocations(
			AreOpponentsClear(Manager)
		);

		ASoccerDebugManager::Message(
			&Manager,
			ESoccerDebugCategory::Restarts,
			TEXT("TIRO LIBRE: humano se alejo, ejecutor bot reasignado"),
			FColor::Yellow
		);
	}

	// Once the authored restart montage has started, contact geometry no longer
	// owns the kick. Wait for the timed foot impact, then complete the match-state
	// bookkeeping without launching the ball a second time.
	if (bAIKickMontageStarted)
	{
		if (IsValid(TakerAI) && TakerAI->HasAIKickMontageImpactedBall())
		{
			Complete(Manager);
			return !IsRuntimeValid();
		}

		if (IsValid(TakerAI) && TakerAI->IsAIKickMontageActive())
		{
			return false;
		}

		// The montage was interrupted before impact. Return to the normal run-up
		// recovery instead of leaving the restart permanently inactive.
		bAIKickMontageStarted = false;
		PendingAIKickTargetLocation = FVector::ZeroVector;
		RecoverFinalRunAfterMiss(Manager);
		return false;
	}

	if (!bFinalRunActive)
	{
		if (Manager.UpdateActiveRestartReadiness(0.0f, 0.0f))
		{
			BeginFinalRun(Manager);
		}
		return false;
	}

	if (!IsTakerAtBallContact(Manager))
	{
		return false;
	}

	Complete(Manager);
	return !IsRuntimeValid();
}

void FSoccerFreeKickRestart::Complete(ASoccerMatchManager& Manager)
{
	Manager.DestroyActiveRestartHumanRestrictionIndicator();

	if (!IsValid(Manager.SoccerBall) || !IsValid(TakerAI) || !IsValid(ReceiverAI))
	{
		ResetRuntime(Manager);
		Manager.EndRestartContext();
		Manager.MatchPlayState = ESoccerMatchPlayState::Playing;
		Manager.ClearAssignedAI();
		return;
	}

	if (!bAIKickMontageStarted)
	{
		Manager.CommitActiveRestartLivePositioningForAIAction();

		if (!IsValid(Manager.GetActiveRestartExecutionReceiver()))
		{
			Manager.SelectActiveRestartExecutionReceiver(
				RestartTeam,
				TakerAI,
				ReceiverAI,
				false
			);
		}
	}

	ASoccerAICharacter* CompletedTaker = TakerAI;
	ASoccerAICharacter* CompletedReceiver = ReceiverAI;

	FVector PassTargetLocation =
		bAIKickMontageStarted
		? PendingAIKickTargetLocation
		: Manager.GetActiveRestartExecutionTargetLocation(
			CompletedReceiver->GetActorLocation()
		);
	PassTargetLocation.Z = Manager.SoccerBall->GetActorLocation().Z;

	// First contact with the stationary ball now starts the authored montage.
	// The restart remains active until the montage's timed impact actually moves
	// the ball. Missing/unplayable montages keep the old immediate fallback.
	if (!bAIKickMontageStarted)
	{
		FVector FacingDirection =
			PassTargetLocation - CompletedTaker->GetActorLocation();
		FacingDirection.Z = 0.0f;

		if (FacingDirection.Normalize())
		{
			CompletedTaker->SetActorRotation(FacingDirection.Rotation());
		}

		if (CompletedTaker->StartAIKickMontageForRestart(
			Manager.SoccerBall,
			PassTargetLocation,
			Manager.OffsideRestartPassHorizontalSpeed,
			Manager.OffsideRestartPassMinTravelTime,
			Manager.OffsideRestartPassMaxTravelTime,
			false
		))
		{
			bAIKickMontageStarted = true;
			PendingAIKickTargetLocation = CompletedTaker->GetPendingAIKickTarget();
			bFinalRunActive = false;
			Manager.ResetRestartKickContactTracking(ContactTracker);
			return;
		}
	}

	const bool bMontageImpactAlreadyLaunchedBall =
		bAIKickMontageStarted &&
		CompletedTaker->HasAIKickMontageImpactedBall();

	if (bAIKickMontageStarted && !bMontageImpactAlreadyLaunchedBall)
	{
		return;
	}

	const ESoccerRestartType CompletedRestartType = RestartType;
	ASoccerCharacterBase* CompletedExecutionReceiver =
		Manager.GetActiveRestartExecutionReceiver();
	const bool bPassWasIntendedForHuman =
		Manager.IsActiveRestartExecutionReceiverHuman();

	Manager.MatchPlayState = ESoccerMatchPlayState::Playing;

	if (!Manager.TryRegisterIntentionalBallTouch(CompletedTaker))
	{
		ResetRuntime(Manager);
		Manager.EndRestartContext();
		Manager.ClearAssignedAI();
		return;
	}

	Manager.EndRestartContext();
	Manager.StartNoRetouchRestriction(CompletedTaker);
	Manager.StartAttackRunReleaseForTeam(CompletedTaker->GetTeam());

	if (!bMontageImpactAlreadyLaunchedBall)
	{
		CompletedTaker->PlayAIKickAnimationForRestart();
		(FSoccerKickDiagScope1(CompletedTaker, ESoccerKickIntentDiag1::Restart),
            Manager.SoccerBall->KickToTarget(
			PassTargetLocation,
			Manager.OffsideRestartPassHorizontalSpeed,
			Manager.OffsideRestartPassMinTravelTime,
			Manager.OffsideRestartPassMaxTravelTime
		));
	}

	ResetRuntime(Manager);
	Manager.ClearAssignedAI();

	if (bPassWasIntendedForHuman && IsValid(CompletedExecutionReceiver))
	{
		Manager.RegisterOpenPlayPassIntent(
			CompletedTaker,
			CompletedExecutionReceiver,
			PassTargetLocation
		);
	}

	ASoccerDebugManager::Message(
		&Manager,
		ESoccerDebugCategory::Restarts,
		CompletedRestartType == ESoccerRestartType::DirectFreeKick
			? TEXT("Tiro libre directo realizado")
			: TEXT("Tiro libre por offside realizado"),
		FColor::Green
	);
}

FVector FSoccerFreeKickRestart::BuildReceiverMoveLocation(const ASoccerMatchManager& Manager) const
{
	if (!ReceiverHoldLocation.IsNearlyZero())
	{
		return ReceiverHoldLocation;
	}

	return BuildReceiverDesiredMoveLocation(Manager);
}

void FSoccerFreeKickRestart::CommitLiveReceiver(
	ASoccerAICharacter* InReceiverAI,
	const FVector& InReceiverHoldLocation
)
{
	if (
		!IsValid(InReceiverAI) ||
		InReceiverAI == TakerAI ||
		InReceiverAI->GetTeam() != RestartTeam ||
		InReceiverAI->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper
	)
	{
		return;
	}

	ReceiverAI = InReceiverAI;
	ReceiverHoldLocation = InReceiverHoldLocation.IsNearlyZero()
		? InReceiverAI->GetActorLocation()
		: InReceiverHoldLocation;
}

FVector FSoccerFreeKickRestart::BuildReceiverDesiredMoveLocation(const ASoccerMatchManager& Manager) const
{
    if (!IsValid(ReceiverAI))
    {
        return RestartLocation;
    }

    const FVector ReceiverPos = ReceiverAI->GetActorLocation();
    const UCapsuleComponent* Capsule = ReceiverAI->GetCapsuleComponent();
    const float Inset = FMath::Max(45.f, Capsule ? Capsule->GetScaledCapsuleRadius() + 10.f : 45.f);
    const ESoccerAIOrder ReceiverOrder = Manager.GetDefaultRestartAttackOrderForCharacter(ReceiverAI);
    auto ClampInside = [&](FVector P)
    {
        P = IsValid(Manager.SoccerField)
            ? Manager.SoccerField->ClampWorldLocationInsidePitch(P, Inset)
            : SoccerFieldDimensions::ClampLocationInsidePitch(P, Inset);
        P.Z = ReceiverPos.Z;
        return P;
    };
    auto Inside = [&](const FVector& P)
    {
        return IsValid(Manager.SoccerField)
            ? Manager.SoccerField->IsWorldLocationInsidePitch(P, Inset - 1.f)
            : FVector::DistSquared2D(P, SoccerFieldDimensions::ClampLocationInsidePitch(P, Inset - 1.f)) <= 1.f;
    };
    auto OffsideSafe = [&](const FVector& P)
    {
        return Manager.ApplyOffsideSafetyToAttackMoveLocation(ReceiverAI, P, ReceiverOrder);
    };

    FVector OwnGoalLocation = FVector::ZeroVector;
    FVector AttackDirection = FVector::ZeroVector;
    float FieldLength = 0.f;
    if (!Manager.TryGetAttackFieldFrame(RestartTeam, OwnGoalLocation, AttackDirection, FieldLength))
    {
        AttackDirection = Manager.GetFieldAttackDirectionForTeam(RestartTeam);
    }
    AttackDirection.Z = 0.f;
    if (!AttackDirection.Normalize()) AttackDirection = FVector::ForwardVector;
    FVector LateralDirection = FVector::CrossProduct(FVector::UpVector, AttackDirection);
    LateralDirection.Z = 0.f;
    if (!LateralDirection.Normalize()) LateralDirection = FVector::RightVector;

    // Measure the side in the attack frame, not world Y: the lateral axis
    // reverses at half time and also follows a rotated pitch.
    const float Side = FVector::DotProduct(ReceiverPos - RestartLocation, LateralDirection) >= 0.f ? 1.f : -1.f;
    const FVector ForwardOffset = AttackDirection * Manager.OffsideRestartReceiverForwardDistance;
    const FVector SideOffset = LateralDirection * Side * Manager.OffsideRestartReceiverLateralDistance;
    const FVector Raw = RestartLocation + ForwardOffset + SideOffset;
    const FVector Preferred = ClampInside(OffsideSafe(Raw));
    UWorld* World = Manager.GetWorld();
    UNavigationSystemV1* Nav = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
    const bool bLog = IsValid(Manager.SoccerBall) && Manager.SoccerBall->IsKickDiag1Enabled();
    const uint32 Id = ReceiverAI->GetUniqueID();
    int32 Probes = 0;
    FVector Chosen = Preferred;
    auto TryCandidate = [&](const FVector& Desired)
    {
        ++Probes;
        if (!Nav || Desired.ContainsNaN()) return false;
        const FVector Bounded = ClampInside(OffsideSafe(Desired));
        FNavLocation Projected;
        if (!Nav->ProjectPointToNavigation(Bounded, Projected, FVector(100.f, 100.f, 250.f))) return false;
        FVector Goal = Projected.Location;
        Goal.Z = ReceiverPos.Z;
        // Projection can move the point across a touchline or offside limit.
        // Do not clamp it again and accidentally lose its NavMesh guarantee.
        if (Goal.ContainsNaN() || !Inside(Goal) || Goal.IsNearlyZero() ||
            FVector::Dist2D(Goal, OffsideSafe(Goal)) > 5.f ||
            FVector::Dist2D(Goal, RestartLocation) < 150.f) return false;
        for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
        {
            const ASoccerCharacterBase* Other = *It;
            if (!IsValid(Other) || Other == ReceiverAI || Other->IsHidden()) continue;
            const UCapsuleComponent* OtherCapsule = Other->GetCapsuleComponent();
            const float Clearance = (Capsule ? Capsule->GetScaledCapsuleRadius() : 24.f) +
                (OtherCapsule ? OtherCapsule->GetScaledCapsuleRadius() : 24.f) + 10.f;
            if (FVector::Dist2D(Goal, Other->GetActorLocation()) < Clearance) return false;
        }
        // Use the actual receiver as the pathfinding context (agent settings).
        // The small already-there case still requires valid navigation projection.
        if (FVector::Dist2D(ReceiverPos, Goal) > 10.f)
        {
            UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, ReceiverPos, Projected.Location, ReceiverAI);
            if (!IsValid(Path) || !Path->IsValid() || Path->IsPartial() || Path->PathPoints.Num() < 2 ||
                FVector::Dist2D(Path->PathPoints.Last(), Goal) > 15.f) return false;
            for (const FVector& Point : Path->PathPoints)
            {
                if (Point.ContainsNaN()) return false;
                if (IsValid(Manager.SoccerField) && !Manager.SoccerField->IsWorldLocationInsidePitch(Point)) return false;
                if (!IsValid(Manager.SoccerField) && FVector::DistSquared2D(Point, SoccerFieldDimensions::ClampLocationInsidePitch(Point, 0.f)) > 1.f) return false;
            }
        }
        Chosen = Goal;
        return true;
    };

    // Preserve the tactical intention first; if blocked, try the other flank,
    // shorter forward support, then nearby in-field points. No partial paths.
    bool bFound = TryCandidate(Raw);
    if (!bFound) bFound = TryCandidate(RestartLocation + ForwardOffset - SideOffset);
    if (!bFound) bFound = TryCandidate(RestartLocation + ForwardOffset);
    if (!bFound) bFound = TryCandidate(RestartLocation + ForwardOffset * 0.5f + SideOffset);
    if (!bFound) bFound = TryCandidate(RestartLocation + ForwardOffset * 0.5f - SideOffset);
    for (int32 Ring = 0; !bFound && Ring < 2; ++Ring)
    {
        for (int32 J = 0; !bFound && J < 8; ++J)
        {
            bFound = TryCandidate(Preferred + AttackDirection.RotateAngleAxis(45.f * J, FVector::UpVector) * (Ring == 0 ? 250.f : 500.f));
        }
    }
    // A missing/disconnected NavMesh is not success. Keep a bounded tactical
    // point and let the fixed-preparation recovery retry. Never declare ready.
    if (bLog)
    {
        UE_LOG(LogTemp, Display, TEXT("[Restart332] RECEIVER id=%u %s"), Id, *ReceiverAI->GetName());
        UE_LOG(LogTemp, Display, TEXT("[Restart332] RAW id=%u x=%.1f y=%.1f"), Id, Raw.X, Raw.Y);
        UE_LOG(LogTemp, Display, TEXT("[Restart332] GOAL id=%u x=%.1f y=%.1f"), Id, Chosen.X, Chosen.Y);
        UE_LOG(LogTemp, Display, TEXT("[Restart332] CHECK id=%u route=%d probes=%d"), Id, bFound ? 1 : 0, Probes);
        UE_LOG(LogTemp, Display, TEXT("[Restart332] CLAMP id=%u d=%.1f inset=%.1f"), Id, FVector::Dist2D(Raw, Preferred), Inset);
    }
    return Chosen;
}

bool FSoccerFreeKickRestart::IsCharacterTooClose(
	const ASoccerMatchManager& Manager,
	const ASoccerCharacterBase* Character
) const
{
	if (
		!IsActive(Manager) ||
		!IsValid(Character) ||
		Character->GetTeam() == RestartTeam
	)
	{
		return false;
	}

	const ASoccerAICharacter* OpponentAI =
		Cast<const ASoccerAICharacter>(Character);

	if (
		IsValid(OpponentAI) &&
		OpponentAI->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper
	)
	{
		return false;
	}

	// Keep the exact regulatory radius for the human. Bots get a small
	// additional clearance band so legality cannot chatter when path following
	// stops them a few centimetres either side of the circle boundary.
	float RequiredDistance =
		FMath::Max(0.0f, Manager.OffsideRestartOpponentRequiredDistance);

	if (Cast<const ASoccerAICharacter>(Character) != nullptr)
	{
		RequiredDistance +=
			FMath::Max(0.0f, Manager.OffsideRestartOpponentLegalBuffer);
	}

	return FVector::Dist2D(
		Character->GetActorLocation(),
		RestartLocation
	) < RequiredDistance;
}

bool FSoccerFreeKickRestart::AreOpponentsClear(const ASoccerMatchManager& Manager) const
{
	if (!IsActive(Manager))
	{
		return true;
	}

	UWorld* World = Manager.GetWorld();
	if (World == nullptr)
	{
		return false;
	}

	for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
	{
		const ASoccerCharacterBase* Candidate = *It;

		if (IsCharacterTooClose(Manager, Candidate))
		{
			return false;
		}
	}

	return true;
}

bool FSoccerFreeKickRestart::ShouldDefendingCharacterFaceBall(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (
		!bDefensiveWallActive ||
		RestartType != ESoccerRestartType::DirectFreeKick ||
		!IsValid(SoccerAICharacter) ||
		SoccerAICharacter->GetTeam() == RestartTeam
	)
	{
		return false;
	}

	return
		SoccerAICharacter->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
		DefensiveWallMembers.Contains(SoccerAICharacter);
}

bool FSoccerFreeKickRestart::IsDefensiveWallMember(
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	return
		bDefensiveWallActive &&
		IsValid(SoccerAICharacter) &&
		DefensiveWallMembers.Contains(SoccerAICharacter);
}

FVector FSoccerFreeKickRestart::BuildTakerWaitingLocation(
	const ASoccerMatchManager& Manager,
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return RestartLocation;
	}

	FVector AttackDirection = Manager.GetFieldAttackDirectionForTeam(RestartTeam);
	AttackDirection.Z = 0.0f;
	if (!AttackDirection.Normalize())
	{
		AttackDirection = FVector(1.0f, 0.0f, 0.0f);
	}

	FVector LateralDirection = FVector::CrossProduct(FVector::UpVector, AttackDirection);
	LateralDirection.Z = 0.0f;
	if (!LateralDirection.Normalize())
	{
		LateralDirection = FVector(0.0f, 1.0f, 0.0f);
	}

	float WaitingSideSign = 1.0f;
	float ClosestIllegalOpponentDistanceSquared = TNumericLimits<float>::Max();
	UWorld* World = Manager.GetWorld();

	if (World != nullptr)
	{
		for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
		{
			const ASoccerCharacterBase* Candidate = *It;
			if (
				!IsValid(Candidate) ||
				Candidate->GetTeam() == RestartTeam ||
				!IsCharacterTooClose(Manager, Candidate)
			)
			{
				continue;
			}

			const float DistanceSquared = FVector::DistSquared2D(
				Candidate->GetActorLocation(),
				RestartLocation
			);

			if (DistanceSquared >= ClosestIllegalOpponentDistanceSquared)
			{
				continue;
			}

			ClosestIllegalOpponentDistanceSquared = DistanceSquared;
			FVector RelativeLocation = Candidate->GetActorLocation() - RestartLocation;
			RelativeLocation.Z = 0.0f;
			const float OpponentSide = FVector::DotProduct(RelativeLocation, LateralDirection);
			WaitingSideSign = OpponentSide >= 0.0f ? -1.0f : 1.0f;
		}
	}

	FVector WaitingLocation =
		RestartLocation -
		AttackDirection * Manager.OffsideRestartTakerWaitingBackDistance +
		LateralDirection * WaitingSideSign * Manager.OffsideRestartTakerWaitingLateralDistance;
	WaitingLocation.Z = SoccerAICharacter->GetActorLocation().Z;

	return Manager.ProjectLocationToNavigation(WaitingLocation, SoccerAICharacter);
}

FVector FSoccerFreeKickRestart::BuildOpponentMoveLocation(
	const ASoccerMatchManager& Manager,
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return FVector::ZeroVector;
	}

	if (SoccerAICharacter->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
	{
		if (bDefensiveWallActive && !GoalkeeperWallHoldLocation.IsNearlyZero())
		{
			return GoalkeeperWallHoldLocation;
		}

		return Manager.ProjectLocationToNavigation(
			Manager.GetGoalkeeperMoveLocation(SoccerAICharacter),
			SoccerAICharacter
		);
	}

	if (const FVector* LockedLocation =
		OpponentHoldLocations.Find(SoccerAICharacter))
	{
		return *LockedLocation;
	}

	return BuildOpponentDesiredMoveLocation(Manager, SoccerAICharacter);
}

FVector FSoccerFreeKickRestart::BuildOpponentDesiredMoveLocation(
	const ASoccerMatchManager& Manager,
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return FVector::ZeroVector;
	}

	if (SoccerAICharacter->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
	{
		if (bDefensiveWallActive && !GoalkeeperWallHoldLocation.IsNearlyZero())
		{
			return GoalkeeperWallHoldLocation;
		}

		return Manager.ProjectLocationToNavigation(
			Manager.GetGoalkeeperMoveLocation(SoccerAICharacter),
			SoccerAICharacter
		);
	}

	const FVector DesiredLocation = Manager.BuildDefendCompactShapeLocation(SoccerAICharacter);
	return Manager.BuildCircularRestartOpponentMoveLocation(
		SoccerAICharacter,
		DesiredLocation,
		RestartLocation,
		Manager.OffsideRestartOpponentRequiredDistance +
			FMath::Max(0.0f, Manager.OffsideRestartOpponentLegalBuffer),
		Manager.OffsideRestartOpponentMoveExtraDistance
	);
}

FVector FSoccerFreeKickRestart::BuildLiveDefenderMoveLocation(
	const ASoccerMatchManager& Manager,
	const ASoccerAICharacter* SoccerAICharacter,
	const FVector& DesiredTacticalLocation
) const
{
	if (
		!IsValid(SoccerAICharacter) ||
		SoccerAICharacter->GetTeam() == RestartTeam
	)
	{
		return FVector::ZeroVector;
	}

	if (
		SoccerAICharacter->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
		DefensiveWallMembers.Contains(SoccerAICharacter)
	)
	{
		return BuildOpponentMoveLocation(Manager, SoccerAICharacter);
	}

	const float RequiredClearance = FMath::Max(
		0.0f,
		Manager.OffsideRestartOpponentRequiredDistance +
			FMath::Max(0.0f, Manager.OffsideRestartOpponentLegalBuffer)
	);
	const float ProtectedPathRadius =
		RequiredClearance +
		FMath::Max(0.0f, Manager.FreeKickOpponentPathSafetyMargin);
	const FVector CurrentLocation = SoccerAICharacter->GetActorLocation();

	// If a physical contact pushed the bot back inside the circle, preserve the
	// existing mandatory-escape target; the shared recovery system owns this case.
	if (FVector::Dist2D(CurrentLocation, RestartLocation) < RequiredClearance)
	{
		return BuildOpponentMoveLocation(Manager, SoccerAICharacter);
	}

	FVector LegalTarget = Manager.BuildCircularRestartOpponentMoveLocation(
		SoccerAICharacter,
		DesiredTacticalLocation,
		RestartLocation,
		RequiredClearance,
		Manager.OffsideRestartOpponentMoveExtraDistance
	);

	if (
		LegalTarget.IsNearlyZero() ||
		FVector::Dist2D(LegalTarget, RestartLocation) < RequiredClearance ||
		!DoesNavigationPathAvoidRestartCircle(
			Manager,
			SoccerAICharacter,
			LegalTarget,
			ProtectedPathRadius
		)
	)
	{
		// Both the current and candidate positions are legal, but a shortest path
		// that cuts through the circle is not. Holding position avoids a route loop.
		return CurrentLocation;
	}

	return LegalTarget;
}


bool FSoccerFreeKickRestart::DoesNavigationPathAvoidRestartCircle(
	const ASoccerMatchManager& Manager,
	const ASoccerAICharacter* SoccerAICharacter,
	const FVector& TargetLocation,
	float ProtectedRadius
) const
{
	if (!IsValid(SoccerAICharacter) || TargetLocation.IsNearlyZero())
	{
		return false;
	}

	UWorld* World = Manager.GetWorld();
	if (World == nullptr)
	{
		return false;
	}

	const float SafeRadius = FMath::Max(0.0f, ProtectedRadius);
	const FVector StartLocation = SoccerAICharacter->GetActorLocation();

	if (
		FVector::Dist2D(StartLocation, RestartLocation) < SafeRadius ||
		FVector::Dist2D(TargetLocation, RestartLocation) < SafeRadius
	)
	{
		return false;
	}

	UNavigationPath* NavigationPath =
		UNavigationSystemV1::FindPathToLocationSynchronously(
			World,
			StartLocation,
			TargetLocation,
			const_cast<ASoccerAICharacter*>(SoccerAICharacter)
		);

	if (
		!IsValid(NavigationPath) ||
		!NavigationPath->IsValid() ||
		NavigationPath->IsPartial() ||
		NavigationPath->PathPoints.Num() < 2
	)
	{
		return false;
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

	for (
		int32 PointIndex = 1;
		PointIndex < NavigationPath->PathPoints.Num();
		++PointIndex
	)
	{
		if (
			DistancePointToSegment2D(
				RestartLocation,
				NavigationPath->PathPoints[PointIndex - 1],
				NavigationPath->PathPoints[PointIndex]
			) < SafeRadius
		)
		{
			return false;
		}
	}

	return true;
}

void FSoccerFreeKickRestart::InitializeOpponentPositioningPlan(
	ASoccerMatchManager& Manager
)
{
	OpponentHoldLocations.Empty();
	OpponentsCompletingMandatoryEscape.Empty();
	OpponentsThatUsedLegalReposition.Empty();
	DefensiveWallMembers.Empty();
	GoalkeeperWallHoldLocation = FVector::ZeroVector;
	bDefensiveWallActive = false;

	UWorld* World = Manager.GetWorld();
	if (World == nullptr)
	{
		return;
	}

	const float RequiredClearance =
		FMath::Max(
			0.0f,
			Manager.OffsideRestartOpponentRequiredDistance +
				FMath::Max(0.0f, Manager.OffsideRestartOpponentLegalBuffer)
		);

	const float ProtectedPathRadius =
		RequiredClearance +
		FMath::Max(0.0f, Manager.FreeKickOpponentPathSafetyMargin);

	InitializeDefensiveWall(Manager);

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;

		if (
			!IsValid(Candidate) ||
			Candidate->GetTeam() == RestartTeam ||
			Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper
		)
		{
			continue;
		}

		if (DefensiveWallMembers.Contains(Candidate))
		{
			continue;
		}

		const FVector CurrentLocation = Candidate->GetActorLocation();
		const bool bStartsIllegal =
			FVector::Dist2D(CurrentLocation, RestartLocation) <
			RequiredClearance;

		if (bStartsIllegal)
		{
			FVector EscapeLocation =
				BuildOpponentDesiredMoveLocation(Manager, Candidate);

			if (
				EscapeLocation.IsNearlyZero() ||
				FVector::Dist2D(EscapeLocation, RestartLocation) <
					RequiredClearance
			)
			{
				EscapeLocation =
					Manager.BuildCircularRestartOpponentMoveLocation(
						Candidate,
						CurrentLocation,
						RestartLocation,
						RequiredClearance,
						Manager.OffsideRestartOpponentMoveExtraDistance
					);
			}

			if (!EscapeLocation.IsNearlyZero())
			{
				OpponentHoldLocations.Add(Candidate, EscapeLocation);
				OpponentsCompletingMandatoryEscape.Add(Candidate);
			}

			continue;
		}

		// A player that already satisfies the rule may take one initial tactical
		// position, but only if the actual NavMesh route remains outside the
		// protected circle. Otherwise its current legal position is safer.
		FVector DesiredLocation =
			BuildOpponentDesiredMoveLocation(Manager, Candidate);

		if (
			DesiredLocation.IsNearlyZero() ||
			FVector::Dist2D(DesiredLocation, RestartLocation) <
				RequiredClearance ||
			!DoesNavigationPathAvoidRestartCircle(
				Manager,
				Candidate,
				DesiredLocation,
				ProtectedPathRadius
			)
		)
		{
			DesiredLocation = CurrentLocation;
		}

		OpponentHoldLocations.Add(Candidate, DesiredLocation);
		OpponentsThatUsedLegalReposition.Add(Candidate);
	}
}

void FSoccerFreeKickRestart::InitializeDefensiveWall(
	ASoccerMatchManager& Manager
)
{
	if (
		RestartType != ESoccerRestartType::DirectFreeKick ||
		!Manager.bEnableFreeKickDefensiveWall
	)
	{
		return;
	}

	UWorld* World = Manager.GetWorld();
	if (World == nullptr)
	{
		return;
	}

	const ESoccerTeam DefendingTeam = Manager.GetOppositeTeam(RestartTeam);
	const FVector OwnGoalLocation =
		Manager.GetOwnGoalReferenceLocation(DefendingTeam);
	FVector GoalToBall = RestartLocation - OwnGoalLocation;
	GoalToBall.Z = 0.0f;
	const float GoalDistance = GoalToBall.Size();

	const float MaximumGoalDistance = FMath::Max(
		100.0f,
		Manager.FreeKickWallMaximumGoalDistance
	);
	if (GoalDistance > MaximumGoalDistance || GoalDistance <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	FVector GoalNormal =
		Manager.GetFieldAttackDirectionForTeam(DefendingTeam);
	GoalNormal.Z = 0.0f;
	if (!GoalNormal.Normalize())
	{
		return;
	}

	const float DirectnessDot = FMath::Clamp(
		FVector::DotProduct(GoalToBall / GoalDistance, GoalNormal),
		-1.0f,
		1.0f
	);
	const float GoalAngleDegrees =
		FMath::RadiansToDegrees(FMath::Acos(DirectnessDot));
	if (
		GoalAngleDegrees > FMath::Clamp(
			Manager.FreeKickWallMaximumGoalAngleDegrees,
			0.0f,
			89.0f
		)
	)
	{
		return;
	}

	struct FWallCandidate
	{
		ASoccerAICharacter* Character = nullptr;
		int32 RolePriority = 0;
		float TravelDistanceSquared = 0.0f;
	};

	TArray<FWallCandidate> Candidates;
	ASoccerAICharacter* Goalkeeper = nullptr;
	float MaximumWallPlayerDiameter = 0.0f;

	for (TActorIterator<ASoccerAICharacter> It(World); It; ++It)
	{
		ASoccerAICharacter* Candidate = *It;
		if (!IsValid(Candidate) || Candidate->GetTeam() != DefendingTeam)
		{
			continue;
		}

		if (Candidate->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
		{
			Goalkeeper = Candidate;
			continue;
		}

		FWallCandidate Entry;
		Entry.Character = Candidate;
		Entry.RolePriority =
			Candidate->GetPlayerRole() == ESoccerPlayerRole::Defender
			? 0
			: Candidate->GetPlayerRole() == ESoccerPlayerRole::Midfielder
				? 1
				: 2;
		Entry.TravelDistanceSquared = FVector::DistSquared2D(
			Candidate->GetActorLocation(),
			RestartLocation
		);
		Candidates.Add(Entry);

		if (const UCapsuleComponent* Capsule = Candidate->GetCapsuleComponent())
		{
			MaximumWallPlayerDiameter = FMath::Max(
				MaximumWallPlayerDiameter,
				Capsule->GetScaledCapsuleRadius() * 2.0f
			);
		}
	}

	const int32 MaximumSelectablePlayers = FMath::Max(
		0,
		Candidates.Num() -
			FMath::Max(0, Manager.FreeKickWallMinimumNonWallOutfieldPlayers)
	);
	if (MaximumSelectablePlayers <= 0)
	{
		return;
	}

	const int32 MinimumPlayers = FMath::Max(
		1,
		Manager.FreeKickWallMinimumPlayers
	);
	const int32 MaximumPlayers = FMath::Max(
		MinimumPlayers,
		Manager.FreeKickWallMaximumPlayers
	);
	const float MaximumPlayersDistance = FMath::Clamp(
		Manager.FreeKickWallMinimumGoalDistanceForMaximumPlayers,
		100.0f,
		MaximumGoalDistance
	);
	const float DistanceAlpha = FMath::Clamp(
		(GoalDistance - MaximumPlayersDistance) /
			FMath::Max(1.0f, MaximumGoalDistance - MaximumPlayersDistance),
		0.0f,
		1.0f
	);
	const int32 DesiredPlayers = FMath::RoundToInt(
		FMath::Lerp(
			static_cast<float>(MaximumPlayers),
			static_cast<float>(MinimumPlayers),
			DistanceAlpha
		)
	);
	const int32 WallPlayerCount = FMath::Clamp(
		DesiredPlayers,
		1,
		MaximumSelectablePlayers
	);

	FVector GoalRightDirection =
		Manager.GetFieldRightDirectionForTeam(DefendingTeam);
	GoalRightDirection.Z = 0.0f;
	if (!GoalRightDirection.Normalize())
	{
		GoalRightDirection = FVector::RightVector;
	}

	const float BallLateral = FVector::DotProduct(
		RestartLocation - OwnGoalLocation,
		GoalRightDirection
	);
	const float ProtectedSideSign = BallLateral >= 0.0f ? 1.0f : -1.0f;
	const FVector ProtectedGoalLocation =
		OwnGoalLocation +
		GoalRightDirection * ProtectedSideSign *
		SoccerFieldDimensions::GoalHalfWidthCm *
		FMath::Clamp(
			Manager.FreeKickWallProtectedGoalLateralAlpha,
			0.0f,
			1.0f
		);

	FVector BallToProtectedGoal = ProtectedGoalLocation - RestartLocation;
	BallToProtectedGoal.Z = 0.0f;
	if (!BallToProtectedGoal.Normalize())
	{
		return;
	}

	FVector WallLateralDirection = FVector::CrossProduct(
		FVector::UpVector,
		BallToProtectedGoal
	);
	WallLateralDirection.Z = 0.0f;
	if (!WallLateralDirection.Normalize())
	{
		return;
	}

	const float WallDistanceFromBall =
		FMath::Max(0.0f, Manager.OffsideRestartOpponentRequiredDistance) +
		FMath::Max(0.0f, Manager.OffsideRestartOpponentLegalBuffer) +
		FMath::Max(1.0f, Manager.FreeKickWallMoveAcceptanceRadius) +
		FMath::Max(0.0f, Manager.FreeKickWallExtraDistanceFromBall);
	const FVector WallCenter =
		RestartLocation + BallToProtectedGoal * WallDistanceFromBall;

	Candidates.Sort(
		[](const FWallCandidate& A, const FWallCandidate& B)
		{
			if (A.RolePriority != B.RolePriority)
			{
				return A.RolePriority < B.RolePriority;
			}
			return A.TravelDistanceSquared < B.TravelDistanceSquared;
		}
	);

	const float PlayerSpacing = FMath::Max3(
		40.0f,
		Manager.FreeKickWallPlayerSpacing,
		MaximumWallPlayerDiameter +
			FMath::Max(0.0f, Manager.FreeKickWallMinimumBodyGap)
	);
	for (int32 WallIndex = 0; WallIndex < WallPlayerCount; ++WallIndex)
	{
		ASoccerAICharacter* WallPlayer = Candidates[WallIndex].Character;
		if (!IsValid(WallPlayer))
		{
			continue;
		}

		const float CenteredIndex =
			static_cast<float>(WallIndex) -
			(static_cast<float>(WallPlayerCount - 1) * 0.5f);
		FVector WallLocation =
			WallCenter + WallLateralDirection * CenteredIndex * PlayerSpacing;
		WallLocation.Z = WallPlayer->GetActorLocation().Z;
		WallLocation = Manager.ProjectLocationToNavigation(
			WallLocation,
			WallPlayer
		);

		OpponentHoldLocations.Add(WallPlayer, WallLocation);
		DefensiveWallMembers.Add(WallPlayer);
		OpponentsThatUsedLegalReposition.Add(WallPlayer);

		if (
			FVector::Dist2D(
				WallPlayer->GetActorLocation(),
				RestartLocation
			) < WallDistanceFromBall
		)
		{
			OpponentsCompletingMandatoryEscape.Add(WallPlayer);
		}
	}

	if (DefensiveWallMembers.Num() <= 0)
	{
		return;
	}

	bDefensiveWallActive = true;

	if (IsValid(Goalkeeper))
	{
		FVector GoalkeeperLocation =
			Manager.GetGoalkeeperMoveLocation(Goalkeeper);
		GoalkeeperLocation -=
			GoalRightDirection * ProtectedSideSign *
			FMath::Max(
				0.0f,
				Manager.FreeKickWallGoalkeeperOppositeSideOffset
			);
		GoalkeeperLocation.Z = Goalkeeper->GetActorLocation().Z;
		GoalkeeperWallHoldLocation = Manager.ProjectLocationToNavigation(
			GoalkeeperLocation,
			Goalkeeper
		);
	}

	UE_LOG(
		LogTemp,
		Display,
		TEXT("[FreeKickWall] team=%d players=%d goalDistance=%.0f angle=%.1f."),
		static_cast<int32>(DefendingTeam),
		DefensiveWallMembers.Num(),
		GoalDistance,
		GoalAngleDegrees
	);
}

bool FSoccerFreeKickRestart::UpdateOpponentPositioningAfterEscape(
	ASoccerMatchManager& Manager
)
{
	if (
		!IsActive(Manager) ||
		OpponentsCompletingMandatoryEscape.Num() <= 0
	)
	{
		return false;
	}

	const float RequiredClearance =
		FMath::Max(
			0.0f,
			Manager.OffsideRestartOpponentRequiredDistance +
				FMath::Max(0.0f, Manager.OffsideRestartOpponentLegalBuffer)
		);

	const float ProtectedPathRadius =
		RequiredClearance +
		FMath::Max(0.0f, Manager.FreeKickOpponentPathSafetyMargin);

	const float ArrivalDistance =
		FMath::Max(
			1.0f,
			Manager.FreeKickOpponentEscapeArrivalDistance
		);

	const float MinimumRepositionDistance =
		FMath::Max(
			0.0f,
			Manager.FreeKickOpponentLegalRepositionMinDistance
		);

	bool bChangedAnyTarget = false;

	TArray<const ASoccerAICharacter*> EscapingOpponents;
	EscapingOpponents.Reserve(
		OpponentsCompletingMandatoryEscape.Num()
	);

	for (const ASoccerAICharacter* Candidate :
		OpponentsCompletingMandatoryEscape)
	{
		EscapingOpponents.Add(Candidate);
	}

	for (const ASoccerAICharacter* Candidate : EscapingOpponents)
	{
		if (!IsValid(Candidate))
		{
			OpponentsCompletingMandatoryEscape.Remove(Candidate);
			OpponentHoldLocations.Remove(Candidate);
			OpponentsThatUsedLegalReposition.Remove(Candidate);
			continue;
		}

		const FVector* EscapeLocation =
			OpponentHoldLocations.Find(Candidate);

		if (
			EscapeLocation == nullptr ||
			IsCharacterTooClose(Manager, Candidate) ||
			FVector::Dist2D(
				Candidate->GetActorLocation(),
				*EscapeLocation
			) > ArrivalDistance
		)
		{
			continue;
		}

		// The regulatory escape is complete. From this point on the player is
		// never sent through the circle again.
		OpponentsCompletingMandatoryEscape.Remove(Candidate);

		if (
			!Manager.bAllowFreeKickOpponentLegalReposition ||
			OpponentsThatUsedLegalReposition.Contains(Candidate)
		)
		{
			continue;
		}

		OpponentsThatUsedLegalReposition.Add(Candidate);

		FVector DesiredLocation =
			BuildOpponentDesiredMoveLocation(Manager, Candidate);

		if (
			DesiredLocation.IsNearlyZero() ||
			FVector::Dist2D(DesiredLocation, RestartLocation) <
				RequiredClearance ||
			FVector::Dist2D(
				Candidate->GetActorLocation(),
				DesiredLocation
			) < MinimumRepositionDistance ||
			!DoesNavigationPathAvoidRestartCircle(
				Manager,
				Candidate,
				DesiredLocation,
				ProtectedPathRadius
			)
		)
		{
			continue;
		}

		OpponentHoldLocations.Add(Candidate, DesiredLocation);
		bChangedAnyTarget = true;
	}

	return bChangedAnyTarget;
}

void FSoccerFreeKickRestart::AdoptOpponentRecoveryTarget(
	const ASoccerAICharacter* SoccerAICharacter,
	const FVector& LegalTargetLocation
)
{
	if (
		!IsValid(SoccerAICharacter) ||
		LegalTargetLocation.IsNearlyZero() ||
		SoccerAICharacter->GetTeam() == RestartTeam ||
		SoccerAICharacter->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper
	)
	{
		return;
	}

	if (DefensiveWallMembers.Contains(SoccerAICharacter))
	{
		return;
	}

	OpponentHoldLocations.Add(
		SoccerAICharacter,
		LegalTargetLocation
	);
	OpponentsCompletingMandatoryEscape.Add(SoccerAICharacter);
}


FVector FSoccerFreeKickRestart::GetMoveLocation(
	const ASoccerMatchManager& Manager,
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsActive(Manager) || !IsValid(SoccerAICharacter))
	{
		return FVector::ZeroVector;
	}

    // The manager may recapture all targets every few seconds. Preserve an
    // accepted, reachable ordinary-player recovery target for this preparation.
    // Do not apply to live positioning, run-up, keeper, receiver, wall or escape.
    if (Manager.MatchPlayState == ESoccerMatchPlayState::OffsideRestartSetup &&
        !Manager.IsActiveRestartLivePositioningActive() && SoccerAICharacter != TakerAI &&
        SoccerAICharacter != ReceiverAI && SoccerAICharacter->GetPlayerRole() != ESoccerPlayerRole::Goalkeeper &&
        !IsDefensiveWallMember(SoccerAICharacter) && !OpponentsCompletingMandatoryEscape.Contains(SoccerAICharacter) &&
        !Manager.ActiveRestartEmergencyAssistedBots.Contains(const_cast<ASoccerAICharacter*>(SoccerAICharacter)))
    {
        const ASoccerAIController* C = Cast<ASoccerAIController>(SoccerAICharacter->GetController());
        if (IsValid(C) && C->bUseFixedFreeKickRecovery331)
        {
            const auto& R = C->FixedFreeKickRecovery331;
            const UWorld* World = Manager.GetWorld();
            if (World && R.bAlternate && R.Manager.Get() == &Manager && R.Pawn.Get() == SoccerAICharacter &&
                R.Setup == SetupStartTime && World->GetTimeSeconds() >= R.LastWatch &&
                World->GetTimeSeconds() - R.LastWatch <= 1.f && !R.AlternateTarget.ContainsNaN())
                return R.AlternateTarget;
        }
    }

	if (SoccerAICharacter == TakerAI)
	{
		if (bHumanTakerClaimed)
		{
			return BuildFallbackTakerHoldLocation(Manager, SoccerAICharacter);
		}

		if (!AreOpponentsClear(Manager))
		{
			return !TakerWaitingLocation.IsNearlyZero()
				? TakerWaitingLocation
				: BuildTakerWaitingLocation(Manager, SoccerAICharacter);
		}
		if (bFinalRunActive)
		{
			return RunThroughLocation;
		}
		if (!RunUpStartLocation.IsNearlyZero())
		{
			return RunUpStartLocation;
		}
		return Manager.ProjectLocationToNavigation(RestartLocation, SoccerAICharacter);
	}

	if (SoccerAICharacter == ReceiverAI)
	{
		return BuildReceiverMoveLocation(Manager);
	}

	if (SoccerAICharacter->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
	{
		// El arquero defensor conserva la cobertura especial de barrera.
		if (SoccerAICharacter->GetTeam() != RestartTeam)
		{
			return BuildOpponentMoveLocation(Manager, SoccerAICharacter);
		}

		// El arquero del equipo ejecutor tampoco participa de la forma ofensiva
		// de los jugadores de campo: acompana lateralmente la pelota sin dejar
		// su profundidad segura durante la reanudacion.
		return Manager.ProjectLocationToNavigation(
			Manager.GetGoalkeeperMoveLocation(SoccerAICharacter),
			SoccerAICharacter
		);
	}

	if (SoccerAICharacter->GetTeam() == RestartTeam)
	{
		const ESoccerAIOrder RestartAttackOrder =
			Manager.GetDefaultRestartAttackOrderForCharacter(SoccerAICharacter);

		FVector DesiredLocation = Manager.BuildAttackShapeLocation(
			SoccerAICharacter,
			RestartAttackOrder
		);
		DesiredLocation = Manager.ApplyOffsideSafetyToAttackMoveLocation(
			SoccerAICharacter,
			DesiredLocation,
			RestartAttackOrder
		);
		return Manager.ProjectLocationToNavigation(DesiredLocation, SoccerAICharacter);
	}

	return BuildOpponentMoveLocation(Manager, SoccerAICharacter);
}

bool FSoccerFreeKickRestart::UpdateHumanTakerClaimDuringPreparation(
	ASoccerMatchManager& Manager
)
{
	AThirdPersonCppCharacter* CandidateHuman =
		Manager.FindHumanCharacterForTeam(RestartTeam);

	HumanTaker = IsValid(CandidateHuman)
		? CandidateHuman
		: nullptr;

	const bool bPreviousClaim = bHumanTakerClaimed;

	if (!IsValid(HumanTaker))
	{
		bHumanTakerClaimed = false;
		return bPreviousClaim != bHumanTakerClaimed;
	}

	const float ClaimRadius =
		FMath::Max(50.0f, Manager.FreeKickHumanTakerClaimRadius);
	const float ReleaseRadius =
		FMath::Max(
			ClaimRadius,
			Manager.FreeKickHumanTakerReleaseRadius
		);

	const float DistanceToRestart = FVector::Dist2D(
		HumanTaker->GetActorLocation(),
		RestartLocation
	);

	bHumanTakerClaimed =
		bPreviousClaim
		? DistanceToRestart <= ReleaseRadius
		: DistanceToRestart <= ClaimRadius;

	if (bPreviousClaim != bHumanTakerClaimed)
	{
		ASoccerDebugManager::Message(
			&Manager,
			ESoccerDebugCategory::Restarts,
			bHumanTakerClaimed
				? TEXT("TIRO LIBRE: humano reclama el saque")
				: TEXT("TIRO LIBRE: humano cede el saque al bot"),
			bHumanTakerClaimed ? FColor::Cyan : FColor::Yellow
		);
	}

	return bPreviousClaim != bHumanTakerClaimed;
}

bool FSoccerFreeKickRestart::ShouldHumanKeepExecutionClaim(
	const ASoccerMatchManager& Manager
) const
{
	if (
		!bHumanTakerClaimed ||
		!bHumanExecutionAuthorized ||
		!IsValid(HumanTaker)
	)
	{
		return false;
	}

	const float ReleaseRadius =
		FMath::Max(
			FMath::Max(50.0f, Manager.FreeKickHumanTakerClaimRadius),
			Manager.FreeKickHumanTakerReleaseRadius
		);

	return FVector::Dist2D(
		HumanTaker->GetActorLocation(),
		RestartLocation
	) <= ReleaseRadius;
}

FVector FSoccerFreeKickRestart::BuildFallbackTakerHoldLocation(
	const ASoccerMatchManager& Manager,
	const ASoccerAICharacter* SoccerAICharacter
) const
{
	if (!IsValid(SoccerAICharacter))
	{
		return FVector::ZeroVector;
	}

	const ESoccerAIOrder RestartAttackOrder =
		Manager.GetDefaultRestartAttackOrderForCharacter(SoccerAICharacter);

	FVector DesiredLocation = Manager.BuildAttackShapeLocation(
		SoccerAICharacter,
		RestartAttackOrder
	);
	DesiredLocation = Manager.ApplyOffsideSafetyToAttackMoveLocation(
		SoccerAICharacter,
		DesiredLocation,
		RestartAttackOrder
	);

	if (DesiredLocation.IsNearlyZero())
	{
		DesiredLocation = SoccerAICharacter->GetActorLocation();
	}

	// Keep the fallback visibly clear of the human run-up even if the normal
	// tactical shape happens to place this bot near the restart spot.
	const float MinimumDistance =
		FMath::Max(
			500.0f,
			FMath::Max(
				Manager.FreeKickHumanTakerClaimRadius,
				Manager.FreeKickHumanTakerReleaseRadius
			) + 100.0f
		);

	FVector FromRestart = DesiredLocation - RestartLocation;
	FromRestart.Z = 0.0f;

	if (FromRestart.Size() < MinimumDistance)
	{
		if (!FromRestart.Normalize())
		{
			FVector AttackDirection =
				Manager.GetFieldAttackDirectionForTeam(RestartTeam);
			AttackDirection.Z = 0.0f;
			if (!AttackDirection.Normalize())
			{
				AttackDirection = FVector::ForwardVector;
			}

			FromRestart =
				FVector::CrossProduct(FVector::UpVector, AttackDirection);
			FromRestart.Z = 0.0f;
			if (!FromRestart.Normalize())
			{
				FromRestart = FVector::RightVector;
			}
		}

		DesiredLocation =
			RestartLocation + FromRestart * MinimumDistance;
		DesiredLocation.Z = SoccerAICharacter->GetActorLocation().Z;
	}

	return Manager.ProjectLocationToNavigation(
		DesiredLocation,
		SoccerAICharacter
	);
}

void FSoccerFreeKickRestart::RecalculateRunUpGeometry(ASoccerMatchManager& Manager)
{
	if (!IsValid(Manager.SoccerBall) || !IsValid(TakerAI) || !IsValid(ReceiverAI))
	{
		KickDirection = FVector::ForwardVector;
		RunUpStartLocation = FVector::ZeroVector;
		RunThroughLocation = FVector::ZeroVector;
		return;
	}

	const FVector BallLocation = Manager.SoccerBall->GetActorLocation();
	const FVector ReceiverTargetLocation = BuildReceiverMoveLocation(Manager);
	KickDirection = ReceiverTargetLocation - BallLocation;
	KickDirection.Z = 0.0f;

	if (!KickDirection.Normalize())
	{
		KickDirection = Manager.GetFieldAttackDirectionForTeam(RestartTeam);
		KickDirection.Z = 0.0f;
		if (!KickDirection.Normalize())
		{
			KickDirection = FVector::ForwardVector;
		}
	}

	RunUpStartLocation =
		BallLocation - KickDirection * FMath::Max(50.0f, Manager.OffsideRestartRunUpDistance);
	RunUpStartLocation.Z = TakerAI->GetActorLocation().Z;
	RunUpStartLocation = Manager.ProjectLocationToNavigation(RunUpStartLocation, TakerAI);

	RunThroughLocation =
		BallLocation + KickDirection * FMath::Max(50.0f, Manager.OffsideRestartRunThroughDistance);
	RunThroughLocation.Z = TakerAI->GetActorLocation().Z;
	RunThroughLocation = Manager.ProjectLocationToNavigation(RunThroughLocation, TakerAI);
}

void FSoccerFreeKickRestart::BeginFinalRun(ASoccerMatchManager& Manager)
{
	if (!IsValid(TakerAI) || !IsValid(ReceiverAI) || !IsValid(Manager.SoccerBall))
	{
		return;
	}

	bHumanTakerClaimed = false;
	bHumanExecutionAuthorized = false;

	Manager.SelectActiveRestartExecutionReceiver(
		RestartTeam,
		TakerAI,
		ReceiverAI,
		false
	);

	const FVector BallLocation = Manager.SoccerBall->GetActorLocation();
	const FVector ReceiverTargetLocation =
		Manager.GetActiveRestartExecutionTargetLocation(
			BuildReceiverMoveLocation(Manager)
		);
	KickDirection = ReceiverTargetLocation - BallLocation;
	KickDirection.Z = 0.0f;

	if (!KickDirection.Normalize())
	{
		KickDirection = Manager.GetFieldAttackDirectionForTeam(RestartTeam);
	}

	if (!Manager.BuildRestartKickRunGeometryFromCurrentTaker(
		TakerAI,
		Manager.OffsideRestartRunThroughDistance,
		RunDirection,
		RunThroughLocation
	))
	{
		return;
	}

	bFinalRunActive = true;
	Manager.InitializeRestartKickContactTracking(ContactTracker, TakerAI);
	Manager.MatchPlayState = ESoccerMatchPlayState::OffsideRestartTaking;
	Manager.ResetActiveRestartReadyHold();
}

bool FSoccerFreeKickRestart::IsTakerAtBallContact(ASoccerMatchManager& Manager)
{
	if (!bFinalRunActive)
	{
		Manager.ResetRestartKickContactTracking(ContactTracker);
		return false;
	}

	const ERestartKickContactResult ContactResult = Manager.EvaluateRestartKickContact(
		TakerAI,
		RunDirection,
		Manager.OffsideRestartMaxBallSurfaceGapForKick,
		Manager.OffsideRestartMinimumFacingDot,
		ContactTracker
	);

	if (ContactResult == ERestartKickContactResult::MissedBall)
	{
		RecoverFinalRunAfterMiss(Manager);
		return false;
	}

	return ContactResult == ERestartKickContactResult::Contact;
}

void FSoccerFreeKickRestart::RecoverFinalRunAfterMiss(ASoccerMatchManager& Manager)
{
	bFinalRunActive = false;
	Manager.ResetRestartKickContactTracking(ContactTracker);
	RecalculateRunUpGeometry(Manager);

	if (IsValid(TakerAI) && !RunUpStartLocation.IsNearlyZero())
	{
		Manager.ActiveRestartAITargetLocations.Add(TakerAI, RunUpStartLocation);
	}

	Manager.ResetActiveRestartReadyHold();
}

void FSoccerFreeKickRestart::ResetRuntime(ASoccerMatchManager& Manager)
{
	if (bAIKickMontageStarted && IsValid(TakerAI))
	{
		TakerAI->CancelAIKickMontageBeforeImpact();
	}

	bFinalRunActive = false;
	bAIKickMontageStarted = false;
	PendingAIKickTargetLocation = FVector::ZeroVector;
	RestartType = ESoccerRestartType::None;
	RestartTeam = ESoccerTeam::PlayerTeam;
	RestartLocation = FVector::ZeroVector;
	SetupStartTime = -1000.0f;
	TakerAI = nullptr;
	ReceiverAI = nullptr;
	HumanTaker = nullptr;
	bHumanTakerClaimed = false;
	bHumanExecutionAuthorized = false;
	TakerWaitingLocation = FVector::ZeroVector;
	ReceiverHoldLocation = FVector::ZeroVector;
	OpponentHoldLocations.Empty();
	OpponentsCompletingMandatoryEscape.Empty();
	OpponentsThatUsedLegalReposition.Empty();
	DefensiveWallMembers.Empty();
	GoalkeeperWallHoldLocation = FVector::ZeroVector;
	bDefensiveWallActive = false;
	KickDirection = FVector::ForwardVector;
	RunDirection = FVector::ForwardVector;
	RunUpStartLocation = FVector::ZeroVector;
	RunThroughLocation = FVector::ZeroVector;
	Manager.ResetRestartKickContactTracking(ContactTracker);
}
