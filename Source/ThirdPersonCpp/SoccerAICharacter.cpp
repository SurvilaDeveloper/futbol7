//SoccerAICharacter.cpp

#include "SoccerAICharacter.h"
#include "SoccerTraceBridge83.h"
#include "AnimNotify_SoccerTurnContact34.h"
#include "SoccerTurnPhysics341.h"
#include "SoccerTurnMovement34310534.h"
#include "SoccerAutoPassRecovery34310536.h"
#include "SoccerAutoPassApproach34310537.h"
#include "SoccerAutoPassLaunch34310538.h"
#include "SoccerTurnApproachCapture343105.h"
#include "SoccerTurnGeometry3421.h"
#include "Templates/SharedPointer.h"
#include "HAL/PlatformTime.h"
#include "HAL/ConsoleManager.h"
#include "SoccerAIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Rondo/SoccerRondoGameMode.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "SoccerBall.h"
#include "SoccerContactGeometryUC3.h"
#include "SoccerDebugManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "TimerManager.h"
#include "Engine/CurveTable.h"
#include "Curves/RealCurve.h"
#include "DrawDebugHelpers.h"
#include "SoccerMatchManager.h"
#include "SoccerField.h"
#include "SoccerPlayerProfile.h"
#include "EngineUtils.h"
#include "CoreGlobals.h"

namespace
{
    // Same exporter gate as the native Notify bridge. Do not spend time
    // on counterfactual searches in ordinary matches or non-editor builds.
    bool SoccerAIReachTraceEnabledUC53()
    {
#if WITH_EDITOR
        const IConsoleVariable* Gate=IConsoleManager::Get().FindConsoleVariable(TEXT("Soccer.Trace82.Enabled"));
        return Gate && Gate->GetInt()!=0;
#else
        return false;
#endif
    }
}

ASoccerAICharacter::ASoccerAICharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	CurrentAIMovementMode =
		ESoccerAIMovementMode::Run;

	CurrentAIMovementReason =
		ESoccerAIMovementReason::NormalPlay;

	GetCharacterMovement()->MaxWalkSpeed = RunSpeed;
	GetCharacterMovement()->bOrientRotationToMovement = true;

	bUseControllerRotationYaw = false;
}

bool ASoccerAICharacter::StartGoalkeeperRetreatBackpedalAnimation()
{
	if (
		GetPlayerRole() != ESoccerPlayerRole::Goalkeeper ||
		GoalkeeperRetreatBackpedalAnimation == nullptr ||
		GetMesh() == nullptr
		)
	{
		return false;
	}

	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();

	if (AnimInstance == nullptr)
	{
		return false;
	}

	if (
		ActiveGoalkeeperRetreatBackpedalMontage != nullptr &&
		AnimInstance->Montage_IsPlaying(
			ActiveGoalkeeperRetreatBackpedalMontage
		)
		)
	{
		return true;
	}

	ActiveGoalkeeperRetreatBackpedalMontage =
		AnimInstance->PlaySlotAnimationAsDynamicMontage(
			GoalkeeperRetreatBackpedalAnimation,
			GoalkeeperRetreatBackpedalSlotName,
			FMath::Max(0.0f, GoalkeeperRetreatBackpedalBlendInTime),
			FMath::Max(0.0f, GoalkeeperRetreatBackpedalBlendOutTime),
			FMath::Max(0.10f, GoalkeeperRetreatBackpedalPlayRate),
			FMath::Max(1, GoalkeeperRetreatBackpedalLoopCount),
			-1.0f,
			0.0f
		);

	return ActiveGoalkeeperRetreatBackpedalMontage != nullptr;
}

void ASoccerAICharacter::StopGoalkeeperRetreatBackpedalAnimation(
	float BlendOutTime
)
{
	if (ActiveGoalkeeperRetreatBackpedalMontage == nullptr)
	{
		return;
	}

	if (GetMesh() != nullptr)
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			const float SafeBlendOutTime =
				BlendOutTime >= 0.0f
				? BlendOutTime
				: GoalkeeperRetreatBackpedalBlendOutTime;

			// Do not gate this with Montage_IsActive(). Dynamic montages can be
			// transitioning through the slot while that query is already false.
			// In that case clearing our pointer without issuing Montage_Stop()
			// leaves the backpedal pose alive until another montage replaces it.
			AnimInstance->Montage_Stop(
				FMath::Max(0.0f, SafeBlendOutTime),
				ActiveGoalkeeperRetreatBackpedalMontage
			);
		}
	}

	ActiveGoalkeeperRetreatBackpedalMontage = nullptr;
}

void ASoccerAICharacter::UpdateGoalkeeperRetreatBackpedalAnimationFromVelocity()
{
	if (
		GetPlayerRole() != ESoccerPlayerRole::Goalkeeper ||
		GoalkeeperRetreatBackpedalAnimation == nullptr ||
		bGoalkeeperActionActive ||
		bAIIsPossessingBall ||
		bAIIsKickingForAnimation
		)
	{
		StopGoalkeeperRetreatBackpedalAnimation();
		return;
	}

	const UCharacterMovementComponent* Movement = GetCharacterMovement();

	if (Movement == nullptr)
	{
		StopGoalkeeperRetreatBackpedalAnimation();
		return;
	}

	FVector HorizontalVelocity = Movement->Velocity;
	HorizontalVelocity.Z = 0.0f;

	FVector ForwardDirection = GetActorForwardVector();
	ForwardDirection.Z = 0.0f;

	if (!ForwardDirection.Normalize())
	{
		StopGoalkeeperRetreatBackpedalAnimation();
		return;
	}

	const float ForwardSpeed = FVector::DotProduct(
		HorizontalVelocity,
		ForwardDirection
	);

	const float SafeStartSpeed =
		FMath::Max(1.0f, GoalkeeperBackpedalStartSpeed);

	const float SafeStopSpeed =
		FMath::Clamp(
			GoalkeeperBackpedalStopSpeed,
			0.0f,
			SafeStartSpeed
		);

	// La referencia del montage es nuestra fuente de verdad. No usamos
	// Montage_IsPlaying() para decidir el stop porque un Dynamic Montage
	// puede seguir afectando el slot durante una transicion aunque esa
	// consulta ya haya cambiado de estado.
	const bool bBackpedalMontageTracked =
		ActiveGoalkeeperRetreatBackpedalMontage != nullptr;

	if (!bBackpedalMontageTracked)
	{
		if (ForwardSpeed <= -SafeStartSpeed)
		{
			StartGoalkeeperRetreatBackpedalAnimation();
		}

		return;
	}

	if (ForwardSpeed >= -SafeStopSpeed)
	{
		StopGoalkeeperRetreatBackpedalAnimation();
	}
}

void ASoccerAICharacter::BeginPlay()
{
	Super::BeginPlay();

	ApplyPlayerProfilePhysicalTuning();

	GetCharacterMovement()->MaxWalkSpeed = RunSpeed;

	if (GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
	{
		GetCharacterMovement()->bOrientRotationToMovement = false;
		GetCharacterMovement()->bUseControllerDesiredRotation = false;

		bUseControllerRotationYaw = false;
	}
	else
	{
		GetCharacterMovement()->bOrientRotationToMovement = true;
		GetCharacterMovement()->bUseControllerDesiredRotation = false;

		bUseControllerRotationYaw = false;
	}
	RequestAIMovementMode(
		ESoccerAIMovementMode::Run,
		ESoccerAIMovementReason::NormalPlay,
		true
	);
}

void ASoccerAICharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ResetAISharedReception34310537(TEXT("ACTION"));
    ClearAISharedPreparation34310533(TEXT("END_PLAY"));
    ResetAIProgressiveTurn34310531();
    ResetTurnContact34();
    if (GetWorld())
    {
        GetWorldTimerManager().ClearTimer(AIDribbleTurnImpactTimerHandle);
        GetWorldTimerManager().ClearTimer(AIDribbleTurnFinishTimerHandle);
    }
    EndTurnMontageDiag32();
    Super::EndPlay(EndPlayReason);
}

void ASoccerAICharacter::NotifyHit(UPrimitiveComponent* SelfComponentUC551,AActor* OtherActorUC551,
    UPrimitiveComponent* OtherComponentUC551,bool bSelfMovedUC551,FVector HitLocationUC551,
    FVector HitNormalUC551,FVector NormalImpulseUC551,const FHitResult& HitUC551)
{
    // Native hit evidence, not a movement veto. Some collisions may not emit
    // NotifyHit; absence of a trace is not proof that the path was clear.
    if (bAIUC55Active && bAIProgressiveTurn34310531 && !bAIDribbleTurnAutoPassHasImpactedBall &&
        !bAIUC551ContactReported && bLogAIReachUC53 && SoccerAIReachTraceEnabledUC53() &&
        (HitUC551.bBlockingHit || HitUC551.bStartPenetrating))
    {
        ++AIUC551BlockingHits;
        const bool bCapsuleUC551=SelfComponentUC551==GetCapsuleComponent();
        if (bCapsuleUC551) ++AIUC551CapsuleHits;
        // Bound the number of records per turn, but keep counting subsequent hits.
        if (AIUC551BlockingHits<=4)
        {
            SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_UC551_BLOCK_HIT"),
                FString::Printf(TEXT("other=%s selfComp=%s otherComp=%s capsule=%d selfMoved=%d blocking=%d penetrating=%d penetrationCm=%.3f incomingDot=%.3f normal=%s"),
                    *GetNameSafe(OtherActorUC551),*GetNameSafe(SelfComponentUC551),*GetNameSafe(OtherComponentUC551),
                    bCapsuleUC551?1:0,bSelfMovedUC551?1:0,HitUC551.bBlockingHit?1:0,HitUC551.bStartPenetrating?1:0,
                    HitUC551.PenetrationDepth,FVector::DotProduct(AIProgressiveIncoming34310531,HitNormalUC551),*HitNormalUC551.ToString()));
        }
    }
    Super::NotifyHit(SelfComponentUC551,OtherActorUC551,OtherComponentUC551,bSelfMovedUC551,
        HitLocationUC551,HitNormalUC551,NormalImpulseUC551,HitUC551);
}

void ASoccerAICharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

    // Sample the world delta used by the contact planner, not wall time.
    if (GetWorld() && bUseUC5PlannedAITurnContact && bUseUC51FrameContactPrediction &&
        bUseUC55VariableFramePrediction && AIUC55HistoryFrame!=GFrameCounter)
    {
        if (AIUC55HistoryFrame!=GFrameCounter-1)
            AIUC55FrameHistory=SoccerTurnFramePredictionUC55::FFrameHistory();
        AIUC55HistoryFrame=GFrameCounter;
        AIUC55FrameHistory.Add(GetWorld()->GetDeltaSeconds());
    }

    if (bTurnPrep31Active && !IsTurnPrepOwner31()) CancelTurnPreparation31(TEXT("INTERRUPT"));
    if (OwnsAISharedPreparation34310533() && AISharedPreparation34310533.IsActive() &&
        (!GetWorld() || !AISharedPreparation34310533.IsTimeValid(GetWorld()->GetTimeSeconds(),GetWorld()->GetDeltaSeconds())))
        CancelTurnPreparation31(TEXT("TIME"));
    // Observe even after the kick, until the turn state ends. This is read-only.
    if (bTurnDiag32Observing) SampleTurnMontageDiag32(TEXT("TICK"));

	if (bAIKickMontageActive && ShouldCancelPendingAIKickAnimation())
	{
		CancelPendingAIKickAnimation(true);
	}

	if (ShouldCancelTrainingDribbleTurn6AM10())
	{
		CancelTrainingDribbleTurn6AM10();
	}

    ValidateAIProgressiveResume34310534();
    // Higher priority actions retain their movement. Never drive a stale turn.
    if (bAIProgressiveTurn34310531)
    {
        const bool bInterrupted = IsTackleActive() || IsTackleEvasionActive() ||
            IsTackleFallReactionActive() || IsAerialActionQueuedOrPlaying() ||
            !GetCharacterMovement() || !GetCharacterMovement()->IsMovingOnGround();
        if (bInterrupted) CancelAIProgressiveTurn34310531(TEXT("ACTION"));
        else if (!bAIDribbleTurnAutoPassHasImpactedBall)
        {
            if (const TCHAR* Reason = GetTurnContactCancelReason34()) CancelAIProgressiveTurn34310531(Reason);
            else if (!IsTurnContactInstanceLive34()) CancelAIProgressiveTurn34310531(TEXT("MONTAGE"));
        }
    }
	if (IsAerialActionLocked() || IsAerialActionWaitingToStart())
	{
		StopGoalkeeperRetreatBackpedalAnimation();

		ScriptedLocomotionVelocity = FVector::ZeroVector;
		bScriptedLocomotionVelocityActive = false;

		if (UCharacterMovementComponent* Movement = GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
		}

		UpdateAIPlayerEnergy(DeltaTime);
		return;
	}

	if (bAIIsPossessingBall && !IsValid(ControlledBall))
	{
		bAIIsPossessingBall = false;
		bGoalkeeperHoldingBall = false;
		ControlledBall = nullptr;

		RequestAIMovementReevaluation();
	}

	UpdateAIDribbleTurnActorRotation(DeltaTime);
    UpdateAIProgressiveMovement34310531();
    if (TurnDiag3Id != 0 && bAIDribbleTurnAutoPassActive && !bAIDribbleTurnAutoPassHasImpactedBall)
    {
        SampleTurnDiag3(TEXT("TICK"), TurnDiagBall.Get(), false);
    }

	UpdateAIPlayerEnergy(DeltaTime);
	UpdateAIMovementSpeed();

	UpdateGoalkeeperSaveCurveMotion();
	UpdateGoalkeeperActionState();
	UpdateGoalkeeperRetreatBackpedalAnimationFromVelocity();
}

AActor* ASoccerAICharacter::GetHomePositionActor() const
{
	return HomePositionActor;
}

bool ASoccerAICharacter::ResolveAerialActiveHeaderTarget(
	FVector& OutTargetLocation
) const
{
	if (
		bHasAIAerialHeaderTarget &&
		(
			AIAerialHeaderTactic ==
				ESoccerAIAerialHeaderTactic::ShotAtGoal ||
			AIAerialHeaderTactic ==
				ESoccerAIAerialHeaderTactic::PassToTeammate ||
			AIAerialHeaderTactic ==
				ESoccerAIAerialHeaderTactic::ProlongAttack
		)
	)
	{
		OutTargetLocation = AIAerialHeaderTargetLocation;
		return true;
	}

	UWorld* World = GetWorld();

	if (World != nullptr)
	{
		for (TActorIterator<ASoccerMatchManager> It(World); It; ++It)
		{
			ASoccerMatchManager* MatchManager = *It;

			if (IsValid(MatchManager))
			{
				OutTargetLocation =
					MatchManager->GetShotTargetLocation(this);
				return true;
			}
		}
	}

	return Super::ResolveAerialActiveHeaderTarget(
		OutTargetLocation
	);
}

bool ASoccerAICharacter::ResolveAerialDefensiveBlockTarget(
	FVector& OutTargetLocation
) const
{
	if (
		bHasAIAerialHeaderTarget &&
		(
			AIAerialHeaderTactic ==
				ESoccerAIAerialHeaderTactic::DefensiveClearance ||
			AIAerialHeaderTactic ==
				ESoccerAIAerialHeaderTactic::DefensivePass
		)
	)
	{
		OutTargetLocation = AIAerialHeaderTargetLocation;
		return true;
	}

	return Super::ResolveAerialDefensiveBlockTarget(
		OutTargetLocation
	);
}

float ASoccerAICharacter::ResolveAerialActiveHeaderSpeedOverride() const
{
	if (
		bHasAIAerialHeaderTarget &&
		(
			AIAerialHeaderTactic ==
				ESoccerAIAerialHeaderTactic::ShotAtGoal ||
			AIAerialHeaderTactic ==
				ESoccerAIAerialHeaderTactic::PassToTeammate ||
			AIAerialHeaderTactic ==
				ESoccerAIAerialHeaderTactic::ProlongAttack
		)
	)
	{
		return AIAerialHeaderHorizontalSpeedOverride;
	}

	return Super::ResolveAerialActiveHeaderSpeedOverride();
}

float ASoccerAICharacter::ResolveAerialDefensiveBlockSpeedOverride() const
{
	if (
		bHasAIAerialHeaderTarget &&
		(
			AIAerialHeaderTactic ==
				ESoccerAIAerialHeaderTactic::DefensiveClearance ||
			AIAerialHeaderTactic ==
				ESoccerAIAerialHeaderTactic::DefensivePass
		)
	)
	{
		return AIAerialHeaderHorizontalSpeedOverride;
	}

	return Super::ResolveAerialDefensiveBlockSpeedOverride();
}

void ASoccerAICharacter::OnAerialBallContactResolved(
	const FSoccerAerialContactResult& ContactResult
)
{
	Super::OnAerialBallContactResolved(ContactResult);
    if (ContactResult.bContactResolved && ContactResult.bTouchAcceptedByRules &&
        AIAerialHeaderTactic == ESoccerAIAerialHeaderTactic::ShotAtGoal)
    {
        if (UWorld* StatisticsWorld = GetWorld())
        {
            for (TActorIterator<ASoccerMatchManager> It(StatisticsWorld); It; ++It)
            {
                if (IsValid(*It))
                {
                    (*It)->RegisterShot5E(this);
                    break;
                }
            }
        }
    }
	ClearAIAerialHeaderDecision();
}

void ASoccerAICharacter::ConfigureAIAerialHeaderDecision(
	ESoccerAIAerialHeaderTactic NewTactic,
	const FVector& TargetLocation,
	float HorizontalSpeedOverride
)
{
	AIAerialHeaderTactic = NewTactic;
	AIAerialHeaderTargetLocation = TargetLocation;
	AIAerialHeaderHorizontalSpeedOverride = HorizontalSpeedOverride;
	bHasAIAerialHeaderTarget =
		NewTactic != ESoccerAIAerialHeaderTactic::None &&
		!TargetLocation.ContainsNaN();
}

void ASoccerAICharacter::ClearAIAerialHeaderDecision()
{
	AIAerialHeaderTactic = ESoccerAIAerialHeaderTactic::None;
	bHasAIAerialHeaderTarget = false;
	AIAerialHeaderTargetLocation = FVector::ZeroVector;
	AIAerialHeaderHorizontalSpeedOverride = -1.0f;
}

bool ASoccerAICharacter::HasAIAerialHeaderTarget() const
{
	return bHasAIAerialHeaderTarget;
}

FVector ASoccerAICharacter::GetAIAerialHeaderTargetLocation() const
{
	return bHasAIAerialHeaderTarget
		? AIAerialHeaderTargetLocation
		: FVector::ZeroVector;
}

FVector ASoccerAICharacter::GetVelocity() const
{
	if (bScriptedLocomotionVelocityActive)
	{
		return ScriptedLocomotionVelocity;
	}

	return Super::GetVelocity();
}

void ASoccerAICharacter::SetScriptedLocomotionVelocity(
	const FVector& WorldVelocity,
	ESoccerAIMovementMode MovementMode,
	ESoccerAIMovementReason MovementReason
)
{
	ScriptedLocomotionVelocity = WorldVelocity;
	ScriptedLocomotionVelocity.Z = 0.0f;

	bScriptedLocomotionVelocityActive =
		!ScriptedLocomotionVelocity.IsNearlyZero();

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->Velocity = ScriptedLocomotionVelocity;
	}

	if (bScriptedLocomotionVelocityActive)
	{
		RequestAIMovementMode(
			MovementMode,
			MovementReason,
			true
		);
	}
}

void ASoccerAICharacter::ClearScriptedLocomotionVelocity()
{
	bScriptedLocomotionVelocityActive = false;
	ScriptedLocomotionVelocity = FVector::ZeroVector;

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->Velocity = FVector::ZeroVector;
	}

	RequestAIMovementReevaluation();
}

void ASoccerAICharacter::SetAIPossessionCarryActive(bool bNewActive)
{
	const bool bCanCarryBall =
		bNewActive &&
		bAIIsPossessingBall &&
		!bGoalkeeperHoldingBall &&
		IsValid(ControlledBall);

	if (bAIPossessionCarryActive == bCanCarryBall)
	{
		return;
	}

	// Open-play carry is logical only. The ball keeps simulating physics and
	// retains both its linear and angular velocity. This flag still describes
	// the tactical/animation state, but it no longer attaches, blends or snaps
	// the ball to a point in front of the character.
	bAIPossessionCarryActive = bCanCarryBall;
	bAICarryEntryBlendActive = false;
}

void ASoccerAICharacter::SetAIChasingBall(bool bNewAIChasingBall)
{
	if (bAIIsChasingBall == bNewAIChasingBall)
	{
		return;
	}

	bAIIsChasingBall = bNewAIChasingBall;

	if (bAIIsChasingBall)
	{
		RequestAIMovementMode(
			ESoccerAIMovementMode::FastRun,
			ESoccerAIMovementReason::FreeBallRace,
			true
		);
	}
	else
	{
		RequestAIMovementReevaluation();
	}
}

void ASoccerAICharacter::UpdateSoccerAnimationState()
{
	Super::UpdateSoccerAnimationState();

	UWorld* World = GetWorld();

	const float CurrentTime =
		World != nullptr
		? World->GetTimeSeconds()
		: 0.0f;

	if (bAIIsKickingForAnimation && CurrentTime >= AIKickingAnimationEndTime)
	{
		bAIIsKickingForAnimation = false;
	}

	const bool bShouldForceTurnLocomotion =
		bAIDribbleTurnAutoPassActive;

	const float ForcedTurnSpeed =
		bAIDribbleTurnAutoPassActive
		? ActiveAIDribbleTurnForcedLocomotionSpeed
		: 0.0f;

	SetSoccerAnimationState(
		bAIIsPossessingBall || bAIDribbleTurnAutoPassActive,
		bAIIsChasingBall,
		bAIIsKickingForAnimation &&
		!bAIDribbleTurnAutoPassActive &&
		!bGoalkeeperActionActive,
		GetAIPlayerEnergyPercent(),
		bShouldForceTurnLocomotion,
		ForcedTurnSpeed
	);
}

void ASoccerAICharacter::PossessAIBall(ASoccerBall* NewControlledBall)
{
    ResetAISharedReception34310537(TEXT("ACTION"));
	if (!IsValid(NewControlledBall))
	{
		return;
	}

    if (OwnsAIProgressiveTurnMovement34310531()) CancelAIProgressiveTurn34310531(TEXT("NEW_POSSESSION"));
    if (bAISharedDestination34310535) ClearAIAutoPassState();
    CancelTurnPreparation31(TEXT("NEW_POSSESSION"));
    AISharedPreparation34310533.ResetOrder();
    bTurnPrep31Tried = false;
    bTurnPrep31RetryLogged = false;

	// A new possession invalidates a kick that was still waiting for impact.
	// This prevents an old timer from kicking a ball after control changed.
	if (bAIKickMontageActive)
	{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (IsValid(PendingAIKickBall) && !bPendingAIKickHasImpactedBall)
            PendingAIKickBall->CancelShotUC681(this,TEXT("NEW_POSSESSION"));
#endif
		CancelPendingAIKickAnimation(true);
	}

	// Toda posesiï¿½n nueva comienza como posesiï¿½n normal.
	// HoldGoalkeeperBallInHands() la marcarï¿½ despuï¿½s
	// explï¿½citamente como pelota sostenida.
	bGoalkeeperHoldingBall = false;

	ControlledBall = NewControlledBall;
	bAIIsPossessingBall = true;
	++AIPossessionSequence;
	bAIIsChasingBall = false;
	bAIPossessionCarryActive = false;
	bAICarryEntryBlendActive = false;

	LastAIPossessionStartTime =
		GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;

	AIDribbleTurnCurrentDirection =
		GetActorForwardVector();

	AIDribbleTurnCurrentDirection.Z = 0.0f;
	AIDribbleTurnCurrentDirection =
		AIDribbleTurnCurrentDirection.GetSafeNormal();

	// Field possession is logical only. SetPossessed(false) guarantees that the
	// rigid body is awake without erasing the velocity with which it arrived.
	ControlledBall->SetPossessed(false);
	ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Control, ControlledBall->GetActorLocation());

	RequestAIMovementReevaluation();
}

void ASoccerAICharacter::ReleaseAIBall(bool bStartRecoveryCooldown)
{
    ResetAISharedReception34310537(TEXT("ACTION"));
    CancelTurnPreparation31(TEXT("RELEASE"));
	// A completed turn calls ReleaseAIBall from its own physical impact.
	// Only an EXTERNAL loss before that impact invalidates the pending turn.
	if (bTrainingDribbleTurn6AM10 && !bAIDribbleTurnAutoPassHasImpactedBall)
	{
		CancelTrainingDribbleTurn6AM10();
	}

	// External possession cleanup (restart, reset, etc.) must also erase a
	// delayed kick. The normal montage-start path calls ReleaseAIBall before
	// bAIKickMontageActive is set, so it does not enter this branch.
	if (bAIKickMontageActive)
	{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (IsValid(PendingAIKickBall) && !bPendingAIKickHasImpactedBall)
            PendingAIKickBall->CancelShotUC681(this,TEXT("POSSESSION_CLEANUP"));
#endif
		CancelPendingAIKickAnimation(true);
	}

	const bool bHadPossession =
		bAIIsPossessingBall;

	ASoccerBall* BallToRelease =
		ControlledBall;
    if (TurnDiag3Id != 0 && bAIDribbleTurnAutoPassActive &&
        !bAIDribbleTurnAutoPassHasImpactedBall && bHadPossession)
    {
        UE_LOG(LogTemp, Display, TEXT("[KickDiag3] LOSS id=%u f=%llu"),
            TurnDiag3Id, static_cast<unsigned long long>(GFrameCounter));
        SampleTurnDiag3(TEXT("LOSS"), BallToRelease, true);
    }
    if (OwnsAIProgressiveTurnMovement34310531()) CancelAIProgressiveTurn34310531(TEXT("LOST_CONTROL"));

	if (IsValid(BallToRelease))
	{
		const bool bWasAttachedToThisCharacter =
			BallToRelease->GetAttachParentActor() == this;

		if (
			bGoalkeeperHoldingBall ||
			bWasAttachedToThisCharacter
			)
		{
			BallToRelease->DetachFromActor(
				FDetachmentTransformRules::
				KeepWorldTransform
			);
		}

		// Mientras estaba en las manos quedï¿½ sin colisiï¿½n.
		BallToRelease->SetActorEnableCollision(true);

		// Reactiva fï¿½sica y gravedad.
		BallToRelease->SetPossessed(false);
	}

	ControlledBall = nullptr;
	bAIIsPossessingBall = false;
	bGoalkeeperHoldingBall = false;
	bAIPossessionCarryActive = false;
	bAICarryEntryBlendActive = false;

	if (bHadPossession && bStartRecoveryCooldown)
	{
		LastAIBallReleasedTime =
			GetWorld() != nullptr
			? GetWorld()->GetTimeSeconds()
			: 0.0f;
	}

	RequestAIMovementReevaluation();
}

bool ASoccerAICharacter::WouldAutoPassCrossOwnBody22(const ASoccerBall* Ball,
    const FVector& Target, float Speed, float MinTime, float MaxTime, bool* bOutPredictiveOnly) const
{
    if (bOutPredictiveOnly) *bOutPredictiveOnly = false;
    return bUseAutoPassOwnBodyGuard22 && IsValid(Ball) &&
        Ball->WouldTargetKickCrossOwnBody22(this, Target, Speed, MinTime, MaxTime, bOutPredictiveOnly);
}

bool ASoccerAICharacter::PrepareDefensiveAutoPass22(const ASoccerBall* Ball,
    FVector& InOutTarget, float& InOutSpeed, float MinTime, float MaxTime) const
{
    if (!IsValid(Ball)) return false;
    InOutTarget = GetProfileAdjustedAutoPassTarget(Ball->GetActorLocation(), InOutTarget);
    InOutSpeed = GetProfileAdjustedDribbleTouchSpeed(InOutSpeed, true);
    float MontageSpeed = InOutSpeed;
    if (bPlayImmediateDefensiveContactAnimation && !bAIKickMontageActive)
    {
        if (!SelectAIKickMontageForBallLocation(Ball->GetActorLocation(), InOutTarget, MontageSpeed, false))
            MontageSpeed = InOutSpeed;
    }
    bool bPredictiveOnly = false;
    if (!WouldAutoPassCrossOwnBody22(Ball, InOutTarget, InOutSpeed, MinTime, MaxTime, &bPredictiveOnly) &&
        !WouldAutoPassCrossOwnBody22(Ball, InOutTarget, MontageSpeed, MinTime, MaxTime, &bPredictiveOnly)) return true;
    if (Ball->IsKickDiag1Enabled())
        UE_LOG(LogTemp, Display, TEXT("[KickDiag22] BLOCK phase=DEF bot=%s mode=%s"),
            *GetName(), bPredictiveOnly ? TEXT("REL") : TEXT("STATIC"));
    return false;
}

bool ASoccerAICharacter::RejectAutoPassImpact22(ASoccerBall* Ball,
    const FVector& Target, float Speed, float MinTime, float MaxTime, const TCHAR* Phase)
{
    bool bPredictiveOnly = false;
    if (!WouldAutoPassCrossOwnBody22(Ball, Target, Speed, MinTime, MaxTime, &bPredictiveOnly)) return false;
    if (Ball->IsKickDiag1Enabled())
        UE_LOG(LogTemp, Display, TEXT("[KickDiag22] BLOCK phase=%s bot=%s mode=%s"),
            Phase, *GetName(), bPredictiveOnly ? TEXT("REL") : TEXT("STATIC"));
    Ball->LogKickMissDiag1(this,
        FSoccerKickDiagScope1::Resolve(this, ESoccerKickIntentDiag1::Auto), TEXT("SELF_PATH"));
    return true;
}

void ASoccerAICharacter::ExecuteImmediateAIContactKick(
	ASoccerBall* SoccerBall,
	const FVector& TargetLocation,
	float HorizontalSpeed,
	float MinTravelTime,
	float MaxTravelTime,
	bool bUseAirTarget,
	bool bTreatAsShot,
	bool bTreatAsControlledTouch,
	bool bForceGroundPass,
    bool bControlledTouchPrepared22
)
{
    FSoccerKickDiagScope1 KickDiagScope(this, bTreatAsShot ? ESoccerKickIntentDiag1::Shot : bTreatAsControlledTouch ? ESoccerKickIntentDiag1::Auto : ESoccerKickIntentDiag1::Other, true);

	if (!IsValid(SoccerBall) || TargetLocation.IsNearlyZero())
	{
		return;
	}

	const FVector BallLocation = SoccerBall->GetActorLocation();
	FVector ExecutedTarget = TargetLocation;
	float ExecutedSpeed = HorizontalSpeed;

	if (bTreatAsControlledTouch)
	{
        if (!bControlledTouchPrepared22)
        {
            ExecutedTarget = GetProfileAdjustedAutoPassTarget(BallLocation, ExecutedTarget);
            ExecutedSpeed = GetProfileAdjustedDribbleTouchSpeed(ExecutedSpeed, true);
        }
        if (!bUseAirTarget && !bForceGroundPass &&
            RejectAutoPassImpact22(SoccerBall, ExecutedTarget, ExecutedSpeed,
                MinTravelTime, MaxTravelTime, TEXT("CONTACT"))) return;
	}
	else
	{
		ExecutedTarget = GetProfileAdjustedTechnicalKickTarget(BallLocation, ExecutedTarget, bTreatAsShot);
		ExecutedSpeed = GetProfileAdjustedTechnicalKickSpeed(ExecutedSpeed, bTreatAsShot);
	}

	if (bPlayImmediateDefensiveContactAnimation && !bAIKickMontageActive)
	{
		float MontageAdjustedSpeed = ExecutedSpeed;
		UAnimMontage* ContactMontage = SelectAIKickMontageForBallLocation(
			BallLocation,
			ExecutedTarget,
			MontageAdjustedSpeed,
			bForceGroundPass
		);

		if (ContactMontage != nullptr)
		{
            if (bTreatAsControlledTouch && !bUseAirTarget && !bForceGroundPass &&
                SoccerBall->IsKickDiag23PredictiveGuardEnabled() &&
                !FMath::IsNearlyEqual(MontageAdjustedSpeed, ExecutedSpeed) &&
                RejectAutoPassImpact22(SoccerBall, ExecutedTarget, MontageAdjustedSpeed,
                    MinTravelTime, MaxTravelTime, TEXT("CONTACT_SPEED"))) return;
			const float MontageDuration = PlayAnimMontage(ContactMontage);
			if (MontageDuration > 0.0f)
			{
				ExecutedSpeed = MontageAdjustedSpeed;
			}
		}

		// The existing Animation Blueprint also receives its normal short kick
		// signal when the distance selector intentionally returns no montage.
		StartAIKickAnimation();
	}

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (KickDiagScope.Intent==ESoccerKickIntentDiag1::Shot)
        SoccerBall->ArmShotUC68(this,TEXT("AI_CONTACT"),TargetLocation,HorizontalSpeed,0.f);
#endif
	SoccerBall->SetPossessed(false);
	if (bForceGroundPass && !bUseAirTarget)
	{
		SoccerBall->KickGroundToTarget(ExecutedTarget, ExecutedSpeed);
	}
	else if (bUseAirTarget)
	{
		SoccerBall->KickToAirTarget(ExecutedTarget, ExecutedSpeed, MinTravelTime, MaxTravelTime);
	}
	else
	{
		SoccerBall->KickToTarget(ExecutedTarget, ExecutedSpeed, MinTravelTime, MaxTravelTime);
	}
}

bool ASoccerAICharacter::IsAIPossessingBall() const
{
	return bAIIsPossessingBall;
}

bool ASoccerAICharacter::IsGoalkeeperHoldingBall() const
{
	return
		bGoalkeeperHoldingBall &&
		bAIIsPossessingBall &&
		IsValid(ControlledBall);
}

ASoccerBall* ASoccerAICharacter::GetControlledAIBall() const
{
	return ControlledBall;
}

float ASoccerAICharacter::PlayGoalkeeperDistributionMontage(
	ESoccerGoalkeeperDistributionType DistributionType
)
{
	if (
		GetPlayerRole() != ESoccerPlayerRole::Goalkeeper ||
		DistributionType ==
		ESoccerGoalkeeperDistributionType::None
		)
	{
		return 0.0f;
	}

	UAnimMontage* MontageToPlay =
		GetGoalkeeperDistributionMontage(
			DistributionType
		);

	if (MontageToPlay == nullptr)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				2.0f,
				FColor::Red,
				TEXT(
					"GK distribucion: montage no asignado"
				)
			);
		}

		return 0.0f;
	}

	if (GetMesh() == nullptr)
	{
		return 0.0f;
	}

	UAnimInstance* AnimInstance =
		GetMesh()->GetAnimInstance();

	if (AnimInstance == nullptr)
	{
		return 0.0f;
	}

	StopGoalkeeperRetreatBackpedalAnimation(0.05f);

	const float MontageDuration =
		AnimInstance->Montage_Play(
			MontageToPlay,
			1.0f
		);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			1.2f,
			MontageDuration > 0.0f
			? FColor::Green
			: FColor::Red,
			FString::Printf(
				TEXT(
					"GK distribucion montage: %s | %.2f s"
				),
				*MontageToPlay->GetName(),
				MontageDuration
			)
		);
	}

	return MontageDuration;
}

bool ASoccerAICharacter::
GetGoalkeeperDistributionMontagePlaybackState(
	ESoccerGoalkeeperDistributionType DistributionType,
	float& OutMontagePosition,
	float& OutMontageLength
) const
{
	OutMontagePosition = 0.0f;
	OutMontageLength = 0.0f;

	if (GetMesh() == nullptr)
	{
		return false;
	}

	UAnimMontage* DistributionMontage =
		GetGoalkeeperDistributionMontage(
			DistributionType
		);

	if (DistributionMontage == nullptr)
	{
		return false;
	}

	UAnimInstance* AnimInstance =
		GetMesh()->GetAnimInstance();

	if (AnimInstance == nullptr)
	{
		return false;
	}

	if (
		!AnimInstance->Montage_IsActive(
			DistributionMontage
		)
		)
	{
		return false;
	}

	OutMontagePosition =
		AnimInstance->Montage_GetPosition(
			DistributionMontage
		);

	OutMontageLength =
		DistributionMontage->GetPlayLength();

	return OutMontageLength > KINDA_SMALL_NUMBER;
}

bool ASoccerAICharacter::
MoveGoalkeeperDistributionByWorldDelta(
	const FVector& WorldDelta
)
{
	FVector HorizontalDelta =
		WorldDelta;

	HorizontalDelta.Z = 0.0f;

	if (HorizontalDelta.IsNearlyZero())
	{
		return true;
	}

	FHitResult MovementHit;

	AddActorWorldOffset(
		HorizontalDelta,
		true,
		&MovementHit,
		ETeleportType::None
	);

	return !MovementHit.bStartPenetrating;
}

bool ASoccerAICharacter::HoldThrowInBall(
	ASoccerBall* SoccerBall
)
{
	if (!IsValid(SoccerBall) || GetMesh() == nullptr)
	{
		return false;
	}

	if (
		ThrowInBallHoldSocketName.IsNone() ||
		!GetMesh()->DoesSocketExist(ThrowInBallHoldSocketName)
		)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				3.0f,
				FColor::Red,
				FString::Printf(
					TEXT("Throw in: no existe socket/hueso %s"),
					*ThrowInBallHoldSocketName.ToString()
				)
			);
		}

		return false;
	}

	if (
		bAIIsPossessingBall &&
		IsValid(ControlledBall) &&
		ControlledBall != SoccerBall
		)
	{
		ReleaseAIBall();
	}

	PossessAIBall(SoccerBall);

	if (!bAIIsPossessingBall || ControlledBall != SoccerBall)
	{
		return false;
	}

	ControlledBall->SetPossessed(true);
	ControlledBall->SetActorEnableCollision(false);

	ControlledBall->AttachToComponent(
		GetMesh(),
		FAttachmentTransformRules::SnapToTargetNotIncludingScale,
		ThrowInBallHoldSocketName
	);

	const bool bAttached =
		ControlledBall->GetAttachParentActor() == this;

	if (!bAttached)
	{
		ControlledBall->SetActorEnableCollision(true);
		ReleaseAIBall();
		return false;
	}

	RequestAIMovementReevaluation();
	return true;
}

float ASoccerAICharacter::PlayThrowInMontage()
{
	if (ThrowInMontage == nullptr || GetMesh() == nullptr)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				2.5f,
				FColor::Red,
				TEXT("Throw in: montage no asignado")
			);
		}

		return 0.0f;
	}

	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();

	if (AnimInstance == nullptr)
	{
		return 0.0f;
	}

	return AnimInstance->Montage_Play(ThrowInMontage, 1.0f);
}

bool ASoccerAICharacter::GetThrowInMontagePlaybackState(
	float& OutMontagePosition,
	float& OutMontageLength
) const
{
	OutMontagePosition = 0.0f;
	OutMontageLength = 0.0f;

	if (
		ThrowInMontage == nullptr ||
		GetMesh() == nullptr
		)
	{
		return false;
	}

	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();

	if (
		AnimInstance == nullptr ||
		!AnimInstance->Montage_IsActive(ThrowInMontage)
		)
	{
		return false;
	}

	OutMontagePosition =
		AnimInstance->Montage_GetPosition(ThrowInMontage);

	OutMontageLength = ThrowInMontage->GetPlayLength();

	return OutMontageLength > KINDA_SMALL_NUMBER;
}

bool ASoccerAICharacter::MoveThrowInByWorldDelta(
	const FVector& WorldDelta
)
{
	FVector HorizontalDelta = WorldDelta;
	HorizontalDelta.Z = 0.0f;

	if (HorizontalDelta.IsNearlyZero())
	{
		return true;
	}

	FHitResult MovementHit;

	AddActorWorldOffset(
		HorizontalDelta,
		true,
		&MovementHit,
		ETeleportType::None
	);

	return !MovementHit.bStartPenetrating;
}

bool ASoccerAICharacter::ReleaseHeldThrowInBallToAirTarget(
	const FVector& TargetLocation,
	float HorizontalSpeed,
	float MinTravelTime,
	float MaxTravelTime
)
{
    FSoccerKickDiagScope1 KickDiagScope(this, ESoccerKickIntentDiag1::Hand);

	if (!bAIIsPossessingBall || !IsValid(ControlledBall))
	{
		return false;
	}

	ASoccerBall* BallToRelease = ControlledBall;
	ReleaseAIBall();

	if (!IsValid(BallToRelease))
	{
		return false;
	}

	BallToRelease->KickToAirTarget(
		TargetLocation,
		HorizontalSpeed,
		MinTravelTime,
		MaxTravelTime,
		false // Hand release, not a foot kick
	);

	return true;
}

bool ASoccerAICharacter::ReleaseHeldGoalkeeperBallToAirTarget(
	const FVector& TargetLocation,
	float HorizontalSpeed,
	float MinTravelTime,
	float MaxTravelTime
)
{
    FSoccerKickDiagScope1 KickDiagScope(this, ESoccerKickIntentDiag1::Hand);

	if (!IsGoalkeeperHoldingBall())
	{
		return false;
	}

	if (!IsValid(ControlledBall))
	{
		return false;
	}

	ASoccerBall* BallToRelease =
		ControlledBall;

	ReleaseAIBall();

	if (!IsValid(BallToRelease))
	{
		return false;
	}

	BallToRelease->KickToAirTarget(
		TargetLocation,
		HorizontalSpeed,
		MinTravelTime,
		MaxTravelTime,
		false // Hand release, not a foot kick
	);

	return true;
}

bool ASoccerAICharacter::
ReleaseHeldGoalkeeperBallForDrop(
	float ForwardSpeed,
	float LateralSpeed,
	float UpwardSpeed
)
{
    FSoccerKickDiagScope1 KickDiagScope(this, ESoccerKickIntentDiag1::Hand);

	if (!IsGoalkeeperHoldingBall())
	{
		return false;
	}

	if (!IsValid(ControlledBall))
	{
		return false;
	}

	ASoccerBall* BallToDrop =
		ControlledBall;

	// Eje X local del personaje:
	// hacia donde mira el arquero.
	FVector ForwardDirection =
		GetActorForwardVector();

	ForwardDirection.Z = 0.0f;
	ForwardDirection =
		ForwardDirection.GetSafeNormal();

	// Eje Y local del personaje:
	// positivo hacia la derecha del arquero.
	FVector RightDirection =
		GetActorRightVector();

	RightDirection.Z = 0.0f;
	RightDirection =
		RightDirection.GetSafeNormal();

	if (
		ForwardDirection.IsNearlyZero() ||
		RightDirection.IsNearlyZero()
		)
	{
		return false;
	}

	// Primero desadjuntamos la pelota y reactivamos
	// colisiï¿½n, gravedad y simulaciï¿½n fï¿½sica.
	ReleaseAIBall();

	if (!IsValid(BallToDrop))
	{
		return false;
	}

	// Borra cualquier velocidad residual producida
	// por el socket o por el movimiento del personaje.
	BallToDrop->StopBallKeepingPhysics();

	const float SafeForwardSpeed =
		FMath::Max(
			0.0f,
			ForwardSpeed
		);

	// No se limita a valores positivos:
	// negativo significa izquierda.
	const float SafeLateralSpeed =
		LateralSpeed;

	const float SafeUpwardSpeed =
		FMath::Max(
			0.0f,
			UpwardSpeed
		);

	// Construimos la velocidad horizontal completa
	// en los ejes locales del arquero.
	const FVector HorizontalVelocity =
		ForwardDirection * SafeForwardSpeed +
		RightDirection * SafeLateralSpeed;

	const float HorizontalSpeed =
		HorizontalVelocity.Size();

	const FVector HorizontalDirection =
		HorizontalVelocity.GetSafeNormal();

	if (
		HorizontalSpeed > KINDA_SMALL_NUMBER ||
		SafeUpwardSpeed > KINDA_SMALL_NUMBER
		)
	{
		BallToDrop->Kick(
			HorizontalDirection,
			HorizontalSpeed,
			SafeUpwardSpeed,
			false // Goalkeeper drop from hands
		);
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			1.5f,
			FColor::Yellow,
			FString::Printf(
				TEXT(
					"GK Drop Release | Forward %.0f | Lateral %.0f | Up %.0f"
				),
				SafeForwardSpeed,
				SafeLateralSpeed,
				SafeUpwardSpeed
			)
		);
	}

	return true;
}

bool ASoccerAICharacter::
PlaceHeldGoalkeeperBallForDistribution()
{
	if (!IsGoalkeeperHoldingBall())
	{
		return false;
	}

	if (!IsValid(ControlledBall))
	{
		return false;
	}

	ASoccerBall* BallToPlace =
		ControlledBall;

	// ReleaseAIBall usa KeepWorldTransform.
	// Por lo tanto, la pelota queda exactamente donde
	// la animaciï¿½n y el socket la dejaron.
	ReleaseAIBall();

	if (!IsValid(BallToPlace))
	{
		return false;
	}

	BallToPlace->StopBallKeepingPhysics();

	// Congela temporalmente la pelota en ese punto,
	// mientras el arquero retrocede y toma carrera.
	BallToPlace->SetPossessed(true);

	// Aunque no simule fï¿½sica, conserva colisiï¿½n.
	BallToPlace->SetActorEnableCollision(true);

	return true;
}

bool ASoccerAICharacter::
KickReleasedGoalkeeperDistributionBall(
	ASoccerBall* SoccerBall,
	const FVector& TargetLocation,
	float HorizontalSpeed,
	float MinTravelTime,
	float MaxTravelTime,
	bool bUseGroundPass
)
{
    FSoccerKickDiagScope1 KickDiagScope(this, ESoccerKickIntentDiag1::Other, true);

	if (!IsValid(SoccerBall))
	{
		return false;
	}

	if (TargetLocation.IsNearlyZero())
	{
		return false;
	}

	SoccerBall->SetActorEnableCollision(true);

	if (bUseGroundPass)
	{
		SoccerBall->KickGroundToTarget(
			TargetLocation,
			HorizontalSpeed
		);
	}
	else
	{
		SoccerBall->KickToAirTarget(
			TargetLocation,
			HorizontalSpeed,
			MinTravelTime,
			MaxTravelTime
		);
	}

	return true;
}

bool ASoccerAICharacter::HoldGoalkeeperBallInHands(
	ASoccerBall* SoccerBall
)
{
	if (
		GetPlayerRole() != ESoccerPlayerRole::Goalkeeper ||
		!IsValid(SoccerBall)
		)
	{
		return false;
	}

	USkeletalMeshComponent* CharacterMesh =
		GetMesh();

	if (CharacterMesh == nullptr)
	{
		return false;
	}

	if (
		GoalkeeperBallHoldSocketName.IsNone() ||
		!CharacterMesh->DoesSocketExist(
			GoalkeeperBallHoldSocketName
		)
		)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				3.0f,
				FColor::Red,
				FString::Printf(
					TEXT("GK: no existe el socket %s"),
					*GoalkeeperBallHoldSocketName.ToString()
				)
			);
		}

		return false;
	}

	// Si por algï¿½n caso excepcional ya controlaba otra pelota,
	// liberamos primero la posesiï¿½n anterior.
	if (
		bAIIsPossessingBall &&
		IsValid(ControlledBall) &&
		ControlledBall != SoccerBall
		)
	{
		ReleaseAIBall();
	}

	// Registra la posesiï¿½n lï¿½gica y actualiza sus tiempos.
	PossessAIBall(SoccerBall);

	if (
		!bAIIsPossessingBall ||
		ControlledBall != SoccerBall
		)
	{
		return false;
	}

	// La pelota deja de simular fï¿½sica mientras permanece
	// adjunta a la mano.
	ControlledBall->SetPossessed(true);

	// Evita que la pelota sostenida choque con postes,
	// paredes, red u otros elementos.
	ControlledBall->SetActorEnableCollision(false);

	ControlledBall->AttachToComponent(
		CharacterMesh,
		FAttachmentTransformRules::
		SnapToTargetNotIncludingScale,
		GoalkeeperBallHoldSocketName
	);

	const bool bAttached =
		ControlledBall->GetAttachParentActor() == this;

	if (!bAttached)
	{
		ControlledBall->SetActorEnableCollision(true);

		ReleaseAIBall();

		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				2.0f,
				FColor::Red,
				TEXT("GK: no se pudo adjuntar la pelota")
			);
		}

		return false;
	}

	bGoalkeeperHoldingBall = true;

	RequestAIMovementReevaluation();

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			1.2f,
			FColor::Green,
			TEXT("GK: pelota adjunta a las manos")
		);
	}

	return true;
}

void ASoccerAICharacter::UpdateAIPossessedBallLocation()
{
	if (!bAIIsPossessingBall || !IsValid(ControlledBall))
	{
		bAIIsPossessingBall = false;
		ControlledBall = nullptr;
		return;
	}

	const FVector Forward = GetActorForwardVector();

	const float GroundZ =
		GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	FVector BallLocation =
		GetActorLocation()
		+ Forward * AIPossessedBallForwardOffset;

	BallLocation.Z = GroundZ + AIPossessedBallHeight;

	FVector LocationToApply = BallLocation;
	if (bAICarryEntryBlendActive)
	{
		const float CurrentTime = GetWorld() != nullptr
			? GetWorld()->GetTimeSeconds()
			: AICarryEntryBlendStartTime;
		const float RawAlpha = AICarryEntryBlendDuration > KINDA_SMALL_NUMBER
			? (CurrentTime - AICarryEntryBlendStartTime) / AICarryEntryBlendDuration
			: 1.0f;
		const float BlendAlpha = FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp(RawAlpha, 0.0f, 1.0f));
		LocationToApply = FMath::Lerp(AICarryEntryBlendStartLocation, BallLocation, BlendAlpha);
		if (RawAlpha >= 1.0f)
		{
			bAICarryEntryBlendActive = false;
		}
	}

	ControlledBall->SetActorLocation(
		LocationToApply,
		false,
		nullptr,
		ETeleportType::TeleportPhysics
	);
}

namespace
{
	void ReportActualHumanRequestedPassKick(ASoccerAICharacter* Passer, ASoccerBall* Ball,
		const FVector& PlannedTarget, bool bAerial, uint32 PreviousLaunchSerial,
        const FVector& ExecutedTarget, float SpeedBeforeError, float SpeedAfterError)
	{
		if (!IsValid(Passer) || !IsValid(Ball) || !Passer->GetWorld()) return;
		for (TActorIterator<ASoccerMatchManager> It(Passer->GetWorld()); It; ++It)
		{
            if (IsValid(*It))
            {
                if (Ball->GetTargetKickLaunchSerial() == PreviousLaunchSerial)
                {
                    (*It)->LogBotPassKickIssue51(Passer, PlannedTarget, bAerial, TEXT("LAUNCH_SERIAL_UNCHANGED"), Ball);
                    continue;
                }
                (*It)->NotifyHumanRequestedPassKick(Passer, Ball, PlannedTarget, bAerial);
                (*It)->NotifyBotPassKick5(Passer, Ball, PlannedTarget, bAerial, ExecutedTarget, SpeedBeforeError, SpeedAfterError);
            }
		}
	}
}

void ASoccerAICharacter::EstimateOpenPlayKickPreparation(
	const FVector& TargetLocation, float RequestedSpeed,
	float& OutContactDelay, float& OutNominalSpeed) const
{
	OutContactDelay = 0.0f;
	OutNominalSpeed = RequestedSpeed;
	if (!IsValid(ControlledBall) || GetMesh() == nullptr || GetMesh()->GetAnimInstance() == nullptr)
	{
		return;
	}
	float MontageSpeed = RequestedSpeed;
	UAnimMontage* Montage = SelectAIKickMontageForTarget(TargetLocation, MontageSpeed);
	if (Montage == nullptr)
	{
		return; // The real kick uses its immediate fallback and the original requested speed.
	}
	const float Length = FMath::Max(0.05f, Montage->GetPlayLength());
	const float AuthoredDelay = GetAIKickImpactDelayForMontage(Montage, Length);
	const float PlayRate = BuildAIKickMontagePhysicalPlayRate(ControlledBall, AuthoredDelay, false);
	const float Duration = Length / FMath::Max(1.0f, PlayRate);
	OutContactDelay = CalculateAIKickImpactDelay(AuthoredDelay, Duration, PlayRate);
	OutNominalSpeed = MontageSpeed;
	// Do not sample random technical errors here: the actual kick applies them once.
}

bool ASoccerAICharacter::IsReadyForOpenPlayPass52(const ASoccerBall* Ball) const
{
    return IsValid(Ball) && ControlledBall == Ball && bAIIsPossessingBall &&
        !bAIKickMontageActive && IsBallWithinAIKickPhysicalContact(Ball);
}

bool ASoccerAICharacter::DispatchRegisteredImmediatePass52(ASoccerBall* Ball, const FVector& Target)
{
    if (!bAIKickMontageActive || !bPendingAIKickImmediateDispatch52 || bPendingAIKickHasImpactedBall ||
        bPendingAIKickIsRestart || bPendingAIKickIsAutoPass || bPendingAIKickForceGround6AN ||
        bPendingAIKickIsShotForStatistics5E || !IsValid(Ball) || PendingAIKickBall != Ball ||
        !PendingAIKickTarget.Equals(Target, 1.0f)) return false;
    // The caller has now published the pass intent and all montage flags.
    // Reuse the same physical contact and referee snapshot path, once only.
    GetWorldTimerManager().ClearTimer(AIKickImpactTimerHandle);
    bPendingAIKickImmediateDispatch52 = false;
    PerformPendingAIKickImpact();
    return true;
}

void ASoccerAICharacter::KickAIBallToTarget(
	const FVector& TargetLocation,
	float HorizontalSpeed,
	float MinTravelTime,
	float MaxTravelTime
)
{
    FSoccerKickDiagScope1 KickDiagScope(this, ESoccerKickIntentDiag1::Other, true);

	if (
		bAIKickMontageActive ||
		!bAIIsPossessingBall ||
		!IsValid(ControlledBall)
		)
	{
        if (GetWorld())
        {
            const TCHAR* Reason51 = bAIKickMontageActive ? TEXT("ALREADY_KICKING") :
                !bAIIsPossessingBall ? TEXT("NO_POSSESSION") : TEXT("INVALID_BALL");
            for (TActorIterator<ASoccerMatchManager> It(GetWorld()); It; ++It)
                if (IsValid(*It)) (*It)->LogBotPassKickIssue51(this, TargetLocation, false, Reason51, ControlledBall);
        }
		return;
	}

	float HorizontalSpeedToUse = HorizontalSpeed;

	UAnimMontage* KickMontage = SelectAIKickMontageForTarget(
		TargetLocation,
		HorizontalSpeedToUse
	);

	if (
		KickMontage != nullptr &&
		StartAIKickMontage(
			KickMontage,
			TargetLocation,
			HorizontalSpeedToUse,
			MinTravelTime,
			MaxTravelTime,
			false
		)
		)
	{
		return;
	}

	// Short kick, unassigned montage, or montage playback failure: preserve
	// the previous immediate AI behavior as a safe fallback.
	StartAIKickAnimation();

	ASoccerBall* BallToKick = ControlledBall;
	FVector ExecutedTarget = TargetLocation;
	float ExecutedHorizontalSpeed = HorizontalSpeed;

	const bool bProfileShot = IsPlayerProfileShotTarget(ExecutedTarget);
	ExecutedTarget = GetProfileAdjustedTechnicalKickTarget(
		BallToKick->GetActorLocation(),
		ExecutedTarget,
		bProfileShot
	);
	ExecutedHorizontalSpeed = GetProfileAdjustedTechnicalKickSpeed(
		ExecutedHorizontalSpeed,
		bProfileShot
	);

	ReleaseAIBall();

	ASoccerRondoGameMode::Report(this, BallToKick, ERondoContact::Kick, BallToKick->GetActorLocation());
	const uint32 PreviousLaunchSerial = BallToKick->GetTargetKickLaunchSerial();
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (KickDiagScope.Intent==ESoccerKickIntentDiag1::Shot)
        BallToKick->ArmShotUC68(this,TEXT("AI_TARGET"),TargetLocation,HorizontalSpeed,0.f);
#endif
	BallToKick->KickToTarget(
		ExecutedTarget,
		ExecutedHorizontalSpeed,
		MinTravelTime,
		MaxTravelTime
	);
	ReportActualHumanRequestedPassKick(this, BallToKick, TargetLocation, false, PreviousLaunchSerial,
        ExecutedTarget, HorizontalSpeed, ExecutedHorizontalSpeed);
}

void ASoccerAICharacter::KickAIBallToAirTarget(
	const FVector& TargetLocation,
	float HorizontalSpeed,
	float MinTravelTime,
	float MaxTravelTime,
    bool bRecordShotForStatistics5E
)
{
    FSoccerKickDiagScope1 KickDiagScope(this, bRecordShotForStatistics5E ? ESoccerKickIntentDiag1::Shot : ESoccerKickIntentDiag1::Other, true);

	if (
		bAIKickMontageActive ||
		!bAIIsPossessingBall ||
		!IsValid(ControlledBall)
		)
	{
        if (GetWorld())
        {
            const TCHAR* Reason51 = bAIKickMontageActive ? TEXT("ALREADY_KICKING") :
                !bAIIsPossessingBall ? TEXT("NO_POSSESSION") : TEXT("INVALID_BALL");
            for (TActorIterator<ASoccerMatchManager> It(GetWorld()); It; ++It)
                if (IsValid(*It)) (*It)->LogBotPassKickIssue51(this, TargetLocation, true, Reason51, ControlledBall);
        }
		return;
	}

	float HorizontalSpeedToUse = HorizontalSpeed;

	UAnimMontage* KickMontage = SelectAIKickMontageForTarget(
		TargetLocation,
		HorizontalSpeedToUse
	);

	if (
		KickMontage != nullptr &&
		StartAIKickMontage(
			KickMontage,
			TargetLocation,
			HorizontalSpeedToUse,
			MinTravelTime,
			MaxTravelTime,
			true
		)
		)
	{
        bPendingAIKickIsShotForStatistics5E = bRecordShotForStatistics5E;
		return;
	}

	StartAIKickAnimation();

	ASoccerBall* BallToKick = ControlledBall;
	FVector ExecutedTarget = TargetLocation;
	float ExecutedHorizontalSpeed = HorizontalSpeed;

	const bool bProfileShot = IsPlayerProfileShotTarget(ExecutedTarget);
	ExecutedTarget = GetProfileAdjustedTechnicalKickTarget(
		BallToKick->GetActorLocation(),
		ExecutedTarget,
		bProfileShot
	);
	ExecutedHorizontalSpeed = GetProfileAdjustedTechnicalKickSpeed(
		ExecutedHorizontalSpeed,
		bProfileShot
	);

	ReleaseAIBall();

	ASoccerRondoGameMode::Report(this, BallToKick, ERondoContact::Kick, BallToKick->GetActorLocation());
	const uint32 PreviousLaunchSerial = BallToKick->GetTargetKickLaunchSerial();
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (KickDiagScope.Intent==ESoccerKickIntentDiag1::Shot)
        BallToKick->ArmShotUC68(this,TEXT("AI_AIR"),TargetLocation,HorizontalSpeed,0.f);
#endif
	BallToKick->KickToAirTarget(
		ExecutedTarget,
		ExecutedHorizontalSpeed,
		MinTravelTime,
		MaxTravelTime
	);
	ReportActualHumanRequestedPassKick(this, BallToKick, TargetLocation, true, PreviousLaunchSerial,
        ExecutedTarget, HorizontalSpeed, ExecutedHorizontalSpeed);
    if (bRecordShotForStatistics5E)
    {
        if (UWorld* StatisticsWorld = GetWorld())
        {
            for (TActorIterator<ASoccerMatchManager> It(StatisticsWorld); It; ++It)
            {
                if (IsValid(*It))
                {
                    (*It)->RegisterShot5E(this);
                    break;
                }
            }
        }
    }
}

void ASoccerAICharacter::PlayAIKickAnimationForRestart()
{
	StartAIKickAnimation();
}

bool ASoccerAICharacter::StartAIKickMontageForRestart(
	ASoccerBall* BallToKick,
	const FVector& TargetLocation,
	float HorizontalSpeed,
	float MinTravelTime,
	float MaxTravelTime,
	bool bUseAirTarget
)
{
    FSoccerKickDiagScope1 KickDiagScope(this, ESoccerKickIntentDiag1::Restart, true);

	if (!IsValid(BallToKick) || bAIKickMontageActive)
	{
		return false;
	}

	float HorizontalSpeedToUse = HorizontalSpeed;
	UAnimMontage* KickMontage = SelectAIKickMontageForBallLocation(
		BallToKick->GetActorLocation(),
		TargetLocation,
		HorizontalSpeedToUse
	);

	if (KickMontage == nullptr)
	{
		return false;
	}

	return StartAIKickMontageWithBall(
		BallToKick,
		KickMontage,
		TargetLocation,
		HorizontalSpeedToUse,
		MinTravelTime,
		MaxTravelTime,
		bUseAirTarget,
		false,
		false,
		true
	);
}

bool ASoccerAICharacter::TryStartAIKickMontageForOpenPlay(
	ASoccerBall* BallToKick,
	const FVector& TargetLocation,
	float HorizontalSpeed,
	float MinTravelTime,
	float MaxTravelTime,
	bool bUseAirTarget,
	bool bForceGroundPass6AN,
	bool bResolveAtContact
)
{
    FSoccerKickDiagScope1 KickDiagScope(this, ESoccerKickIntentDiag1::Other, true);

	if (!IsValid(BallToKick) || !bAIIsPossessingBall ||
		ControlledBall != BallToKick || bAIKickMontageActive)
	{
		return false;
	}

	// A first-contact action must validate the live ball BEFORE releasing control.
	if (bResolveAtContact && (!IsBallWithinAIKickPhysicalContact(BallToKick) ||
		FVector::Dist2D(BallToKick->GetActorLocation(), TargetLocation) < 10.f))
	{
		UE_LOG(LogTemp, Display, TEXT("[AIKickContact2] REJECT actor=%s distance=%.1f"),
			*GetName(), FVector::Dist2D(GetActorLocation(), BallToKick->GetActorLocation()));
		return false;
	}
	float SpeedToUse = HorizontalSpeed;
	UAnimMontage* KickMontage = (bForceGroundPass6AN || bResolveAtContact)
        ? SelectAIKickMontageForBallLocation(BallToKick->GetActorLocation(), TargetLocation, SpeedToUse, true)
        : SelectAIKickMontageForTarget(TargetLocation, SpeedToUse);
	const bool bStarted = KickMontage && StartAIKickMontage(
		KickMontage, TargetLocation, SpeedToUse,
		MinTravelTime, MaxTravelTime, bUseAirTarget, false);
	if (bStarted)
	{
		bPendingAIKickForceGround6AN = bForceGroundPass6AN && !bUseAirTarget;
		if (bResolveAtContact)
		{
			// The complete action is now initialized. No other player's Tick can
			// acquire the released ball between this contact and the impulse.
			GetWorldTimerManager().ClearTimer(AIKickImpactTimerHandle);
			PerformPendingAIKickImpact();
			return HasAIKickMontageImpactedBall();
		}
		return true;
	}
	if (!bResolveAtContact || !bAIIsPossessingBall || ControlledBall != BallToKick)
		return false;
	// No suitable/playing montage: reuse the match's immediate defensive
	// contact action, including profile adjustments and normal physics.
	const FVector ContactLocation = BallToKick->GetActorLocation();
	ReleaseAIBall();
	ExecuteImmediateAIContactKick(BallToKick, TargetLocation, HorizontalSpeed,
		MinTravelTime, MaxTravelTime, bUseAirTarget, false, false, bForceGroundPass6AN);
	ASoccerRondoGameMode::Report(this, BallToKick, ERondoContact::Kick, ContactLocation);
	UE_LOG(LogTemp, Display, TEXT("[AIKickContact2] FALLBACK APPLIED actor=%s speed=%.1f"),
		*GetName(), BallToKick->GetBallPhysicsVelocity().Size2D());
	return true;
}

bool ASoccerAICharacter::IsAIKickMontageActive() const
{
	return bAIKickMontageActive;
}

bool ASoccerAICharacter::HasAIKickMontageImpactedBall() const
{
	return
		bPendingAIKickHasImpactedBall ||
		bLastAIKickMontageEndedAfterImpact;
}

bool ASoccerAICharacter::ShouldAIKickMontageLockController() const
{
	return
		bAIKickMontageActive &&
		!(bPendingAIKickIsAutoPass && bPendingAIKickHasImpactedBall);
}

FVector ASoccerAICharacter::GetPendingAIKickTarget() const
{
	return PendingAIKickTarget;
}

void ASoccerAICharacter::CancelAIKickMontageBeforeImpact()
{
	if (bAIKickMontageActive && !bPendingAIKickHasImpactedBall)
	{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (IsValid(PendingAIKickBall) && !bPendingAIKickHasImpactedBall)
            PendingAIKickBall->CancelShotUC681(this,TEXT("EXTERNAL_CANCEL"));
#endif
		CancelPendingAIKickAnimation(true);
	}
}

float ASoccerAICharacter::GetTimeSinceAIPossessionStarted() const
{
	const float CurrentTime =
		GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;

	return CurrentTime - LastAIPossessionStartTime;
}

float ASoccerAICharacter::GetTimeSinceAIBallReleased() const
{
	const float CurrentTime =
		GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;

	return CurrentTime - LastAIBallReleasedTime;
}

bool ASoccerAICharacter::IsAIPossessionProtected(float ProtectionTime) const
{
	if (!bAIIsPossessingBall)
	{
		return false;
	}

	return GetTimeSinceAIPossessionStarted() < ProtectionTime;
}

bool ASoccerAICharacter::IsAIStealRecoveryActive(float RecoveryTime) const
{
	return GetTimeSinceAIBallReleased() < RecoveryTime;
}

void ASoccerAICharacter::StartAIAutoPassToLocation(
	const FVector& TargetLocation,
	float HorizontalSpeed,
	float MinTravelTime,
	float MaxTravelTime
)
{
    FSoccerKickDiagScope1 KickDiagScope(this, ESoccerKickIntentDiag1::Auto, true);

	if (!bAIIsPossessingBall || !IsValid(ControlledBall))
	{
		return;
	}

	RequestAIMovementMode(
		ESoccerAIMovementMode::FastRun,
		ESoccerAIMovementReason::ChaseOwnAutoPass,
		true
	);

	if (
		TryStartAIDribbleTurnAutoPassToLocation(
			TargetLocation,
			HorizontalSpeed,
			MinTravelTime,
			MaxTravelTime
		)
		)
	{
		return;
	}

    if (RejectAutoPassImpact22(ControlledBall, TargetLocation, HorizontalSpeed,
        MinTravelTime, MaxTravelTime, TEXT("START"))) return;

	float HorizontalSpeedToUse = HorizontalSpeed;
	UAnimMontage* AutoPassMontage = SelectAIKickMontageForTarget(
		TargetLocation,
		HorizontalSpeedToUse
	);

	if (
		AutoPassMontage != nullptr &&
		StartAIKickMontage(
			AutoPassMontage,
			TargetLocation,
			HorizontalSpeedToUse,
			MinTravelTime,
			MaxTravelTime,
			false,
			true
		)
		)
	{
		if (ASoccerRondoGameMode::Find(this) &&
			GetAIKickImpactDelayForMontage(AutoPassMontage, AutoPassMontage->GetPlayLength()) <= 0.f)
		{
			GetWorldTimerManager().ClearTimer(AIKickImpactTimerHandle);
			PerformPendingAIKickImpact();
		}
		return;
	}

	ExecuteAIAutoPassImmediate(
		TargetLocation,
		HorizontalSpeed,
		MinTravelTime,
		MaxTravelTime,
		true
	);
}

// 6AM.7.2: one controlled training-only entry point to the same immediate
// physical auto-pass used internally when a match kick montage is unavailable.
// Crucially we do not stop navigation or start a generic kick animation here.
bool ASoccerAICharacter::StartTrainingRunningAutoPass6AM72(
	const FVector& TargetLocation,
	float HorizontalSpeed,
	float MinTravelTime,
	float MaxTravelTime
)
{
	if (!bAIIsPossessingBall || !IsValid(ControlledBall) || bAIAutoPassActive ||
		bAIKickMontageActive || bAIDribbleTurnAutoPassActive ||
		IsTackleActive() || IsTackleEvasionActive() || IsTackleFallReactionActive())
	{
		return false;
	}

	RequestAIMovementMode(
		ESoccerAIMovementMode::FastRun,
		ESoccerAIMovementReason::ChaseOwnAutoPass,
		true);
	ExecuteAIAutoPassImmediate(
		TargetLocation, HorizontalSpeed, MinTravelTime, MaxTravelTime, false);
	return bAIAutoPassActive;
}

bool ASoccerAICharacter::TryStartTrainingDribbleTurn6AM10(
	const FVector& TargetLocation,
	float HorizontalSpeed,
	float MinTravelTime,
	float MaxTravelTime
)
{
	if (!bAIIsPossessingBall || !IsValid(ControlledBall) || bAIAutoPassActive ||
		bAIKickMontageActive || bAIDribbleTurnAutoPassActive ||
		IsTackleActive() || IsTackleEvasionActive() || IsTackleFallReactionActive() ||
		IsAerialActionQueuedOrPlaying())
	{
		return false;
	}

    const int32 Prep = PlanTurnPreparation31(TargetLocation, HorizontalSpeed, MinTravelTime,
        MaxTravelTime, ESoccerKickIntentDiag1::Drib, true);
    if (Prep == 1) return true;
    if (Prep == 2) return false;
	bTrainingDribbleTurn6AM10 = true;
	if (TryStartAIDribbleTurnAutoPassToLocation(
		TargetLocation, HorizontalSpeed, MinTravelTime, MaxTravelTime))
	{
		return true;
	}
	bTrainingDribbleTurn6AM10 = false;
	return false;
}

bool ASoccerAICharacter::ShouldCancelTrainingDribbleTurn6AM10() const
{
	return bTrainingDribbleTurn6AM10 && bAIDribbleTurnAutoPassActive &&
		(IsTackleActive() || IsTackleEvasionActive() || IsTackleFallReactionActive() ||
		 IsAerialActionQueuedOrPlaying() ||
		 (!bAIDribbleTurnAutoPassHasImpactedBall &&
		  (!bAIIsPossessingBall || !IsValid(ControlledBall))));
}

void ASoccerAICharacter::CancelTrainingDribbleTurn6AM10()
{
    if (bTurnPrep31Active && bTurnPrep31Training) CancelTurnPreparation31(TEXT("TRAIN_CANCEL"));
	if (!bTrainingDribbleTurn6AM10)
	{
		return;
	}

	UAnimMontage* MontageToStop = TrainingDribbleTurnMontage6AM10;
	// Finish normally attempts a fallback impact. Mark it handled BEFORE
	// finishing so an interrupted turn can never launch a delayed ball.
    if (TurnDiag3Id != 0 && !bAIDribbleTurnAutoPassHasImpactedBall)
    {
        ResultTurnDiag3(TEXT("CANCEL"));
        SampleTurnDiag3(TEXT("CANCEL"), TurnDiagBall.Get(), true);
    }
	if (!bAIDribbleTurnAutoPassHasImpactedBall && !bTurnDiagMissLogged && TurnDiagBall.IsValid())
    {
        TurnDiagBall->LogKickMissDiag1(this, PendingTurnIntentDiag1, TEXT("TURN_CANCEL"));
        bTurnDiagMissLogged = true;
    }
    bAIDribbleTurnAutoPassHasImpactedBall = true;
	FinishAIDribbleTurnAutoPassAnimation();
	if (IsValid(MontageToStop) && GetMesh())
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_Stop(0.08f, MontageToStop);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[Training6AM10] TURN CANCELLED"));
}

bool ASoccerAICharacter::IsAIAutoPassActive() const
{
	return bAIAutoPassActive;
}

ASoccerBall* ASoccerAICharacter::GetAIAutoPassBall() const
{
	return AIAutoPassBall;
}

FVector ASoccerAICharacter::GetAIAutoPassTargetLocation() const
{
	return AIAutoPassTargetLocation;
}

FVector ASoccerAICharacter::GetAIAutoPassStartBallLocation() const
{
	return AIAutoPassStartBallLocation;
}

float ASoccerAICharacter::GetTimeSinceAIAutoPassStarted() const
{
	const float CurrentTime =
		GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;

	return CurrentTime - AIAutoPassStartTime;
}

bool ASoccerAICharacter::HasAISharedDestinationFoot34310535(const ASoccerBall* Ball, float& Left, float& Right) const
{
    SoccerContactGeometryUC3::ReadLiveDistances(GetMesh(), Ball, Left, Right);
    return SoccerContactGeometryUC3::HasContact(Left, Right,
        SoccerContactGeometryUC3::ContactLimit(Ball, SoccerContactGeometryUC3::DefaultFootExtra));
}

void ASoccerAICharacter::ResetAISharedRecovery34310536()
{
    bAIRecoveryActive34310536=false;
    bAIRecoveryApproach34310536=false;
    AIRecoveryDirection34310536=AIRecoveryMove34310536=FVector::ZeroVector;
    AIRecoverySide34310536=0.f;
    AIRecoveryUntil34310536=-1.f;
    AIRecoveryCount34310536=0;
    AIRecoveryLog34310536=-1000.f;
    AISharedDestination34310535.ContactWait=-1.f;
}

bool ASoccerAICharacter::BeginAISharedRecovery34310536(const FVector& BallLocation,float Now,const TCHAR* Reason)
{
    using namespace SoccerAutoPassRecovery34310536;
    const FVector Direction=(AIAutoPassTargetLocation-BallLocation).GetSafeNormal2D();
    if (Direction.ContainsNaN() || Direction.IsNearlyZero() ||
        !TryBeginRetry(Now,AIRecoveryUntil34310536,AIRecoveryCount34310536)) return false;
    ResetAISharedApproach34310537();
    bAIRecoveryActive34310536=true;
    bAIRecoveryApproach34310536=false;
    AIRecoveryDirection34310536=Direction;
    AIRecoverySide34310536=ChooseSide(GetActorLocation(),BallLocation,Direction,GetActorRightVector());
    const auto Setup=Plan(GetActorLocation(),BallLocation,Direction,AIRecoverySide34310536,DefaultSetupRadius);
    if (!Setup.bValid) return false;
    // The shared human geometry can be ready far behind the ball. The
    // adapter may then approach, but never considers this a valid contact.
    bAIRecoveryApproach34310536=Setup.bReady;
    AIRecoveryMove34310536=Setup.bReady?BallLocation:Setup.Target;
    AIRecoveryMove34310536.Z=GetActorLocation().Z;
    AISharedDestination34310535.ContactWait=-1.f;
    ClearBallPursuitTarget();
    if (bLogAISharedDestination34310535)
    {
        UE_LOG(LogTemp,Display,TEXT("[AIRecovery34310536] START id=%u n=%d why=%s"),AISharedDestinationId34310535,AIRecoveryCount34310536,Reason);
        UE_LOG(LogTemp,Display,TEXT("[AIRecovery34310536] GEO id=%u f=%.0f l=%.0f"),AISharedDestinationId34310535,Setup.Forward,Setup.Lateral);
    }
    return true;
}

void ASoccerAICharacter::CancelAISharedRecovery34310536(const TCHAR* Reason)
{
    ResetAISharedDestination34310535(Reason);
    ClearAIAutoPassState();
}

void ASoccerAICharacter::ResetAISharedDestination34310535(const TCHAR* Reason)
{
    ResetAISharedApproach34310537();
    ResetAISharedRecovery34310536();
    if (bAISharedDestination34310535)
    {
        if (bLogAISharedDestination34310535)
        {
            UE_LOG(LogTemp,Display,TEXT("[AIDest34310535] END id=%u why=%s n=%d"),
                AISharedDestinationId34310535,Reason,AISharedDestination34310535.CorrectionCount);
        }
        ClearBallPursuitTarget();
    }
    bAISharedDestination34310535=false;
    bAISharedDestinationZone34310535=false;
    AISharedDestination34310535.Reset();
    AISharedDestinationId34310535=AISharedDestinationSerial34310535=0;
    AISharedDestinationLastKick34310535=-1000.f;
    AISharedDestinationWaitLog34310535=-1000.f;
    AISharedDestinationInput34310535=AISharedDestinationMin34310535=AISharedDestinationMax34310535=0.f;
}

void ASoccerAICharacter::StartAISharedDestination34310535(ASoccerBall* Ball, const FVector& Target,
    float Speed, float MinTime, float MaxTime)
{
    if (!GetWorld() || !IsValid(Ball) || !bAIAutoPassActive || AIAutoPassBall!=Ball ||
        bTrainingDribbleTurn6AM10 || ASoccerRondoGameMode::Find(this) ||
        GetPlayerRole()==ESoccerPlayerRole::Goalkeeper || Target.ContainsNaN() ||
        !FMath::IsFinite(Speed) || !FMath::IsFinite(MinTime) || !FMath::IsFinite(MaxTime) ||
        Speed<=0.f || MinTime<=0.f || MaxTime<MinTime) return;
    bool bMatch=false;
    for (TActorIterator<ASoccerMatchManager> It(GetWorld()); It; ++It)
    {
        const auto* M=*It;
        if (!IsValid(M) || M->GetSoccerBall()!=Ball) continue;
        const auto* Field=M->GetSoccerField();
        bMatch=IsValid(Field) && Field->IsWorldLocationInsidePitch(Target) &&
            M->GetMatchPlayState()==ESoccerMatchPlayState::Playing && M->IsMatchPeriodGameplayActive();
        break;
    }
    if (!bMatch) return;
    ResetAISharedDestination34310535(TEXT("RESTART"));
    static uint32 NextId=0;
    bAISharedDestination34310535=true;
    AISharedDestinationId34310535=++NextId;
    AISharedDestinationSerial34310535=Ball->GetTargetKickLaunchSerial();
    AISharedDestinationLastKick34310535=GetWorld()->GetTimeSeconds();
    AISharedDestinationInput34310535=FMath::Max(100.f,Speed);
    AISharedDestinationMin34310535=MinTime;
    AISharedDestinationMax34310535=MaxTime;
    // The intended mark is immutable; the adjusted aim was used only for
    // the actual launch, not for redefining where the order ends.
    AIAutoPassTargetLocation=Target;
    AIAutoPassTargetLocation.Z=0.f;
    AISharedDestination34310535.ProgressTime=AISharedDestinationLastKick34310535;
    AISharedDestination34310535.BestDistance=FVector::Dist2D(Ball->GetActorLocation(),AIAutoPassTargetLocation);
    ClearBallPursuitTarget();
    if (bLogAISharedDestination34310535)
    {
        UE_LOG(LogTemp,Display,TEXT("[AIDest34310535] START id=%u turn=%u d=%.0f"),AISharedDestinationId34310535,TurnDiag3Id,AISharedDestination34310535.BestDistance);
        UE_LOG(LogTemp,Display,TEXT("[AIDest34310535] TARGET id=%u x=%.0f y=%.0f"),AISharedDestinationId34310535,Target.X,Target.Y);
    }
}

bool ASoccerAICharacter::UpdateAISharedDestination34310535(ASoccerMatchManager* DestinationManager)
{
    using namespace SoccerAutoPassDestination34310535;
    const auto Abort=[&](const TCHAR* Reason)
    {
        ResetAISharedDestination34310535(Reason);
        ClearAIAutoPassState();
        return false;
    };
    if (!bAISharedDestination34310535) return false;
    ASoccerBall* Ball=AIAutoPassBall;
    auto* Move=GetCharacterMovement();
    auto* Capsule=GetCapsuleComponent();
    if (!bUseAISharedDestination34310535 || !bAIAutoPassActive || !GetWorld() || !IsValid(Ball) ||
        !Move || !Capsule || !Move->IsMovingOnGround() || IsTackleActive() || IsTackleEvasionActive() ||
        IsTackleFallReactionActive() || IsAerialActionQueuedOrPlaying() || bAIKickMontageActive ||
        bAIDribbleTurnAutoPassActive || bScriptedLocomotionVelocityActive || bAIIsPossessingBall)
        return Abort(TEXT("ACTION"));
    if (!IsValid(DestinationManager) || DestinationManager->GetSoccerBall()!=Ball ||
        DestinationManager->GetMatchPlayState()!=ESoccerMatchPlayState::Playing ||
        !DestinationManager->IsMatchPeriodGameplayActive() || DestinationManager->IsHalfTimeFieldTransitionActive() ||
        DestinationManager->IsOffsideRestartActive() || DestinationManager->IsPenaltyKickRestartActive() ||
        DestinationManager->IsGoalLineRestartActive() || DestinationManager->IsThrowInRestartActive() ||
        DestinationManager->IsCharacterInVisualSubstitution(this) || !DestinationManager->CanCharacterTouchBallNow(this))
        return Abort(TEXT("RULE"));
    const auto* Field=DestinationManager->GetSoccerField();
    const FVector BallLocation=Ball->GetActorLocation();
    if (!IsValid(Field) || BallLocation.ContainsNaN() || !Field->IsWorldLocationInsidePitch(BallLocation) ||
        !Field->IsWorldLocationInsidePitch(AIAutoPassTargetLocation)) return Abort(TEXT("PITCH"));
    const auto* OtherOwner34310537=DestinationManager->GetPossessingCharacter();
    const auto* OtherLast34310537=DestinationManager->GetLastTouchCharacter();
    const bool bOwnerChanged34310537=IsValid(OtherOwner34310537) && OtherOwner34310537!=this;
    const bool bLastChanged34310537=IsValid(OtherLast34310537) && OtherLast34310537!=this;
    const bool bSerialChanged34310537=Ball->GetTargetKickLaunchSerial()!=AISharedDestinationSerial34310535;
    if (bOwnerChanged34310537 || bLastChanged34310537 || bSerialChanged34310537)
    {
        if (bLogAISharedDestination34310535)
        {
            UE_LOG(LogTemp,Display,TEXT("[AIReceive34310537] LOST id=%u owner=%d last=%d serial=%d"),AISharedDestinationId34310535,
                bOwnerChanged34310537?1:0,bLastChanged34310537?1:0,bSerialChanged34310537?1:0);
            UE_LOG(LogTemp,Display,TEXT("[AIReceive34310537] OWNER id=%u %s"),AISharedDestinationId34310535,*GetNameSafe(OtherOwner34310537));
            UE_LOG(LogTemp,Display,TEXT("[AIReceive34310537] LAST id=%u %s"),AISharedDestinationId34310535,*GetNameSafe(OtherLast34310537));
            UE_LOG(LogTemp,Display,TEXT("[AIReceive34310537] SERIAL id=%u old=%u new=%u"),AISharedDestinationId34310535,AISharedDestinationSerial34310535,Ball->GetTargetKickLaunchSerial());
        }
        return Abort(bOwnerChanged34310537?TEXT("OTHER_OWNER"):(bLastChanged34310537?TEXT("OTHER_LAST_TOUCH"):TEXT("OTHER_SERIAL")));
    }
    const float Now=GetWorld()->GetTimeSeconds();
    // Unlike the old two-second path timeout, allow progress and correction.
    // A separate hard AI deadline prevents suppressing tactics indefinitely.
    if (Now-AIAutoPassStartTime>=8.f) return Abort(TEXT("LIMIT"));
    FInput In;
    In.Target=AIAutoPassTargetLocation;
    In.Player=GetActorLocation();
    In.Cap=FMath::Max(1.f,Move->GetMaxSpeed());
    In.Reach=GetAIKickPhysicalContactRadius52();
    In.Arrival=FMath::Max(10.f,AISharedDestinationArrival34310535);
    In.GroundZ=In.Player.Z-Capsule->GetScaledCapsuleHalfHeight();
    In.MinHeight=AIPendingKickMinimumPhysicalContactHeight;
    In.MaxHeight=AIPendingKickMaximumPhysicalContactHeight;
    In.StopSpeed=AISharedDestinationStopSpeed34310535;
    In.RawTargetInput=AISharedDestinationInput34310535;
    In.bPreferSettledRolling343105381=bPreferAISettledRolling343105381;
    In.bUseTwoPhase343105383=bUseAITwoPhasePrediction343105383;
    In.MinTravelTime=AISharedDestinationMin34310535;
    In.MaxTravelTime=AISharedDestinationMax34310535;
    const auto Result=AISharedDestination34310535.Update(*Ball,In,Now,bAISharedDestinationZone34310535);
    if (bLogAISharedDestination34310535)
    {
        if (Result.bEntered) { UE_LOG(LogTemp,Display,TEXT("[AIDest34310535] ZONE id=%u d=%.0f b=%.0f"),AISharedDestinationId34310535,Result.Distance,Result.Speed); }
        if (Result.bExited) { UE_LOG(LogTemp,Display,TEXT("[AIDest34310535] EXIT_ZONE id=%u d=%.0f"),AISharedDestinationId34310535,Result.Distance); }
        if (Result.bForecast)
        {
            UE_LOG(LogTemp,Display,TEXT("[AIDest34310535] FORE id=%u d=%.0f best=%.0f"),AISharedDestinationId34310535,
                Result.Distance,Result.Preview.Best<TNumericLimits<float>::Max()?Result.Preview.Best:-1.f);
            UE_LOG(LogTemp,Display,TEXT("[AIDest34310535] DEC id=%u need=%d valid=%d"),AISharedDestinationId34310535,
                AISharedDestination34310535.bNeedsCorrection?1:0,Result.bValid?1:0);
        }
    }
    if (Result.bForecast && bLogAITwoPhasePrediction343105383 && In.bUseTwoPhase343105383)
    {
        UE_LOG(LogTemp,Display,TEXT("[AIModel343105383] FORE id=%u two=%d end=%.0f"),AISharedDestinationId34310535,
            Result.bUsedTwoPhase343105383?1:0,Result.Preview.End<TNumericLimits<float>::Max()?Result.Preview.End:-1.f);
    }
    if (Result.bStall) return Abort(TEXT("STALL"));
    const float Gap=FVector::Dist2D(In.Player,BallLocation);
    const bool bCanRecover=bUseAISharedRecovery34310536 && Ball->IsNearGroundForPrediction() &&
        Gap<=350.f && BallLocation.Z-In.GroundZ>=In.MinHeight && BallLocation.Z-In.GroundZ<=In.MaxHeight;
    const auto Retry=[&](const TCHAR* Reason)
    {
        if (!bCanRecover) return true;
        if (!BeginAISharedRecovery34310536(BallLocation,Now,Reason)) return Abort(TEXT("RECOVERY_LIMIT"));
        return true;
    };
    if (!AISharedDestination34310535.bNeedsCorrection || bAISharedDestinationZone34310535)
    {
        ResetAISharedRecovery34310536();
        return true;
    }
    if (bAIRecoveryActive34310536)
    {
        using namespace SoccerAutoPassRecovery34310536;
        if (!bCanRecover) { ResetAISharedRecovery34310536(); return true; }
        if (Now>=AIRecoveryUntil34310536) return Abort(TEXT("RECOVERY_TIME"));
        const FVector Direction=(In.Target-BallLocation).GetSafeNormal2D();
        if (Direction.IsNearlyZero() || Direction.ContainsNaN()) return Abort(TEXT("RECOVERY_DIR"));
        // Retarget only a meaningful change, just as the human setup does.
        if (FVector::DotProduct(Direction,AIRecoveryDirection34310536)<FMath::Cos(FMath::DegreesToRadians(35.f)))
        {
            AIRecoveryDirection34310536=Direction;
            AIRecoverySide34310536=ChooseSide(In.Player,BallLocation,Direction,GetActorRightVector());
            bAIRecoveryApproach34310536=false;
        }
        const auto Setup=Plan(In.Player,BallLocation,AIRecoveryDirection34310536,AIRecoverySide34310536,DefaultSetupRadius);
        if (!Setup.bValid) return Abort(TEXT("RECOVERY_GEO"));
        if (!bAIRecoveryApproach34310536 && Setup.bReady)
        {
            bAIRecoveryApproach34310536=true;
            AISharedDestination34310535.NextCorrection=Now;
            if (bLogAISharedDestination34310535)
            {
                UE_LOG(LogTemp,Display,TEXT("[AIRecovery34310536] READY id=%u f=%.0f l=%.0f"),AISharedDestinationId34310535,Setup.Forward,Setup.Lateral);
            }
        }
        AIRecoveryMove34310536=bAIRecoveryApproach34310536?BallLocation:Setup.Target;
        AIRecoveryMove34310536.Z=In.Player.Z;
        if (bLogAISharedDestination34310535 && Now-AIRecoveryLog34310536>=.12f)
        {
            AIRecoveryLog34310536=Now;
            UE_LOG(LogTemp,Display,TEXT("[AIRecovery34310536] STEP id=%u ph=%s d=%.0f"),AISharedDestinationId34310535,
                bAIRecoveryApproach34310536?TEXT("APPROACH"):(Setup.bSide?TEXT("SIDE"):TEXT("BEHIND")),Gap);
            UE_LOG(LogTemp,Display,TEXT("[AIRecovery34310536] POS id=%u f=%.0f l=%.0f"),AISharedDestinationId34310535,Setup.Forward,Setup.Lateral);
            UE_LOG(LogTemp,Display,TEXT("[AIRecovery34310536] VEL id=%u p=%.0f b=%.0f"),AISharedDestinationId34310535,GetVelocity().Size2D(),Result.Speed);
        }
        if (!bAIRecoveryApproach34310536) return true;
        // A moving ball may pass the player during approach. Re-establish the
        // safe side rather than repeating a correction from the wrong side.
        if (Gap<=In.Reach && (Setup.Forward<=0.f || FMath::Abs(Setup.Lateral)>45.f)) return Retry(TEXT("PASSED"));
    }
    if (Now-AISharedDestinationLastKick34310535<.12f || Gap>115.f)
    {
        AISharedDestination34310535.ContactWait=-1.f;
        return true;
    }
    float Left=-1.f, Right=-1.f;
    if (!IsBallWithinAIKickPhysicalContact(Ball) || !HasAISharedDestinationFoot34310535(Ball,Left,Right))
    {
        if (bLogAISharedDestination34310535 && Now-AISharedDestinationWaitLog34310535>=.25f)
        {
            AISharedDestinationWaitLog34310535=Now;
            UE_LOG(LogTemp,Display,TEXT("[AIDest34310535] WAIT id=%u why=FOOT d=%.0f"),AISharedDestinationId34310535,FVector::Dist2D(In.Player,BallLocation));
        }
        if (bCanRecover && SoccerAutoPassRecovery34310536::SlowContactWait(Now,GetVelocity().Size2D(),Result.Speed,
            AISharedDestination34310535.ContactWait)) return Retry(TEXT("FOOT"));
        if (!bCanRecover) AISharedDestination34310535.ContactWait=-1.f;
        return true;
    }
    AISharedDestination34310535.ContactWait=-1.f;
    if (Now<AISharedDestination34310535.NextCorrection) return true;
    AISharedDestination34310535.NextCorrection=Now+.18f;
    const auto Choice=Choose(*Ball,In);
    if (bLogAISharedDestination34310535)
    {
        UE_LOG(LogTemp,Display,TEXT("[AIDest34310535] CAND id=%u roll=%.0f kick=%.0f"),AISharedDestinationId34310535,
            Choice.RollingPreview.Best<TNumericLimits<float>::Max()?Choice.RollingPreview.Best:-1.f,
            Choice.TargetPreview.Best<TNumericLimits<float>::Max()?Choice.TargetPreview.Best:-1.f);
    }
    if (bLogAIRollingCalibration343105381)
    {
        const auto& R=Choice.RollingPreview;
        const auto& T=Choice.TargetPreview;
        UE_LOG(LogTemp,Display,TEXT("[AIRoll343105381] CHOICE id=%u pref=%d roll=%d"),
            AISharedDestinationId34310535,Choice.bPreferredRolling343105381?1:0,Choice.bRolling?1:0);
        UE_LOG(LogTemp,Display,TEXT("[AIRoll343105381] ENTRY id=%u r=%.0f t=%.0f"),AISharedDestinationId34310535,
            R.bArrival?R.EntrySpeed:-1.f,T.bArrival?T.EntrySpeed:-1.f);
        UE_LOG(LogTemp,Display,TEXT("[AIRoll343105381] SETTLE id=%u end=%.0f ok=%d"),AISharedDestinationId34310535,
            R.End<TNumericLimits<float>::Max()?R.End:-1.f,(R.bComplete&&R.bCleanGroundPath)?1:0);
    }
    if (bLogAITwoPhasePrediction343105383 && In.bUseTwoPhase343105383)
    {
        UE_LOG(LogTemp,Display,TEXT("[AIModel343105383] CHOICE id=%u two=%d roll=%d input=%.0f"),
            AISharedDestinationId34310535,Choice.bUsedTwoPhase343105383?1:0,Choice.bRolling?1:0,Choice.Input);
    }
    if (!Choice.bProgress)
    {
        if (bLogAISharedDestination34310535) { UE_LOG(LogTemp,Display,TEXT("[AIDest34310535] WAIT id=%u why=NO_PROGRESS"),AISharedDestinationId34310535); }
        if (GetVelocity().Size2D()<220.f && Result.Speed<220.f) return Retry(TEXT("NO_PROGRESS"));
        return true;
    }
    const FVector Executed=GetProfileAdjustedAutoPassTarget(BallLocation,In.Target);
    const float Input=GetProfileAdjustedDribbleTouchSpeed(Choice.Input,true);
    const FVector Direction=(Executed-BallLocation).GetSafeNormal2D();
    if (Executed.ContainsNaN() || Direction.IsNearlyZero() || FVector::Dist2D(Executed,BallLocation)<10.f ||
        Input<=0.f || !FMath::IsFinite(Input) || !Field->IsWorldLocationInsidePitch(Executed) ||
        (Choice.bRolling ? Ball->WouldDribbleTouchCrossOwnBody341(this,Direction,Input,0.f) :
            Ball->WouldTargetKickCrossOwnBody22(this,Executed,Input,In.MinTravelTime,In.MaxTravelTime)))
    {
        if (bLogAISharedDestination34310535) { UE_LOG(LogTemp,Display,TEXT("[AIDest34310535] WAIT id=%u why=SELF_PATH"),AISharedDestinationId34310535); }
        return Retry(TEXT("SELF_PATH"));
    }
    if (Choice.bRolling && Choice.bUsedTwoPhase343105383)
    {
        TArray<FSoccerBallTrajectorySample> ActualPath;
        if (!Ball->BuildPredictedTwoPhaseAutoPass343105383(Direction,Input,false,4.f,.08f,ActualPath))
        {
            if (bLogAITwoPhasePrediction343105383) { UE_LOG(LogTemp,Display,TEXT("[AIModel343105383] WAIT id=%u why=ACTUAL_PATH"),AISharedDestinationId34310535); }
            return Retry(TEXT("ACTUAL_PATH"));
        }
        for (const auto& S:ActualPath)
            if (!Field->IsWorldLocationInsidePitch(S.Location)) return Retry(TEXT("ACTUAL_PITCH"));
    }
    if (!DestinationManager->TryRegisterIntentionalBallTouch(this)) return Abort(TEXT("TOUCH_RULE"));
    // Rule callbacks may have invalidated the follow. Never execute a stale plan.
    if (!bAISharedDestination34310535 || !bAIAutoPassActive || AIAutoPassBall!=Ball ||
        !IsValid(Ball) || Ball->GetTargetKickLaunchSerial()!=AISharedDestinationSerial34310535)
        return Abort(TEXT("TOUCH_CHANGED"));
    DestinationManager->StartAttackRunReleaseForTeam(GetTeam());
    FSoccerKickDiagScope1 KickDiagScope(this,ESoccerKickIntentDiag1::Auto,true);
    const int32 BeforeRevision=Ball->GetTrajectoryRevision();
    const uint32 BeforeSerial=Ball->GetTargetKickLaunchSerial();
    if (Choice.bRolling) Ball->DribbleTouch(Direction,Input,0.f);
    else Ball->KickToTarget(Executed,Input,In.MinTravelTime,In.MaxTravelTime);
    const bool bLaunched=Choice.bRolling ? Ball->GetTrajectoryRevision()!=BeforeRevision : Ball->GetTargetKickLaunchSerial()!=BeforeSerial;
    if (!bLaunched) return Abort(TEXT("NO_LAUNCH"));
    AISharedDestinationSerial34310535=Ball->GetTargetKickLaunchSerial();
    AISharedDestinationLastKick34310535=Now;
    AISharedDestination34310535.MarkCorrection();
    if (Choice.bRolling && Choice.bUsedTwoPhase343105383 && bLogAIRollingCalibration343105381)
    {
        if (bLogAITwoPhasePrediction343105383) { UE_LOG(LogTemp,Display,TEXT("[AIModel343105383] CORRECTION id=%u turn=%u n=%d"),AISharedDestinationId34310535,TurnDiag3Id,AISharedDestination34310535.CorrectionCount); }
        Ball->BeginRollingCalibration343105381(this,TurnDiag3Id,In.Target);
    }
    if (bAIRecoveryActive34310536 && bLogAISharedDestination34310535)
    {
        UE_LOG(LogTemp,Display,TEXT("[AIRecovery34310536] OK id=%u n=%d"),AISharedDestinationId34310535,AIRecoveryCount34310536);
    }
    ResetAISharedRecovery34310536();
    ClearBallPursuitTarget();
    if (bLogAISharedDestination34310535)
    {
        UE_LOG(LogTemp,Display,TEXT("[AIDest34310535] KICK id=%u n=%d roll=%d d=%.0f"),AISharedDestinationId34310535,
            AISharedDestination34310535.CorrectionCount,Choice.bRolling?1:0,Result.Distance);
        UE_LOG(LogTemp,Display,TEXT("[AIDest34310535] AIM id=%u err=%.0f v=%.0f"),AISharedDestinationId34310535,
            FVector::Dist2D(Executed,In.Target),Ball->GetBallPhysicsVelocity().Size2D());
        UE_LOG(LogTemp,Display,TEXT("[AIDest34310535] FOOT id=%u l=%.1f r=%.1f lim=%.1f"),AISharedDestinationId34310535,Left,Right,Ball->GetBallRadiusCm()+10.f);
    }
    return true;
}

void ASoccerAICharacter::ClearAIAutoPassState()
{
    ResetAISharedReception34310537(TEXT("CLEAR"));
    ResetAISharedDestination34310535(TEXT("CLEAR"));
	bAIAutoPassActive = false;
	AIAutoPassBall = nullptr;
	AIAutoPassTargetLocation = FVector::ZeroVector;
	AIAutoPassStartBallLocation = FVector::ZeroVector;
	AIAutoPassStartTime = 0.0f;
    if (bAIProgressiveResume34310534) CancelAIProgressiveTurn34310531(TEXT("FOLLOW_CLEARED"));
}

bool ASoccerAICharacter::TryCollectAIAutoPassIfClose(float CollectDistance, ASoccerMatchManager* DestinationManager)
{
	if (!bAIAutoPassActive || !IsValid(AIAutoPassBall))
	{
		ClearAIAutoPassState();
		return false;
	}

	const float CurrentTime =
		GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;

	if (CurrentTime - AIAutoPassStartTime < AIAutoPassMinCollectDelay)
	{
		return false;
	}

	const float BallTravelDistance = FVector::Dist2D(
		AIAutoPassStartBallLocation,
		AIAutoPassBall->GetActorLocation()
	);

	if (!bAISharedDestination34310535 && BallTravelDistance < AIAutoPassMinBallTravelDistanceBeforeCollect)
	{
		return false;
	}

	const float CharacterGroundZ =
		GetActorLocation().Z -
		GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	const float BallHeightFromGround =
		AIAutoPassBall->GetActorLocation().Z - CharacterGroundZ;

	if (
		BallHeightFromGround < -20.0f ||
		BallHeightFromGround > AIAutoPassMaxCollectBallHeight
		)
	{
		return false;
	}

	const float DistanceToBall = FVector::Dist2D(
		GetActorLocation(),
		AIAutoPassBall->GetActorLocation()
	);

	if (DistanceToBall > CollectDistance)
	{
		return false;
	}

    bool bControlledCollect34310537=bAISharedDestination34310535 && bUseAISharedReception34310537;
    FVector ReceptionAim34310537=FVector::ZeroVector;
    FVector ReceptionCarry34310537=FVector::ZeroVector;
    float ReceptionSpeed34310537=0.f;
    const uint32 ReceptionId34310537=AISharedDestinationId34310535;
    const uint32 ReceptionSerial34310537=AIAutoPassBall->GetTargetKickLaunchSerial();
    if (bAISharedDestination34310535)
    {
        float Left=-1.f, Right=-1.f;
        if (CurrentTime-AISharedDestinationLastKick34310535<.12f ||
            !bAISharedDestinationZone34310535 || !IsValid(DestinationManager) ||
            DestinationManager->GetSoccerBall()!=AIAutoPassBall ||
            !DestinationManager->CanCharacterTouchBallNow(this) ||
            !IsBallWithinAIKickPhysicalContact(AIAutoPassBall) ||
            !HasAISharedDestinationFoot34310535(AIAutoPassBall,Left,Right)) return false;
        ASoccerBall* const CollectBall34310535=AIAutoPassBall;
        if (bControlledCollect34310537)
        {
            ReceptionCarry34310537=SoccerAutoPassApproach34310537::CarryDirection(GetVelocity(),GetActorForwardVector());
            ReceptionAim34310537=GetActorForwardVector().GetSafeNormal2D();
            if (ReceptionAim34310537.IsNearlyZero()) ReceptionAim34310537=ReceptionCarry34310537;
            ReceptionSpeed34310537=SoccerAutoPassApproach34310537::CarryStartSpeed(GetVelocity().Size2D(),.65f,180.f);
            if (ReceptionAim34310537.IsNearlyZero() || ReceptionCarry34310537.IsNearlyZero() ||
                CollectBall34310535->WouldDribbleTouchCrossOwnBody341(this,ReceptionAim34310537,120.f,0.f))
            {
                if (bLogAISharedDestination34310535)
                {
                    UE_LOG(LogTemp,Display,TEXT("[AIReceive34310537] LEGACY id=%u why=SELF_PATH"),ReceptionId34310537);
                }
                bControlledCollect34310537=false;
            }
        }
        if (!DestinationManager->TryRegisterIntentionalBallTouch(this) ||
            !bAISharedDestination34310535 || !bAIAutoPassActive || AIAutoPassBall!=CollectBall34310535 ||
            !IsValid(CollectBall34310535) || CollectBall34310535->GetTargetKickLaunchSerial()!=ReceptionSerial34310537 ||
            (IsValid(DestinationManager->GetPossessingCharacter()) && DestinationManager->GetPossessingCharacter()!=this))
        {
            ClearAIAutoPassState();
            return false;
        }
        if (bLogAISharedDestination34310535)
        {
            UE_LOG(LogTemp,Display,TEXT("[AIDest34310535] ARRIVE id=%u d=%.0f n=%d"),AISharedDestinationId34310535,
                FVector::Dist2D(AIAutoPassBall->GetActorLocation(),AIAutoPassTargetLocation),AISharedDestination34310535.CorrectionCount);
        }
    }
	ASoccerBall* BallToCollect = AIAutoPassBall;
	ClearAIAutoPassState();

	PossessAIBall(BallToCollect);
    if (bControlledCollect34310537 && bAIIsPossessingBall && ControlledBall==BallToCollect && IsValid(BallToCollect) &&
        BallToCollect->GetTargetKickLaunchSerial()==ReceptionSerial34310537 && IsValid(DestinationManager) &&
        DestinationManager->GetSoccerBall()==BallToCollect && DestinationManager->CanCharacterTouchBallNow(this) &&
        DestinationManager->GetMatchPlayState()==ESoccerMatchPlayState::Playing && DestinationManager->IsMatchPeriodGameplayActive() &&
        (!IsValid(DestinationManager->GetPossessingCharacter()) || DestinationManager->GetPossessingCharacter()==this) &&
        (!IsValid(DestinationManager->GetLastTouchCharacter()) || DestinationManager->GetLastTouchCharacter()==this) &&
        IsBallWithinAIKickPhysicalContact(BallToCollect))
    {
        // Revalidate after possession callbacks. Never launch a stale touch.
        float L=-1.f,R=-1.f;
        if (HasAISharedDestinationFoot34310535(BallToCollect,L,R) &&
            !BallToCollect->WouldDribbleTouchCrossOwnBody341(this,ReceptionAim34310537,120.f,0.f))
        {
            const int32 Rev=BallToCollect->GetTrajectoryRevision();
            const float BeforeBallSpeed34310537=BallToCollect->GetBallPhysicsVelocity().Size2D();
            FSoccerKickDiagScope1 KickDiagScope(this,ESoccerKickIntentDiag1::Drib,true);
            BallToCollect->DribbleTouch(ReceptionAim34310537,120.f,0.f);
            if (Rev!=BallToCollect->GetTrajectoryRevision())
            {
                bAISharedReception34310537=true;
                AIReceptionBall34310537=BallToCollect;
                AIReceptionDirection34310537=ReceptionCarry34310537;
                AIReceptionSpeed34310537=ReceptionSpeed34310537;
                AIReceptionStart34310537=CurrentTime;
                AIReceptionId34310537=ReceptionId34310537;
                AIReceptionSerial34310537=BallToCollect->GetTargetKickLaunchSerial();
                if (bLogAISharedDestination34310535)
                {
                    UE_LOG(LogTemp,Display,TEXT("[AIReceive34310537] SOFT id=%u before=%.0f after=%.0f"),ReceptionId34310537,
                        BeforeBallSpeed34310537,BallToCollect->GetBallPhysicsVelocity().Size2D());
                    UE_LOG(LogTemp,Display,TEXT("[AIReceive34310537] CARRY id=%u ms=180 p=%.0f"),ReceptionId34310537,ReceptionSpeed34310537);
                }
            }
        }
    }
    if (bControlledCollect34310537 && !bAISharedReception34310537 && bLogAISharedDestination34310535)
    {
        UE_LOG(LogTemp,Display,TEXT("[AIReceive34310537] LEGACY id=%u why=REVALIDATE"),ReceptionId34310537);
    }

	RequestAIMovementReevaluation();

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			0.8f,
			FColor::Green,
			TEXT("AI recupero su autopase")
		);
	}

	return true;
}

////////////

UAnimMontage* ASoccerAICharacter::SelectAIKickMontageForTarget(
	const FVector& TargetLocation,
	float& OutHorizontalSpeed
) const
{
	if (!IsValid(ControlledBall))
	{
		return nullptr;
	}

	return SelectAIKickMontageForBallLocation(
		ControlledBall->GetActorLocation(),
		TargetLocation,
		OutHorizontalSpeed
	);
}

UAnimMontage* ASoccerAICharacter::SelectAIKickMontageForBallLocation(
	const FVector& BallLocation,
	const FVector& TargetLocation,
	float& OutHorizontalSpeed,
	bool bAllowShortPassMontage6AN1
) const
{
	const float Distance2D = FVector::Dist2D(
		BallLocation,
		TargetLocation
	);

	// Keep the same initial thresholds as the human, but in AI-owned
	// properties so future AI tuning does not affect player controls.
	if (!bAllowShortPassMontage6AN1 && Distance2D <= AIShortKickMaxDistance)
	{
		return nullptr;
	}

	FVector PlayerForward = GetActorForwardVector();
	PlayerForward.Z = 0.0f;
	PlayerForward = PlayerForward.GetSafeNormal();

	FVector BallToTarget = TargetLocation - BallLocation;
	BallToTarget.Z = 0.0f;
	BallToTarget = BallToTarget.GetSafeNormal();

	if (PlayerForward.IsNearlyZero() || BallToTarget.IsNearlyZero())
	{
		return nullptr;
	}

	const float Dot = FMath::Clamp(
		FVector::DotProduct(PlayerForward, BallToTarget),
		-1.0f,
		1.0f
	);

	const float AngleDegrees = FMath::RadiansToDegrees(
		FMath::Acos(Dot)
	);

	const float CrossZ = FVector::CrossProduct(
		PlayerForward,
		BallToTarget
	).Z;

	// Same leg convention used by the human selection logic.
	const bool bUseRightLeg = CrossZ < 0.0f;

	const bool bSideKick =
		AngleDegrees > AISideKickMinAngleDegrees;

	const bool bPlayerIsMoving =
		GetVelocity().Size2D() >= AIRunningKickMinSpeed;

	const bool bLongDistance =
		Distance2D >= AILongKickMinDistance;

	const bool bCanUseStrike =
		bLongDistance && !bSideKick;

	if (bCanUseStrike)
	{
		return bUseRightLeg
			? StrikeRightLegForwardJogMontage
			: StrikeLeftLegForwardJogMontage;
	}

	if (bLongDistance && bSideKick)
	{
		OutHorizontalSpeed = AIForcedLongAnglePassSpeed;
	}

	if (bPlayerIsMoving)
	{
		if (bSideKick)
		{
			return bUseRightLeg
				? RunningRightLegSidePassMontage
				: RunningLeftLegSidePassMontage;
		}

		return bUseRightLeg
			? RunningRightLegPassMontage
			: RunningLeftLegPassMontage;
	}

	if (bSideKick)
	{
		return bUseRightLeg
			? StandRightLegSidePassMontage
			: StandLeftLegSidePassMontage;
	}

	return bUseRightLeg
		? StandRightLegPassMontage
		: StandLeftLegPassMontage;
}

bool ASoccerAICharacter::StartAIKickMontage(
	UAnimMontage* KickMontage,
	const FVector& TargetLocation,
	float HorizontalSpeed,
	float MinTravelTime,
	float MaxTravelTime,
	bool bUseAirTarget,
	bool bTreatAsAutoPass
)
{
	if (
		KickMontage == nullptr ||
		bAIKickMontageActive ||
		!bAIIsPossessingBall ||
		!IsValid(ControlledBall)
		)
	{
		return false;
	}

	return StartAIKickMontageWithBall(
		ControlledBall,
		KickMontage,
		TargetLocation,
		HorizontalSpeed,
		MinTravelTime,
		MaxTravelTime,
		bUseAirTarget,
		true,
		bTreatAsAutoPass,
		false
	);
}

bool ASoccerAICharacter::StartAIKickMontageWithBall(
	ASoccerBall* BallToKick,
	UAnimMontage* KickMontage,
	const FVector& TargetLocation,
	float HorizontalSpeed,
	float MinTravelTime,
	float MaxTravelTime,
	bool bUseAirTarget,
	bool bReleaseCurrentAIPossession,
	bool bTreatAsAutoPass,
	bool bTreatAsRestart
)
{
	if (
		KickMontage == nullptr ||
		bAIKickMontageActive ||
		!IsValid(BallToKick)
		)
	{
		return false;
	}

	const float AuthoredMontageLength = FMath::Max(
		0.05f,
		KickMontage->GetPlayLength()
	);
	const float AuthoredImpactDelay = GetAIKickImpactDelayForMontage(
		KickMontage,
		AuthoredMontageLength
	);
	const float MontagePlayRate = BuildAIKickMontagePhysicalPlayRate(
		BallToKick,
		AuthoredImpactDelay,
		bTreatAsRestart
	);
	const float MontagePlayResult = PlayAnimMontage(
		KickMontage,
		MontagePlayRate
	);

	if (MontagePlayResult <= 0.0f)
	{
		return false;
	}

	const float MontageDuration =
		AuthoredMontageLength / FMath::Max(1.0f, MontagePlayRate);

	if (bReleaseCurrentAIPossession)
	{
		if (!bAIIsPossessingBall || ControlledBall != BallToKick)
		{
			StopAnimMontage(KickMontage);
			return false;
		}

		ReleaseAIBall();
	}

	if (!IsValid(BallToKick))
	{
		StopAnimMontage(KickMontage);
		return false;
	}

	if (bTreatAsRestart)
	{
		// A legally placed restart must remain on its mark while the authored
		// animation approaches contact. Open play deliberately skips this lock.
		BallToKick->SetPossessed(true);
		BallToKick->StopBallKeepingPhysics();
	}
	else
	{
		// Keep all incoming linear/angular motion. A later physical contact test
		// decides whether the animated foot actually reaches the live ball.
		BallToKick->SetPossessed(false);
	}

	PendingAIKickBall = BallToKick;
	ActiveAIKickMontage = KickMontage;
	PendingAIKickTarget = TargetLocation;
	PendingAIKickStartBallLocation = BallToKick->GetActorLocation();
	PendingAIKickHorizontalSpeed = HorizontalSpeed;
	PendingAIKickMinTravelTime = MinTravelTime;
	PendingAIKickMaxTravelTime = MaxTravelTime;
	bPendingAIKickUsesAirTarget = bUseAirTarget;
	bPendingAIKickForceGround6AN = false;
	bPendingAIKickHasImpactedBall = false;
    bPendingAIKickImmediateDispatch52 = false;
	bLastAIKickMontageEndedAfterImpact = false;
	bPendingAIKickIsAutoPass = bTreatAsAutoPass;
	bPendingAIKickIsRestart = bTreatAsRestart;
    bKickDiagContactMissLogged = false;
    PendingKickIntentDiag1 = bTreatAsRestart ? ESoccerKickIntentDiag1::Restart :
        FSoccerKickDiagScope1::Resolve(this, bTreatAsAutoPass ? ESoccerKickIntentDiag1::Auto : ESoccerKickIntentDiag1::Other);
	bAIKickMontageActive = true;

	SetAIChasingBall(false);
	ClearScriptedLocomotionVelocity();

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
	}

	StartAIKickAnimation();

	if (UWorld* World = GetWorld())
	{
		AIKickingAnimationEndTime =
			World->GetTimeSeconds() +
			MontageDuration +
			FMath::Max(0.0f, AIKickAnimationFinishExtraDelay);
	}

	const float ImpactDelay = CalculateAIKickImpactDelay(AuthoredImpactDelay, MontageDuration, MontagePlayRate);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (PendingKickIntentDiag1==ESoccerKickIntentDiag1::Shot)
        BallToKick->ArmShotUC68(this,TEXT("AI_MONTAGE"),TargetLocation,HorizontalSpeed,ImpactDelay);
#endif
    bPendingAIKickImmediateDispatch52 = ImpactDelay <= 0.0f;

	GetWorldTimerManager().ClearTimer(AIKickImpactTimerHandle);
	GetWorldTimerManager().ClearTimer(AIKickFinishTimerHandle);

	UE_LOG(LogTemp, Display, TEXT("[KickTiming6AO53] AI actor=%s montage=%s authored=%.3f actual=%.3f rate=%.2f nextTick=%d"),
		*GetName(), *GetNameSafe(KickMontage), AuthoredImpactDelay, ImpactDelay, MontagePlayRate, ImpactDelay <= 0.f ? 1 : 0);
	if (ImpactDelay <= 0.f)
	{
		// The calling pass/shot functions set ground-pass and statistics
		// flags AFTER StartAIKickMontage returns. Keep that contract intact.
		// No authored delay, but dispatch on the next timer tick.
		AIKickImpactTimerHandle = GetWorldTimerManager().SetTimerForNextTick(
			this, &ASoccerAICharacter::PerformPendingAIKickImpact);
	}
	else
	{
		GetWorldTimerManager().SetTimer(
			AIKickImpactTimerHandle, this,
			&ASoccerAICharacter::PerformPendingAIKickImpact, ImpactDelay, false);
	}

	GetWorldTimerManager().SetTimer(
		AIKickFinishTimerHandle,
		this,
		&ASoccerAICharacter::FinishPendingAIKickAnimation,
		MontageDuration + FMath::Max(0.0f, AIKickAnimationFinishExtraDelay),
		false
	);

	return true;
}

float ASoccerAICharacter::GetAIKickImpactDelayForMontage(
	UAnimMontage* KickMontage,
	float MontageDuration
) const
{
	float DesiredDelay = bAIImmediatePassKickImpact6AO55 ? 0.f : AIPassKickImpactDelay;

	if (
		KickMontage == StrikeLeftLegForwardJogMontage ||
		KickMontage == StrikeRightLegForwardJogMontage
		)
	{
		DesiredDelay = bAIStrikeKickImpactAtMontageStart6AO53 ? 0.f : AIStrikeKickImpactDelay;
	}

	if (DesiredDelay <= 0.f) return 0.f;
	const float MaxSafeDelay = FMath::Max(
		0.05f,
		MontageDuration - 0.05f
	);

	return FMath::Clamp(
		DesiredDelay,
		0.05f,
		MaxSafeDelay
	);
}

float ASoccerAICharacter::CalculateAIKickImpactDelay(
	float AuthoredImpactDelay, float MontageDuration, float MontagePlayRate) const
{
	return AuthoredImpactDelay <= 0.f ? 0.f : FMath::Clamp(
		AuthoredImpactDelay / FMath::Max(1.0f, MontagePlayRate),
		FMath::Max(0.01f, AIKickMontageMinimumPhysicalImpactDelay),
		FMath::Max(0.05f, MontageDuration - 0.05f));
}

void ASoccerAICharacter::PerformPendingAIKickImpact()
{
    FSoccerKickDiagScope1 KickDiagScope(this, PendingKickIntentDiag1);

    bPendingAIKickImmediateDispatch52 = false;
	if (!bAIKickMontageActive || bPendingAIKickHasImpactedBall)
	{
		return;
	}

    auto LogIssue51 = [&](const TCHAR* Reason)
    {
        if (bPendingAIKickIsRestart || bPendingAIKickIsAutoPass || bPendingAIKickForceGround6AN || !GetWorld()) return;
        for (TActorIterator<ASoccerMatchManager> It(GetWorld()); It; ++It)
            if (IsValid(*It)) (*It)->LogBotPassKickIssue51(this, PendingAIKickTarget, bPendingAIKickUsesAirTarget, Reason, PendingAIKickBall);
    };
	if (ShouldCancelPendingAIKickAnimation())
	{
		if (ASoccerRondoGameMode::Find(this))
		{
			UE_LOG(LogTemp, Display, TEXT("[AIKickContact2] CANCEL actor=%s reason=state_or_carrier"), *GetName());
		}
		LogIssue51(TEXT("STATE_OR_CARRIER"));
        if (IsValid(PendingAIKickBall))
        {
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (IsValid(PendingAIKickBall) && !bPendingAIKickHasImpactedBall)
            PendingAIKickBall->CancelShotUC681(this,TEXT("STATE_OR_CARRIER"));
#endif
            PendingAIKickBall->LogKickMissDiag1(this, PendingKickIntentDiag1, TEXT("STATE_OR_CARRIER"));
            bKickDiagContactMissLogged = true;
        }
		CancelPendingAIKickAnimation(true);
		return;
	}

	ASoccerBall* BallToKick = PendingAIKickBall;

	if (!IsValid(BallToKick))
	{
        LogIssue51(TEXT("INVALID_BALL"));
		CancelPendingAIKickAnimation(false);
		return;
	}

	if (
		!bPendingAIKickIsRestart &&
		!IsPendingAIKickBallWithinPhysicalContact()
		)
	{
		if (ASoccerRondoGameMode::Find(this))
		{
			UE_LOG(LogTemp, Display, TEXT("[AIKickContact2] CANCEL actor=%s reason=physical_contact distance=%.1f"), *GetName(), FVector::Dist2D(GetActorLocation(), BallToKick->GetActorLocation()));
		}
        LogIssue51(TEXT("PHYSICAL_CONTACT_MISSED"));
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (IsValid(PendingAIKickBall) && !bPendingAIKickHasImpactedBall)
            PendingAIKickBall->CancelShotUC681(this,TEXT("PHYSICAL_CONTACT"));
#endif
        BallToKick->LogKickMissDiag1(this, PendingKickIntentDiag1, TEXT("PHYSICAL_CONTACT"));
        bKickDiagContactMissLogged = true;
		// A moving ball escaped before the authored contact frame. Missing the
		// kick is preferable to pulling it back or striking it remotely.
		CancelPendingAIKickAnimation(false);
		return;
	}

    if (!bPendingAIKickIsRestart && !bPendingAIKickIsAutoPass && !bPendingAIKickForceGround6AN)
    {
        if (UWorld* World = GetWorld())
        {
            for (TActorIterator<ASoccerMatchManager> It(World); It; ++It)
            {
                if (IsValid(*It)) (*It)->NotifyDelayedOpenPlayPassContact(this, BallToKick);
            }
        }
    }
	FVector ExecutedKickTarget = PendingAIKickTarget;
	float ExecutedKickHorizontalSpeed = PendingAIKickHorizontalSpeed;

	if (bPendingAIKickIsAutoPass)
	{
		ExecutedKickTarget = GetProfileAdjustedAutoPassTarget(
			BallToKick->GetActorLocation(),
			ExecutedKickTarget
		);
		ExecutedKickHorizontalSpeed = GetProfileAdjustedDribbleTouchSpeed(
			ExecutedKickHorizontalSpeed,
			true
		);

        if (!bPendingAIKickIsRestart && !bPendingAIKickUsesAirTarget && !bPendingAIKickForceGround6AN &&
            RejectAutoPassImpact22(BallToKick, ExecutedKickTarget, ExecutedKickHorizontalSpeed,
                PendingAIKickMinTravelTime, PendingAIKickMaxTravelTime, TEXT("MONTAGE")))
        {
            bKickDiagContactMissLogged = true;
            // The ordinary montage released logical possession at start.
            // Do not restore/freeze/teleport a ball that has kept moving.
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (IsValid(PendingAIKickBall) && !bPendingAIKickHasImpactedBall)
            PendingAIKickBall->CancelShotUC681(this,TEXT("SELF_PATH"));
#endif
            CancelPendingAIKickAnimation(false);
            if (GetWorld())
                for (TActorIterator<ASoccerMatchManager> It(GetWorld()); It; ++It)
                    if (IsValid(*It) && (*It)->GetSoccerBall() == BallToKick)
                    {
                        (*It)->ReleaseControlledBallPossession(this);
                        break;
                    }
            return;
        }

		ResetAISharedDestination34310535(TEXT("LEGACY_KICK"));
		PendingAIKickTarget = ExecutedKickTarget;
		AIAutoPassBall = BallToKick;
		bAIAutoPassActive = true;
		AIAutoPassTargetLocation = ExecutedKickTarget;
		AIAutoPassStartBallLocation = BallToKick->GetActorLocation();
		AIAutoPassStartTime =
			GetWorld() != nullptr
			? GetWorld()->GetTimeSeconds()
			: 0.0f;

		FVector NewCurrentDirection = ExecutedKickTarget - GetActorLocation();
		NewCurrentDirection.Z = 0.0f;
		NewCurrentDirection = NewCurrentDirection.GetSafeNormal();

		if (!NewCurrentDirection.IsNearlyZero())
		{
			AIDribbleTurnCurrentDirection = NewCurrentDirection;
		}
	}
	else
	{
		const bool bProfileShot = IsPlayerProfileShotTarget(ExecutedKickTarget);
		ExecutedKickTarget = GetProfileAdjustedTechnicalKickTarget(
			BallToKick->GetActorLocation(),
			ExecutedKickTarget,
			bProfileShot
		);
		ExecutedKickHorizontalSpeed = GetProfileAdjustedTechnicalKickSpeed(
			ExecutedKickHorizontalSpeed,
			bProfileShot
		);
	}

	bPendingAIKickHasImpactedBall = true;
	const FVector ContactLocation = BallToKick->GetActorLocation();
	const uint32 PreviousLaunchSerial = BallToKick->GetTargetKickLaunchSerial();
	if (bPendingAIKickForceGround6AN)
	{
		BallToKick->KickGroundToTarget(ExecutedKickTarget, ExecutedKickHorizontalSpeed);
	}
	else if (bPendingAIKickUsesAirTarget)
	{
		BallToKick->KickToAirTarget(
			ExecutedKickTarget,
			ExecutedKickHorizontalSpeed,
			PendingAIKickMinTravelTime,
			PendingAIKickMaxTravelTime
		);
	}
	else
	{
		BallToKick->KickToTarget(
			ExecutedKickTarget,
			ExecutedKickHorizontalSpeed,
			PendingAIKickMinTravelTime,
			PendingAIKickMaxTravelTime
		);
	}
	if (!bPendingAIKickIsRestart && !bPendingAIKickIsAutoPass && !bPendingAIKickForceGround6AN)
	{
		ReportActualHumanRequestedPassKick(this, BallToKick, PendingAIKickTarget, bPendingAIKickUsesAirTarget, PreviousLaunchSerial,
            ExecutedKickTarget, PendingAIKickHorizontalSpeed, ExecutedKickHorizontalSpeed);
	}
	if (ASoccerRondoGameMode::Find(this))
	{
		UE_LOG(LogTemp, Display, TEXT("[AIKickContact2] APPLIED actor=%s montage=%s speed=%.1f requested=%.1f ground=%d autopass=%d"),
			*GetName(), *GetNameSafe(ActiveAIKickMontage), BallToKick->GetBallPhysicsVelocity().Size2D(),
			ExecutedKickHorizontalSpeed, bPendingAIKickForceGround6AN ? 1 : 0, bPendingAIKickIsAutoPass ? 1 : 0);
		ASoccerRondoGameMode::Report(this, BallToKick, bPendingAIKickIsAutoPass ? ERondoContact::Dribble : ERondoContact::Kick, ContactLocation);
	}
    if (bPendingAIKickIsShotForStatistics5E)
    {
        if (UWorld* StatisticsWorld = GetWorld())
        {
            for (TActorIterator<ASoccerMatchManager> It(StatisticsWorld); It; ++It)
            {
                if (IsValid(*It))
                {
                    (*It)->RegisterShot5E(this);
                    break;
                }
            }
        }
    }
}

void ASoccerAICharacter::FinishPendingAIKickAnimation()
{
	if (!bAIKickMontageActive)
	{
		return;
	}

	if (!bPendingAIKickHasImpactedBall)
	{
		PerformPendingAIKickImpact();
	}

	if (!bAIKickMontageActive)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(AIKickImpactTimerHandle);
	GetWorldTimerManager().ClearTimer(AIKickFinishTimerHandle);

	bLastAIKickMontageEndedAfterImpact = bPendingAIKickHasImpactedBall;

	PendingAIKickBall = nullptr;
	ActiveAIKickMontage = nullptr;
	PendingAIKickTarget = FVector::ZeroVector;
	PendingAIKickStartBallLocation = FVector::ZeroVector;
	PendingAIKickHorizontalSpeed = 0.0f;
	PendingAIKickMinTravelTime = 0.0f;
	PendingAIKickMaxTravelTime = 0.0f;
	bPendingAIKickUsesAirTarget = false;
	bPendingAIKickForceGround6AN = false;
	bPendingAIKickHasImpactedBall = false;
    bPendingAIKickImmediateDispatch52 = false;
	bPendingAIKickIsAutoPass = false;
	bPendingAIKickIsRestart = false;
    bPendingAIKickIsShotForStatistics5E = false;
	bAIKickMontageActive = false;
	bAIIsKickingForAnimation = false;
	AIKickingAnimationEndTime = -1000.0f;

	RequestAIMovementReevaluation();
}

void ASoccerAICharacter::CancelPendingAIKickAnimation(
	bool bReleaseFrozenBall
)
{
	if (!bAIKickMontageActive)
	{
		return;
	}

	ASoccerBall* BallToRelease = PendingAIKickBall;
	UAnimMontage* MontageToStop = ActiveAIKickMontage;
	const bool bBallAlreadyKicked = bPendingAIKickHasImpactedBall;
	const bool bWasRestartKick = bPendingAIKickIsRestart;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (IsValid(PendingAIKickBall) && !bPendingAIKickHasImpactedBall)
            PendingAIKickBall->CancelShotUC681(this,TEXT("MONTAGE_CANCEL"));
#endif
    if (!bBallAlreadyKicked && !bKickDiagContactMissLogged && IsValid(BallToRelease))
        BallToRelease->LogKickMissDiag1(this, PendingKickIntentDiag1, TEXT("MONTAGE_CANCEL"));
	if (!bBallAlreadyKicked && ASoccerRondoGameMode::Find(this))
	{
		UE_LOG(LogTemp, Display, TEXT("[AIKickContact2] CANCEL BEFORE IMPACT actor=%s montage=%s"), *GetName(), *GetNameSafe(MontageToStop));
	}

	bool bBallClaimedByAnotherCharacter = false;

	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ASoccerMatchManager> It(World); It; ++It)
		{
			ASoccerMatchManager* MatchManager = *It;

			if (!IsValid(MatchManager))
			{
				continue;
			}

            if (!bBallAlreadyKicked && !bPendingAIKickIsRestart && !bPendingAIKickIsAutoPass && !bPendingAIKickForceGround6AN)
            {
                MatchManager->LogBotPassKickIssue51(this, PendingAIKickTarget, bPendingAIKickUsesAirTarget,
                    TEXT("MONTAGE_CANCEL_BEFORE_IMPACT"), BallToRelease);
            }
			ASoccerCharacterBase* PossessingCharacter =
				MatchManager->GetPossessingCharacter();

			bBallClaimedByAnotherCharacter =
				IsValid(PossessingCharacter) &&
				PossessingCharacter != this;

			break;
		}
	}

	GetWorldTimerManager().ClearTimer(AIKickImpactTimerHandle);
	GetWorldTimerManager().ClearTimer(AIKickFinishTimerHandle);

	PendingAIKickBall = nullptr;
	ActiveAIKickMontage = nullptr;
	PendingAIKickTarget = FVector::ZeroVector;
	PendingAIKickStartBallLocation = FVector::ZeroVector;
	PendingAIKickHorizontalSpeed = 0.0f;
	PendingAIKickMinTravelTime = 0.0f;
	PendingAIKickMaxTravelTime = 0.0f;
	bPendingAIKickUsesAirTarget = false;
	bPendingAIKickForceGround6AN = false;
	bPendingAIKickHasImpactedBall = false;
    bPendingAIKickImmediateDispatch52 = false;
	bLastAIKickMontageEndedAfterImpact = false;
	bPendingAIKickIsAutoPass = false;
	bPendingAIKickIsRestart = false;
    bPendingAIKickIsShotForStatistics5E = false;
	bAIKickMontageActive = false;
	bAIIsKickingForAnimation = false;
	AIKickingAnimationEndTime = -1000.0f;

	if (
		MontageToStop != nullptr &&
		GetMesh() != nullptr
		)
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_Stop(0.08f, MontageToStop);
		}
	}

	if (
		bReleaseFrozenBall &&
		!bBallAlreadyKicked &&
		IsValid(BallToRelease) &&
		!bBallClaimedByAnotherCharacter &&
		BallToRelease->GetAttachParentActor() == nullptr
		)
	{
		BallToRelease->SetPossessed(false);
		if (bWasRestartKick)
		{
			BallToRelease->StopBallKeepingPhysics();
		}
	}

	RequestAIMovementReevaluation();
}

bool ASoccerAICharacter::ShouldCancelPendingAIKickAnimation() const
{
	if (!bAIKickMontageActive)
	{
		return true;
	}

	if (
		IsTackleFallReactionActive() ||
		IsTackleActive() ||
		IsTackleEvasionActive() ||
		IsAerialActionLocked() ||
		IsAerialActionWaitingToStart()
		)
	{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (IsValid(PendingAIKickBall) && !bPendingAIKickHasImpactedBall)
            PendingAIKickBall->CancelShotUC681(this,IsTackleFallReactionActive()?TEXT("FALL"):IsTackleActive()?TEXT("TACKLE"):IsTackleEvasionActive()?TEXT("EVASION"):IsAerialActionLocked()?TEXT("AERIAL_LOCK"):TEXT("AERIAL_WAIT"));
#endif
		return true;
	}

	// After the authored foot contact the ball is expected to leave this spot
	// and may immediately become another player's possession. Keep only the
	// animation lock until blend-out; ball-validity checks below are pre-impact.
	if (bPendingAIKickHasImpactedBall)
	{
		return false;
	}

	if (!IsValid(PendingAIKickBall))
	{
		return true;
	}

	if (
		bPendingAIKickIsRestart &&
		FVector::Dist2D(
			PendingAIKickBall->GetActorLocation(),
			PendingAIKickStartBallLocation
		) > FMath::Max(10.0f, AIPendingKickMaxBallDriftDistance)
		)
	{
		return true;
	}

	if (auto* Rondo = ASoccerRondoGameMode::Find(this))
	{
		const auto* Carrier = Rondo->GetCarrier();
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (IsValid(PendingAIKickBall) && !bPendingAIKickHasImpactedBall && Carrier && Carrier!=this)
            PendingAIKickBall->CancelShotUC681(this,TEXT("RONDO_CARRIER"));
#endif
		if (Carrier && Carrier != this) return true;
	}
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ASoccerMatchManager> It(World); It; ++It)
		{
			ASoccerMatchManager* MatchManager = *It;

			if (!IsValid(MatchManager))
			{
				continue;
			}

			ASoccerCharacterBase* PossessingCharacter =
				MatchManager->GetPossessingCharacter();

			if (
				IsValid(PossessingCharacter) &&
				PossessingCharacter != this
				)
			{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (IsValid(PendingAIKickBall) && !bPendingAIKickHasImpactedBall)
            PendingAIKickBall->CancelShotUC681(this,TEXT("OTHER_CARRIER"));
#endif
				return true;
			}

			break;
		}
	}

	return false;
}

bool ASoccerAICharacter::IsPendingAIKickBallWithinPhysicalContact() const
{
	return IsBallWithinAIKickPhysicalContact(PendingAIKickBall);
}

bool ASoccerAICharacter::IsBallWithinAIKickPhysicalContact(
	const ASoccerBall* SoccerBall
) const
{
	if (!IsValid(SoccerBall))
	{
		return false;
	}

	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float GroundZ = Capsule != nullptr
		? GetActorLocation().Z - Capsule->GetScaledCapsuleHalfHeight()
		: GetActorLocation().Z;
	const float BallHeight =
		SoccerBall->GetActorLocation().Z - GroundZ;
	const float HorizontalDistance = FVector::Dist2D(
		GetActorLocation(),
		SoccerBall->GetActorLocation()
	);

	return SoccerTurnPhysics341::WithinEnvelope(HorizontalDistance, BallHeight,
        AIPendingKickMaxPhysicalContactDistance, AIPendingKickMinimumPhysicalContactHeight,
        AIPendingKickMaximumPhysicalContactHeight);
}

float ASoccerAICharacter::BuildAIKickMontagePhysicalPlayRate(
	const ASoccerBall* SoccerBall,
	float AuthoredImpactDelay,
	bool bTreatAsRestart
) const
{
	if (
		AuthoredImpactDelay <= 0.f ||
		bTreatAsRestart ||
		!bUseAIKickMontagePhysicalTiming ||
		!IsValid(SoccerBall)
		)
	{
		return 1.0f;
	}

	FVector RelativeLocation =
		SoccerBall->GetActorLocation() - GetActorLocation();
	RelativeLocation.Z = 0.0f;
	FVector BallVelocity = SoccerBall->GetBallPhysicsVelocity();
	BallVelocity.Z = 0.0f;

	const float Radius = FMath::Max(
		1.0f,
		AIPendingKickMaxPhysicalContactDistance
	);
	const float SpeedSquared = BallVelocity.SizeSquared2D();
	if (
		SpeedSquared <= KINDA_SMALL_NUMBER ||
		RelativeLocation.SizeSquared2D() > FMath::Square(Radius)
		)
	{
		return 1.0f;
	}

	const float B = 2.0f * FVector::DotProduct(
		RelativeLocation,
		BallVelocity
	);
	const float C = RelativeLocation.SizeSquared2D() - FMath::Square(Radius);
	const float Discriminant = B * B - 4.0f * SpeedSquared * C;
	if (Discriminant <= 0.0f)
	{
		return 1.0f;
	}

	const float ExitTime =
		(-B + FMath::Sqrt(Discriminant)) / (2.0f * SpeedSquared);
	if (ExitTime <= KINDA_SMALL_NUMBER)
	{
		return FMath::Max(1.0f, AIKickMontageMaximumPhysicalPlayRate);
	}

	const float SafeContactTime = FMath::Max(
		AIKickMontageMinimumPhysicalImpactDelay,
		ExitTime * FMath::Clamp(
			AIKickMontageContactWindowSafetyFraction,
			0.10f,
			1.0f
		)
	);
	const float RequiredPlayRate =
		FMath::Max(0.01f, AuthoredImpactDelay) /
		FMath::Max(0.01f, SafeContactTime);

	return FMath::Clamp(
		RequiredPlayRate,
		1.0f,
		FMath::Max(1.0f, AIKickMontageMaximumPhysicalPlayRate)
	);
}

void ASoccerAICharacter::StartAIKickAnimation()
{
	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return;
	}

	bAIIsKickingForAnimation = true;

	AIKickingAnimationEndTime =
		World->GetTimeSeconds() + AIKickAnimationDuration;
}

//x//////////

// KickDiag3: instrumentation only. The original contact predicate and timers
// remain the authority; sampled positions/foot bones never affect gameplay.
void ASoccerAICharacter::BeginTurnDiag3(UAnimMontage* Montage, float Angle,
    const FVector& Target, float ForcedSpeed)
{
    EndTurnMontageDiag32();
    TurnDiag3Id = 0;
    if (!bLogKickDiag3 || !IsValid(ControlledBall) || !ControlledBall->IsKickDiag1Enabled()) return;
    // Turn starts and timer callbacks run on the game thread.
    static uint32 NextTurnDiag3Id = 0;
    TurnDiag3Id = ++NextTurnDiag3Id;
    if (TurnDiag3Id == 0) TurnDiag3Id = ++NextTurnDiag3Id;
    TurnDiag3StartPossession = AIPossessionSequence;
    TurnDiag3Attempt = 0;
    TurnDiag3StartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
    TurnDiag3ExpectedDelay = -1.0f;
    TurnDiag3FirstOutsideMs = -1.0f;
    TurnDiag3LastInsideMs = -1.0f;
    TurnDiag3StartPlayer = GetActorLocation();
    TurnDiag3StartBall = ControlledBall->GetActorLocation();
    TurnDiag3Montage = Montage;
    bTurnDiag3FinishFallback = false;
    bTurnDiag3PlayFailed = false;
    bTurnDiag3InImpact = false;
    TurnDiag3LastResult = TEXT("NONE");
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] START id=%u type=%s"),
        TurnDiag3Id, SoccerKickIntentNameDiag1(PendingTurnIntentDiag1));
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bLogAITurnApproach3431052 && AITurnApproachId3431052 != 0 &&
        AITurnApproachBall3431052.Get() == ControlledBall && AITurnApproachPossession3431052 == AIPossessionSequence &&
        FVector::DistSquared(Target, AITurnApproachTarget3431052) <= 1.f &&
        TurnDiag3StartTime >= LastAITurnApproach3431052 && TurnDiag3StartTime - LastAITurnApproach3431052 <= 1.5f)
    {
        UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] LINK id=%u turn=%u ms=%.0f"),
            AITurnApproachId3431052, TurnDiag3Id, (TurnDiag3StartTime-LastAITurnApproach3431052)*1000.f);
        AITurnApproachId3431052 = 0;
    }
#endif
    if (TurnPrep31CommitId != 0)
        UE_LOG(LogTemp, Display, TEXT("[KickDiag31] LINK id=%u turn=%u"), TurnPrep31CommitId, TurnDiag3Id);
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] BOT id=%u %s"), TurnDiag3Id, *GetName());
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] MONT id=%u %s"), TurnDiag3Id, *GetNameSafe(Montage));
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] TURN id=%u ang=%.1f p=%.1f"), TurnDiag3Id, Angle, GetVelocity().Size2D());
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] TARGET id=%u yaw=%.1f d=%.1f"),
        TurnDiag3Id, (Target - GetActorLocation()).Rotation().Yaw, FVector::Dist2D(Target, GetActorLocation()));
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] SPEED id=%u force=%.1f kick=%.1f"),
        TurnDiag3Id, ForcedSpeed, ActiveAIDribbleTurnAutoPassHorizontalSpeed);
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] LIM id=%u r=%.1f lo=%.1f hi=%.1f"),
        TurnDiag3Id, FMath::Max(1.0f, AIPendingKickMaxPhysicalContactDistance),
        AIPendingKickMinimumPhysicalContactHeight,
        FMath::Max(AIPendingKickMinimumPhysicalContactHeight, AIPendingKickMaximumPhysicalContactHeight));
    SampleTurnDiag3(TEXT("START"), ControlledBall, true);
}

void ASoccerAICharacter::SampleTurnDiag3(const TCHAR* Phase,
    const ASoccerBall* SampleBall, bool bDetail)
{
    if (TurnDiag3Id == 0) return;
    if (bDetail && bTurnDiag32Observing) SampleTurnMontageDiag32(Phase);
    const float DiagElapsedMs = GetWorld() ? (GetWorld()->GetTimeSeconds() - TurnDiag3StartTime) * 1000.0f : 0.0f;
    const float DiagFrameMs = GetWorld() ? GetWorld()->GetDeltaSeconds() * 1000.0f : 0.0f;
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] FRAME id=%u ph=%s f=%llu"),
        TurnDiag3Id, Phase, static_cast<unsigned long long>(GFrameCounter));
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] CLOCK id=%u ms=%.1f dt=%.1f"), TurnDiag3Id, DiagElapsedMs, DiagFrameMs);
    const bool bValidBall = IsValid(SampleBall);
    const bool bOriginal = bValidBall && SampleBall == TurnDiagBall.Get();
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] OWN id=%u has=%d same=%d seq=%d orig=%d"),
        TurnDiag3Id, bAIIsPossessingBall ? 1 : 0,
        TurnDiagBall.IsValid() && ControlledBall == TurnDiagBall.Get() ? 1 : 0,
        AIPossessionSequence == TurnDiag3StartPossession ? 1 : 0, bOriginal ? 1 : 0);
    if (!bValidBall)
    {
        UE_LOG(LogTemp, Display, TEXT("[KickDiag3] INVALID id=%u"), TurnDiag3Id);
        return;
    }
    const FVector DiagPlayerLocation = GetActorLocation();
    const FVector DiagBallLocation = SampleBall->GetActorLocation();
    const UCapsuleComponent* DiagCapsule = GetCapsuleComponent();
    const float DiagGroundZ = DiagCapsule ? DiagPlayerLocation.Z - DiagCapsule->GetScaledCapsuleHalfHeight() : DiagPlayerLocation.Z;
    const float DiagDistance = FVector::Dist2D(DiagPlayerLocation, DiagBallLocation);
    const float DiagHeight = DiagBallLocation.Z - DiagGroundZ;
    const bool bDistanceOK = DiagDistance <= FMath::Max(1.0f, AIPendingKickMaxPhysicalContactDistance);
    const bool bHeightOK = DiagHeight >= AIPendingKickMinimumPhysicalContactHeight &&
        DiagHeight <= FMath::Max(AIPendingKickMinimumPhysicalContactHeight, AIPendingKickMaximumPhysicalContactHeight);
    const bool bContact = IsBallWithinAIKickPhysicalContact(SampleBall);
    if (bOriginal)
    {
        if (bContact) TurnDiag3LastInsideMs = DiagElapsedMs;
        else if (TurnDiag3FirstOutsideMs < 0.0f) TurnDiag3FirstOutsideMs = DiagElapsedMs;
    }
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] GEO id=%u d=%.1f h=%.1f ok=%d"), TurnDiag3Id, DiagDistance, DiagHeight, bContact ? 1 : 0);
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] TEST id=%u dist=%d height=%d"), TurnDiag3Id, bDistanceOK ? 1 : 0, bHeightOK ? 1 : 0);
    const FVector DiagBallVelocity = SampleBall->GetBallPhysicsVelocity();
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] VEL id=%u p=%.1f b=%.1f z=%.1f"), TurnDiag3Id,
        GetVelocity().Size2D(), DiagBallVelocity.Size2D(), DiagBallVelocity.Z);
    if (!bDetail) return;
    if (FCString::Strcmp(Phase, TEXT("STOP")) == 0)
    {
        const FVector DiagRel2D(DiagBallLocation.X - DiagPlayerLocation.X, DiagBallLocation.Y - DiagPlayerLocation.Y, 0.0f);
        const FVector DiagVel2D(DiagBallVelocity.X, DiagBallVelocity.Y, 0.0f);
        const float DiagRadius = FMath::Max(1.0f, AIPendingKickMaxPhysicalContactDistance);
        const float DiagA = DiagVel2D.SizeSquared2D();
        float DiagExitMs = -1.0f;
        if (DiagA > KINDA_SMALL_NUMBER && DiagRel2D.SizeSquared2D() <= FMath::Square(DiagRadius))
        {
            const float DiagB = 2.0f * FVector::DotProduct(DiagRel2D, DiagVel2D);
            const float DiagC = DiagRel2D.SizeSquared2D() - FMath::Square(DiagRadius);
            const float DiagDisc = DiagB * DiagB - 4.0f * DiagA * DiagC;
            if (DiagDisc > 0.0f)
                DiagExitMs = 1000.0f * (-DiagB + FMath::Sqrt(DiagDisc)) / (2.0f * DiagA);
        }
        UE_LOG(LogTemp, Display, TEXT("[KickDiag3] PRED id=%u exit=%.1f force=%.1f"),
            TurnDiag3Id, DiagExitMs, ActiveAIDribbleTurnForcedLocomotionSpeed);
    }
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] MOVE id=%u p=%.1f b=%.1f"), TurnDiag3Id,
        FVector::Dist2D(DiagPlayerLocation, TurnDiag3StartPlayer), FVector::Dist2D(DiagBallLocation, TurnDiag3StartBall));
    const FVector DiagRelative = DiagBallLocation - DiagPlayerLocation;
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] POS id=%u x=%.1f y=%.1f z=%.1f"), TurnDiag3Id,
        FVector::DotProduct(DiagRelative, GetActorForwardVector()), FVector::DotProduct(DiagRelative, GetActorRightVector()), DiagRelative.Z);
    const FVector DiagRelativeVelocity = DiagBallVelocity - GetVelocity();
    const float DiagRadial = FVector::DotProduct(DiagRelative.GetSafeNormal2D(), DiagRelativeVelocity);
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] RV id=%u radial=%.1f yaw=%.1f"), TurnDiag3Id, DiagRadial, GetActorRotation().Yaw);
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] WINDOW id=%u out=%.1f in=%.1f"),
        TurnDiag3Id, TurnDiag3FirstOutsideMs, TurnDiag3LastInsideMs);
    const USkeletalMeshComponent* DiagMesh = GetMesh();
    UAnimMontage* DiagMontage = TurnDiag3Montage.Get();
    UAnimInstance* DiagAnim = DiagMesh ? DiagMesh->GetAnimInstance() : nullptr;
    const bool bPlaying = DiagAnim && DiagMontage && DiagAnim->Montage_IsPlaying(DiagMontage);
    const float DiagMontageMs = DiagAnim && DiagMontage ? DiagAnim->Montage_GetPosition(DiagMontage) * 1000.0f : -1.0f;
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] ANIM id=%u play=%d ms=%.1f"), TurnDiag3Id, bPlaying ? 1 : 0, DiagMontageMs);
    if (bUseTurnPreparation31)
    {
        const bool bActive = DiagAnim && DiagMontage && DiagAnim->Montage_IsActive(DiagMontage);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag31] ANIM turn=%u active=%d selected=%d"),
            TurnDiag3Id, bActive ? 1 : 0, DiagMontage ? 1 : 0);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag31] LIVE turn=%u %s"), TurnDiag3Id,
            *GetNameSafe(DiagAnim ? DiagAnim->GetCurrentActiveMontage() : nullptr));
    }
    // Bone locations are the current evaluated pose, not a foot/ball sweep.
    // Prefer the project's usual skeleton names, also accept UE mannequin names.
    float DiagLeftDistance = -1.0f;
    float DiagRightDistance = -1.0f;
    if (DiagMesh)
    {
        const FName DiagLeftPrimary(TEXT("LeftFoot"));
        const FName DiagRightPrimary(TEXT("RightFoot"));
        const FName DiagLeftBone = DiagMesh->GetBoneIndex(DiagLeftPrimary) != INDEX_NONE ? DiagLeftPrimary : FName(TEXT("foot_l"));
        const FName DiagRightBone = DiagMesh->GetBoneIndex(DiagRightPrimary) != INDEX_NONE ? DiagRightPrimary : FName(TEXT("foot_r"));
        if (DiagMesh->GetBoneIndex(DiagLeftBone) != INDEX_NONE) DiagLeftDistance = FVector::Dist(DiagMesh->GetBoneLocation(DiagLeftBone), DiagBallLocation);
        if (DiagMesh->GetBoneIndex(DiagRightBone) != INDEX_NONE) DiagRightDistance = FVector::Dist(DiagMesh->GetBoneLocation(DiagRightBone), DiagBallLocation);
    }
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] FOOT id=%u l=%.1f r=%.1f"), TurnDiag3Id, DiagLeftDistance, DiagRightDistance);
}

void ASoccerAICharacter::ResultTurnDiag3(const TCHAR* Result)
{
    SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_RESULT"),FString(Result));
    if (TurnDiag3Id == 0) return;
    TurnDiag3LastResult = Result;
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] RESULT id=%u n=%u %s"), TurnDiag3Id, TurnDiag3Attempt, Result);
}

void ASoccerAICharacter::EndTurnDiag3()
{
    if (bTurnDiag32Observing) SampleTurnMontageDiag32(TEXT("END"));
    EndTurnMontageDiag32();
    if (TurnDiag3Id == 0) return;
    UE_LOG(LogTemp, Display, TEXT("[KickDiag3] END id=%u n=%u %s"), TurnDiag3Id, TurnDiag3Attempt, TurnDiag3LastResult);
    TurnDiag3Id = 0;
    TurnDiag3Montage.Reset();
    bTurnDiag3InImpact = false;
}

// KickDiag3.2: multicast observers do not replace montage-specific callbacks.
void ASoccerAICharacter::BeginTurnMontageDiag32(UAnimMontage* Montage, float RequestedRate)
{
    EndTurnMontageDiag32();
    if (!bLogTurnMontage32 || TurnDiag3Id == 0 || !IsValid(Montage)) return;
    UAnimInstance* TurnAnim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
    if (!IsValid(TurnAnim))
    {
        UE_LOG(LogTemp, Display, TEXT("[KickDiag32] ANIM_MISSING turn=%u"), TurnDiag3Id);
        return;
    }
    TurnDiag32AnimInstance = TurnAnim;
    bTurnDiag32Observing = true;
    TurnDiag32LastState = -1;
    TurnDiag32LastPositionMs = -1.f;
    TurnAnim->OnMontageBlendingOut.AddUniqueDynamic(this, &ASoccerAICharacter::OnTurnMontageBlendOut32);
    TurnAnim->OnMontageEnded.AddUniqueDynamic(this, &ASoccerAICharacter::OnTurnMontageEnded32);
    UE_LOG(LogTemp, Display, TEXT("[KickDiag32] PRIOR turn=%u same=%d"),
        TurnDiag3Id, TurnAnim->Montage_IsActive(Montage) ? 1 : 0);
    UE_LOG(LogTemp, Display, TEXT("[KickDiag32] ASSET turn=%u len=%.1f rate=%.2f scale=%.2f"),
        TurnDiag3Id, Montage->GetPlayLength() * 1000.f, RequestedRate, Montage->RateScale);
    UE_LOG(LogTemp, Display, TEXT("[KickDiag32] BLENDCFG turn=%u out=%.1f trig=%.1f"),
        TurnDiag3Id, Montage->GetDefaultBlendOutTime() * 1000.f, Montage->BlendOutTriggerTime * 1000.f);
}

void ASoccerAICharacter::SampleTurnMontageDiag32(const TCHAR* Phase)
{
    if (!bTurnDiag32Observing || TurnDiag3Id == 0) return;
    UAnimInstance* BoundAnim = TurnDiag32AnimInstance.Get();
    UAnimInstance* LiveAnim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
    UAnimMontage* Selected = TurnDiag3Montage.Get();
    const bool bSame = IsValid(BoundAnim) && BoundAnim == LiveAnim;
    const bool bActive = bSame && IsValid(Selected) && BoundAnim->Montage_IsActive(Selected);
    const bool bPlaying = bActive && BoundAnim->Montage_IsPlaying(Selected);
    const float PositionMs = bActive ? BoundAnim->Montage_GetPosition(Selected) * 1000.f : -1.f;
    if (bActive) TurnDiag32LastPositionMs = PositionMs;
    const float ElapsedMs = GetWorld() ? (GetWorld()->GetTimeSeconds() - TurnDiag3StartTime) * 1000.f : -1.f;
    const int32 State = !bSame ? 3 : (bPlaying ? 2 : (bActive ? 1 : 0));
    UE_LOG(LogTemp, Display, TEXT("[KickDiag32] ANIM turn=%u ph=%s f=%llu"),
        TurnDiag3Id, Phase, static_cast<unsigned long long>(GFrameCounter));
    UE_LOG(LogTemp, Display, TEXT("[KickDiag32] POS turn=%u ms=%.1f pos=%.1f a=%d p=%d"),
        TurnDiag3Id, ElapsedMs, PositionMs, bActive ? 1 : 0, bPlaying ? 1 : 0);
    UAnimMontage* LiveMontage = IsValid(LiveAnim) ? LiveAnim->GetCurrentActiveMontage() : nullptr;
    if (State != TurnDiag32LastState || LiveMontage != TurnDiag32LastLiveMontage.Get())
    {
        UE_LOG(LogTemp, Display, TEXT("[KickDiag32] CHANGE turn=%u from=%d to=%d last=%.1f"),
            TurnDiag3Id, TurnDiag32LastState, State, TurnDiag32LastPositionMs);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag32] LIVE turn=%u %s"), TurnDiag3Id,
            *GetNameSafe(LiveMontage));
        TurnDiag32LastState = State;
        TurnDiag32LastLiveMontage = LiveMontage;
    }
}

void ASoccerAICharacter::OnTurnMontageBlendOut32(UAnimMontage* Montage, bool bInterrupted)
{
    if (!bTurnDiag32Observing || TurnDiag3Id == 0 || Montage != TurnDiag3Montage.Get()) return;
    const float ElapsedMs = GetWorld() ? (GetWorld()->GetTimeSeconds() - TurnDiag3StartTime) * 1000.f : -1.f;
    UE_LOG(LogTemp, Display, TEXT("[KickDiag32] BLENDOUT turn=%u ms=%.1f int=%d"),
        TurnDiag3Id, ElapsedMs, bInterrupted ? 1 : 0);
    UE_LOG(LogTemp, Display, TEXT("[KickDiag32] EVENTFRAME turn=%u f=%llu"),
        TurnDiag3Id, static_cast<unsigned long long>(GFrameCounter));
    SampleTurnMontageDiag32(TEXT("BLEND"));
}

void ASoccerAICharacter::OnTurnMontageEnded32(UAnimMontage* Montage, bool bInterrupted)
{
    if (!bTurnDiag32Observing || TurnDiag3Id == 0 || Montage != TurnDiag3Montage.Get()) return;
    const float ElapsedMs = GetWorld() ? (GetWorld()->GetTimeSeconds() - TurnDiag3StartTime) * 1000.f : -1.f;
    UE_LOG(LogTemp, Display, TEXT("[KickDiag32] MONT_END turn=%u ms=%.1f int=%d"),
        TurnDiag3Id, ElapsedMs, bInterrupted ? 1 : 0);
    UE_LOG(LogTemp, Display, TEXT("[KickDiag32] EVENTFRAME turn=%u f=%llu"),
        TurnDiag3Id, static_cast<unsigned long long>(GFrameCounter));
    SampleTurnMontageDiag32(TEXT("MONT_END"));
}

void ASoccerAICharacter::EndTurnMontageDiag32()
{
    bTurnDiag32Observing = false;
    if (UAnimInstance* TurnAnim = TurnDiag32AnimInstance.Get())
    {
        TurnAnim->OnMontageBlendingOut.RemoveDynamic(this, &ASoccerAICharacter::OnTurnMontageBlendOut32);
        TurnAnim->OnMontageEnded.RemoveDynamic(this, &ASoccerAICharacter::OnTurnMontageEnded32);
    }
    TurnDiag32AnimInstance.Reset();
    TurnDiag32LastLiveMontage.Reset();
    TurnDiag32LastState = -1;
    TurnDiag32LastPositionMs = -1.f;
}

bool ASoccerAICharacter::IsAIDribbleTurnAutoPassActive() const
{
	return bAIDribbleTurnAutoPassActive;
}

float ASoccerAICharacter::PlanAIInitialRollingLaunch34310538(ASoccerBall* Ball, const FVector& Target,
    const FVector& ExecutedTarget, float OriginalInput, float AdjustedInput) const
{
    using namespace SoccerAutoPassLaunch34310538;
    if (!bUseAIInitialRollingLaunch34310538 || !bUseAISharedDestination34310535 ||
        !bUseAISharedTurnResume34310534 || !bAIProgressiveTurn34310531 || !bAIDribbleTurnAutoPassActive ||
        !GetWorld() || !IsValid(Ball) || Ball!=ControlledBall || !bAIIsPossessingBall ||
        bTrainingDribbleTurn6AM10 || ASoccerRondoGameMode::Find(this) || GetPlayerRole()==ESoccerPlayerRole::Goalkeeper)
        return 0.f;
    const auto Skip=[&](const TCHAR* Reason)
    {
        if (bLogAIInitialRollingLaunch34310538)
        {
            UE_LOG(LogTemp,Display,TEXT("[AILaunch34310538] SKIP turn=%u why=%s"),TurnDiag3Id,Reason);
        }
        return 0.f;
    };
    const ASoccerField* Field=nullptr;
    for (TActorIterator<ASoccerMatchManager> It(GetWorld()); It; ++It)
    {
        auto* M=*It;
        if (!IsValid(M) || M->GetSoccerBall()!=Ball) continue;
        if (M->GetMatchPlayState()!=ESoccerMatchPlayState::Playing || !M->IsMatchPeriodGameplayActive() ||
            M->IsHalfTimeFieldTransitionActive() || M->IsOffsideRestartActive() || M->IsPenaltyKickRestartActive() ||
            M->IsGoalLineRestartActive() || M->IsThrowInRestartActive() || M->IsCharacterInVisualSubstitution(this) ||
            !M->CanCharacterTouchBallNow(this)) return Skip(TEXT("RULE"));
        Field=M->GetSoccerField(); break;
    }
    const FVector Start=Ball->GetActorLocation(), Player=GetActorLocation();
    const FVector Direction=(Target-Start).GetSafeNormal2D(), ActualDirection=(ExecutedTarget-Start).GetSafeNormal2D();
    if (!IsValid(Field) || Target.ContainsNaN() || ExecutedTarget.ContainsNaN() || Start.ContainsNaN() ||
        Player.ContainsNaN() || !Field->IsWorldLocationInsidePitch(Target) || !Field->IsWorldLocationInsidePitch(ExecutedTarget) ||
        Direction.IsNearlyZero() || ActualDirection.IsNearlyZero() || !FMath::IsFinite(OriginalInput) || OriginalInput<=0.f ||
        !FMath::IsFinite(AdjustedInput) || AdjustedInput<=0.f) return Skip(TEXT("CONTEXT"));
    float Scale=0.f,Damping=0.f;
    if (!Ball->GetRollingDribbleModel34391(Scale,Damping)) return Skip(TEXT("GROUND"));
    const float Distance=FVector::Dist2D(Start,Target);
    const float Arrival=FMath::Max(10.f,AISharedDestinationArrival34310535);
    const float Stop=FMath::Max(0.f,AISharedDestinationStopSpeed34310535);
    const float Cap=bAIProgressiveStrong34310531?GetEnergyAdjustedAIFastRunSpeed():RunSpeed;
    const float Resume=FMath::Max(0.f,FMath::Min(Cap,bAIProgressiveStrong34310531?FastRunSpeed:RunSpeed)*AIResumeRetention34310534);
    const float Ramp=AIResumeDuration34310534-FMath::Max(0.f,GetWorld()->GetTimeSeconds()-AIProgressiveStart34310531);
    if (!FMath::IsFinite(Distance) || !FMath::IsFinite(Cap) || Cap<=1.f || !FMath::IsFinite(Resume) ||
        !FMath::IsFinite(Ramp) || Ramp<=.01f || Ramp>1.f || Distance<Arrival+80.f || Distance>1500.f)
        return Skip(TEXT("RANGE"));
    const float LegacySeed=SoccerAutoPassDestination34310535::RollingInputForDistance(Distance,Damping,Scale,
        FMath::Max(Ball->GetRollingStopSpeed34393(),60.f),OriginalInput);
    const float Reach=GetAIKickPhysicalContactRadius52();
    const float Pressure=GetPlayerProfileTechnicalPressureAlpha();
    float BestInput=0.f;
    FQuality Best, Actual;
    TArray<FSoccerBallTrajectorySample> Samples;
    const auto Inspect=[&](const FVector& Dir,float Input,bool bTwoPhase,FQuality& Q)
    {
        const bool bBuilt=bTwoPhase?Ball->BuildPredictedTwoPhaseAutoPass343105383(Dir,Input,true,4.f,.06f,Samples):
            Ball->BuildPredictedRollingAutoPass34393(Dir,Input,3.f,.06f,Samples);
        if (!bBuilt || Samples.Num()<2) return false;
        for (const auto& S:Samples)
        {
            const bool bSafe=!S.Location.ContainsNaN() && !S.Velocity.ContainsNaN() && S.bNearGround &&
                !S.bHitObstacle && !S.bTrajectoryTerminated && Field->IsWorldLocationInsidePitch(S.Location);
            Q.Sample(S.TimeFromNow,FVector::Dist2D(S.Location,Target),FVector::Dist2D(S.Location,Player),
                S.Velocity.Size2D(),Reach,Arrival,Stop,Resume,Cap,Ramp,bAIProgressiveStrong34310531,bSafe);
            if (!Q.bValid) return false;
            if (S.bBallStopped) break;
        }
        return Q.bValid;
    };
    const float Ratio=AdjustedInput/OriginalInput;
    const float MaxSpeed=FMath::IsFinite(AIInitialRollingMaxSpeed343105383)?FMath::Clamp(AIInitialRollingMaxSpeed343105383,100.f,1800.f):1800.f;
    // Account for the already drawn profile speed error without erasing it.
    const float Limit=FMath::Min(1.65f*OriginalInput,MaxSpeed/(Scale*FMath::Max(1.f,Ratio)));
    float Seed=0.f;
    bool bUsedTwoPhase=false;
    const auto Search=[&](bool bTwoPhase,float NominalSeed)
    {
        const float Floor=FMath::Min(Limit,OriginalInput*(.60f+.30f*(FMath::IsFinite(Pressure)?FMath::Clamp(Pressure,0.f,1.f):1.f)));
        if (!SelectNominal343105384([&](int I)
            { return bTwoPhase ? TwoPhaseCandidate343105384(NominalSeed,Floor,Limit,I)
                : CandidateInput(NominalSeed,OriginalInput,I,Pressure); },
            [&](float Input,FQuality& Q) { return Inspect(Direction,Input,bTwoPhase,Q); },
            Arrival,Stop,BestInput,Best)) return false;
        const float Input=BestInput*Ratio;
        Actual=FQuality();
        return FMath::IsFinite(Input) && Input>0.f && Inspect(ActualDirection,Input,bTwoPhase,Actual) &&
            !Ball->WouldDribbleTouchCrossOwnBody341(this,ActualDirection,Input,0.f);
    };
    if (bUseAITwoPhasePrediction343105383)
    {
        const bool bSeed=Limit>0.f && Ball->FindTwoPhaseAutoPassInput343105383(Direction,Distance,Limit,true,Seed);
        if (bSeed) bUsedTwoPhase=Search(true,Seed);
        if (!bUsedTwoPhase && bLogAITwoPhasePrediction343105383)
        {
            UE_LOG(LogTemp,Display,TEXT("[AIModel343105383] FALLBACK turn=%u why=%s"),TurnDiag3Id,
                bSeed?TEXT("NO_SAFE_CANDIDATE"):TEXT("MODEL_OR_RANGE"));
        }
    }
    if (!bUsedTwoPhase && !Search(false,LegacySeed)) return Skip(TEXT("NO_SAFE_PLAN"));
    const float ActualInput=BestInput*Ratio;
    if (bLogAITwoPhasePrediction343105383 && bUseAITwoPhasePrediction343105383)
    {
        UE_LOG(LogTemp,Display,TEXT("[AIModel343105383] PLAN turn=%u two=%d seed=%.0f input=%.0f"),TurnDiag3Id,bUsedTwoPhase?1:0,Seed,ActualInput);
        UE_LOG(LogTemp,Display,TEXT("[AIModel343105383] PRED turn=%u end=%.0f entry=%.0f"),TurnDiag3Id,Actual.End,Actual.EntrySpeed);
    }
    if (bLogAIInitialRollingLaunch34310538)
    {
        UE_LOG(LogTemp,Display,TEXT("[AILaunch34310538] PLAN turn=%u d=%.0f raw=%.0f old=%.0f"),TurnDiag3Id,Distance,BestInput,OriginalInput);
        UE_LOG(LogTemp,Display,TEXT("[AILaunch34310538] MODEL turn=%u damp=%.2f scale=%.2f press=%.2f"),TurnDiag3Id,Damping,Scale,Pressure);
        UE_LOG(LogTemp,Display,TEXT("[AILaunch34310538] MEET turn=%u ms=%.0f b=%.0f pcap=%.0f"),TurnDiag3Id,Best.MeetTime*1000.f,Best.MeetSpeed,Cap);
        UE_LOG(LogTemp,Display,TEXT("[AILaunch34310538] PRED turn=%u end=%.0f entry=%.0f actual=%.0f"),TurnDiag3Id,Best.End,Best.EntrySpeed,Actual.End);
        UE_LOG(LogTemp,Display,TEXT("[AILaunch34310538] ERROR turn=%u entry=%.0f endv=%.0f"),TurnDiag3Id,Actual.EntrySpeed,Actual.EndSpeed);
    }
    return ActualInput;
}

void ASoccerAICharacter::ExecuteAIAutoPassImmediate(
	const FVector& TargetLocation,
	float HorizontalSpeed,
	float MinTravelTime,
	float MaxTravelTime,
	bool bPlayGenericKickAnimation
)
{
    FSoccerKickDiagScope1 KickDiagScope(this, ESoccerKickIntentDiag1::Auto, true);

	if (!bAIIsPossessingBall || !IsValid(ControlledBall))
	{
        if (bTurnDiag3InImpact) ResultTurnDiag3(TEXT("NO_CONTROL"));
		return;
	}

	ASoccerBall* BallToKick = ControlledBall;

	const FVector ExecutedAutoPassTarget = GetProfileAdjustedAutoPassTarget(
		BallToKick->GetActorLocation(),
		TargetLocation
	);
	const float ExecutedAutoPassSpeed = GetProfileAdjustedDribbleTouchSpeed(
		HorizontalSpeed,
		true
	);

    const float RollingInput34310538=PlanAIInitialRollingLaunch34310538(BallToKick,TargetLocation,
        ExecutedAutoPassTarget,HorizontalSpeed,ExecutedAutoPassSpeed);
    if (RollingInput34310538<=0.f && RejectAutoPassImpact22(BallToKick, ExecutedAutoPassTarget, ExecutedAutoPassSpeed,
        MinTravelTime, MaxTravelTime, bAIDribbleTurnAutoPassActive ? TEXT("TURN") : TEXT("IMMEDIATE")))
    {
        // A rejected touch is not a release: retain the current logical
        // possession until ordinary physical/rule checks say otherwise.
        if (bTurnDiag3InImpact) ResultTurnDiag3(TEXT("SELF_PATH"));
        RequestAIMovementReevaluation();
        return;
    }
    if (bPlayGenericKickAnimation) StartAIKickAnimation();

    ResetAISharedDestination34310535(TEXT("NEW_KICK"));
    const bool bStartSharedDestination34310535 = bUseAISharedDestination34310535 && bAIProgressiveTurn34310531;
	AIAutoPassBall = BallToKick;
	bAIAutoPassActive = true;
	AIAutoPassTargetLocation = ExecutedAutoPassTarget;
	AIAutoPassStartBallLocation = BallToKick->GetActorLocation();

	AIAutoPassStartTime =
		GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;

	FVector NewCurrentDirection =
		ExecutedAutoPassTarget - GetActorLocation();

	NewCurrentDirection.Z = 0.0f;
	NewCurrentDirection =
		NewCurrentDirection.GetSafeNormal();

	if (!NewCurrentDirection.IsNearlyZero())
	{
		AIDribbleTurnCurrentDirection =
			NewCurrentDirection;
	}

    const uint32 PlannedSerial34310538=BallToKick->GetTargetKickLaunchSerial();
    const FVector PlannedPosition34310538=BallToKick->GetActorLocation();
	ReleaseAIBall();
    if (RollingInput34310538>0.f && (!IsValid(BallToKick) || !bAIAutoPassActive || AIAutoPassBall!=BallToKick ||
        BallToKick->GetTargetKickLaunchSerial()!=PlannedSerial34310538 ||
        FVector::DistSquared(PlannedPosition34310538,BallToKick->GetActorLocation())>1.f))
    {
        if (bLogAIInitialRollingLaunch34310538)
        {
            UE_LOG(LogTemp,Display,TEXT("[AILaunch34310538] CANCEL turn=%u why=RELEASE_CHANGED"),TurnDiag3Id);
        }
        ClearAIAutoPassState(); RequestAIMovementReevaluation(); return;
    }
	ASoccerRondoGameMode::Report(this, BallToKick, ERondoContact::Dribble, BallToKick->GetActorLocation());
    if (bTurnDiag3InImpact && TurnDiag3Id != 0)
    {
        ResultTurnDiag3(TEXT("LAUNCH_CALL"));
        UE_LOG(LogTemp, Display, TEXT("[KickDiag3] AIM id=%u d=%.1f v=%.1f"),
            TurnDiag3Id, FVector::Dist2D(BallToKick->GetActorLocation(), ExecutedAutoPassTarget),
            RollingInput34310538>0.f?RollingInput34310538:ExecutedAutoPassSpeed);
    }
    const uint32 TurnLaunchSerial31 = BallToKick->GetTargetKickLaunchSerial();
    if (RollingInput34310538>0.f)
    {
        // Recheck the exact launch after releasing possession. Never switch
        // to an unvalidated legacy kick after a failed rolling launch.
        bool bLegal34310538=false;
        if (GetWorld() && IsValid(BallToKick))
        {
            for (TActorIterator<ASoccerMatchManager> It(GetWorld()); It; ++It)
            {
                auto* M=*It;
                if (!IsValid(M) || M->GetSoccerBall()!=BallToKick) continue;
                bLegal34310538=M->GetMatchPlayState()==ESoccerMatchPlayState::Playing && M->IsMatchPeriodGameplayActive() &&
                    !M->IsHalfTimeFieldTransitionActive() && !M->IsOffsideRestartActive() && !M->IsPenaltyKickRestartActive() &&
                    !M->IsGoalLineRestartActive() && !M->IsThrowInRestartActive() && !M->IsCharacterInVisualSubstitution(this) &&
                    M->CanCharacterTouchBallNow(this) &&
                    (!IsValid(M->GetPossessingCharacter()) || M->GetPossessingCharacter()==this) &&
                    (!IsValid(M->GetLastTouchCharacter()) || M->GetLastTouchCharacter()==this);
                break;
            }
        }
        const FVector Direction34310538=IsValid(BallToKick)?(ExecutedAutoPassTarget-BallToKick->GetActorLocation()).GetSafeNormal2D():FVector::ZeroVector;
        float Left34310538=-1.f,Right34310538=-1.f;
        const bool bSent34310538=bLegal34310538 && bAIAutoPassActive && AIAutoPassBall==BallToKick && IsValid(BallToKick) &&
            BallToKick->GetTargetKickLaunchSerial()==PlannedSerial34310538 &&
            IsBallWithinAIKickPhysicalContact(BallToKick) && HasAISharedDestinationFoot34310535(BallToKick,Left34310538,Right34310538) &&
            !BallToKick->WouldDribbleTouchCrossOwnBody341(this,Direction34310538,RollingInput34310538,0.f) &&
            BallToKick->KickRollingAutoPass34310538(Direction34310538,RollingInput34310538);
        if (bLogAIInitialRollingLaunch34310538)
        {
            UE_LOG(LogTemp,Display,TEXT("[AILaunch34310538] KICK turn=%u sent=%d input=%.0f"),TurnDiag3Id,bSent34310538?1:0,RollingInput34310538);
            if (bSent34310538)
            {
                UE_LOG(LogTemp,Display,TEXT("[AILaunch34310538] VEL turn=%u b=%.0f z=%.0f"),TurnDiag3Id,
                    BallToKick->GetBallPhysicsVelocity().Size2D(),BallToKick->GetBallPhysicsVelocity().Z);
            }
        }
        if (!bSent34310538) { ClearAIAutoPassState(); RequestAIMovementReevaluation(); return; }
        if (bLogAIRollingCalibration343105381)
            BallToKick->BeginRollingCalibration343105381(this,TurnDiag3Id,TargetLocation);
    }
    else
    {
        BallToKick->KickToTarget(ExecutedAutoPassTarget,ExecutedAutoPassSpeed,MinTravelTime,MaxTravelTime);
    }
    if (bStartSharedDestination34310535 && BallToKick->GetTargetKickLaunchSerial()!=TurnLaunchSerial31)
        StartAISharedDestination34310535(BallToKick,TargetLocation,HorizontalSpeed,MinTravelTime,MaxTravelTime);
    if (bTurnDiag3InImpact && TurnDiag3Id != 0 && bUseTurnPreparation31)
        UE_LOG(LogTemp, Display, TEXT("[KickDiag31] KICK turn=%u sent=%d"), TurnDiag3Id,
            BallToKick->GetTargetKickLaunchSerial() != TurnLaunchSerial31 ? 1 : 0);
}

UAnimMontage* ASoccerAICharacter::SelectAIDribbleTurnMontageForDirection(
	const FVector& DesiredDirection,
	float CurrentSpeed,
	float& OutAngleDegrees,
	float& OutForcedLocomotionSpeed
) const
{
	OutAngleDegrees = 0.0f;
	OutForcedLocomotionSpeed = 0.0f;

	FVector CurrentDirection =
		AIDribbleTurnCurrentDirection;

	CurrentDirection.Z = 0.0f;
	CurrentDirection =
		CurrentDirection.GetSafeNormal();

	if (CurrentDirection.IsNearlyZero())
	{
		CurrentDirection =
			GetActorForwardVector();

		CurrentDirection.Z = 0.0f;
		CurrentDirection =
			CurrentDirection.GetSafeNormal();
	}

	FVector NewDirection =
		DesiredDirection;

	NewDirection.Z = 0.0f;
	NewDirection =
		NewDirection.GetSafeNormal();

	if (CurrentDirection.IsNearlyZero() || NewDirection.IsNearlyZero())
	{
		return nullptr;
	}

	const float Dot =
		FMath::Clamp(
			FVector::DotProduct(
				CurrentDirection,
				NewDirection
			),
			-1.0f,
			1.0f
		);

	OutAngleDegrees =
		FMath::RadiansToDegrees(
			FMath::Acos(Dot)
		);

	const float CrossZ =
		FVector::CrossProduct(
			CurrentDirection,
			NewDirection
		).Z;

	const bool bTurnRight =
		CrossZ > 0.0f;

	if (CurrentSpeed >= AIStrongRunDribbleTurnMinPlayerSpeed)
	{
		if (OutAngleDegrees < AIStrongRunDribbleTurnMinAngleDegrees)
		{
			return nullptr;
		}

		OutForcedLocomotionSpeed =
			AIStrongRunDribbleTurnForcedSpeed;

		const bool bHardTurn =
			OutAngleDegrees >= AIStrongRunDribbleTurnHardAngleDegrees;

		if (bHardTurn)
		{
			return bTurnRight
				? AIStrongRunDribbleTurnRightOver90Montage
				: AIStrongRunDribbleTurnLeftOver90Montage;
		}

		return bTurnRight
			? AIStrongRunDribbleTurnRight45To90Montage
			: AIStrongRunDribbleTurnLeft45To90Montage;
	}

	if (
		CurrentSpeed >= AINormalRunDribbleTurnMinPlayerSpeed &&
		CurrentSpeed < AINormalRunDribbleTurnMaxPlayerSpeed
		)
	{
		if (OutAngleDegrees < AINormalRunDribbleTurnMinAngleDegrees)
		{
			return nullptr;
		}

		OutForcedLocomotionSpeed =
			AINormalRunDribbleTurnForcedSpeed;

		const bool bHardTurn =
			OutAngleDegrees >= AINormalRunDribbleTurnHardAngleDegrees;

		if (bHardTurn)
		{
			return bTurnRight
				? AINormalRunDribbleTurnRightOver90Montage
				: AINormalRunDribbleTurnLeftOver90Montage;
		}

		return bTurnRight
			? AINormalRunDribbleTurnRight45To90Montage
			: AINormalRunDribbleTurnLeft45To90Montage;
	}

	return nullptr;
}

UAnimMontage* ASoccerAICharacter::SelectTurnCandidate31(const FVector& Target, float SelectionSpeed,
    FVector& OutDirection, float& OutAngle, float& OutForced) const
{
    OutAngle = 0.f;
    OutForced = 0.f;
    OutDirection = (Target - GetActorLocation()).GetSafeNormal2D();
    if (!bAIIsPossessingBall || !IsValid(ControlledBall) || OutDirection.IsNearlyZero()) return nullptr;
    if (bAIImmediatePassKickImpact6AO55 &&
        FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),
            (Target - ControlledBall->GetActorLocation()).GetSafeNormal2D()) >= 0.f) return nullptr;
    return SelectAIDribbleTurnMontageForDirection(OutDirection, SelectionSpeed, OutAngle, OutForced);
}

// KickDiag3.4: use exactly one native contact marker on the selected montage.
// The authored delay is expressed in seconds at PlayAnimMontage rate 1,
// including the asset's RateScale only on the new notify path. Legacy assets
// retain their original timing and playback calculations.
float ASoccerAICharacter::ResolveTurnImpactDelay34(UAnimMontage* Montage,
    bool bStrong, bool& bOutNotify, float& OutMarkerTime) const
{
    return UAnimNotify_SoccerTurnContact34::ResolveImpactDelay(
        Montage, bUseTurnContactNotify34,
        bStrong ? AIStrongRunDribbleTurnImpactDelay : AINormalRunDribbleTurnImpactDelay,
        bOutNotify, OutMarkerTime);
}

float ASoccerAICharacter::GetTurnContactWatchdogMargin34() const
{
    // Wait one recent frame before a backup timer can compete with a notify.
    // The same extra interval is reserved by the preparation predictor.
    const float RecentFrame = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.f;
    return FMath::Clamp(RecentFrame, 0.025f, 0.3334f);
}

void ASoccerAICharacter::ResetTurnContact34()
{
    bTurnContactNotifyMode34 = false;
    bTurnContactFromNotify34 = false;
    TurnContactInstanceId34 = INDEX_NONE;
    TurnContactPossession34 = 0;
    TurnContactAnim34.Reset();
    TurnContactMontage34.Reset();
}

bool ASoccerAICharacter::IsTurnContactInstanceLive34() const
{
    UAnimInstance* Anim34 = TurnContactAnim34.Get();
    UAnimMontage* Montage34 = TurnContactMontage34.Get();
    if (!GetMesh() || !IsValid(Anim34) || GetMesh()->GetAnimInstance() != Anim34 ||
        !IsValid(Montage34) || TurnContactInstanceId34 == INDEX_NONE) return false;
    FAnimMontageInstance* Instance34 = Anim34->GetActiveInstanceForMontage(Montage34);
    return Instance34 && Instance34->GetInstanceID() == TurnContactInstanceId34 &&
        Anim34->Montage_IsPlaying(Montage34);
}

const TCHAR* ASoccerAICharacter::GetTurnContactCancelReason34() const
{
    if (!bAIIsPossessingBall || !IsValid(ControlledBall) || !TurnDiagBall.IsValid() ||
        ControlledBall != TurnDiagBall.Get() || AIPossessionSequence != TurnContactPossession34)
        return TEXT("LOST_CONTROL");
    if (IsTackleActive() || IsTackleEvasionActive() || IsTackleFallReactionActive() ||
        IsAerialActionQueuedOrPlaying() || bAIKickMontageActive)
        return TEXT("ACTION");
    if (!GetWorld()) return TEXT("WORLD");
    // No MatchManager exists in training/rondo. In a match do not allow an
    // old turn to launch the protected restart ball or another carrier's ball.
    for (TActorIterator<ASoccerMatchManager> It(GetWorld()); It; ++It)
    {
        ASoccerMatchManager* TurnManager34 = *It;
        if (!IsValid(TurnManager34)) continue;
        if (TurnManager34->GetSoccerBall() != ControlledBall ||
            TurnManager34->GetMatchPlayState() != ESoccerMatchPlayState::Playing ||
            !TurnManager34->IsMatchPeriodGameplayActive() ||
            TurnManager34->IsHalfTimeFieldTransitionActive() ||
            TurnManager34->IsOffsideRestartActive() || TurnManager34->IsPenaltyKickRestartActive() ||
            TurnManager34->IsGoalLineRestartActive() || TurnManager34->IsThrowInRestartActive() ||
            !TurnManager34->CanCharacterTouchBallNow(this) ||
            (bAIProgressiveTurn34310531 && TurnManager34->IsCharacterInVisualSubstitution(this))) return TEXT("RULE");
        const ASoccerCharacterBase* Owner34 = TurnManager34->GetPossessingCharacter();
        if (IsValid(Owner34) && Owner34 != this) return TEXT("OTHER_OWNER");
        break;
    }
    return nullptr;
}

void ASoccerAICharacter::CancelTurnContactImpact34(const TCHAR* Reason)
{
    SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_CANCEL"),FString(Reason));
    const bool bLost34 = FCString::Strcmp(Reason, TEXT("LOST_CONTROL")) == 0;
    // Mark even a cancelled attempt handled: finish must never retry it.
    bAIDribbleTurnAutoPassHasImpactedBall = true;
    RestoreAIProgressiveRotation34310531();
    GetWorldTimerManager().ClearTimer(AIDribbleTurnImpactTimerHandle);
    ResultTurnDiag3(bLost34 ? TEXT("LOST_CONTROL") : TEXT("NOTIFY_CANCEL"));
    if (bLogTurnContactNotify34 && TurnDiag3Id != 0)
        UE_LOG(LogTemp, Display, TEXT("[KickDiag34] CANCEL turn=%u why=%s"), TurnDiag3Id, Reason);
    if (!bTurnDiagMissLogged && TurnDiagBall.IsValid())
    {
        TurnDiagBall->LogKickMissDiag1(this, PendingTurnIntentDiag1,
            bLost34 ? TEXT("TURN_LOST_CONTROL") : TEXT("TURN_NOTIFY_CANCEL"));
        bTurnDiagMissLogged = true;
    }
    RequestAIMovementReevaluation();
}

void ASoccerAICharacter::HandleTurnContactNotify34(USkeletalMeshComponent* NotifyMesh,
    UAnimMontage* NotifyMontage, int32 NotifyInstanceId, bool bDeferredUC1, bool bPoseReadyUC1)
{
    if (!bTurnContactNotifyMode34 || !bAIDribbleTurnAutoPassActive) return;
    const TCHAR* Drop34 = nullptr;
    if (bAIDribbleTurnAutoPassHasImpactedBall || bTurnContactFromNotify34) Drop34 = TEXT("HANDLED");
    else if (NotifyMesh != GetMesh() || NotifyMontage != TurnContactMontage34.Get()) Drop34 = TEXT("ASSET");
    else if (NotifyInstanceId == INDEX_NONE || NotifyInstanceId != TurnContactInstanceId34) Drop34 = TEXT("INSTANCE");
    else if (!(bDeferredUC1 && !bPoseReadyUC1) && !IsTurnContactInstanceLive34()) Drop34 = TEXT("NOT_PLAYING");
    if (Drop34)
    {
        SOCCER_TRACE_EVENT83(this,TurnDiag3Id,NotifyInstanceId,TEXT("AI_NOTIFY_DROP"),FString(Drop34));
        if (bLogTurnContactNotify34 && TurnDiag3Id != 0)
            UE_LOG(LogTemp, Display, TEXT("[KickDiag34] DROP turn=%u why=%s"), TurnDiag3Id, Drop34);
        return;
    }
    if (bDeferredUC1 && !bPoseReadyUC1)
    {
        if (bAIProgressiveTurn34310531) CancelAIProgressiveTurn34310531(TEXT("UC1_POSE_UNAVAILABLE"));
        else CancelTurnContactImpact34(TEXT("UC1_POSE_UNAVAILABLE"));
        return;
    }
    if (!bDeferredUC1 && UAnimNotify_SoccerTurnContact34::IsDeferredContactEnabledUC1())
    {
        if (!UAnimNotify_SoccerTurnContact34::QueueContactUC1(NotifyMesh, NotifyMontage, NotifyInstanceId))
        {
            CancelTurnContactImpact34(TEXT("UC1_QUEUE_FAILED"));
            return;
        }
        GetWorldTimerManager().ClearTimer(AIDribbleTurnImpactTimerHandle);
        SOCCER_TRACE_EVENT83(this,TurnDiag3Id,NotifyInstanceId,TEXT("UC1_QUEUE"),FString::Printf(TEXT("positionS=%.6f"),TurnContactAnim34->Montage_GetPosition(NotifyMontage)));
        return;
    }
    if (bLogTurnContactNotify34 && TurnDiag3Id != 0)
    {
        UE_LOG(LogTemp, Display, TEXT("[KickDiag34] NOTIFY turn=%u inst=%d"), TurnDiag3Id, NotifyInstanceId);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag34] FRAME turn=%u f=%llu"), TurnDiag3Id,
            static_cast<unsigned long long>(GFrameCounter));
    }
    GetWorldTimerManager().ClearTimer(AIDribbleTurnImpactTimerHandle);
    bTurnContactFromNotify34 = true;
    PerformAIDribbleTurnAutoPassImpact();
    bTurnContactFromNotify34 = false;
}

bool ASoccerAICharacter::IsTurnWindowViable31(UAnimMontage* Montage, float ForcedSpeed,
    float& OutDelay, float& OutMargin, float& OutPredictedDistance) const
{
    OutDelay = 0.f;
    OutMargin = 0.f;
    OutPredictedDistance = -1.f;
    if (!IsValid(Montage) || !IsValid(ControlledBall) || !GetWorld()) return false;
    const bool bStrong = ForcedSpeed >= AIStrongRunDribbleTurnForcedSpeed - 1.f;
    bool bNotify34 = false;
    float Marker34 = -1.f;
    const float Authored = ResolveTurnImpactDelay34(Montage, bStrong, bNotify34, Marker34);
    const float Rate = FMath::Max(1.f, BuildAIKickMontagePhysicalPlayRate(ControlledBall, Authored, false));
    const float Scale34 = bNotify34 ? Montage->RateScale : 1.f;
    OutDelay = FMath::Clamp(Authored / Rate, 0.f, Montage->GetPlayLength() / (Rate * Scale34));
    if (OutDelay <= KINDA_SMALL_NUMBER) return false;
    // The timer is serviced after physics, at frame granularity. Reserve one
    // recent frame (including the launch frame), never extend physical reach.
    const float RecentFrame = FMath::Clamp(GetWorld()->GetDeltaSeconds(), 0.f, 0.3334f);
    OutMargin = FMath::Max(FMath::Max(0.f, TurnPreparationMinFrameMargin31), RecentFrame);
    // The first check can read pre-physics positions whereas the timer
    // fires after physics. Reserve an extra frame of ball travel as well.
    if (bUseTurnPreparationContinuity32)
        OutMargin += RecentFrame * FMath::Clamp(TurnPreparationExtraPhysicsFrames32, 0.f, 2.f);
    if (bNotify34) OutMargin += GetTurnContactWatchdogMargin34();
    const FVector Relative = ControlledBall->GetActorLocation() - GetActorLocation();
    const FVector Velocity = ControlledBall->GetBallPhysicsVelocity();
    const float Reach = FMath::Max(1.f, AIPendingKickMaxPhysicalContactDistance);
    // Conservative linear extrapolation of horizontal motion. No invented
    // braking, teleports, or enlargement of the original contact predicate.
    OutPredictedDistance = (Relative + Velocity * (OutDelay + OutMargin)).Size2D();
    return IsBallWithinAIKickPhysicalContact(ControlledBall) &&
        OutPredictedDistance <= FMath::Max(1.f, Reach - FMath::Max(0.f, TurnPreparationReachMargin31));
}

bool ASoccerAICharacter::IsTurnPrepOwner31() const
{
    return bUseTurnPreparation31 && bTurnPrep31Active && bAIIsPossessingBall &&
        TurnPrep31Sequence == AIPossessionSequence && TurnPrep31Ball.IsValid() &&
        ControlledBall == TurnPrep31Ball.Get() && GetWorld() && !bAIKickMontageActive &&
        !bAIAutoPassActive && !bAIDribbleTurnAutoPassActive && !IsTackleActive() &&
        !IsTackleEvasionActive() && !IsTackleFallReactionActive() && !IsAerialActionQueuedOrPlaying();
}

void ASoccerAICharacter::LogTurnPrep31(const TCHAR* Phase, float Delay, float Margin, float Predicted) const
{
    const ASoccerBall* Ball = TurnPrep31Ball.Get();
    if (!bLogKickDiag3 || !IsValid(Ball) || !Ball->IsKickDiag1Enabled()) return;
    UE_LOG(LogTemp, Display, TEXT("[KickDiag31] %s id=%u bot=%s"), Phase, TurnPrep31Id, *GetName());
    UE_LOG(LogTemp, Display, TEXT("[KickDiag31] WINDOW id=%u hit=%.1f margin=%.1f"),
        TurnPrep31Id, Delay * 1000.f, Margin * 1000.f);
    UE_LOG(LogTemp, Display, TEXT("[KickDiag31] GEO id=%u d=%.1f pred=%.1f"),
        TurnPrep31Id, FVector::Dist2D(GetActorLocation(), Ball->GetActorLocation()), Predicted);
    UE_LOG(LogTemp, Display, TEXT("[KickDiag31] VEL id=%u p=%.0f b=%.0f"),
        TurnPrep31Id, GetVelocity().Size2D(), Ball->GetBallPhysicsVelocity().Size2D());
}

void ASoccerAICharacter::ObserveTurnPreparationOwner32(ASoccerCharacterBase* GlobalOwner)
{
    const ASoccerBall* PrepBall = TurnPrep31Ball.Get();
    if (!bTurnPrep31Active || !bLogKickDiag3 || !IsValid(PrepBall) || !PrepBall->IsKickDiag1Enabled()) return;
    if (!IsValid(GlobalOwner)) GlobalOwner = nullptr;
    const int32 State = !GlobalOwner ? 0 : (GlobalOwner == this ? 1 : 2);
    if (State == TurnPrep32LastGlobalOwnerState && GlobalOwner == TurnPrep32LastGlobalOwner.Get()) return;
    TurnPrep32LastGlobalOwnerState = State;
    TurnPrep32LastGlobalOwner = GlobalOwner;
    UE_LOG(LogTemp, Display, TEXT("[KickDiag32] OWNER id=%u global=%d local=%d seq=%d"),
        TurnPrep31Id, State, bAIIsPossessingBall ? 1 : 0, AIPossessionSequence == TurnPrep31Sequence ? 1 : 0);
    UE_LOG(LogTemp, Display, TEXT("[KickDiag32] CARRIER id=%u %s"), TurnPrep31Id, *GetNameSafe(GlobalOwner));
}

// 34310.5.2: the legacy radial gate and the shared progressive model are
// observations of DIFFERENT physical policies. The result must never authorize
// a legacy bot turn (which stops immediately and rotates with SmoothStep).
void ASoccerAICharacter::ObserveAITurnApproach3431052(const FVector& Target, UAnimMontage* LegacyMontage,
    const TCHAR* Via, int32 LegacyReady, float LegacyDelay, float LegacyMargin, float LegacyDistance)
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (!bLogAITurnApproach3431052 || !bLogKickDiag3 || !GetWorld() || !bAIIsPossessingBall ||
        !IsValid(ControlledBall) || !ControlledBall->IsKickDiag1Enabled() || !IsValid(LegacyMontage) ||
        bAIKickMontageActive || bAIAutoPassActive || bAIDribbleTurnAutoPassActive || IsTackleActive() ||
        IsTackleEvasionActive() || IsTackleFallReactionActive() || IsAerialActionQueuedOrPlaying()) return;
    const float Now=GetWorld()->GetTimeSeconds();
    if (Now>=LastAITurnApproach3431052 && Now-LastAITurnApproach3431052<.25f) return;
    // Limit the expensive observation across all bots, not just each bot.
    static uint64 LastFrame3431052=static_cast<uint64>(-1);
    static double LastGlobal3431052=-1000.0;
    const double Started=FPlatformTime::Seconds();
    if (LastFrame3431052==GFrameCounter || Started-LastGlobal3431052<.10) return;
    LastFrame3431052=GFrameCounter;
    LastGlobal3431052=Started;
    LastAITurnApproach3431052=Now;
    AITurnApproachId3431052=0;
    static uint32 NextId3431052=0;
    const uint32 Id=++NextId3431052;
    const FVector Velocity=GetVelocity();
    const FVector BallVelocity=ControlledBall->GetBallPhysicsVelocity();
    const FVector BallLocation=ControlledBall->GetActorLocation();
    const float Speed=Velocity.Size2D();
    const FVector Incoming=Velocity.GetSafeNormal2D();
    const FVector Direction=(Target-BallLocation).GetSafeNormal2D();
    UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] START id=%u via=%s p=%.0f b=%.0f"), Id, Via, Speed, BallVelocity.Size2D());
    UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] BOT id=%u %s"), Id, *GetName());
    UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] CTX id=%u seq=%u t=%.3f d=%.1f"),
        Id, static_cast<uint32>(AIPossessionSequence), Now, FVector::Dist2D(GetActorLocation(),BallLocation));
    UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] LEGACY id=%u ok=%d pred=%.1f"), Id, LegacyReady, LegacyDistance);
    UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] WINDOW id=%u hit=%.0f margin=%.0f"), Id, LegacyDelay*1000.f, LegacyMargin*1000.f);
    UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] OLD_MONT id=%u %s"), Id, *GetNameSafe(LegacyMontage));
    const auto Skip=[&](const TCHAR* Reason) { UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] SKIP id=%u why=%s"), Id, Reason); };
    if (Target.ContainsNaN() || BallLocation.ContainsNaN() || Velocity.ContainsNaN() || BallVelocity.ContainsNaN())
        { Skip(TEXT("NONFINITE")); return; }
    // Keep stationary-ball turns visible as a separate population, not as moving-ball successes.
    if (BallVelocity.Size2D()<150.f) { Skip(TEXT("BALL_SPEED")); return; }
    if (Incoming.IsNearlyZero() || Direction.IsNearlyZero()) { Skip(TEXT("DIRECTION")); return; }
    const bool bStrong=Speed>=AIStrongRunDribbleTurnMinPlayerSpeed;
    if (!bStrong && (Speed<AINormalRunDribbleTurnMinPlayerSpeed || Speed>=AINormalRunDribbleTurnMaxPlayerSpeed))
        { Skip(TEXT("SPEED")); return; }
    const float Angle=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Incoming,Direction),-1.f,1.f)));
    const bool bRight=FVector::CrossProduct(Incoming,Direction).Z>0.f;
    const float MinAngle=bStrong?AIStrongRunDribbleTurnMinAngleDegrees:AINormalRunDribbleTurnMinAngleDegrees;
    const float HardAngle=bStrong?AIStrongRunDribbleTurnHardAngleDegrees:AINormalRunDribbleTurnHardAngleDegrees;
    if (Angle<MinAngle) { Skip(TEXT("ANGLE")); return; }
    const bool bHard=Angle>=HardAngle;
    // Hypothetical selection from measured velocity, not the cached carry direction.
    UAnimMontage* ModelMontage=nullptr;
    if (bStrong)
        ModelMontage=bHard?(bRight?AIStrongRunDribbleTurnRightOver90Montage:AIStrongRunDribbleTurnLeftOver90Montage)
                          :(bRight?AIStrongRunDribbleTurnRight45To90Montage:AIStrongRunDribbleTurnLeft45To90Montage);
    else
        ModelMontage=bHard?(bRight?AINormalRunDribbleTurnRightOver90Montage:AINormalRunDribbleTurnLeftOver90Montage)
                          :(bRight?AINormalRunDribbleTurnRight45To90Montage:AINormalRunDribbleTurnLeft45To90Montage);
    if (!IsValid(ModelMontage)) { Skip(TEXT("MONTAGE")); return; }
    UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] MODEL id=%u fast=%d ang=%.0f same=%d"),
        Id,bStrong?1:0,Angle,ModelMontage==LegacyMontage?1:0);
    UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] MONT id=%u %s"), Id,*GetNameSafe(ModelMontage));
    bool bNotify=false; float Marker=-1.f;
    const float Hit=ResolveTurnImpactDelay34(ModelMontage,bStrong,bNotify,Marker);
    if (!bNotify) { Skip(TEXT("NOTIFY")); return; }
    SoccerTurnApproachPlanner343101::FInput In;
    const TCHAR* Failure=nullptr;
    if (!SoccerTurnApproachCapture343105::Capture(this,ControlledBall,ModelMontage,Marker,Hit,Direction,In,&Failure))
        { Skip(Failure?Failure:TEXT("SNAPSHOT")); return; }
    // Test the human progressive model using the bot's actual profile and family.
    // These are the 34310.4 human defaults, NOT the bot's current stop/rotation law.
    In.Turn.Brake=.18f;
    In.Turn.QuickTime=bStrong?AIStrongRunDribbleTurnQuickRotationDuration:AINormalRunDribbleTurnQuickRotationDuration;
    In.Turn.QuickDegrees=bStrong?90.f:45.f;
    In.Turn.Agility=GetPlayerProfileAgilityTurnDurationMultiplier();
    In.Turn.bStrong=bStrong;
    In.Turn.MaxRate=FMath::Clamp(1.6f,1.f,FMath::Max(1.f,AIKickMontageMaximumPhysicalPlayRate));
    In.Turn.ContactDistance=In.Move.BallRadius+10.f;
    In.Target=Target;
    In.MinSpeed=bStrong?AIStrongRunDribbleTurnMinPlayerSpeed:AINormalRunDribbleTurnMinPlayerSpeed;
    In.MaxSpeedExclusive343104=bStrong?0.f:FMath::Min(AINormalRunDribbleTurnMaxPlayerSpeed,AIStrongRunDribbleTurnMinPlayerSpeed);
    In.MinAngle=MinAngle; In.HardAngle=HardAngle;
    In.StartReach=FMath::Max(1.f,AIPendingKickMaxPhysicalContactDistance)+65.f;
    In.Reach=FMath::Max(1.f,AIPendingKickMaxPhysicalContactDistance-12.f);
    In.MinHeight=AIPendingKickMinimumPhysicalContactHeight; In.MaxHeight=AIPendingKickMaximumPhysicalContactHeight;
    In.RearTolerance=10.f; In.Lateral=65.f; In.bDirectional=true;
    TArray<FSoccerBallTrajectorySample> Samples;
    if (!SoccerTurnApproachCapture343105::CaptureTrajectory(ControlledBall,.20f+Hit+In.Turn.Frame,Samples))
        { Skip(TEXT("TRAJECTORY")); return; }
    const auto R=SoccerTurnApproachPlanner343101::Search(In,Samples);
    using EReject=SoccerTurnApproachPlanner343101::EReject;
    const auto N=[&](EReject E) { return R.Rejected[static_cast<int32>(E)]; };
    UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] RESULT id=%u n=%d now=%d prep=%d exec=%d"),
        Id,R.Tested,R.Immediate.bValid?1:0,R.PreparedNear,R.Executable.bValid?1:0);
    UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] REJ1 id=%u path=%d speed=%d fam=%d start=%d"),
        Id,N(EReject::Path),N(EReject::Speed),N(EReject::Family),N(EReject::Start));
    UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] REJ2 id=%u body=%d time=%d h=%d"),
        Id,N(EReject::Body),N(EReject::Time),N(EReject::Height));
    UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] REJ3 id=%u reach=%d dir=%d foot=%d"),
        Id,N(EReject::Reach),N(EReject::Direction),N(EReject::Foot));
    if (R.Immediate.bValid)
        UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] NOW id=%u foot=%.1f rate=%.2f"),Id,R.Immediate.WorstFoot,R.Immediate.Rate);
    const auto& Best=R.Executable.bValid?R.Executable:R.Prepared;
    if (Best.bValid)
    {
        UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] PREP id=%u ms=%.0f yaw=%.0f frac=%.2f"),
            Id,Best.Wait*1000.f,Best.Offset,Best.Fraction);
        UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] HIT id=%u p=%.0f rate=%.2f foot=%.1f side=%d"),
            Id,Best.Speed,Best.Rate,Best.WorstFoot,Best.Side);
    }
    UE_LOG(LogTemp, Display, TEXT("[AIPrep3431052] COST id=%u ms=%.2f"),Id,(FPlatformTime::Seconds()-Started)*1000.0);
    AITurnApproachId3431052=Id;
    AITurnApproachPossession3431052=AIPossessionSequence;
    AITurnApproachBall3431052=ControlledBall;
    AITurnApproachTarget3431052=Target;
#endif
}

bool ASoccerAICharacter::UseUC5PlannedAITurnContact() const
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (!bUseUC5PlannedAITurnContact || !bUseAIProgressiveTurn34310531 ||
        !bUseAIKickMontagePhysicalTiming || !bUseTurnContactNotify34 ||
        !GetWorld() || !IsValid(ControlledBall) || bTrainingDribbleTurn6AM10 ||
        (bTurnPrep31Active && bTurnPrep31Training) ||
        ASoccerRondoGameMode::Find(this) || GetPlayerRole()==ESoccerPlayerRole::Goalkeeper) return false;
    for (TActorIterator<ASoccerMatchManager> It(GetWorld()); It; ++It)
    {
        const auto* M=*It;
        if (!IsValid(M) || M->GetSoccerBall()!=ControlledBall) continue;
        return M->GetMatchPlayState()==ESoccerMatchPlayState::Playing &&
            M->IsMatchPeriodGameplayActive() && !M->IsHalfTimeFieldTransitionActive() &&
            !M->IsOffsideRestartActive() && !M->IsPenaltyKickRestartActive() &&
            !M->IsGoalLineRestartActive() && !M->IsThrowInRestartActive();
    }
#endif
    return false;
}

bool ASoccerAICharacter::HasAppliedAISharedPreparationUC52() const
{
    // A reservation can be committed immediately without moving. Only a
    // steering command issued on an earlier frame identifies the transition.
    return bAISharedTurn34310533 && AISharedMoveFrame34310533!=static_cast<uint64>(-1) &&
        AISharedMoveFrame34310533<GFrameCounter;
}

SoccerTurnFramePredictionUC55::FModel ASoccerAICharacter::MakeAIFrameModelUC55(float LaunchFrame) const
{
    using namespace SoccerTurnFramePredictionUC55;
    FModel Model;
    const UCharacterMovementComponent* MovementUC55=GetCharacterMovement();
    // Out-of-range launch: keep UC5.2. Stale history uses the current frame.
    if (!MovementUC55 || !GetWorld() || !SupportedFrame(GetWorld()->GetDeltaSeconds()) ||
        !SupportedFrame(LaunchFrame) || !MovementUC55->IsMovingOnGround()) return Model;
    const bool bFreshHistoryUC551=AIUC55HistoryFrame==GFrameCounter || AIUC55HistoryFrame==GFrameCounter-1;
    Model.FutureFrame=bFreshHistoryUC551?AIUC55FrameHistory.Estimate(LaunchFrame):LaunchFrame;
    if (bUseUC551FirstFollowPrediction && bFreshHistoryUC551 && AIUC55FrameHistory.Count>=5)
        Model.FirstFollowFrameUC551=EstimateFirstFollowUC551(Model.FutureFrame);
    Model.Friction=FMath::Max(0.f,MovementUC55->bUseSeparateBrakingFriction?
        MovementUC55->BrakingFriction:MovementUC55->GroundFriction)*FMath::Max(0.f,MovementUC55->BrakingFrictionFactor);
    Model.Deceleration=MovementUC55->GetMaxBrakingDeceleration();
    Model.SubStep=FMath::Clamp(MovementUC55->BrakingSubStepTime,1.f/75.f,1.f/20.f);
    return Model;
}

// Select by actual motion, not cached carry direction. Never force a running
// montage at walking speed; the shared planner evaluates the authored contact.
bool ASoccerAICharacter::BuildAIProgressiveInput34310533(const FVector& Target,
    float KickSpeed, float MinTime, float MaxTime,
    UAnimMontage*& Montage, FVector& Direction, float& Forced,
    SoccerTurnApproachPlanner343101::FInput& In, bool bPreparing, const TCHAR** OutFailure)
{
    Montage=nullptr; Direction=FVector::ZeroVector; Forced=0.f;
    const auto Fail=[&](const TCHAR* Reason) { if (OutFailure) *OutFailure=Reason; return false; };
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (!bUseAIProgressiveTurn34310531 || !bUseAIKickMontagePhysicalTiming || !bUseTurnContactNotify34 ||
        !GetWorld() || !bAIIsPossessingBall || !IsValid(ControlledBall) ||
        bAIKickMontageActive || bAIAutoPassActive || bAIDribbleTurnAutoPassActive || bScriptedLocomotionVelocityActive ||
        IsTackleActive() || IsTackleEvasionActive() || IsTackleFallReactionActive() || IsAerialActionQueuedOrPlaying() ||
        ASoccerRondoGameMode::Find(this) || GetPlayerRole()==ESoccerPlayerRole::Goalkeeper) return Fail(TEXT("CONTEXT"));
    auto* Move=GetCharacterMovement();
    auto* TurnAIController34310531=Cast<ASoccerAIController>(GetController());
    auto* Anim=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
    if (!Move || !Move->IsMovingOnGround() || !TurnAIController34310531 || !TurnAIController34310531->GetPathFollowingComponent() ||
        !Anim || Anim->IsAnyMontagePlaying()) return Fail(TEXT("MOVEMENT"));
    for (TActorIterator<ASoccerMatchManager> It(GetWorld()); It; ++It)
    {
        ASoccerMatchManager* M=*It;
        if (!IsValid(M)) continue;
        if (M->GetSoccerBall()!=ControlledBall || M->GetMatchPlayState()!=ESoccerMatchPlayState::Playing ||
            !M->IsMatchPeriodGameplayActive() || M->IsHalfTimeFieldTransitionActive() ||
            M->IsOffsideRestartActive() || M->IsPenaltyKickRestartActive() || M->IsGoalLineRestartActive() ||
            M->IsThrowInRestartActive() || M->IsCharacterInVisualSubstitution(this) || !M->CanCharacterTouchBallNow(this)) return Fail(TEXT("RULE"));
        const auto* TurnBallOwner34310531=M->GetPossessingCharacter();
        if (IsValid(TurnBallOwner34310531) && TurnBallOwner34310531!=this) return Fail(TEXT("OTHER_OWNER"));
        break;
    }
    const bool bUC5=UseUC5PlannedAITurnContact();
    const FVector Velocity=GetVelocity();
    const FVector BallLocation=ControlledBall->GetActorLocation();
    const FVector BallVelocity=ControlledBall->GetBallPhysicsVelocity();
    if (Target.ContainsNaN() || Velocity.ContainsNaN() || BallLocation.ContainsNaN() || BallVelocity.ContainsNaN() ||
        (!bPreparing && ((!bUC5 && BallVelocity.Size2D()<150.f) || !IsBallWithinAIKickPhysicalContact(ControlledBall))))
        return Fail(TEXT("BALL"));
    const float Speed=Velocity.Size2D();
    const FVector Incoming=Velocity.GetSafeNormal2D();
    Direction=(Target-BallLocation).GetSafeNormal2D();
    if (Incoming.IsNearlyZero() || Direction.IsNearlyZero()) return Fail(TEXT("DIRECTION"));
    const bool bStrong=Speed>=AIStrongRunDribbleTurnMinPlayerSpeed;
    if (!bStrong && (Speed<AINormalRunDribbleTurnMinPlayerSpeed || Speed>=AINormalRunDribbleTurnMaxPlayerSpeed)) return Fail(TEXT("SPEED"));
    const float Angle=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Incoming,Direction),-1.f,1.f)));
    const bool bRight=FVector::CrossProduct(Incoming,Direction).Z>0.f;
    const float MinAngle=bStrong?AIStrongRunDribbleTurnMinAngleDegrees:AINormalRunDribbleTurnMinAngleDegrees;
    const float HardAngle=bStrong?AIStrongRunDribbleTurnHardAngleDegrees:AINormalRunDribbleTurnHardAngleDegrees;
    if (Angle<MinAngle) return Fail(TEXT("ANGLE"));
    const bool bHard=Angle>=HardAngle;
    UAnimMontage* ModelMontage=bStrong
        ? (bHard?(bRight?AIStrongRunDribbleTurnRightOver90Montage:AIStrongRunDribbleTurnLeftOver90Montage)
                  :(bRight?AIStrongRunDribbleTurnRight45To90Montage:AIStrongRunDribbleTurnLeft45To90Montage))
        : (bHard?(bRight?AINormalRunDribbleTurnRightOver90Montage:AINormalRunDribbleTurnLeftOver90Montage)
                  :(bRight?AINormalRunDribbleTurnRight45To90Montage:AINormalRunDribbleTurnLeft45To90Montage));
    if (!IsValid(ModelMontage)) return Fail(TEXT("ASSET"));
    Forced=bStrong?AIStrongRunDribbleTurnForcedSpeed:AINormalRunDribbleTurnForcedSpeed;
    // Legacy start classifies by forced speed; reject ambiguous BP settings.
    if ((Forced>=AIStrongRunDribbleTurnForcedSpeed-1.f)!=bStrong) return Fail(TEXT("FORCED_FAMILY"));
    bool bNotify=false; float Marker=-1.f;
    const float Hit=ResolveTurnImpactDelay34(ModelMontage,bStrong,bNotify,Marker);
    if (!bNotify) return Fail(TEXT("MARKER"));
    const TCHAR* Failure=nullptr;
    if (!SoccerTurnApproachCapture343105::Capture(this,ControlledBall,ModelMontage,Marker,Hit,Direction,In,&Failure)) return Fail(Failure?Failure:TEXT("CAPTURE"));
    // Test the human progressive model using the bot's actual profile and family.
    // These are the 34310.4 human defaults, NOT the bot's current stop/rotation law.
    In.Turn.Brake=.18f;
    In.Turn.QuickTime=bStrong?AIStrongRunDribbleTurnQuickRotationDuration:AINormalRunDribbleTurnQuickRotationDuration;
    In.Turn.QuickDegrees=bStrong?90.f:45.f;
    In.Turn.Agility=GetPlayerProfileAgilityTurnDurationMultiplier();
    In.Turn.bStrong=bStrong;
    In.Turn.MaxRate=FMath::Clamp(1.6f,1.f,FMath::Max(1.f,AIKickMontageMaximumPhysicalPlayRate));
    In.Turn.ContactDistance=In.Move.BallRadius+10.f;
    In.Target=Target;
    if (bUC5)
    {
        if (!FMath::IsFinite(KickSpeed) || KickSpeed<=0.f || !FMath::IsFinite(MinTime) ||
            !FMath::IsFinite(MaxTime) || MinTime<=0.f || MaxTime<MinTime) return Fail(TEXT("KICK_PARAMS"));
        In.Turn.ContactDistance=FMath::Min(In.Turn.ContactDistance,
            SoccerContactGeometryUC3::ContactLimit(ControlledBall,SoccerContactGeometryUC3::DefaultFootExtra));
        // Rank using the same authored foot for the entire contact window,
        // including early native Notify samples; do not reject only the best
        // late-window candidate after ranking.
        In.bFullContactWindow343105385=true;
        if (bUseUC51FrameContactPrediction && UAnimNotify_SoccerTurnContact34::IsDeferredContactEnabledUC1())
        {
            In.bFrameContactUC51=true;
            if (bUseUC55VariableFramePrediction)
            {
                In.FrameModelUC55=MakeAIFrameModelUC55(In.Turn.Frame);
                In.bFrameContactUC55=In.FrameModelUC55.IsValid();
            }
            In.bPreparedFrameUC52=bUseUC52PreparedFramePrediction;
            In.bPreparationAppliedUC52=HasAppliedAISharedPreparationUC52();
            In.bObserveReachUC53=bLogAIReachUC53 && SoccerAIReachTraceEnabledUC53();
            In.PhysicalReachUC53=FMath::Max(1.f,AIPendingKickMaxPhysicalContactDistance);
            // Only the preparation adapter opts in. Direct searches and
            // the final immediate contact recheck use the unchanged model.
            In.bPredictivePreparationUC54=bPreparing &&
                (bAISharedTurn34310533 && AISharedPreparation34310533.IsActive()?
                    bAIUC54PreparedMode:bUseUC54PredictivePreparation);
            // Exact source geometry at each requested late pose. Cache only
            // within this capture (rate/frame/mesh are fixed) so searching
            // many preparations does not resample the same animation bones.
            // Never store the sampler or cached poses in a reservation.
            using FPoseUC51=SoccerTurnApproachPlanner343101::FContactPoseUC51;
            struct FSampleUC51
            {
                float Offset=0.f;
                bool bValid=false;
                FPoseUC51 Pose;
            };
            const auto PoseCacheUC51=MakeShared<TArray<FSampleUC51>>();
            const TWeakObjectPtr<UAnimMontage> PoseMontageUC51=ModelMontage;
            const TWeakObjectPtr<USkeletalMeshComponent> PoseMeshUC51=GetMesh();
            const float AssetRateUC51=ModelMontage->RateScale;
            In.SampleFeetUC51=[this,PoseMontageUC51,PoseMeshUC51,PoseCacheUC51,Marker,AssetRateUC51](
                float Offset,FPoseUC51& Out)
            {
                if (!FMath::IsFinite(Offset) || Offset<0.f || !PoseMontageUC51.IsValid() ||
                    !PoseMeshUC51.IsValid() || GetMesh()!=PoseMeshUC51.Get()) return false;
                for (const auto& Entry : *PoseCacheUC51)
                {
                    if (!FMath::IsNearlyEqual(Entry.Offset,Offset,1.e-5f)) continue;
                    if (Entry.bValid) Out=Entry.Pose;
                    return Entry.bValid;
                }
                FSampleUC51 Entry;
                Entry.Offset=Offset;
                Entry.bValid=SoccerTurnGeometry3421::SampleContactLocal(this,PoseMeshUC51.Get(),
                    PoseMontageUC51.Get(),Marker+Offset*AssetRateUC51,Entry.Pose.Feet);
                PoseCacheUC51->Add(Entry);
                if (Entry.bValid) Out=Entry.Pose;
                return Entry.bValid;
            };
        }
        const TWeakObjectPtr<ASoccerBall> PlannedBall=ControlledBall;
        In.ExitClearUC433=[this,PlannedBall,Target,KickSpeed,MinTime,MaxTime](
            const FVector& BallAtContact,const FVector& PlayerAtContact,const FVector& VelocityAtContact)
        {
            return PlannedBall.IsValid() && PlannedBall.Get()==ControlledBall &&
                PlannedBall->IsPredictedTargetKickExitClearUC433(this,BallAtContact,PlayerAtContact,
                    VelocityAtContact,Target,KickSpeed,MinTime,MaxTime);
        };
    }
    In.MinSpeed=bStrong?AIStrongRunDribbleTurnMinPlayerSpeed:AINormalRunDribbleTurnMinPlayerSpeed;
    In.MaxSpeedExclusive343104=bStrong?0.f:FMath::Min(AINormalRunDribbleTurnMaxPlayerSpeed,AIStrongRunDribbleTurnMinPlayerSpeed);
    In.MinAngle=MinAngle; In.HardAngle=HardAngle;
    In.StartReach=FMath::Max(1.f,AIPendingKickMaxPhysicalContactDistance)+65.f;
    In.Reach=FMath::Max(1.f,AIPendingKickMaxPhysicalContactDistance-12.f);
    In.MinHeight=AIPendingKickMinimumPhysicalContactHeight; In.MaxHeight=AIPendingKickMaximumPhysicalContactHeight;
    In.RearTolerance=10.f; In.Lateral=65.f; In.bDirectional=true;
    Montage=ModelMontage;
    if (OutFailure) *OutFailure=TEXT("OK");
    return true;
#else
    return Fail(TEXT("EDITOR_ONLY"));
#endif
}

// UC5.3: read-only audit after the real search (and after all alternative
// searches in a shared replan). The shadow result is never returned to
// the controller, reservation, selection or execution paths.
void ASoccerAICharacter::TraceAIReachUC53(const SoccerTurnApproachPlanner343101::FInput& In,
    const TArray<FSoccerBallTrajectorySample>& Samples, const SoccerTurnApproachPlanner343101::FResult& Result,
    const UAnimMontage* Montage, const TCHAR* Route,
    const SoccerTurnApproachPlanner343101::FReachAuditUC53* Alternative)
{
    if (!In.bObserveReachUC53 || !In.bFrameContactUC51 || !IsValid(ControlledBall)) return;
    namespace Prep=SoccerTurnApproachPlanner343101;
    const float BallSpeed=ControlledBall->GetBallPhysicsVelocity().Size2D();
    const float BallDistance=FVector::Dist2D(In.Move.Origin,ControlledBall->GetActorLocation());
    const bool bLiveReach=IsBallWithinAIKickPhysicalContact(ControlledBall);
    const auto Count=[&](Prep::EReject Reason) { return Result.ImmediateRejected[static_cast<int32>(Reason)]; };
    SOCCER_TRACE_EVENT83(this,0,-1,TEXT("AI_UC53_CONTEXT"),
        FString::Printf(TEXT("route=%s montage=%s strong=%d angle=%.2f speed=%.2f ballSpeed=%.2f ballDist=%.2f frameS=%.6f planReach=%.2f liveReach=%.2f live=%d immediate=%d executable=%d testedTotal=%d possession=%u revision=%d path=%d speedReject=%d family=%d start=%d body=%d time=%d height=%d reach=%d direction=%d foot=%d pose=%d selfPath=%d"),
            Route,*GetNameSafe(Montage),In.Turn.bStrong?1:0,In.ReferenceAngle,In.Move.Velocity.Size2D(),
            BallSpeed,BallDistance,In.Turn.Frame,In.Reach,In.PhysicalReachUC53,bLiveReach?1:0,
            Result.Immediate.bValid?1:0,Result.Executable.bValid?1:0,Result.Tested,AIPossessionSequence,
            ControlledBall->GetTrajectoryRevision(),Count(Prep::EReject::Path),Count(Prep::EReject::Speed),
            Count(Prep::EReject::Family),Count(Prep::EReject::Start),Count(Prep::EReject::Body),
            Count(Prep::EReject::Time),Count(Prep::EReject::Height),Count(Prep::EReject::Reach),
            Count(Prep::EReject::Direction),Count(Prep::EReject::Foot),Count(Prep::EReject::PoseUC51),
            Count(Prep::EReject::SelfPathUC433)));
    const auto LogAudit=[&](const TCHAR* Kind,const Prep::FReachAuditUC53& Audit)
    {
        if (Audit.Total<=0) return;
        const auto& B=Audit.Best;
        SOCCER_TRACE_EVENT83(this,0,-1,TEXT("AI_UC53_REACH"),
            FString::Printf(TEXT("route=%s kind=%s total=%d complete=%d withinPhysical=%d beyondPhysical=%d incomplete=%d firstEarly=%d firstMarker=%d firstLate=%d bestWorst=%.3f early=%.3f marker=%.3f late=%.3f rate=%.3f waitS=%.3f start=%.3f speed=%.3f worstTimeS=%.3f ballAlong=%.3f playerAlong=%.3f relativeAlong=%.3f possession=%u"),
                Route,Kind,Audit.Total,Audit.Complete,Audit.WithinPhysical,Audit.BeyondPhysical,Audit.Total-Audit.Complete,
                Audit.FirstEarly,Audit.FirstMarker,Audit.FirstLate,B.Worst,B.Early,B.Marker,B.Late,B.Rate,B.Wait,B.Start,
                B.Speed,B.WorstTime,B.BallAlong,B.PlayerAlong,B.RelativeAlong,AIPossessionSequence));
    };
    LogAudit(TEXT("NOW"),Result.ImmediateReachUC53);
    LogAudit(TEXT("PREP"),Result.PreparedReachUC53);
    if (Alternative) LogAudit(TEXT("ALT"),*Alternative);

    // A bounded counterfactual: only immediate plans that could not start,
    // with real live reach and at least one full window inside the physical
    // radius. Reuse the exact foot, pose, yaw, rate, direction and exit rules.
    // Keep the original lateral bound even if a Blueprint changes it.
    if (Result.Immediate.bValid || !bLiveReach || Result.ImmediateReachUC53.WithinPhysical<=0 ||
        In.PhysicalReachUC53<=In.Reach) return;
    const double Started=FPlatformTime::Seconds();
    Prep::FInput Shadow=In;
    Shadow.bObserveReachUC53=false;
    Shadow.Lateral=FMath::Min(In.Lateral,In.Reach);
    Shadow.Reach=In.PhysicalReachUC53;
    const FVector Incoming=In.Move.Velocity.GetSafeNormal2D();
    const auto Hypothetical=Prep::Search(Shadow,Samples,&Incoming,1.f,0.f);
    SOCCER_TRACE_EVENT83(this,0,-1,TEXT("AI_UC53_SHADOW"),
        FString::Printf(TEXT("route=%s ready=%d tested=%d near=%d bestReach=%.3f foot=%.3f rate=%.3f reachReject=%d directionReject=%d footReject=%d poseReject=%d pathReject=%d heightReject=%d selfPath=%d costMs=%.3f possession=%u"),
            Route,Hypothetical.Immediate.bValid?1:0,Hypothetical.Tested,Hypothetical.Near,
            Hypothetical.Immediate.WorstReach,Hypothetical.Immediate.WorstFoot,Hypothetical.Immediate.Rate,
            Hypothetical.ImmediateRejected[static_cast<int32>(Prep::EReject::Reach)],
            Hypothetical.ImmediateRejected[static_cast<int32>(Prep::EReject::Direction)],
            Hypothetical.ImmediateRejected[static_cast<int32>(Prep::EReject::Foot)],
            Hypothetical.ImmediateRejected[static_cast<int32>(Prep::EReject::PoseUC51)],
            Hypothetical.ImmediateRejected[static_cast<int32>(Prep::EReject::Path)],
            Hypothetical.ImmediateRejected[static_cast<int32>(Prep::EReject::Height)],
            Hypothetical.ImmediateRejected[static_cast<int32>(Prep::EReject::SelfPathUC433)],
            (FPlatformTime::Seconds()-Started)*1000.0,AIPossessionSequence));
}

void ASoccerAICharacter::TraceAILiveReachUC53(bool bWithinReach)
{
    if (!bAIUC53ObservedLaunch || !bAIProgressiveTurn34310531 || !GetWorld() || !IsValid(ControlledBall)) return;
    const FVector BallPosition=ControlledBall->GetActorLocation();
    const UCapsuleComponent* Capsule=GetCapsuleComponent();
    const float Ground=GetActorLocation().Z-(Capsule?Capsule->GetScaledCapsuleHalfHeight():0.f);
    const float Elapsed=FMath::Max(0.f,GetWorld()->GetTimeSeconds()-AIProgressiveStart34310531);
    const FVector Prediction=AIProgressiveOrigin34310531+AIProgressiveIncoming34310531*
        SoccerTurnPhysics341::FrameBrakeDistanceUC52(AIProgressiveSpeed34310531,Elapsed+AIUC51LaunchFrame,
            AIProgressiveBrake34310531,bAIProgressiveStrong34310531,AIUC51LaunchFrame,bAIUC52CorrectionActive);
    SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_UC53_LIVE_REACH"),
        FString::Printf(TEXT("accepted=%d distance=%.3f limit=%.3f height=%.3f minHeight=%.3f maxHeight=%.3f revisionArm=%d revisionNow=%d serialArm=%u serialNow=%u ballSpeed=%.3f playerError=%.3f prepared=%d elapsedS=%.6f"),
            bWithinReach?1:0,FVector::Dist2D(GetActorLocation(),BallPosition),FMath::Max(1.f,AIPendingKickMaxPhysicalContactDistance),
            BallPosition.Z-Ground,AIPendingKickMinimumPhysicalContactHeight,AIPendingKickMaximumPhysicalContactHeight,
            AIUC53LaunchRevision,ControlledBall->GetTrajectoryRevision(),AIUC53LaunchSerial,ControlledBall->GetTargetKickLaunchSerial(),
            ControlledBall->GetBallPhysicsVelocity().Size2D(),FVector::Dist2D(Prediction,GetActorLocation()),
            bAIUC52PreparedLaunch?1:0,Elapsed));
}

bool ASoccerAICharacter::ValidateAIProgressiveEarly34310533(
    const SoccerTurnApproachPlanner343101::FInput& In,
    const TArray<FSoccerBallTrajectorySample>& Samples,
    const SoccerTurnApproachPlanner343101::FCandidate& Candidate, float& Foot)
{
    Foot=-1.f;
    if (!SoccerAutoPassPreparation34310532::IsReady(Candidate,In.Turn.ContactDistance)) return false;
    if (In.bFullContactWindow343105385)
    {
        // UC5 has already tested early/nominal/late on the selected foot.
        Foot=Candidate.WorstFoot;
        return Candidate.Side>=0 && Candidate.Side<=1;
    }
    // AI montage playback can advance in the launch frame. Prior logs show
    // native notifies up to one frame BEFORE the nominal world-clock delay.
    // Reserve that early interval as well as the planner's late interval.
    SoccerTurnPlanner3422::FCandidate C;
    C.Rate=Candidate.Rate; C.Hit=In.Turn.AuthoredHit/C.Rate; C.Wait=0.f;
    C.BrakeTime=SoccerTurnPhysics341::BrakeDuration(In.Turn.Brake,C.Hit);
    const int32 Side=Candidate.Side;
    if (Side<0 || Side>1) return false;
    float Worst=Candidate.WorstFoot;
    const FVector Right=FVector::CrossProduct(FVector::UpVector,In.Turn.Direction).GetSafeNormal();
    for (int32 I=1; I<=2; ++I)
    {
        const float T=FMath::Max(0.f,C.Hit-In.Turn.Frame*.5f*I);
        FVector Ball;
        if (!SoccerTurnApproachPlanner343101::SampleGround(Samples,T,Ball)) return false;
        const FVector Position=SoccerTurnPlanner3422::PredictPlayer(In.Turn,C,T);
        const FVector Rel=Ball-Position;
        const float Height=Ball.Z-(In.Move.Origin.Z-In.Move.HalfHeight);
        if (Height<In.MinHeight || Height>In.MaxHeight || Rel.Size2D()>In.Reach ||
            FVector::DotProduct(Rel,In.Turn.Direction)<-In.RearTolerance ||
            FMath::Abs(FVector::DotProduct(Rel,Right))>FMath::Min(In.Reach,In.Lateral)) return false;
        const FTransform Pose(FRotator(0.f,SoccerTurnPlanner3422::PredictYaw(In.Turn,C,T),0.f),Position,In.Turn.Actor.GetScale3D());
        const float D=SoccerTurnPlanner3422::SegmentDistance(Ball,Pose.TransformPosition(In.Turn.Feet[2*Side]),Pose.TransformPosition(In.Turn.Feet[2*Side+1]));
        if (!FMath::IsFinite(D) || D>In.Turn.ContactDistance-2.f)
        {
            if (bLogAIProgressiveTurn34310531)
                UE_LOG(LogTemp, Display, TEXT("[AIPhysics34310531] SKIP why=EARLY_WINDOW foot=%.1f"),D);
            return false;
        }
        Worst=FMath::Max(Worst,D);
    }
    Foot=Worst;
    return true;
}

bool ASoccerAICharacter::FindImmediateProgressiveTurn34310531(const FVector& Target,
    float KickSpeed, float MinTime, float MaxTime,
    UAnimMontage*& Montage, FVector& Direction, float& Forced, float& Rate, float& Foot)
{
    Rate=0.f; Foot=-1.f;
    SoccerTurnApproachPlanner343101::FInput In;
    if (!BuildAIProgressiveInput34310533(Target,KickSpeed,MinTime,MaxTime,Montage,Direction,Forced,In,bAISharedTurn34310533) ||
        !IsBallWithinAIKickPhysicalContact(ControlledBall)) return false;
    TArray<FSoccerBallTrajectorySample> Samples;
    if (!SoccerTurnApproachCapture343105::CaptureTrajectory(ControlledBall,In.Turn.AuthoredHit+In.Turn.Frame,Samples)) return false;
    const FVector Incoming=In.Move.Velocity.GetSafeNormal2D();
    const auto R=SoccerTurnApproachPlanner343101::Search(In,Samples,&Incoming,1.f,0.f);
    const bool bReady=ValidateAIProgressiveEarly34310533(In,Samples,R.Immediate,Foot);
    TraceAIReachUC53(In,Samples,R,Montage,bAISharedTurn34310533?TEXT("PREP_RECHECK"):TEXT("DIRECT"));
    if (In.bFrameContactUC51)
    {
        using EReject=SoccerTurnApproachPlanner343101::EReject;
        SOCCER_TRACE_EVENT83(this,0,-1,TEXT("AI_UC51_PLAN"),
            FString::Printf(TEXT("ready=%d frameS=%.6f tested=%d near=%d footReject=%d poseReject=%d reachReject=%d directionReject=%d selfPath=%d bestMiss=%.3f worstFoot=%.3f rate=%.3f possession=%u prepApplied=%d uc52=%d"),
                bReady?1:0,In.Turn.Frame,R.Tested,R.Near,R.Rejected[static_cast<int32>(EReject::Foot)],
                R.Rejected[static_cast<int32>(EReject::PoseUC51)],R.Rejected[static_cast<int32>(EReject::Reach)],
                R.Rejected[static_cast<int32>(EReject::Direction)],R.Rejected[static_cast<int32>(EReject::SelfPathUC433)],
                R.BestMiss,R.Immediate.WorstFoot,bReady?R.Immediate.Rate:0.f,AIPossessionSequence,
                In.bPreparationAppliedUC52?1:0,In.bPreparedFrameUC52?1:0));
    }
    if (In.bFullContactWindow343105385)
    {
        using EReject=SoccerTurnApproachPlanner343101::EReject;
        SOCCER_TRACE_EVENT83(this,0,-1,TEXT("AI_UC5_PLAN"),
            FString::Printf(TEXT("route=%s ready=%d tested=%d exits=%d selfPath=%d footReject=%d foot=%.3f rate=%.3f montage=%s possession=%u"),
                bAISharedTurn34310533?TEXT("PREP_RECHECK"):TEXT("DIRECT"),bReady?1:0,R.Tested,
                R.ExitCandidatesUC433,R.Rejected[static_cast<int32>(EReject::SelfPathUC433)],
                R.Rejected[static_cast<int32>(EReject::Foot)],R.Immediate.WorstFoot,
                bReady?R.Immediate.Rate:0.f,*GetNameSafe(Montage),AIPossessionSequence));
    }
    if (!bReady) return false;
    Rate=R.Immediate.Rate;
    return true;
}

void ASoccerAICharacter::RestoreAIProgressiveRotation34310531()
{
    SoccerTurnMovement34310534::RestoreRotation(*this,bAIProgressiveRotationOwned34310531,
        bAIProgressiveOldOrient34310531,bAIProgressiveOldDesired34310531,bAIProgressiveOldControllerYaw34310531);
}

void ASoccerAICharacter::ResetAIProgressiveTurn34310531()
{
    if (UAnimInstance* ResumeAnim34310534 = TurnContactAnim34.Get())
        ResumeAnim34310534->OnMontageBlendingOut.RemoveDynamic(this, &ASoccerAICharacter::OnAIResumeBlendOut34310534);
    bAIProgressiveResume34310534=false;
    bAIResumeInterrupted34310534=false;
    AIResumeDuration34310534=AIResumeHit34310534=AIResumeSpeed34310534=0.f;
    AIResumeRetention34310534=1.f;
    AIResumeLaunchSerial34310534=0;
    RestoreAIProgressiveRotation34310531();
    bAIProgressiveTurn34310531=false;
    bAIProgressiveReady34310531=false;
    bAIUC51Active=false;
    AIUC51LaunchFrame=0.f;
    bAIUC52PreparedLaunch=false;
    bAIUC52CorrectionActive=false;
    bAIUC55Active=false;
    AIUC55LaunchModel=SoccerTurnFramePredictionUC55::FModel();
    bAIUC55ReplayValid=false;
    AIUC55ReplayFrame=0;
    AIUC55ReplayCount=0;
    AIUC55ReplayElapsed=AIUC55ReplayTravel=0.f;
    AIUC551Progress=SoccerTurnFramePredictionUC55::FProgressUC551();
    AIUC551FirstObservedFrame=-1.f;
    AIUC551BlockingHits=AIUC551CapsuleHits=0;
    bAIUC551ContactReported=false;
    bAIUC53ObservedLaunch=false;
    AIUC53LaunchRevision=-1;
    AIUC53LaunchSerial=0;
}

void ASoccerAICharacter::CancelAIProgressiveTurn34310531(const TCHAR* Reason)
{
    if (!bAIProgressiveTurn34310531) return;
    if (!bAIDribbleTurnAutoPassHasImpactedBall) TraceAIProgressEndUC551(Reason);
    if (bLogAIProgressiveTurn34310531)
        UE_LOG(LogTemp, Display, TEXT("[AIPhysics34310531] CANCEL turn=%u why=%s"),TurnDiag3Id,Reason);
    UAnimMontage* Montage=TurnContactMontage34.Get();
    const bool bWasResuming34310534=bAIProgressiveResume34310534;
    if (bWasResuming34310534 && bLogAISharedTurnResume34310534)
    {
        UE_LOG(LogTemp,Display,TEXT("[AIResume34310534] CANCEL turn=%u why=%s"),TurnDiag3Id,Reason);
    }
    if (bWasResuming34310534 && bAISharedDestination34310535 && bLogAISharedDestination34310535)
    {
        UE_LOG(LogTemp,Display,TEXT("[AIReceive34310537] RESUME_LOST id=%u why=%s"),AISharedDestinationId34310535,Reason);
    }
    if (!bAIDribbleTurnAutoPassHasImpactedBall) CancelTurnContactImpact34(Reason);
    // Suppress normal resume END on an interrupted action. Reset still unbinds.
    bAIProgressiveResume34310534=false;
    FinishAIDribbleTurnAutoPassAnimation();
    if (bWasResuming34310534) ClearAIAutoPassState();
    if (IsValid(Montage) && GetMesh() && GetMesh()->GetAnimInstance() &&
        GetMesh()->GetAnimInstance()->Montage_IsPlaying(Montage))
        GetMesh()->GetAnimInstance()->Montage_Stop(.08f,Montage);
}

void ASoccerAICharacter::OnAIResumeBlendOut34310534(UAnimMontage* Montage, bool bInterrupted)
{
    // Natural blend-out is expected before the finish timer; an interruption
    // must not drive the character through a different action.
    if (bAIProgressiveResume34310534 && bInterrupted && Montage==TurnContactMontage34.Get())
        bAIResumeInterrupted34310534=true;
}

void ASoccerAICharacter::ArmAIProgressiveResume34310534(ASoccerBall* Ball, uint32 PreviousSerial)
{
    if (!bUseAISharedTurnResume34310534 || !bAIProgressiveTurn34310531 ||
        !bAIDribbleTurnAutoPassActive || !bAIDribbleTurnAutoPassHasImpactedBall ||
        !GetWorld() || !IsValid(Ball) || !bAIAutoPassActive || AIAutoPassBall!=Ball ||
        !GetCharacterMovement()) return;
    if (Ball->GetTargetKickLaunchSerial()==PreviousSerial)
    {
        if (bLogAISharedTurnResume34310534)
            UE_LOG(LogTemp,Display,TEXT("[AIResume34310534] SKIP turn=%u why=NO_LAUNCH"),TurnDiag3Id);
        ClearAIAutoPassState();
        return;
    }
    // This stage is limited to match play; training/rondo retain their adapter.
    bool bMatch=false;
    for (TActorIterator<ASoccerMatchManager> It(GetWorld()); It; ++It)
        if (IsValid(*It) && (*It)->GetSoccerBall()==Ball) { bMatch=true; break; }
    if (!bMatch || bTrainingDribbleTurn6AM10 || ASoccerRondoGameMode::Find(this)) return;
    UAnimInstance* ResumeAnim34310534=TurnContactAnim34.Get();
    if (!IsValid(ResumeAnim34310534) || !IsTurnContactInstanceLive34()) return;
    const float Hit=FMath::Max(0.f,GetWorld()->GetTimeSeconds()-AIProgressiveStart34310531);
    if (AIResumeDuration34310534-Hit<=.01f) return;
    SetAIChasingBall(true);
    RequestAIMovementMode(bAIProgressiveStrong34310531?ESoccerAIMovementMode::FastRun:ESoccerAIMovementMode::Run,
        ESoccerAIMovementReason::ChaseOwnAutoPass,true);
    // Same base speed * balance retention as the human, respecting the bot's
    // actual energy-limited movement cap and avoiding a speed override.
    const float FamilySpeed=bAIProgressiveStrong34310531?FastRunSpeed:RunSpeed;
    AIResumeSpeed34310534=FMath::Max(0.f,FMath::Min(FamilySpeed,GetCharacterMovement()->MaxWalkSpeed)*AIResumeRetention34310534);
    AIResumeHit34310534=Hit;
    AIResumeLaunchSerial34310534=Ball->GetTargetKickLaunchSerial();
    bAIProgressiveResume34310534=true;
    bAIResumeInterrupted34310534=false;
    AIProgressiveLastStep34310531=-1000.f;
    ResumeAnim34310534->OnMontageBlendingOut.AddUniqueDynamic(this,&ASoccerAICharacter::OnAIResumeBlendOut34310534);
    if (bLogAISharedTurnResume34310534)
    {
        UE_LOG(LogTemp,Display,TEXT("[AIResume34310534] START turn=%u fast=%d hit=%.0f"),TurnDiag3Id,bAIProgressiveStrong34310531?1:0,Hit*1000.f);
        UE_LOG(LogTemp,Display,TEXT("[AIResume34310534] PLAN turn=%u ms=%.0f v=%.0f"),TurnDiag3Id,(AIResumeDuration34310534-Hit)*1000.f,AIResumeSpeed34310534);
    }
    ValidateAIProgressiveResume34310534();
}

void ASoccerAICharacter::ValidateAIProgressiveResume34310534(bool bDebugIsolation)
{
    if (!bAIProgressiveResume34310534) return;
    const TCHAR* Reason=nullptr;
    auto* Move=GetCharacterMovement();
    auto* ResumeController34310534=Cast<ASoccerAIController>(GetController());
    auto* Path=ResumeController34310534?ResumeController34310534->GetPathFollowingComponent():nullptr;
    if (!bUseAISharedTurnResume34310534 || !bAIDribbleTurnAutoPassActive || !bAIAutoPassActive ||
        !IsValid(AIAutoPassBall) || AIAutoPassBall!=TurnDiagBall.Get() ||
        AIPossessionSequence!=TurnContactPossession34)
        Reason=TEXT("FOLLOW");
    else if (AIAutoPassBall->GetTargetKickLaunchSerial()!=AIResumeLaunchSerial34310534) Reason=TEXT("OTHER_SERIAL");
    else if (!GetWorld() || !Move || !Move->IsMovingOnGround() || bDebugIsolation ||
        IsTackleActive() || IsTackleEvasionActive() || IsTackleFallReactionActive() ||
        IsAerialActionQueuedOrPlaying() || bAIKickMontageActive || bScriptedLocomotionVelocityActive)
        Reason=TEXT("ACTION");
    else if (bAIResumeInterrupted34310534 || !GetMesh() || !TurnContactAnim34.IsValid() ||
        GetMesh()->GetAnimInstance()!=TurnContactAnim34.Get() ||
        (IsValid(TurnContactAnim34.Get()->GetCurrentActiveMontage()) &&
            TurnContactAnim34.Get()->GetCurrentActiveMontage()!=TurnContactMontage34.Get())) Reason=TEXT("MONTAGE");
    else if (!Path || Path->GetStatus()!=EPathFollowingStatus::Idle) Reason=TEXT("NAVIGATION");
    else
    {
        bool bMatch=false;
        for (TActorIterator<ASoccerMatchManager> It(GetWorld()); It; ++It)
        {
            ASoccerMatchManager* M=*It;
            if (!IsValid(M) || M->GetSoccerBall()!=AIAutoPassBall) continue;
            bMatch=true;
            if (M->GetMatchPlayState()!=ESoccerMatchPlayState::Playing || !M->IsMatchPeriodGameplayActive() ||
                M->IsHalfTimeFieldTransitionActive() || M->IsOffsideRestartActive() || M->IsPenaltyKickRestartActive() ||
                M->IsGoalLineRestartActive() || M->IsThrowInRestartActive() || M->IsCharacterInVisualSubstitution(this) ||
                !M->CanCharacterTouchBallNow(this)) Reason=TEXT("RULE");
            else if (IsValid(M->GetPossessingCharacter()) && M->GetPossessingCharacter()!=this) Reason=TEXT("OTHER_OWNER");
            else if (IsValid(M->GetLastTouchCharacter()) && M->GetLastTouchCharacter()!=this) Reason=TEXT("OTHER_LAST_TOUCH");
            break;
        }
        if (!bMatch) Reason=TEXT("MATCH");
    }
    if (Reason) CancelAIProgressiveTurn34310531(Reason);
}

void ASoccerAICharacter::ObserveAIFrameUC55(float Elapsed)
{
    if (!bAIUC55ReplayValid || GFrameCounter==AIUC55ReplayFrame) return;
    const float Interval=Elapsed-AIUC55ReplayElapsed;
    if (GFrameCounter!=AIUC55ReplayFrame+1 || !GetWorld() ||
        !SoccerTurnFramePredictionUC55::SupportedFrame(Interval) ||
        FMath::Abs(Interval-GetWorld()->GetDeltaSeconds())>.0005f)
    {
        bAIUC55ReplayValid=false;
        return;
    }
    AIUC55ReplayTravel+=SoccerTurnFramePredictionUC55::IntervalSpeed(AIProgressiveSpeed34310531,
        AIUC55ReplayElapsed,AIProgressiveBrake34310531,bAIProgressiveStrong34310531,
        Interval,AIUC55LaunchModel)*Interval;
    AIUC55ReplayElapsed=Elapsed;
    AIUC55ReplayFrame=GFrameCounter;
    ++AIUC55ReplayCount;
    const bool bFirstFollowUC551=AIUC55ReplayCount==2;
    if (bFirstFollowUC551) AIUC551FirstObservedFrame=Interval;
    const FVector ActualDeltaUC551=GetActorLocation()-AIProgressiveOrigin34310531;
    const float ActualAlongUC551=FVector::DotProduct(ActualDeltaUC551,AIProgressiveIncoming34310531);
    const auto StepUC551=AIUC551Progress.Observe(AIUC55ReplayTravel,ActualAlongUC551);
    if (bFirstFollowUC551 || (StepUC551.bLimited && AIUC551Progress.Limited<=4))
    {
        const float LateralUC551=(ActualDeltaUC551-AIProgressiveIncoming34310531*ActualAlongUC551).Size2D();
        SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_UC551_PROGRESS"),
            FString::Printf(TEXT("frameS=%.6f elapsedS=%.6f prefix=%d expectedStepCm=%.3f actualStepCm=%.3f expectedTotalCm=%.3f actualAlongCm=%.3f lateralCm=%.3f deficitCm=%.3f limited=%d streak=%d hits=%d capsuleHits=%d"),
                Interval,Elapsed,bFirstFollowUC551?1:0,StepUC551.Expected,StepUC551.Actual,AIUC55ReplayTravel,
                ActualAlongUC551,LateralUC551,StepUC551.CumulativeDeficit,StepUC551.bLimited?1:0,AIUC551Progress.Consecutive,
                AIUC551BlockingHits,AIUC551CapsuleHits));
    }
}

void ASoccerAICharacter::TraceAIProgressEndUC551(const TCHAR* Reason)
{
    if (!bAIUC55Active || bAIUC551ContactReported || !bLogAIReachUC53 ||
        !SoccerAIReachTraceEnabledUC53()) return;
    // Do not extrapolate a missing/interrupted movement interval at cancellation.
    SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_UC551_END"),
        FString::Printf(TEXT("why=%s replayValid=%d samples=%d limited=%d maxStreak=%d maxDeficitCm=%.3f suspect=%d hits=%d capsuleHits=%d firstObservedS=%.6f"),
            Reason,bAIUC55ReplayValid?1:0,AIUC551Progress.Samples,AIUC551Progress.Limited,AIUC551Progress.MaxConsecutive,
            AIUC551Progress.MaxCumulativeDeficit,AIUC551Progress.IsSuspect()?1:0,AIUC551BlockingHits,AIUC551CapsuleHits,AIUC551FirstObservedFrame));
    bAIUC551ContactReported=true;
}

void ASoccerAICharacter::UpdateAIProgressiveMovement34310531()
{
    if (!OwnsAIProgressiveTurnMovement34310531() || !GetWorld() || !GetCharacterMovement()) return;
    const float Now=GetWorld()->GetTimeSeconds();
    const float E=FMath::Max(0.f,Now-AIProgressiveStart34310531);
    if (!bAIDribbleTurnAutoPassHasImpactedBall) ObserveAIFrameUC55(E);
    const float Before=GetVelocity().Size2D();
    const float Resume=FMath::Min(AIResumeSpeed34310534,FMath::Max(0.f,GetCharacterMovement()->MaxWalkSpeed));
    const float Speed=SoccerTurnMovement34310534::Apply(*this,bAIProgressiveStrong34310531,bAIProgressiveResume34310534,
        AIProgressiveSpeed34310531,Resume,E,AIProgressiveBrake34310531,AIResumeDuration34310534,AIResumeHit34310534,
        AIProgressiveIncoming34310531,ActiveAIDribbleTurnDirection);
    if (Now-AIProgressiveLastStep34310531>=.06f)
    {
        AIProgressiveLastStep34310531=Now;
        if (bAIProgressiveResume34310534 && bLogAISharedTurnResume34310534)
        {
            UE_LOG(LogTemp, Display, TEXT("[AIResume34310534] STEP turn=%u ms=%.0f p=%.0f want=%.0f"),TurnDiag3Id,(E-AIResumeHit34310534)*1000.f,Before,Speed);
        }
        else if (!bAIProgressiveResume34310534 && bLogAIProgressiveTurn34310531)
        {
            UE_LOG(LogTemp, Display, TEXT("[AIPhysics34310531] STEP turn=%u ms=%.0f p=%.0f want=%.0f"),TurnDiag3Id,E*1000.f,Before,Speed);
        }
    }
}

void ASoccerAICharacter::TraceAIPositionUC55(bool bReachAccepted)
{
    if (!bAIUC55Active || !bLogAIReachUC53 || !SoccerAIReachTraceEnabledUC53() || !GetWorld()) return;
    const float E=FMath::Max(0.f,GetWorld()->GetTimeSeconds()-AIProgressiveStart34310531);
    const FVector PredictedUC52=AIProgressiveOrigin34310531+AIProgressiveIncoming34310531*
        SoccerTurnPhysics341::FrameBrakeDistanceUC52(AIProgressiveSpeed34310531,E+AIUC51LaunchFrame,
            AIProgressiveBrake34310531,bAIProgressiveStrong34310531,AIUC51LaunchFrame,bAIUC52CorrectionActive);
    const FVector Predicted=AIProgressiveOrigin34310531+AIProgressiveIncoming34310531*
        SoccerTurnFramePredictionUC55::Distance(AIProgressiveSpeed34310531,E+AIUC51LaunchFrame,
            AIProgressiveBrake34310531,bAIProgressiveStrong34310531,AIUC51LaunchFrame,
            AIUC55LaunchModel,bAIUC52CorrectionActive);
    ObserveAIFrameUC55(E);
    const bool bReplayComplete=bAIUC55ReplayValid && AIUC55ReplayFrame==GFrameCounter &&
        FMath::Abs(AIUC55ReplayElapsed-E)<=.0005f;
    const FVector Replay=AIProgressiveOrigin34310531+AIProgressiveIncoming34310531*AIUC55ReplayTravel;
    SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_UC55_MOVE"),
        FString::Printf(TEXT("prepared=%d reachAccepted=%d notify=%d elapsedS=%.6f launchFrameS=%.6f futureFrameS=%.6f uc52Error=%.6f uc55Error=%.6f replayValid=%d replayFrames=%d replayError=%.6f predicted=%s actual=%s"),
            bAIUC52CorrectionActive?1:0,bReachAccepted?1:0,bTurnContactFromNotify34?1:0,E,AIUC51LaunchFrame,AIUC55LaunchModel.FutureFrame,
            FVector::Dist2D(PredictedUC52,GetActorLocation()),FVector::Dist2D(Predicted,GetActorLocation()),
            bReplayComplete?1:0,AIUC55ReplayCount,bReplayComplete?FVector::Dist2D(Replay,GetActorLocation()):-1.f,
            *Predicted.ToString(),*GetActorLocation().ToString()));
    const FVector PredictedUC551=AIProgressiveOrigin34310531+AIProgressiveIncoming34310531*
        SoccerTurnFramePredictionUC55::DistanceUC551(AIProgressiveSpeed34310531,E+AIUC51LaunchFrame,
            AIProgressiveBrake34310531,bAIProgressiveStrong34310531,AIUC51LaunchFrame,
            AIUC55LaunchModel,bAIUC52CorrectionActive);
    SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_UC551_MOVE"),
        FString::Printf(TEXT("active=%d prepared=%d reachAccepted=%d notify=%d elapsedS=%.6f firstForecastS=%.6f firstObservedS=%.6f futureFrameS=%.6f uc55Error=%.6f uc551Error=%.6f replayValid=%d replayError=%.6f samples=%d limited=%d maxStreak=%d maxDeficitCm=%.3f suspect=%d hits=%d capsuleHits=%d predicted=%s actual=%s"),
            AIUC55LaunchModel.FirstFollowFrameUC551>AIUC55LaunchModel.FutureFrame?1:0,
            bAIUC52CorrectionActive?1:0,bReachAccepted?1:0,bTurnContactFromNotify34?1:0,E,
            AIUC55LaunchModel.FirstFollowFrameUC551>0.f?AIUC55LaunchModel.FirstFollowFrameUC551:AIUC55LaunchModel.FutureFrame,
            AIUC551FirstObservedFrame,AIUC55LaunchModel.FutureFrame,
            FVector::Dist2D(Predicted,GetActorLocation()),FVector::Dist2D(PredictedUC551,GetActorLocation()),
            bReplayComplete?1:0,bReplayComplete?FVector::Dist2D(Replay,GetActorLocation()):-1.f,
            AIUC551Progress.Samples,AIUC551Progress.Limited,AIUC551Progress.MaxConsecutive,AIUC551Progress.MaxCumulativeDeficit,
            AIUC551Progress.IsSuspect()?1:0,AIUC551BlockingHits,AIUC551CapsuleHits,*PredictedUC551.ToString(),*GetActorLocation().ToString()));
    bAIUC551ContactReported=true;
    bAIUC55ReplayValid=false;
}

void ASoccerAICharacter::ReportAIProgressiveImpact34310531()
{
    if (!bAIProgressiveTurn34310531 || !GetWorld() || !IsValid(ControlledBall)) return;
    const float E=FMath::Max(0.f,GetWorld()->GetTimeSeconds()-AIProgressiveStart34310531);
    const FVector Continuous=AIProgressiveOrigin34310531+AIProgressiveIncoming34310531*
        SoccerTurnPhysics341::BrakeDistance(AIProgressiveSpeed34310531,E,AIProgressiveBrake34310531,bAIProgressiveStrong34310531);
    const FVector FramePredictedUC51=bAIUC51Active?
        AIProgressiveOrigin34310531+AIProgressiveIncoming34310531*
            SoccerTurnPhysics341::FrameBrakeDistanceUC51(AIProgressiveSpeed34310531,E+AIUC51LaunchFrame,
                AIProgressiveBrake34310531,bAIProgressiveStrong34310531,AIUC51LaunchFrame):Continuous;
    const FVector PredictedUC52=bAIUC52CorrectionActive?
        AIProgressiveOrigin34310531+AIProgressiveIncoming34310531*
            SoccerTurnPhysics341::FrameBrakeDistanceUC52(AIProgressiveSpeed34310531,E+AIUC51LaunchFrame,
                AIProgressiveBrake34310531,bAIProgressiveStrong34310531,AIUC51LaunchFrame,true):FramePredictedUC51;
    if (bAIUC51Active)
    {
        UAnimInstance* ImpactAnimUC51=TurnContactAnim34.Get();
        UAnimMontage* ImpactMontageUC51=TurnContactMontage34.Get();
        const float PosePositionUC51=IsValid(ImpactAnimUC51) && IsValid(ImpactMontageUC51)?
            ImpactAnimUC51->Montage_GetPosition(ImpactMontageUC51):-1.f;
        SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_UC51_MOVE"),
            FString::Printf(TEXT("elapsedS=%.6f frameS=%.6f physicalS=%.6f montageS=%.6f continuousError=%.6f frameError=%.6f continuous=%s predicted=%s actual=%s"),
                E,AIUC51LaunchFrame,E+AIUC51LaunchFrame,PosePositionUC51,
                FVector::Dist2D(Continuous,GetActorLocation()),FVector::Dist2D(FramePredictedUC51,GetActorLocation()),
                *Continuous.ToString(),*FramePredictedUC51.ToString(),*GetActorLocation().ToString()));
        SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_UC52_MOVE"),
            FString::Printf(TEXT("prepared=%d applied=%d elapsedS=%.6f frameS=%.6f correctionCm=%.3f uc51Error=%.6f uc52Error=%.6f predicted=%s actual=%s"),
                bAIUC52PreparedLaunch?1:0,bAIUC52CorrectionActive?1:0,E,AIUC51LaunchFrame,
                FVector::Dist2D(FramePredictedUC51,PredictedUC52),FVector::Dist2D(FramePredictedUC51,GetActorLocation()),
                FVector::Dist2D(PredictedUC52,GetActorLocation()),*PredictedUC52.ToString(),*GetActorLocation().ToString()));
    }
    const FVector Predicted=bAIUC55Active?
        AIProgressiveOrigin34310531+AIProgressiveIncoming34310531*
            SoccerTurnFramePredictionUC55::DistanceUC551(AIProgressiveSpeed34310531,E+AIUC51LaunchFrame,
                AIProgressiveBrake34310531,bAIProgressiveStrong34310531,AIUC51LaunchFrame,
                AIUC55LaunchModel,bAIUC52CorrectionActive):PredictedUC52;
    const float Quick=bAIProgressiveStrong34310531?AIStrongRunDribbleTurnQuickRotationDuration:AINormalRunDribbleTurnQuickRotationDuration;
    const float Delta=FMath::FindDeltaAngleDegrees(AIDribbleTurnActorStartRotation.Yaw,AIDribbleTurnActorTargetRotation.Yaw);
    const float Expected=AIDribbleTurnActorStartRotation.Yaw+SoccerTurnPhysics341::TurnYawDelta(Delta,E,
        FMath::Max(Quick,AIDribbleTurnActorRotationCurrentDuration),Quick,bAIProgressiveStrong34310531?90.f:45.f);
    SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("UC4_ROTATION_IMPACT"),
        FString::Printf(TEXT("elapsedS=%.6f expectedYaw=%.6f actualYaw=%.6f errorDeg=%.6f owned=%d"),
            E,Expected,GetActorRotation().Yaw,FMath::Abs(FMath::FindDeltaAngleDegrees(Expected,GetActorRotation().Yaw)),bAIProgressiveRotationOwned34310531?1:0));
    SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_PREDICTED_MOVE"),FString::Printf(TEXT("elapsedS=%.6f predicted=%s actual=%s errorXY=%.6f"),E,*Predicted.ToString(),*GetActorLocation().ToString(),FVector::Dist2D(Predicted,GetActorLocation())));
    if (bLogAIProgressiveTurn34310531)
    {
        UE_LOG(LogTemp, Display, TEXT("[AIPhysics34310531] HIT turn=%u ms=%.0f err=%.1f"),TurnDiag3Id,E*1000.f,FVector::Dist2D(Predicted,GetActorLocation()));
        UE_LOG(LogTemp, Display, TEXT("[AIPhysics34310531] MOVE turn=%u real=%.1f pred=%.1f"),TurnDiag3Id,
            FVector::Dist2D(AIProgressiveOrigin34310531,GetActorLocation()),FVector::Dist2D(AIProgressiveOrigin34310531,Predicted));
    }
}

// The existing turn-preparation owner and rules adapter remain authoritative.
// Only the movement/decision within the short reservation is shared with the human.
bool ASoccerAICharacter::TryReserveAISharedPreparation34310533(const FVector& Target,
    float KickSpeed, float MinTime, float MaxTime)
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    namespace Shared=SoccerAutoPassPreparation34310532;
    namespace Prep=SoccerTurnApproachPlanner343101;
    if (!bUseAISharedPreparation34310533 || !bUseAIProgressiveTurn34310531 ||
        !AISharedPreparation34310533.CanArm() || !GetWorld() || !IsValid(ControlledBall)) return false;
    const float Now=GetWorld()->GetTimeSeconds();
    if (Now>=AISharedLastSearch34310533 && Now-AISharedLastSearch34310533<.12f) return false;
    AISharedLastSearch34310533=Now;
    // Bound full active searches; the fixed reservation rechecks remain per frame.
    static uint64 LastSharedSearchFrame34310533=static_cast<uint64>(-1);
    static double LastSharedSearchClock34310533=-1000.0;
    const double Clock=FPlatformTime::Seconds();
    if (LastSharedSearchFrame34310533==GFrameCounter || Clock-LastSharedSearchClock34310533<.10) return false;
    LastSharedSearchFrame34310533=GFrameCounter;
    LastSharedSearchClock34310533=Clock;
    const auto* Move=GetCharacterMovement();
    // The shared model assumes movement owns yaw, not controller focus.
    if (!Move || bUseControllerRotationYaw || Move->bUseControllerDesiredRotation) return false;
    UAnimMontage* Montage=nullptr; FVector Direction; float Forced=0.f;
    Prep::FInput In;
    const TCHAR* Why=TEXT("OK");
    if (!BuildAIProgressiveInput34310533(Target,KickSpeed,MinTime,MaxTime,Montage,Direction,Forced,In,true,&Why))
    {
        if (bLogAISharedPreparation34310533)
            UE_LOG(LogTemp,Display,TEXT("[AIShared34310533] SKIP bot=%s why=%s"),*GetName(),Why);
        return false;
    }
    if (bAIImmediatePassKickImpact6AO55 && FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),
        (Target-ControlledBall->GetActorLocation()).GetSafeNormal2D())>=0.f) return false;
    if ((!In.bFullContactWindow343105385 && ControlledBall->GetBallPhysicsVelocity().Size2D()<150.f) ||
        !Shared::IsBodyClear(ControlledBall->GetActorLocation()-GetActorLocation(),GetVelocity(),In.Move.CapsuleRadius)) return false;
    TArray<FSoccerBallTrajectorySample> Samples;
    if (!SoccerTurnApproachCapture343105::CaptureTrajectory(ControlledBall,.20f+In.Turn.AuthoredHit+In.Turn.Frame,Samples)) return false;
    const double SearchStartedUC54=FPlatformTime::Seconds();
    auto R=Prep::Search(In,Samples);
    const double SearchCostUC54=(FPlatformTime::Seconds()-SearchStartedUC54)*1000.0;
    TraceAIReachUC53(In,Samples,R,Montage,TEXT("RESERVE"));
    float EarlyFoot=-1.f;
    // The full-window UC5 search already accounts for early Notify frames.
    // Preserve the separate early guard for older callers, plus live reach
    // and the same two-centimeter reserve in both modes.
    if (R.Immediate.bValid && (!IsBallWithinAIKickPhysicalContact(ControlledBall) ||
        !ValidateAIProgressiveEarly34310533(In,Samples,R.Immediate,EarlyFoot))) R.Immediate.bValid=false;
    const auto Initial=Shared::SelectInitial(R,In.Turn.ContactDistance,true,false);
    const bool bTraceUC54=In.bFrameContactUC51 && SoccerAIReachTraceEnabledUC53();
    if (bTraceUC54)
    {
        const auto& C=R.Executable;
        SOCCER_TRACE_EVENT83(this,0,-1,TEXT("AI_UC54_SEARCH"),
            FString::Printf(TEXT("enabled=%d decision=%d immediate=%d prepared=%d frameS=%.6f tested=%d near=%d startReject=%d waitS=%.6f hitS=%.6f nowDist=%.3f startDist=%.3f foot=%.3f reach=%.3f frac=%.3f offset=%.1f rate=%.3f costMs=%.3f possession=%u"),
                In.bPredictivePreparationUC54?1:0,static_cast<int32>(Initial),R.Immediate.bValid?1:0,
                C.bValid?1:0,In.Turn.Frame,R.Tested,R.PreparedNear,R.PrepStartRejectUC54,
                C.Wait,C.Hit,FVector::Dist2D(In.Move.Origin,ControlledBall->GetActorLocation()),C.StartDistance,
                C.WorstFoot,C.WorstReach,C.Fraction,C.Offset,C.Rate,SearchCostUC54,AIPossessionSequence));
    }
    if (In.bFrameContactUC51)
    {
        SOCCER_TRACE_EVENT83(this,0,-1,TEXT("AI_UC51_SEARCH"),
            FString::Printf(TEXT("frameS=%.6f immediate=%d prepared=%d decision=%d tested=%d near=%d footReject=%d poseReject=%d selfPath=%d bestMiss=%.3f possession=%u uc52=%d"),
                In.Turn.Frame,R.Immediate.bValid?1:0,R.Executable.bValid?1:0,static_cast<int32>(Initial),
                R.Tested,R.Near,R.Rejected[static_cast<int32>(Prep::EReject::Foot)],
                R.Rejected[static_cast<int32>(Prep::EReject::PoseUC51)],R.Rejected[static_cast<int32>(Prep::EReject::SelfPathUC433)],
                R.BestMiss,AIPossessionSequence,In.bPreparedFrameUC52?1:0));
    }
    if (In.bFullContactWindow343105385)
    {
        SOCCER_TRACE_EVENT83(this,0,-1,TEXT("AI_UC5_SEARCH"),
            FString::Printf(TEXT("immediate=%d prepared=%d decision=%d tested=%d exits=%d selfPath=%d footReject=%d possession=%u"),
                R.Immediate.bValid?1:0,R.Executable.bValid?1:0,static_cast<int32>(Initial),R.Tested,
                R.ExitCandidatesUC433,R.Rejected[static_cast<int32>(Prep::EReject::SelfPathUC433)],
                R.Rejected[static_cast<int32>(Prep::EReject::Foot)],AIPossessionSequence));
    }
    if (bLogAISharedPreparation34310533)
    {
        UE_LOG(LogTemp,Display,TEXT("[AIShared34310533] SEARCH bot=%s now=%d exec=%d"),*GetName(),R.Immediate.bValid?1:0,R.Executable.bValid?1:0);
        UE_LOG(LogTemp,Display,TEXT("[AIShared34310533] MODEL fast=%d p=%.0f b=%.0f"),In.Turn.bStrong?1:0,GetVelocity().Size2D(),ControlledBall->GetBallPhysicsVelocity().Size2D());
    }
    if (Initial==Shared::EInitial::None) return false;
    static uint32 NextSharedId=0;
    const uint32 Id=++NextSharedId;
    if (Initial==Shared::EInitial::Prepare)
    {
        if (!AISharedPreparation34310533.Arm(ControlledBall,Montage,ControlledBall->GetTrajectoryRevision(),
            AIPossessionSequence,Id,Target,In.Turn.bStrong,Now,In.Move.Velocity,R.Executable)) return false;
        bAIUC54PreparedMode=In.bPredictivePreparationUC54;
        bAIUC541RecoveryMode=bAIUC54PreparedMode && bUseUC541EarlierRecovery;
        bAIUC54TraceReservation=bTraceUC54;
        if (bTraceUC54)
        {
            const auto& C=R.Executable;
            SOCCER_TRACE_EVENT83(this,0,-1,TEXT("AI_UC54_ARM"),
                FString::Printf(TEXT("id=%u enabled=%d waitS=%.6f startDist=%.3f foot=%.3f reach=%.3f frac=%.3f offset=%.1f possession=%u uc541=%d"),
                    Id,bAIUC54PreparedMode?1:0,C.Wait,C.StartDistance,C.WorstFoot,C.WorstReach,
                    C.Fraction,C.Offset,AIPossessionSequence,bAIUC541RecoveryMode?1:0));
        }
        if (bLogAISharedPreparation34310533)
        {
            const auto& C=R.Executable;
            UE_LOG(LogTemp,Display,TEXT("[AIShared34310533] ARM id=%u p=%.0f b=%.0f"),Id,GetVelocity().Size2D(),ControlledBall->GetBallPhysicsVelocity().Size2D());
            UE_LOG(LogTemp,Display,TEXT("[AIShared34310533] CMD id=%u ms=%.0f yaw=%.0f frac=%.2f"),Id,C.Wait*1000.f,C.Offset,C.Fraction);
            UE_LOG(LogTemp,Display,TEXT("[AIShared34310533] EXPECT id=%u p=%.0f foot=%.1f rate=%.2f"),Id,C.Speed,C.WorstFoot,C.Rate);
        }
    }
    else
    {
        AISharedPreparation34310533.MarkAttempted();
        if (bLogAISharedPreparation34310533)
            UE_LOG(LogTemp,Display,TEXT("[AIShared34310533] NOW id=%u p=%.0f foot=%.1f"),Id,GetVelocity().Size2D(),EarlyFoot);
    }
    AISharedId34310533=Id;
    bAISharedTurn34310533=true;
    AISharedRevision34310533=ControlledBall->GetTrajectoryRevision();
    AISharedMontage34310533=Montage;
    AISharedMoveFrame34310533=static_cast<uint64>(-1);
    return true;
#else
    return false;
#endif
}

void ASoccerAICharacter::ClearAISharedPreparation34310533(const TCHAR* Reason)
{
    if (bAIUC54TraceReservation && bAISharedTurn34310533 && AISharedPreparation34310533.IsActive() &&
        GetWorld() && SoccerAIReachTraceEnabledUC53())
    {
        const float ActualDistUC54=IsValid(ControlledBall)?
            FVector::Dist2D(GetActorLocation(),ControlledBall->GetActorLocation()):-1.f;
        SOCCER_TRACE_EVENT83(this,0,-1,TEXT("AI_UC54_END"),
            FString::Printf(TEXT("id=%u enabled=%d why=%s elapsedS=%.6f dist=%.3f speed=%.3f changes=%d moved=%d possession=%u uc541=%d retimes=%d"),
                AISharedId34310533,bAIUC54PreparedMode?1:0,Reason,
                GetWorld()->GetTimeSeconds()-AISharedPreparation34310533.GetStart(),ActualDistUC54,
                GetVelocity().Size2D(),AISharedPreparation34310533.GetChanges(),
                HasAppliedAISharedPreparationUC52()?1:0,AIPossessionSequence,
                bAIUC541RecoveryMode?1:0,AISharedPreparation34310533.GetRetimesUC541()));
    }
    bAIUC541RecoveryMode=false;
    bAIUC54TraceReservation=false;
    bAIUC54PreparedMode=false;
    if (bAISharedTurn34310533 && bLogAISharedPreparation34310533)
        UE_LOG(LogTemp,Display,TEXT("[AIShared34310533] END id=%u why=%s"),AISharedId34310533,Reason);
    if (bAISharedTurn34310533 && AISharedMoveFrame34310533==GFrameCounter)
        ConsumeMovementInputVector();
    AISharedPreparation34310533.ClearReservation();
    bAISharedTurn34310533=false;
    AISharedMontage34310533.Reset();
    AISharedId34310533=0;
    AISharedRevision34310533=-1;
    AISharedMoveFrame34310533=static_cast<uint64>(-1);
}

int32 ASoccerAICharacter::UpdateAISharedPreparation34310533()
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    namespace Shared=SoccerAutoPassPreparation34310532;
    namespace Prep=SoccerTurnApproachPlanner343101;
    const auto Fail=[&](const TCHAR* Reason) { CancelTurnPreparation31(Reason); return 0; };
    if (!IsTurnPrepOwner31() || !bUseAISharedPreparation34310533 ||
        ControlledBall->GetTrajectoryRevision()!=AISharedRevision34310533) return Fail(TEXT("CONTEXT"));
    const float Now=GetWorld()->GetTimeSeconds(), Frame=GetWorld()->GetDeltaSeconds();
    auto* Move=GetCharacterMovement();
    if (!Move || bUseControllerRotationYaw || Move->bUseControllerDesiredRotation) return Fail(TEXT("ROTATION"));
    UAnimMontage* Montage=nullptr; FVector Direction; float Forced=0.f;
    Prep::FInput In;
    const TCHAR* Why=TEXT("OK");
    if (!BuildAIProgressiveInput34310533(TurnPrep31Target,TurnPrep31Speed,TurnPrep31Min,TurnPrep31Max,Montage,Direction,Forced,In,true,&Why)) return Fail(Why);
    if (AISharedMontage34310533.Get()!=Montage ||
        (AISharedPreparation34310533.IsActive() && AISharedPreparation34310533.IsStrong()!=In.Turn.bStrong))
        return Fail(TEXT("FAMILY"));
    if (!Shared::IsBodyClear(ControlledBall->GetActorLocation()-GetActorLocation(),GetVelocity(),In.Move.CapsuleRadius)) return Fail(TEXT("BODY"));
    // Immediate decision goes through the same live gate as a prepared commit.
    if (!AISharedPreparation34310533.IsActive())
    {
        float Rate=0.f, Foot=-1.f;
        if (!FindImmediateProgressiveTurn34310531(TurnPrep31Target,TurnPrep31Speed,TurnPrep31Min,TurnPrep31Max,Montage,Direction,Forced,Rate,Foot)) return Fail(TEXT("IMMEDIATE_RECHECK"));
        bAIProgressiveReady34310531=true;
        return 2;
    }
    if (!AISharedPreparation34310533.IsTimeValid(Now,Frame) ||
        !AISharedPreparation34310533.MatchesContext(ControlledBall,ControlledBall->GetTrajectoryRevision(),AIPossessionSequence,TurnPrep31Target) ||
        !AISharedPreparation34310533.MatchesMontage(Montage)) return Fail(TEXT("TIME_CONTEXT"));
    if (AISharedMoveFrame34310533==GFrameCounter) return 3;
    const auto Timing=AISharedPreparation34310533.Timing(Now,Frame);
    TArray<FSoccerBallTrajectorySample> Samples;
    if (!SoccerTurnApproachCapture343105::CaptureTrajectory(ControlledBall,Timing.Wait+In.Turn.AuthoredHit+In.Turn.Frame,Samples)) return Fail(TEXT("PATH"));
    const bool bTraceStepUC541=bAIUC54TraceReservation && SoccerAIReachTraceEnabledUC53();
    const double StepStartedUC541=bTraceStepUC541?FPlatformTime::Seconds():0.0;
    const auto Step=AISharedPreparation34310533.Evaluate(In,Samples,Now,Timing,true,bAIUC541RecoveryMode);
    const double StepCostUC541=bTraceStepUC541?(FPlatformTime::Seconds()-StepStartedUC541)*1000.0:0.0;
    if (bTraceStepUC541 && Step.bSearchedEarlierUC541)
    {
        SOCCER_TRACE_EVENT83(this,0,-1,TEXT("AI_UC541_RETIME"),
            FString::Printf(TEXT("id=%u recovered=%d changed=%d oldWaitS=%.6f oldRemainingS=%.6f newWaitS=%.6f advanceS=%.6f frameS=%.6f fixedWaits=%d altWaits=%d tested=%d foot=%.3f reach=%.3f costMs=%.3f possession=%u"),
                AISharedId34310533,Step.bRetimedUC541?1:0,Step.bRetimeChangedCommandUC541?1:0,
                Timing.Wait,Timing.Remaining,Step.RetimeNewWaitUC541,Step.RetimeAdvanceUC541,Timing.Frame,
                Step.RetimeFixedWaitsUC541,Step.RetimeAltWaitsUC541,Step.RetimeTestedUC541,
                Step.Chosen.WorstFoot,Step.Chosen.WorstReach,StepCostUC541,AIPossessionSequence));
    }
    if (bTraceStepUC541)
    {
        const auto& C=Step.Chosen;
        SOCCER_TRACE_EVENT83(this,0,-1,TEXT("AI_UC54_STEP"),
            FString::Printf(TEXT("id=%u enabled=%d decision=%d why=%s elapsedS=%.6f remainingS=%.6f waitS=%.6f due=%d actualDist=%.3f startDist=%.3f foot=%.3f reach=%.3f speed=%.3f frac=%.3f switched=%d startReject=%d possession=%u uc541=%d retimed=%d costMs=%.3f"),
                AISharedId34310533,bAIUC54PreparedMode?1:0,static_cast<int32>(Step.Decision),Step.Reason,
                Now-AISharedPreparation34310533.GetStart(),Timing.Remaining,Timing.Wait,Timing.bDue?1:0,
                FVector::Dist2D(In.Move.Origin,ControlledBall->GetActorLocation()),C.StartDistance,C.WorstFoot,
                C.WorstReach,In.Move.Velocity.Size2D(),AISharedPreparation34310533.GetFraction(),
                Step.bSwitched?1:0,Step.Search.PrepStartRejectUC54,AIPossessionSequence,
                bAIUC541RecoveryMode?1:0,Step.bRetimedUC541?1:0,StepCostUC541));
    }
    TraceAIReachUC53(In,Samples,Step.Search,Montage,TEXT("REPLAN"),
        Step.bSearchedAlternative?&Step.Alternative.PreparedReachUC53:nullptr);
    if (In.bFrameContactUC51 && (Step.bSearchedAlternative || Step.Decision!=Shared::EDecision::Continue))
    {
        SOCCER_TRACE_EVENT83(this,0,-1,TEXT("AI_UC51_REPLAN"),
            FString::Printf(TEXT("id=%u decision=%d why=%s poseReject=%d altPoseReject=%d foot=%.3f switched=%d possession=%u prepApplied=%d uc52=%d"),
                AISharedId34310533,static_cast<int32>(Step.Decision),Step.Reason,
                Step.Search.Rejected[static_cast<int32>(Prep::EReject::PoseUC51)],
                Step.Alternative.Rejected[static_cast<int32>(Prep::EReject::PoseUC51)],Step.Chosen.WorstFoot,
                Step.bSwitched?1:0,AIPossessionSequence,In.bPreparationAppliedUC52?1:0,In.bPreparedFrameUC52?1:0));
    }
    if (In.bFullContactWindow343105385 && (Step.bSearchedAlternative || Step.Decision!=Shared::EDecision::Continue))
    {
        SOCCER_TRACE_EVENT83(this,0,-1,TEXT("AI_UC5_REPLAN"),
            FString::Printf(TEXT("id=%u decision=%d why=%s selfPath=%d altSelfPath=%d foot=%.3f switched=%d possession=%u"),
                AISharedId34310533,static_cast<int32>(Step.Decision),Step.Reason,
                Step.Search.Rejected[static_cast<int32>(Prep::EReject::SelfPathUC433)],
                Step.Alternative.Rejected[static_cast<int32>(Prep::EReject::SelfPathUC433)],
                Step.Chosen.WorstFoot,Step.bSwitched?1:0,AIPossessionSequence));
    }
    if (bLogAISharedPreparation34310533 && Step.bSearchedAlternative)
        UE_LOG(LogTemp,Display,TEXT("[AIShared34310533] SEARCH_ALT id=%u n=%d ok=%d"),AISharedId34310533,Step.Alternative.Commands,Step.Alternative.Viable);
    if (bLogAISharedPreparation34310533 && Step.bSwitched)
        UE_LOG(LogTemp,Display,TEXT("[AIShared34310533] SWITCH id=%u n=%d frac=%.2f"),AISharedId34310533,AISharedPreparation34310533.GetChanges(),AISharedPreparation34310533.GetFraction());
    if (Step.Decision==Shared::EDecision::Cancel) return Fail(Step.Reason);
    if (Step.Decision==Shared::EDecision::Commit)
    {
        float Foot=-1.f;
        if (!IsBallWithinAIKickPhysicalContact(ControlledBall) ||
            !ValidateAIProgressiveEarly34310533(In,Samples,Step.Chosen,Foot)) return Fail(TEXT("EARLY_WINDOW"));
        bAIProgressiveReady34310531=true;
        if (bLogAISharedPreparation34310533)
            UE_LOG(LogTemp,Display,TEXT("[AIShared34310533] READY id=%u p=%.0f foot=%.1f"),AISharedId34310533,GetVelocity().Size2D(),Foot);
        return 2;
    }
    // Reject movement that would leave the normal field navigation inset.
    // This is an adapter restriction, not a modification to the shared search.
    SoccerLocomotionMovePlanner3431::FCommand Cmd;
    Cmd.Mode=SoccerLocomotionMovePlanner3431::EMode::Steer;
    Cmd.Direction=AISharedPreparation34310533.GetCommand();
    Cmd.SpeedFraction=AISharedPreparation34310533.GetFraction(); Cmd.bAnalog3437=true;
    const float ActiveWaitUC541=Step.bRetimedUC541?Step.RetimeNewWaitUC541:Timing.Wait;
    const auto Next=SoccerLocomotionMovePlanner3431::Simulate(In.Move,Cmd,FMath::Max(Frame,ActiveWaitUC541));
    for (TActorIterator<ASoccerMatchManager> It(GetWorld()); It; ++It)
    {
        const auto* M=*It;
        if (!IsValid(M)) continue;
        const auto* Field=M->GetSoccerField();
        if (!IsValid(Field) || FVector::DistSquared2D(Next.Position,Field->ClampWorldLocationInsidePitch(Next.Position,45.f))>1.f)
            return Fail(TEXT("PITCH"));
        break;
    }
    auto* TurnController=Cast<ASoccerAIController>(GetController());
    auto* Path=TurnController?TurnController->GetPathFollowingComponent():nullptr;
    if (!IsValid(Path)) return Fail(TEXT("NAV"));
    if (Path->GetStatus()!=EPathFollowingStatus::Idle)
        Path->AbortMove(*this,FPathFollowingResultFlags::ForcedScript,FAIRequestID::CurrentRequest,EPathFollowingVelocityMode::Keep);
    // AbortMove can run callbacks synchronously. Never restore old speed.
    if (!OwnsAISharedPreparation34310533() || !IsTurnPrepOwner31() ||
        !IsValid(TurnController) || GetController()!=TurnController || !IsValid(Path) ||
        ControlledBall->GetTrajectoryRevision()!=AISharedRevision34310533 ||
        Path->GetStatus()!=EPathFollowingStatus::Idle || GetCharacterMovement()!=Move ||
        FVector::DistSquared2D(GetActorLocation(),In.Move.Origin)>1.f ||
        FVector::DistSquared2D(GetVelocity(),In.Move.Velocity)>1.f)
        return Fail(TEXT("NAV_CHANGED"));
    ConsumeMovementInputVector();
    AISharedPreparation34310533.ApplyMovement(*this,Frame);
    AISharedMoveFrame34310533=GFrameCounter;
    if (bLogAISharedPreparation34310533)
        UE_LOG(LogTemp,Display,TEXT("[AIShared34310533] STEP id=%u left=%.0f p=%.0f foot=%.1f"),AISharedId34310533,Timing.Remaining*1000.f,GetVelocity().Size2D(),Step.Chosen.WorstFoot);
    return 3;
#else
    CancelTurnPreparation31(TEXT("EDITOR_ONLY")); return 0;
#endif
}

int32 ASoccerAICharacter::PlanTurnPreparation31(const FVector& Target, float Speed, float MinTime,
    float MaxTime, ESoccerKickIntentDiag1 Intent, bool bTraining)
{
    if (!bUseTurnPreparation31 || !GetWorld() || !bAIIsPossessingBall || !IsValid(ControlledBall) ||
        bAIKickMontageActive || bAIAutoPassActive || bAIDribbleTurnAutoPassActive ||
        IsTackleActive() || IsTackleEvasionActive() || IsTackleFallReactionActive() || IsAerialActionQueuedOrPlaying()) return 0;
    if (bTurnPrep31Active)
    {
        if (IsTurnPrepOwner31()) return 1;
        CancelTurnPreparation31(TEXT("OWNER"));
    }
    FVector Direction;
    float Angle = 0.f, Forced = 0.f, Delay = 0.f, Margin = 0.f, Predicted = -1.f;
    UAnimMontage* Montage = SelectTurnCandidate31(Target, GetVelocity().Size2D(), Direction, Angle, Forced);
    const bool bLegacyReady = Montage && IsTurnWindowViable31(Montage, Forced, Delay, Margin, Predicted);
    // Do not run a second full shadow search for the same tactical request.
    // The active adapter logs its own search; retain the old observer for A/B and training.
    if (Montage && (!bUseAISharedPreparation34310533 || !bUseAIProgressiveTurn34310531 || bTraining))
        ObserveAITurnApproach3431052(Target, Montage, TEXT("PLAN"), bLegacyReady?1:0, Delay, Margin, Predicted);
    // Keep the previous one-attempt policy. Full shared search precedes any legacy slowdown.
    const bool bSharedReserved=!bTraining && FMath::IsFinite(Speed) && Speed>0.f &&
        FMath::IsFinite(MinTime) && FMath::IsFinite(MaxTime) && MinTime>0.f && MaxTime>=MinTime &&
        !(bTurnPrep31Tried && TurnPrep31Sequence==AIPossessionSequence) &&
        TryReserveAISharedPreparation34310533(Target,Speed,MinTime,MaxTime);
    // In UC5 a failed shared reservation returns to the existing controller
    // alternatives (normal auto-pass / own-body approach / tactical replan).
    // Do not enter the legacy stop-and-force-running-montage preparation.
    if (!bTraining && UseUC5PlannedAITurnContact() && !bSharedReserved) return 0;
    if (!bSharedReserved && (!Montage || bLegacyReady)) return 0;
    // A failed preparation cannot indefinitely suppress normal tactical alternatives.
    if (bTurnPrep31Tried && TurnPrep31Sequence == AIPossessionSequence)
    {
        if (!bTurnPrep31RetryLogged && bLogKickDiag3 && ControlledBall->IsKickDiag1Enabled())
        {
            bTurnPrep31RetryLogged = true;
            UE_LOG(LogTemp, Display, TEXT("[KickDiag31] REPLAN id=%u bot=%s"), TurnPrep31Id, *GetName());
        }
        return 2;
    }
    static uint32 NextPrep31 = 0;
    TurnPrep31Id = ++NextPrep31;
    TurnPrep32LastGlobalOwnerState = -1;
    TurnPrep32LastGlobalOwner.Reset();
    TurnPrep31Sequence = AIPossessionSequence;
    TurnPrep31Ball = ControlledBall;
    TurnPrep31Target = Target;
    TurnPrep31Speed = Speed;
    TurnPrep31Min = MinTime;
    TurnPrep31Max = MaxTime;
    TurnPrep31Intent = Intent;
    bTurnPrep31Training = bTraining;
    bTurnPrep31Active = true;
    bAIProgressiveReady34310531=false;
    AIProgressiveLastProbe34310531=-1000.f;
    bTurnPrep31Tried = true;
    TurnPrep31Start = GetWorld()->GetTimeSeconds();
    TurnPrep31LastLog = TurnPrep31Start;
    if (bSharedReserved && bLogAISharedPreparation34310533)
    {
        UE_LOG(LogTemp,Display,TEXT("[AIShared34310533] LINK id=%u prep=%u"),AISharedId34310533,TurnPrep31Id);
        UE_LOG(LogTemp,Display,TEXT("[AIShared34310533] LEGACY id=%u ok=%d pred=%.1f"),AISharedId34310533,bLegacyReady?1:0,Predicted);
    }
    LogTurnPrep31(bSharedReserved?TEXT("SHARED"):TEXT("PREP"), Delay, Margin, Predicted);
    return 1;
}

UAnimMontage* ASoccerAICharacter::SelectPreparedTurn31(FVector& OutDirection, float& OutAngle, float& OutForced) const
{
    // The original request was a running turn. After controlled approach the
    // actual speed can be below the running selector threshold. Select the
    // normal-run variant in that case, not the original fast-run montage.
    // Keep the requested turn direction relative to the last carry direction.
    OutDirection = (TurnPrep31Target - GetActorLocation()).GetSafeNormal2D();
    if (OutDirection.IsNearlyZero()) return nullptr;
    const float SelectionSpeed = FMath::Max(GetVelocity().Size2D(), AINormalRunDribbleTurnMinPlayerSpeed);
    return SelectAIDribbleTurnMontageForDirection(OutDirection, SelectionSpeed, OutAngle, OutForced);
}

int32 ASoccerAICharacter::UpdateTurnPreparation31(FVector& OutApproach)
{
    OutApproach = GetActorLocation();
    if (!bTurnPrep31Active) return 0;
    if (!IsTurnPrepOwner31()) { CancelTurnPreparation31(TEXT("OWNER")); return 0; }
    const float Now = GetWorld()->GetTimeSeconds();
    if (Now - TurnPrep31Start >= FMath::Clamp(TurnPreparationMaxSeconds31, 0.10f, 1.50f))
    { CancelTurnPreparation31(TEXT("TIMEOUT")); return 0; }
    if (FVector::Dist2D(TurnPrep31Target, ControlledBall->GetActorLocation()) < 100.f)
    { CancelTurnPreparation31(TEXT("TARGET")); return 0; }
    if (bAISharedTurn34310533)
    {
        bAIProgressiveReady34310531=false;
        return UpdateAISharedPreparation34310533();
    }
    if (!bTurnPrep31Training && UseUC5PlannedAITurnContact())
    {
        CancelTurnPreparation31(TEXT("UC5_NO_RESERVATION"));
        return 0;
    }
    FVector Direction;
    float Angle = 0.f, Forced = 0.f, Delay = 0.f, Margin = 0.f, Predicted = -1.f;
    bAIProgressiveReady34310531=false;
    if (Now<AIProgressiveLastProbe34310531 || Now-AIProgressiveLastProbe34310531>=.10f)
    {
        AIProgressiveLastProbe34310531=Now;
        UAnimMontage* Progressive=nullptr; float Rate=0.f, Foot=-1.f;
        if (FindImmediateProgressiveTurn34310531(TurnPrep31Target,TurnPrep31Speed,TurnPrep31Min,TurnPrep31Max,Progressive,Direction,Forced,Rate,Foot))
        { bAIProgressiveReady34310531=true; return 2; }
    }
    UAnimMontage* Montage = SelectPreparedTurn31(Direction, Angle, Forced);
    if (!Montage) { CancelTurnPreparation31(TEXT("REPLAN")); return 0; }
    const bool bWindow = IsTurnWindowViable31(Montage, Forced, Delay, Margin, Predicted);
    const bool bSafePath = bWindow && !WouldAutoPassCrossOwnBody22(ControlledBall, TurnPrep31Target,
        TurnPrep31Speed, TurnPrep31Min, TurnPrep31Max);
    if (bSafePath) return 2;
    if (Now - TurnPrep31LastLog >= 0.15f)
    {
        TurnPrep31LastLog = Now;
        LogTurnPrep31(bWindow ? TEXT("WAIT_PATH") : TEXT("WAIT"), Delay, Margin, Predicted);
    }
    const FVector BallLocation = ControlledBall->GetActorLocation();
    FVector Velocity = ControlledBall->GetBallPhysicsVelocity();
    Velocity.Z = 0.f;
    FVector TravelDirection = Velocity.GetSafeNormal2D();
    if (Velocity.Size2D() < 40.f) TravelDirection = (BallLocation - GetActorLocation()).GetSafeNormal2D();
    if (TravelDirection.IsNearlyZero()) TravelDirection = GetActorForwardVector().GetSafeNormal2D();
    // Track the live ball using the same behind-ball approach pattern as the
    // existing possession approach. When the requested new direction points
    // into our body, take a short arc around the ball rather than cross it.
    const FVector PredictedBall = BallLocation + Velocity * 0.08f;
    FVector CurrentRadial = (GetActorLocation() - BallLocation).GetSafeNormal2D();
    const FVector DesiredRadial = (BallLocation - TurnPrep31Target).GetSafeNormal2D();
    if (CurrentRadial.IsNearlyZero()) CurrentRadial = -TravelDirection;
    const bool bBodyBlocked = WouldAutoPassCrossOwnBody22(ControlledBall, TurnPrep31Target,
        TurnPrep31Speed, TurnPrep31Min, TurnPrep31Max);
    if (bBodyBlocked && !DesiredRadial.IsNearlyZero() && !CurrentRadial.IsNearlyZero())
    {
        const float DeltaYaw = FMath::FindDeltaAngleDegrees(CurrentRadial.Rotation().Yaw, DesiredRadial.Rotation().Yaw);
        const FVector ArcRadial = CurrentRadial.RotateAngleAxis(FMath::Clamp(DeltaYaw, -60.f, 60.f), FVector::UpVector);
        OutApproach = PredictedBall + ArcRadial * 44.f;
    }
    else
    {
        // When the turn path is clear, stay on the current side of the ball.
        // Do not deliberately move into the opposite side while it slows.
        const FVector Radial = CurrentRadial.IsNearlyZero() ? -TravelDirection : CurrentRadial;
        OutApproach = PredictedBall + Radial * 30.f;
    }
    OutApproach.Z = GetActorLocation().Z;
    return 1;
}

bool ASoccerAICharacter::CommitTurnPreparation31()
{
    if (!IsTurnPrepOwner31()) { CancelTurnPreparation31(TEXT("OWNER")); return false; }
    FVector Direction;
    float Angle = 0.f, Forced = 0.f, Delay = 0.f, Margin = 0.f, Predicted = -1.f;
    UAnimMontage* Montage=nullptr; float ProgressiveRate=0.f, ProgressiveFoot=-1.f;
    const bool bSharedCommit=bAISharedTurn34310533;
    const bool bTraceCommitUC54=bAIUC54TraceReservation && SoccerAIReachTraceEnabledUC53();
    const bool bCommitModeUC54=bAIUC54PreparedMode;
    const uint32 SharedCommitIdUC54=AISharedId34310533;
    // Snapshot before the reservation is cleared. The final live search
    // below still sees the same actual steering history.
    const bool bPreparedLaunchUC52=HasAppliedAISharedPreparationUC52();
    const bool bProgressive=bAIProgressiveReady34310531 &&
        FindImmediateProgressiveTurn34310531(TurnPrep31Target,TurnPrep31Speed,TurnPrep31Min,TurnPrep31Max,Montage,Direction,Forced,ProgressiveRate,ProgressiveFoot);
    bAIProgressiveReady34310531=false;
    if (!bTurnPrep31Training && UseUC5PlannedAITurnContact() && !bProgressive)
    {
        CancelTurnPreparation31(TEXT("UC5_COMMIT_RECHECK"));
        return false;
    }
    if (bSharedCommit && (!bProgressive || AISharedMontage34310533.Get()!=Montage ||
        ControlledBall->GetTrajectoryRevision()!=AISharedRevision34310533))
    { CancelTurnPreparation31(TEXT("COMMIT_RECHECK")); return false; }
    if (bSharedCommit && bLogAISharedPreparation34310533)
        UE_LOG(LogTemp,Display,TEXT("[AIShared34310533] COMMIT id=%u prep=%u p=%.0f foot=%.1f"),
            AISharedId34310533,TurnPrep31Id,GetVelocity().Size2D(),ProgressiveFoot);
    if (bSharedCommit) ClearAISharedPreparation34310533(TEXT("COMMIT"));
    if (!bProgressive) Montage=SelectPreparedTurn31(Direction,Angle,Forced);
    if (!Montage || (!bProgressive && (!IsTurnWindowViable31(Montage, Forced, Delay, Margin, Predicted) ||
        WouldAutoPassCrossOwnBody22(ControlledBall, TurnPrep31Target, TurnPrep31Speed, TurnPrep31Min, TurnPrep31Max))))
    { CancelTurnPreparation31(TEXT("RECHECK")); return false; }
    if (bProgressive)
    {
        if (bLogAIProgressiveTurn34310531)
            UE_LOG(LogTemp, Display, TEXT("[AIPhysics34310531] READY prep=%u rate=%.2f foot=%.1f"),TurnPrep31Id,ProgressiveRate,ProgressiveFoot);
    }
    else LogTurnPrep31(TEXT("READY"), Delay, Margin, Predicted);
    if (bLogKickDiag3 && ControlledBall->IsKickDiag1Enabled())
        UE_LOG(LogTemp, Display, TEXT("[KickDiag31] ELAPSED id=%u ms=%.1f"), TurnPrep31Id,
            (GetWorld()->GetTimeSeconds() - TurnPrep31Start) * 1000.f);
    TurnPrep31CommitId = TurnPrep31Id;
    bTrainingDribbleTurn6AM10 = bTurnPrep31Training;
    bTurnPrep31Active = false;
    FSoccerKickDiagScope1 KickScope(this, TurnPrep31Intent);
    StartAIDribbleTurnAutoPass(Direction, Montage, TurnPrep31Target, TurnPrep31Speed,
        TurnPrep31Min, TurnPrep31Max, Forced, bProgressive?ProgressiveRate:0.f, ProgressiveFoot,bPreparedLaunchUC52);
    if (bTraceCommitUC54)
    {
        const bool bMontageStartedUC54=bAIDribbleTurnAutoPassActive && bProgressive;
        SOCCER_TRACE_EVENT83(this,bMontageStartedUC54?TurnDiag3Id:0,
            bMontageStartedUC54?TurnContactInstanceId34:-1,TEXT("AI_UC54_COMMIT"),
            FString::Printf(TEXT("id=%u enabled=%d montage=%d autoPass=%d applied=%d rate=%.3f foot=%.3f possession=%u"),
                SharedCommitIdUC54,bCommitModeUC54?1:0,bMontageStartedUC54?1:0,bAIAutoPassActive?1:0,
                bPreparedLaunchUC52?1:0,ProgressiveRate,ProgressiveFoot,AIPossessionSequence));
    }
    TurnPrep31CommitId = 0;
    TurnPrep31Ball.Reset();
    return bAIDribbleTurnAutoPassActive || bAIAutoPassActive;
}

void ASoccerAICharacter::CancelTurnPreparation31(const TCHAR* Reason)
{
    ClearAISharedPreparation34310533(Reason);
    bAIProgressiveReady34310531=false;
    if (!bTurnPrep31Active) return;
    const ASoccerBall* Ball = TurnPrep31Ball.Get();
    if (bLogKickDiag3 && IsValid(Ball) && Ball->IsKickDiag1Enabled())
    {
        UE_LOG(LogTemp, Display, TEXT("[KickDiag31] END id=%u why=%s"), TurnPrep31Id, Reason);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag31] ELAPSED id=%u ms=%.1f"), TurnPrep31Id,
            GetWorld() ? (GetWorld()->GetTimeSeconds() - TurnPrep31Start) * 1000.f : -1.f);
    }
    bTurnPrep31Active = false;
    TurnPrep31Ball.Reset();
}

bool ASoccerAICharacter::TryStartAIDribbleTurnAutoPassToLocation(
    const FVector& TargetLocation, float HorizontalSpeed, float MinTravelTime, float MaxTravelTime)
{
    if (!bAIIsPossessingBall || !IsValid(ControlledBall)) return false;
    if (bAIDribbleTurnAutoPassActive) return true;
    if (OwnsAISharedPreparation34310533()) CancelTurnPreparation31(TEXT("NEW_ACTION"));
    if (UseUC5PlannedAITurnContact())
    {
        // The real running direction may be eligible even when the cached
        // carry direction would reject the legacy montage selector.
        UAnimMontage* PlannedMontage=nullptr;
        FVector PlannedDirection;
        float PlannedForced=0.f, PlannedRate=0.f, PlannedFoot=-1.f;
        if (!FindImmediateProgressiveTurn34310531(TargetLocation,HorizontalSpeed,MinTravelTime,MaxTravelTime,
            PlannedMontage,PlannedDirection,PlannedForced,PlannedRate,PlannedFoot))
        {
            // Diagnostic only: count requests that the old selector would
            // have considered, without letting it authorize a turn.
            FVector LegacyDirection;
            float LegacyAngle=0.f, LegacyForced=0.f;
            UAnimMontage* LegacyCandidate=SelectTurnCandidate31(TargetLocation,GetVelocity().Size2D(),
                LegacyDirection,LegacyAngle,LegacyForced);
            if (LegacyCandidate)
            {
                SOCCER_TRACE_EVENT83(this,0,-1,TEXT("AI_UC5_SKIP"),
                    FString::Printf(TEXT("why=NO_IMMEDIATE_PLAN legacy=%s angle=%.3f speed=%.3f possession=%u"),
                        *GetNameSafe(LegacyCandidate),LegacyAngle,GetVelocity().Size2D(),AIPossessionSequence));
            }
            return false;
        }
        StartAIDribbleTurnAutoPass(PlannedDirection,PlannedMontage,TargetLocation,HorizontalSpeed,
            MinTravelTime,MaxTravelTime,PlannedForced,PlannedRate,PlannedFoot);
        return true;
    }
    FVector Direction;
    float Angle = 0.f, Forced = 0.f;
    UAnimMontage* Montage = SelectTurnCandidate31(TargetLocation, GetVelocity().Size2D(), Direction, Angle, Forced);
    if (!Montage) return false;
    float Delay = 0.f, Margin = 0.f, Predicted = -1.f;
    const bool bLegacyGate = bUseTurnPreparation31 && !ASoccerRondoGameMode::Find(this);
    const bool bLegacyReady = !bLegacyGate || IsTurnWindowViable31(Montage, Forced, Delay, Margin, Predicted);
    ObserveAITurnApproach3431052(TargetLocation, Montage, TEXT("DIRECT"), bLegacyGate?(bLegacyReady?1:0):-1, Delay, Margin, Predicted);
    UAnimMontage* Progressive=nullptr; FVector ProgressiveDirection;
    float ProgressiveForced=0.f, ProgressiveRate=0.f, ProgressiveFoot=-1.f;
    if (FindImmediateProgressiveTurn34310531(TargetLocation,HorizontalSpeed,MinTravelTime,MaxTravelTime,Progressive,ProgressiveDirection,ProgressiveForced,ProgressiveRate,ProgressiveFoot))
    {
        StartAIDribbleTurnAutoPass(ProgressiveDirection,Progressive,TargetLocation,HorizontalSpeed,
            MinTravelTime,MaxTravelTime,ProgressiveForced,ProgressiveRate,ProgressiveFoot);
        return true;
    }
    if (!bLegacyReady)
    {
        // Direct callers without a preparation adapter can choose their normal
        // alternative. Never begin a turn that is already known to miss.
        if (bLogKickDiag3 && ControlledBall->IsKickDiag1Enabled())
            UE_LOG(LogTemp, Display, TEXT("[KickDiag31] DIRECT_BLOCK bot=%s pred=%.1f"), *GetName(), Predicted);
        return false;
    }
    StartAIDribbleTurnAutoPass(Direction, Montage, TargetLocation, HorizontalSpeed,
        MinTravelTime, MaxTravelTime, Forced);
    return true;
}

void ASoccerAICharacter::StartAIDribbleTurnAutoPass(
	const FVector& DesiredDirection,
	UAnimMontage* TurnMontage,
	const FVector& TargetLocation,
	float HorizontalSpeed,
	float MinTravelTime,
	float MaxTravelTime,
	float ForcedLocomotionSpeed,
    float ProgressiveRate34310531, float ProgressiveFoot34310531, bool bPreparedLaunchUC52
)
{
	if (!bAIIsPossessingBall || !IsValid(ControlledBall) || TurnMontage == nullptr)
	{
		return;
	}

    const bool bUC5=UseUC5PlannedAITurnContact();
    if (bUC5)
    {
        // Last gate before changing any state. Never silently downgrade a
        // planned match turn to the legacy stopped movement law.
        auto* PlannedController=Cast<ASoccerAIController>(GetController());
        if (!FMath::IsFinite(ProgressiveRate34310531) || ProgressiveRate34310531<1.f ||
            !FMath::IsFinite(ProgressiveFoot34310531) || ProgressiveFoot34310531<0.f ||
            ProgressiveFoot34310531>SoccerContactGeometryUC3::ContactLimit(ControlledBall,SoccerContactGeometryUC3::DefaultFootExtra)-2.f ||
            !GetCharacterMovement() || !PlannedController || !IsValid(PlannedController->GetPathFollowingComponent()))
        {
            SOCCER_TRACE_EVENT83(this,0,-1,TEXT("AI_UC5_BLOCK"),FString(TEXT("why=START_GATE")));
            RequestAIMovementReevaluation();
            return;
        }
    }

	FVector SafeDesiredDirection =
		DesiredDirection;

	SafeDesiredDirection.Z = 0.0f;
	SafeDesiredDirection =
		SafeDesiredDirection.GetSafeNormal();

	if (SafeDesiredDirection.IsNearlyZero())
	{
		return;
	}

	PendingTurnIntentDiag1 = FSoccerKickDiagScope1::Resolve(this, ESoccerKickIntentDiag1::Auto);
    TurnDiagBall = ControlledBall;
    bTurnDiagMissLogged = false;
    ResetAIProgressiveTurn34310531();
    ResetTurnContact34();
    TurnContactPossession34 = AIPossessionSequence;
	bAIDribbleTurnAutoPassActive = true;
	bAIDribbleTurnAutoPassHasImpactedBall = false;
	if (bTrainingDribbleTurn6AM10)
	{
		TrainingDribbleTurnMontage6AM10 = TurnMontage;
	}

	ActiveAIDribbleTurnDirection =
		SafeDesiredDirection;

	ActiveAIDribbleTurnAutoPassTargetLocation =
		TargetLocation;

	ActiveAIDribbleTurnAutoPassHorizontalSpeed =
		HorizontalSpeed;

	ActiveAIDribbleTurnAutoPassMinTravelTime =
		MinTravelTime;

	ActiveAIDribbleTurnAutoPassMaxTravelTime =
		MaxTravelTime;

	FVector CurrentTurnDirection = ProgressiveRate34310531>=1.f ? GetVelocity() : AIDribbleTurnCurrentDirection;
	CurrentTurnDirection.Z = 0.0f;
	CurrentTurnDirection = CurrentTurnDirection.GetSafeNormal();
	if (CurrentTurnDirection.IsNearlyZero())
	{
		CurrentTurnDirection = GetActorForwardVector();
		CurrentTurnDirection.Z = 0.0f;
		CurrentTurnDirection = CurrentTurnDirection.GetSafeNormal();
	}

	const float AITurnDot = FMath::Clamp(
		FVector::DotProduct(CurrentTurnDirection, SafeDesiredDirection),
		-1.0f,
		1.0f
	);
	const float AITurnAngleDegrees = FMath::RadiansToDegrees(
		FMath::Acos(AITurnDot)
	);

    BeginTurnDiag3(TurnMontage, AITurnAngleDegrees, TargetLocation, ForcedLocomotionSpeed);

	if (bTrainingDribbleTurn6AM10)
	{
		UE_LOG(LogTemp, Display,
			TEXT("[Training6AM10] TURN START angle=%.1f speed=%.1f montage=%s"),
			AITurnAngleDegrees, GetVelocity().Size2D(), *GetNameSafe(TurnMontage));
	}

	ActiveAIDribbleTurnForcedLocomotionSpeed =
		ForcedLocomotionSpeed *
		GetPlayerProfileBalanceTurnSpeedRetention(AITurnAngleDegrees);

    if (ProgressiveRate34310531>=1.f && GetCharacterMovement())
    {
        auto* TurnAIController34310531=Cast<ASoccerAIController>(GetController());
        auto* Path=TurnAIController34310531?TurnAIController34310531->GetPathFollowingComponent():nullptr;
        if (Path)
        {
            auto* Move=GetCharacterMovement();
            bAIProgressiveTurn34310531=true;
            bAIProgressiveStrong34310531=ForcedLocomotionSpeed>=AIStrongRunDribbleTurnForcedSpeed-1.f;
            AIProgressiveStart34310531=GetWorld()->GetTimeSeconds();
            bAIUC51Active=bUC5 && bUseUC51FrameContactPrediction && UAnimNotify_SoccerTurnContact34::IsDeferredContactEnabledUC1();
            AIUC51LaunchFrame=bAIUC51Active?FMath::Max(.008f,GetWorld()->GetDeltaSeconds()):0.f;
            bAIUC52PreparedLaunch=bAIUC51Active && bPreparedLaunchUC52;
            bAIUC52CorrectionActive=bAIUC52PreparedLaunch && bUseUC52PreparedFramePrediction;
            if (bAIUC51Active && bUseUC55VariableFramePrediction)
            {
                AIUC55LaunchModel=MakeAIFrameModelUC55(AIUC51LaunchFrame);
                bAIUC55Active=AIUC55LaunchModel.IsValid();
            }
            AIProgressiveSpeed34310531=Move->Velocity.Size2D();
            AIResumeRetention34310534=GetPlayerProfileBalanceTurnSpeedRetention(AITurnAngleDegrees);
            AIProgressiveIncoming34310531=Move->Velocity.GetSafeNormal2D();
            AIProgressiveOrigin34310531=GetActorLocation();
            AIProgressiveFoot34310531=ProgressiveFoot34310531;
            AIProgressiveLastStep34310531=-1000.f;
            SoccerTurnMovement34310534::AcquireRotation(*this,bAIProgressiveRotationOwned34310531,
                bAIProgressiveOldOrient34310531,bAIProgressiveOldDesired34310531,bAIProgressiveOldControllerYaw34310531);
            // Cancel only navigation, keeping the live velocity. No teleport or
            // restoring a previously stopped velocity. The turn owns input.
            const TWeakObjectPtr<ASoccerBall> PlannedBallUC5=ControlledBall;
            const int32 PlannedRevisionUC5=bUC5?ControlledBall->GetTrajectoryRevision():-1;
            const FVector PlannedBallPositionUC5=bUC5?ControlledBall->GetActorLocation():FVector::ZeroVector;
            if (Path->GetStatus()!=EPathFollowingStatus::Idle)
                Path->AbortMove(*this,FPathFollowingResultFlags::ForcedScript,FAIRequestID::CurrentRequest,EPathFollowingVelocityMode::Keep);
            if (!bAIDribbleTurnAutoPassActive) return; // possible synchronous path callback
            if (!IsValid(ControlledBall) || !bAIIsPossessingBall ||
                (bUC5 && (!bAIProgressiveTurn34310531 || !IsValid(TurnAIController34310531) ||
                    GetController()!=TurnAIController34310531 || GetCharacterMovement()!=Move || !IsValid(Move) ||
                    !IsValid(Path) || Path->GetStatus()!=EPathFollowingStatus::Idle ||
                    PlannedBallUC5.Get()!=ControlledBall || ControlledBall->GetTrajectoryRevision()!=PlannedRevisionUC5 ||
                    FVector::DistSquared(PlannedBallPositionUC5,ControlledBall->GetActorLocation())>1.f ||
                    FVector::DistSquared(AIProgressiveOrigin34310531,GetActorLocation())>1.f)) ||
                FVector::Dist2D(Move->Velocity,AIProgressiveIncoming34310531*AIProgressiveSpeed34310531)>1.f)
            { CancelAIProgressiveTurn34310531(TEXT("NAV_CHANGED")); return; }
            ConsumeMovementInputVector();
            if (bLogAIProgressiveTurn34310531)
            {
                UE_LOG(LogTemp, Display, TEXT("[AIPhysics34310531] START turn=%u fast=%d p=%.0f"),TurnDiag3Id,bAIProgressiveStrong34310531?1:0,AIProgressiveSpeed34310531);
                UE_LOG(LogTemp, Display, TEXT("[AIPhysics34310531] PLAN turn=%u rate=%.2f foot=%.1f"),TurnDiag3Id,ProgressiveRate34310531,AIProgressiveFoot34310531);
            }
        }
    }
    if (!bAIProgressiveTurn34310531 && GetCharacterMovement()) GetCharacterMovement()->StopMovementImmediately();
    if (bAIProgressiveTurn34310531 && (!IsValid(ControlledBall) || !bAIIsPossessingBall))
    { CancelAIProgressiveTurn34310531(TEXT("LOST_CONTROL")); return; }

	// Unlike the legacy turn, the live ball is not attached or repositioned.
	// The animation now has to meet the physical ball at its impact time.
	ControlledBall->SetPossessed(false);
    // SetPossessed itself changes the revision: snapshot after releasing
    // the ball, so later changes during the montage can be distinguished.
    if (bAIUC51Active && bLogAIReachUC53 && SoccerAIReachTraceEnabledUC53() && IsValid(ControlledBall))
    {
        bAIUC53ObservedLaunch=true;
        AIUC53LaunchRevision=ControlledBall->GetTrajectoryRevision();
        AIUC53LaunchSerial=ControlledBall->GetTargetKickLaunchSerial();
    }

	const bool bStrongTurn =
		ForcedLocomotionSpeed >= AIStrongRunDribbleTurnForcedSpeed - 1.0f;
    float Marker34 = -1.f;
    const float AuthoredTurnImpactDelay = ResolveTurnImpactDelay34(TurnMontage,
        bStrongTurn, bTurnContactNotifyMode34, Marker34);
    if (bTurnContactNotifyMode34) TurnContactMontage34 = TurnMontage;
    if (bAIProgressiveTurn34310531 && !bTurnContactNotifyMode34)
    { CancelAIProgressiveTurn34310531(TEXT("NO_NOTIFY")); return; }
    if (bLogTurnContactNotify34 && TurnDiag3Id != 0)
    {
        UE_LOG(LogTemp, Display, TEXT("[KickDiag34] MODE turn=%u via=%s"), TurnDiag3Id,
            bTurnContactNotifyMode34 ? TEXT("NOTIFY") : TEXT("LEGACY"));
        UE_LOG(LogTemp, Display, TEXT("[KickDiag34] MARK turn=%u ms=%.1f scale=%.2f"),
            TurnDiag3Id, Marker34 < 0.f ? -1.f : Marker34 * 1000.f, TurnMontage->RateScale);
    }
    const float TurnMontagePlayRate = bAIProgressiveTurn34310531 ? ProgressiveRate34310531 :
        BuildAIKickMontagePhysicalPlayRate(ControlledBall,AuthoredTurnImpactDelay,false);
    if (TurnDiag3Id != 0)
    {
        SampleTurnDiag3(bAIProgressiveTurn34310531?TEXT("PROGRESSIVE"):TEXT("STOP"), ControlledBall, true);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag3] RATE id=%u auth=%.1f rate=%.2f max=%.2f"),
            TurnDiag3Id, AuthoredTurnImpactDelay * 1000.0f, TurnMontagePlayRate, AIKickMontageMaximumPhysicalPlayRate);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag3] CFG id=%u timing=%d frac=%.2f floor=%.1f"),
            TurnDiag3Id, bUseAIKickMontagePhysicalTiming ? 1 : 0,
            AIKickMontageContactWindowSafetyFraction, AIKickMontageMinimumPhysicalImpactDelay * 1000.0f);
    }
    BeginTurnMontageDiag32(TurnMontage, TurnMontagePlayRate);
	const float MontagePlayResult =
		PlayAnimMontage(TurnMontage, TurnMontagePlayRate);
    if (bTurnContactNotifyMode34 && MontagePlayResult > 0.f)
    {
        UAnimInstance* Anim34 = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
        if (IsValid(Anim34))
        {
            TurnContactAnim34 = Anim34;
            if (FAnimMontageInstance* Instance34 = Anim34->GetActiveInstanceForMontage(TurnMontage))
                TurnContactInstanceId34 = Instance34->GetInstanceID();
        }
        if (bLogTurnContactNotify34 && TurnDiag3Id != 0)
            UE_LOG(LogTemp, Display, TEXT("[KickDiag34] ARM turn=%u inst=%d"), TurnDiag3Id, TurnContactInstanceId34);
    }
    if (bAIUC51Active)
    {
        SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_UC51_ARM"),
            FString::Printf(TEXT("frameS=%.6f rate=%.3f foot=%.3f played=%d"),
                AIUC51LaunchFrame,ProgressiveRate34310531,ProgressiveFoot34310531,MontagePlayResult>0.f?1:0));
        SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_UC52_ARM"),
            FString::Printf(TEXT("prepared=%d applied=%d frameS=%.6f speed=%.3f firstLossCm=%.3f origin=%s incoming=%s"),
                bAIUC52PreparedLaunch?1:0,bAIUC52CorrectionActive?1:0,AIUC51LaunchFrame,AIProgressiveSpeed34310531,
                bAIUC52CorrectionActive?SoccerTurnPhysics341::PreparedFirstFrameLossUC52(
                    AIProgressiveSpeed34310531,AIUC51LaunchFrame,AIUC51LaunchFrame):0.f,
                *AIProgressiveOrigin34310531.ToString(),*AIProgressiveIncoming34310531.ToString()));
    }
    if (bUC5)
    {
        SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_UC5_ARM"),
            FString::Printf(TEXT("progressive=%d played=%d rate=%.3f foot=%.3f"),bAIProgressiveTurn34310531?1:0,
                MontagePlayResult>0.f?1:0,ProgressiveRate34310531,ProgressiveFoot34310531));
    }
    SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_ARM"),FString::Printf(TEXT("montage=%s played=%d progressive=%d markerS=%.6f rate=%.6f predictedFoot=%.6f"),*GetNameSafe(TurnMontage),MontagePlayResult>0.f?1:0,bAIProgressiveTurn34310531?1:0,Marker34,TurnMontagePlayRate,bAIProgressiveTurn34310531?AIProgressiveFoot34310531:-1.f));
    SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_TURN_CONTEXT"),FString::Printf(TEXT("target=%s direction=%s angle=%.6f horizontalSpeed=%.6f possession=%u"),*TargetLocation.ToString(),*SafeDesiredDirection.ToString(),AITurnAngleDegrees,HorizontalSpeed,AIPossessionSequence));
    if (bTurnContactNotifyMode34 && MontagePlayResult > 0.f)
        UAnimNotify_SoccerTurnContact34::CoordinateTurnBlendInUC2(GetMesh(), TurnMontage,
            TurnContactInstanceId34, TurnDiag3Id, Marker34, MontagePlayResult);
    SampleTurnMontageDiag32(TEXT("PLAY"));
    if (bTurnDiag32Observing)
    {
        UAnimInstance* PlayedAnim = TurnDiag32AnimInstance.Get();
        UE_LOG(LogTemp, Display, TEXT("[KickDiag32] PLAYRATE turn=%u actual=%.2f"), TurnDiag3Id,
            IsValid(PlayedAnim) ? PlayedAnim->Montage_GetPlayRate(TurnMontage) : -1.f);
    }

    if (TurnDiag3Id != 0 && bUseTurnPreparation31)
    {
        UAnimInstance* TurnAnim31 = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
        UE_LOG(LogTemp, Display, TEXT("[KickDiag31] PLAY turn=%u ret=%.3f active=%d"), TurnDiag3Id,
            MontagePlayResult, TurnAnim31 && TurnAnim31->Montage_IsActive(TurnMontage) ? 1 : 0);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag31] LIVE turn=%u %s"), TurnDiag3Id,
            *GetNameSafe(TurnAnim31 ? TurnAnim31->GetCurrentActiveMontage() : nullptr));
    }

	if (MontagePlayResult <= 0.0f)
	{
        if (TurnDiag3Id != 0)
        {
            bTurnDiag3PlayFailed = true;
            TurnDiag3ExpectedDelay = 0.0f;
            UE_LOG(LogTemp, Display, TEXT("[KickDiag3] PLAY_FAIL id=%u"), TurnDiag3Id);
        }
		if (bTrainingDribbleTurn6AM10)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Training6AM10] TURN MONTAGE FAILED montage=%s"), *GetNameSafe(TurnMontage));
		}
        if (bTurnContactNotifyMode34) CancelTurnContactImpact34(TEXT("PLAY_FAIL"));
        else PerformAIDribbleTurnAutoPassImpact();
		FinishAIDribbleTurnAutoPassAnimation();
		return;
	}

    const float TurnAssetScale34 = bTurnContactNotifyMode34 ? TurnMontage->RateScale : 1.f;
	const float MontageDuration =
		TurnMontage->GetPlayLength() /
		(FMath::Max(1.0f, TurnMontagePlayRate) * TurnAssetScale34);

	const float ImpactDelay =
		AuthoredTurnImpactDelay /
		FMath::Max(1.0f, TurnMontagePlayRate);

	const float FinishExtraDelay =
		bStrongTurn
		? AIStrongRunDribbleTurnFinishExtraDelay
		: AINormalRunDribbleTurnFinishExtraDelay;

	const float BaseActorRotationDuration =
		FMath::Max(
			bStrongTurn
			? AIStrongRunDribbleTurnQuickRotationDuration
			: AINormalRunDribbleTurnQuickRotationDuration,
			MontageDuration
		);
	const float ActorRotationDuration = FMath::Max(
		0.01f,
		BaseActorRotationDuration * GetPlayerProfileAgilityTurnDurationMultiplier()
	);

	StartAIDribbleTurnActorRotation(
		SafeDesiredDirection,
		ActorRotationDuration
	);

	GetWorldTimerManager().ClearTimer(AIDribbleTurnImpactTimerHandle);
	GetWorldTimerManager().ClearTimer(AIDribbleTurnFinishTimerHandle);

	const float SafeImpactDelay =
		FMath::Clamp(
			ImpactDelay,
			0.0f,
			MontageDuration
		);

    if (bAIProgressiveTurn34310531)
    {
        AIProgressiveBrake34310531=SoccerTurnPhysics341::BrakeDuration(.18f,SafeImpactDelay);
        if (bAIUC51Active && bLogAIReachUC53 && SoccerAIReachTraceEnabledUC53())
        {
            bAIUC55ReplayValid=bAIUC55Active;
            AIUC55ReplayFrame=GFrameCounter;
            AIUC55ReplayCount=1;
            AIUC55ReplayElapsed=0.f;
            AIUC55ReplayTravel=SoccerTurnFramePredictionUC55::FirstFrame(AIProgressiveSpeed34310531,
                AIUC51LaunchFrame,AIUC51LaunchFrame,bAIUC52CorrectionActive);
            SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_UC55_ARM"),
                FString::Printf(TEXT("active=%d launchFrameS=%.6f futureFrameS=%.6f history=%d friction=%.6f deceleration=%.3f subStepS=%.6f brakeS=%.6f"),
                    bAIUC55Active?1:0,AIUC51LaunchFrame,AIUC55LaunchModel.FutureFrame,AIUC55FrameHistory.Count,
                    AIUC55LaunchModel.Friction,AIUC55LaunchModel.Deceleration,AIUC55LaunchModel.SubStep,AIProgressiveBrake34310531));
            if (bAIUC55Active)
            {
                SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_UC551_ARM"),
                    FString::Printf(TEXT("active=%d launchFrameS=%.6f firstForecastS=%.6f futureFrameS=%.6f extraMs=%.3f history=%d"),
                        AIUC55LaunchModel.FirstFollowFrameUC551>AIUC55LaunchModel.FutureFrame?1:0,AIUC51LaunchFrame,
                        AIUC55LaunchModel.FirstFollowFrameUC551>0.f?AIUC55LaunchModel.FirstFollowFrameUC551:AIUC55LaunchModel.FutureFrame,
                        AIUC55LaunchModel.FutureFrame,1000.f*FMath::Max(0.f,AIUC55LaunchModel.FirstFollowFrameUC551-AIUC55LaunchModel.FutureFrame),
                        AIUC55FrameHistory.Count));
            }
        }
        AIResumeDuration34310534=MontageDuration;
        if (bLogAIProgressiveTurn34310531)
            UE_LOG(LogTemp, Display, TEXT("[AIPhysics34310531] BRAKE turn=%u ms=%.1f hit=%.1f"),TurnDiag3Id,AIProgressiveBrake34310531*1000.f,SafeImpactDelay*1000.f);
    }
    const float BackupDelay34 = SafeImpactDelay +
        (bTurnContactNotifyMode34 ? GetTurnContactWatchdogMargin34() : 0.f);
    const float FinishDelay34 = bTurnContactNotifyMode34
        ? FMath::Max(MontageDuration + FinishExtraDelay, BackupDelay34 + 0.01f)
        : MontageDuration + FinishExtraDelay;
    if (bLogTurnContactNotify34 && TurnDiag3Id != 0 && bTurnContactNotifyMode34)
        UE_LOG(LogTemp, Display, TEXT("[KickDiag34] PLAN turn=%u hit=%.1f backup=%.1f"),
            TurnDiag3Id, SafeImpactDelay * 1000.f, BackupDelay34 * 1000.f);
    if (TurnDiag3Id != 0)
    {
        TurnDiag3ExpectedDelay = SafeImpactDelay;
        UE_LOG(LogTemp, Display, TEXT("[KickDiag3] PLAN id=%u hit=%.1f end=%.1f"),
            TurnDiag3Id, SafeImpactDelay * 1000.0f, FinishDelay34 * 1000.0f);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag3] ROT id=%u yaw=%.1f dur=%.1f"),
            TurnDiag3Id, AIDribbleTurnActorTotalYawDelta, ActorRotationDuration * 1000.0f);
    }
	GetWorldTimerManager().SetTimer(
		AIDribbleTurnImpactTimerHandle,
		this,
		&ASoccerAICharacter::PerformAIDribbleTurnAutoPassImpact,
		BackupDelay34,
		false
	);

	GetWorldTimerManager().SetTimer(
		AIDribbleTurnFinishTimerHandle,
		this,
		&ASoccerAICharacter::FinishAIDribbleTurnAutoPassAnimation,
		FinishDelay34,
		false
	);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			0.8f,
			FColor::Cyan,
			TEXT("AI giro con autopase")
		);
	}
}

void ASoccerAICharacter::PerformAIDribbleTurnAutoPassImpact()
{
    if (!bAIDribbleTurnAutoPassActive || bAIDribbleTurnAutoPassHasImpactedBall) return;
    // A watchdog or finish fallback cannot bypass UC1 for a notify-driven turn.
    if (bTurnContactNotifyMode34 && !bTurnContactFromNotify34 && UAnimNotify_SoccerTurnContact34::IsDeferredContactEnabledUC1())
    {
        // Do not recurse into Finish from a finish fallback. Mark handled instead.
        CancelTurnContactImpact34(TEXT("UC1_NO_NOTIFY"));
        return;
    }
    FSoccerKickDiagScope1 KickDiagScope(this, PendingTurnIntentDiag1);

	// The timer may execute between character/controller ticks.
	if (ShouldCancelTrainingDribbleTurn6AM10())
	{
		CancelTrainingDribbleTurn6AM10();
		return;
	}
	if (bAIDribbleTurnAutoPassHasImpactedBall)
	{
		return;
	}

    if (TurnDiag3Id != 0)
    {
        ++TurnDiag3Attempt;
        const float Elapsed = GetWorld() ? GetWorld()->GetTimeSeconds() - TurnDiag3StartTime : 0.0f;
        const TCHAR* DiagSource = bTurnContactFromNotify34 ? TEXT("NOTIFY") :
            (bTurnDiag3PlayFailed ? TEXT("PLAY_FAIL") :
            (bTurnDiag3FinishFallback ? TEXT("FINISH") :
            (bTurnContactNotifyMode34 ? TEXT("WATCHDOG") : TEXT("TIMER"))));
        UE_LOG(LogTemp, Display, TEXT("[KickDiag3] IMPACT id=%u n=%u via=%s"),
            TurnDiag3Id, TurnDiag3Attempt, DiagSource);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag3] TIME id=%u ms=%.1f late=%.1f"),
            TurnDiag3Id, Elapsed * 1000.0f,
            TurnDiag3ExpectedDelay >= 0.0f ? (Elapsed - TurnDiag3ExpectedDelay) * 1000.0f : -1.0f);
        SampleTurnDiag3(TEXT("HIT"), IsValid(ControlledBall) ? ControlledBall : TurnDiagBall.Get(), true);
    }
    if (bAIProgressiveTurn34310531 && (!GetCharacterMovement() || !GetCharacterMovement()->IsMovingOnGround()))
    { CancelAIProgressiveTurn34310531(TEXT("ACTION")); return; }
    if (bTurnContactNotifyMode34)
    {
        if (const TCHAR* Reason34 = GetTurnContactCancelReason34())
        {
            if (bAIProgressiveTurn34310531) CancelAIProgressiveTurn34310531(Reason34);
            else CancelTurnContactImpact34(Reason34);
            return;
        }
        // Backup is only legal while the exact montage instance still plays.
        // An interrupted/finished montage must not kick belatedly from a timer.
        if (!IsTurnContactInstanceLive34())
        {
            if (bAIProgressiveTurn34310531) CancelAIProgressiveTurn34310531(TEXT("NO_LIVE_MONTAGE"));
            else CancelTurnContactImpact34(TEXT("NO_LIVE_MONTAGE"));
            return;
        }
        if (!bTurnContactFromNotify34 && bLogTurnContactNotify34 && TurnDiag3Id != 0)
            UE_LOG(LogTemp, Display, TEXT("[KickDiag34] BACKUP turn=%u inst=%d"), TurnDiag3Id, TurnContactInstanceId34);
    }
	if (!bAIIsPossessingBall || !IsValid(ControlledBall))
	{
        ResultTurnDiag3(TEXT("LOST_CONTROL"));
        if (!bTurnDiagMissLogged && TurnDiagBall.IsValid())
        {
            TurnDiagBall->LogKickMissDiag1(this, PendingTurnIntentDiag1, TEXT("TURN_LOST_CONTROL"));
            bTurnDiagMissLogged = true;
        }
		return;
	}

    const bool bWithinTurnReachUC53=IsBallWithinAIKickPhysicalContact(ControlledBall);
    TraceAILiveReachUC53(bWithinTurnReachUC53);
    TraceAIPositionUC55(bWithinTurnReachUC53);
	if (!bWithinTurnReachUC53)
	{
        if (bAIProgressiveTurn34310531) { CancelAIProgressiveTurn34310531(TEXT("REACH")); return; }
        ResultTurnDiag3(TEXT("TURN_CONTACT"));
		if (!bTurnDiagMissLogged)
            ControlledBall->LogKickMissDiag1(this, PendingTurnIntentDiag1, TEXT("TURN_CONTACT"));
        bTurnDiagMissLogged = true;
		bAIDribbleTurnAutoPassHasImpactedBall = true;
		ReleaseAIBall(false);
		return;
	}

    if (bAIProgressiveTurn34310531)
    {
        if (!bTurnContactFromNotify34) { CancelAIProgressiveTurn34310531(TEXT("NO_NOTIFY")); return; }
        ReportAIProgressiveImpact34310531();
    }
    const bool bUC3 = SoccerContactGeometryUC3::ShouldEnforceMatchTurn(this, ControlledBall);
    const bool bStrictFoot = bAIProgressiveTurn34310531 || bUC3;
    SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_CONTACT_ROUTE"),FString::Printf(TEXT("progressive=%d strictFootGate=%d uc3=%d"),bAIProgressiveTurn34310531?1:0,bStrictFoot?1:0,bUC3?1:0));
    if (bStrictFoot)
    {
        float L=-1.f, R=-1.f;
        const bool bFoot=HasAISharedDestinationFoot34310535(ControlledBall,L,R);
        const float Limit=SoccerContactGeometryUC3::ContactLimit(ControlledBall,SoccerContactGeometryUC3::DefaultFootExtra);
        if (bLogAIProgressiveTurn34310531 && bAIProgressiveTurn34310531)
            UE_LOG(LogTemp, Display, TEXT("[AIPhysics34310531] FOOT turn=%u l=%.1f r=%.1f lim=%.1f"),TurnDiag3Id,L,R,Limit);
        SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_FOOT"),FString::Printf(TEXT("accepted=%d left=%.6f right=%.6f limit=%.6f"),bFoot?1:0,L,R,Limit));
        if (bUC3)
        {
            SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("UC3_FOOT"),FString::Printf(TEXT("route=AI_TURN accepted=%d left=%.6f right=%.6f limit=%.6f notify=%d progressive=%d"),bFoot?1:0,L,R,Limit,bTurnContactFromNotify34?1:0,bAIProgressiveTurn34310531?1:0));
            UE_LOG(LogTemp,Display,TEXT("[UC3] AI turn=%u ok=%d L=%.1f R=%.1f lim=%.1f"),TurnDiag3Id,bFoot?1:0,L,R,Limit);
        }
        if (!bFoot)
        {
            // Mark handled in both branches. Neither finish nor watchdog can
            // retry a rejected impact. The existing AI re-evaluation remains.
            if (bAIProgressiveTurn34310531) CancelAIProgressiveTurn34310531(bUC3?TEXT("UC3_FOOT"):TEXT("FOOT"));
            else CancelTurnContactImpact34(TEXT("UC3_FOOT"));
            return;
        }
    }
    ResultTurnDiag3(TEXT("CONTACT_OK"));
	bAIDribbleTurnAutoPassHasImpactedBall = true;
    // A handled contact is not necessarily a physical launch. Keep the old
    // release semantics during Execute; arm the resume only after confirmation.
    const bool bUC5=UseUC5PlannedAITurnContact();
    TWeakObjectPtr<ASoccerBall> ResumeBall34310534=ControlledBall;
    const uint32 ResumeSerial34310534=ControlledBall->GetTargetKickLaunchSerial();

	AIDribbleTurnCurrentDirection =
		ActiveAIDribbleTurnDirection;

    bTurnDiag3InImpact = TurnDiag3Id != 0;
	ExecuteAIAutoPassImmediate(
		ActiveAIDribbleTurnAutoPassTargetLocation,
		ActiveAIDribbleTurnAutoPassHorizontalSpeed,
		ActiveAIDribbleTurnAutoPassMinTravelTime,
		ActiveAIDribbleTurnAutoPassMaxTravelTime,
		false
	);
    bTurnDiag3InImpact = false;
    if (bUC5)
    {
        const bool bLaunchedUC5=ResumeBall34310534.IsValid() &&
            ResumeBall34310534->GetTargetKickLaunchSerial()!=ResumeSerial34310534;
        SOCCER_TRACE_EVENT83(this,TurnDiag3Id,TurnContactInstanceId34,TEXT("AI_UC5_LAUNCH"),
            FString::Printf(TEXT("launched=%d serialBefore=%u serialAfter=%u result=%s"),bLaunchedUC5?1:0,
                ResumeSerial34310534,ResumeBall34310534.IsValid()?ResumeBall34310534->GetTargetKickLaunchSerial():ResumeSerial34310534,
                TurnDiag3LastResult));
    }
    ArmAIProgressiveResume34310534(ResumeBall34310534.Get(),ResumeSerial34310534);
    if (!bAIProgressiveResume34310534 && !bIsAIDribbleTurnActorRotating) RestoreAIProgressiveRotation34310531();
}

void ASoccerAICharacter::FinishAIDribbleTurnAutoPassAnimation()
{
    if (!bAIDribbleTurnAutoPassActive) return;
    // The finish timer may run before the next character/controller tick.
    // Revalidate once before handing off. Cancel clears the resume flag
    // before calling Finish, so this cannot recurse indefinitely.
    ValidateAIProgressiveResume34310534();
    if (!bAIDribbleTurnAutoPassActive) return;
    // Do not recursively enter Finish from an experimental late fallback.
    if (bAIProgressiveTurn34310531 && !bAIDribbleTurnAutoPassHasImpactedBall)
        CancelTurnContactImpact34(TEXT("NO_NOTIFY"));
	if (!bAIDribbleTurnAutoPassHasImpactedBall)
	{
        bTurnDiag3FinishFallback = true;
		PerformAIDribbleTurnAutoPassImpact();
        bTurnDiag3FinishFallback = false;
	}

    if (bAIProgressiveResume34310534 && bLogAISharedTurnResume34310534)
        UE_LOG(LogTemp,Display,TEXT("[AIResume34310534] END turn=%u p=%.0f follow=%d"),TurnDiag3Id,GetVelocity().Size2D(),bAIAutoPassActive?1:0);
    if (bAIProgressiveTurn34310531 && bLogAIProgressiveTurn34310531)
        UE_LOG(LogTemp, Display, TEXT("[AIPhysics34310531] END turn=%u follow=%d"),TurnDiag3Id,bAIAutoPassActive?1:0);
    ResetAIProgressiveTurn34310531();
    EndTurnDiag3();
    ResetTurnContact34();
	TurnDiagBall.Reset();
    bAIDribbleTurnAutoPassActive = false;
	bAIDribbleTurnAutoPassHasImpactedBall = false;
	bTrainingDribbleTurn6AM10 = false;
	TrainingDribbleTurnMontage6AM10 = nullptr;

	ActiveAIDribbleTurnDirection = FVector::ZeroVector;
	ActiveAIDribbleTurnAutoPassTargetLocation = FVector::ZeroVector;

	ActiveAIDribbleTurnAutoPassHorizontalSpeed = 0.0f;
	ActiveAIDribbleTurnAutoPassMinTravelTime = 0.0f;
	ActiveAIDribbleTurnAutoPassMaxTravelTime = 0.0f;

	ActiveAIDribbleTurnForcedLocomotionSpeed = 0.0f;

	bIsAIDribbleTurnActorRotating = false;

	AIDribbleTurnActorRotationElapsedTime = 0.0f;
	AIDribbleTurnActorRotationCurrentDuration = 0.0f;
	AIDribbleTurnActorTotalYawDelta = 0.0f;

	GetWorldTimerManager().ClearTimer(AIDribbleTurnImpactTimerHandle);
	GetWorldTimerManager().ClearTimer(AIDribbleTurnFinishTimerHandle);
}

void ASoccerAICharacter::StartAIDribbleTurnActorRotation(
	const FVector& DesiredDirection,
	float Duration
)
{
	FVector SafeDirection =
		DesiredDirection;

	SafeDirection.Z = 0.0f;
	SafeDirection =
		SafeDirection.GetSafeNormal();

	if (SafeDirection.IsNearlyZero())
	{
		return;
	}

	AIDribbleTurnActorStartRotation =
		GetActorRotation();

	AIDribbleTurnActorTargetRotation =
		SafeDirection.Rotation();

	AIDribbleTurnActorTargetRotation.Pitch = 0.0f;
	AIDribbleTurnActorTargetRotation.Roll = 0.0f;

	AIDribbleTurnActorTotalYawDelta =
		FMath::FindDeltaAngleDegrees(
			AIDribbleTurnActorStartRotation.Yaw,
			AIDribbleTurnActorTargetRotation.Yaw
		);

	AIDribbleTurnActorRotationElapsedTime = 0.0f;

	AIDribbleTurnActorRotationCurrentDuration =
		FMath::Max(
			0.01f,
			Duration
		);

	bIsAIDribbleTurnActorRotating = true;
}

void ASoccerAICharacter::UpdateAIDribbleTurnActorRotation(float DeltaTime)
{
	if (!bIsAIDribbleTurnActorRotating)
	{
		return;
	}

	if (DeltaTime <= 0.0f)
	{
		return;
	}

    if (bAIProgressiveTurn34310531 && GetWorld())
    {
        const float E=FMath::Max(0.f,GetWorld()->GetTimeSeconds()-AIProgressiveStart34310531);
        const float Quick=bAIProgressiveStrong34310531?AIStrongRunDribbleTurnQuickRotationDuration:AINormalRunDribbleTurnQuickRotationDuration;
        const float Total=FMath::Max(Quick,AIDribbleTurnActorRotationCurrentDuration);
        FRotator Rot=AIDribbleTurnActorStartRotation;
        Rot.Pitch=Rot.Roll=0.f;
        Rot.Yaw+=SoccerTurnPhysics341::TurnYawDelta(AIDribbleTurnActorTotalYawDelta,E,Total,Quick,bAIProgressiveStrong34310531?90.f:45.f);
        SetActorRotation(Rot);
        if (E>=Total)
        {
            bIsAIDribbleTurnActorRotating=false;
            // If contact has happened, give steering rotation back to the AI.
            if (bAIDribbleTurnAutoPassHasImpactedBall && !bAIProgressiveResume34310534) RestoreAIProgressiveRotation34310531();
        }
        return;
    }
	AIDribbleTurnActorRotationElapsedTime += DeltaTime;

	const float Alpha =
		FMath::Clamp(
			AIDribbleTurnActorRotationElapsedTime /
			AIDribbleTurnActorRotationCurrentDuration,
			0.0f,
			1.0f
		);

	const float SmoothAlpha =
		FMath::SmoothStep(
			0.0f,
			1.0f,
			Alpha
		);

	FRotator NewRotation =
		AIDribbleTurnActorStartRotation;

	NewRotation.Pitch = 0.0f;
	NewRotation.Roll = 0.0f;

	NewRotation.Yaw =
		AIDribbleTurnActorStartRotation.Yaw +
		AIDribbleTurnActorTotalYawDelta * SmoothAlpha;

	SetActorRotation(NewRotation);

	if (Alpha >= 1.0f)
	{
		bIsAIDribbleTurnActorRotating = false;

		SetActorRotation(
			AIDribbleTurnActorTargetRotation
		);
	}
}

float ASoccerAICharacter::GetAIPlayerEnergyPercent() const
{
	if (MaxAIPlayerEnergy <= 0.0f)
	{
		return 0.0f;
	}

	return FMath::Clamp(
		AIPlayerEnergy / MaxAIPlayerEnergy,
		0.0f,
		1.0f
	);
}

void ASoccerAICharacter::ResetRuntimeStateForIncomingSubstitute()
{
	ReleaseAIBall();
	ClearAIAutoPassState();
	ClearAIAerialHeaderDecision();
	ClearScriptedLocomotionVelocity();
	AIPlayerEnergy = FMath::Max(0.0f, MaxAIPlayerEnergy);
	Super::ResetRuntimeStateForIncomingSubstitute();
	RequestAIMovementReevaluation();
}

void ASoccerAICharacter::RequestAIMovementReevaluation()
{
	bAIMovementReevaluationRequested = true;
}

void ASoccerAICharacter::RequestAIMovementMode(
	ESoccerAIMovementMode NewMovementMode,
	ESoccerAIMovementReason NewMovementReason,
	bool bForceUpdate
)
{
	const ESoccerAIMovementMode LimitedMovementMode =
		LimitAIMovementModeByEnergy(
			NewMovementMode,
			NewMovementReason
		);

	if (
		!bForceUpdate &&
		CurrentAIMovementMode == LimitedMovementMode &&
		CurrentAIMovementReason == NewMovementReason
		)
	{
		return;
	}

	CurrentAIMovementMode = LimitedMovementMode;
	CurrentAIMovementReason = NewMovementReason;

	LastAIMovementDecisionTime =
		GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;

	bAIMovementReevaluationRequested = false;

	UpdateAIMovementSpeed();
}

void ASoccerAICharacter::SetTrainingRunSpeedMultiplier6AL63(float Multiplier)
{
	TrainingRunSpeedMultiplier6AL63 = FMath::Clamp(Multiplier, 1.0f, 1.5f);
	UpdateAIMovementSpeed();
}

void ASoccerAICharacter::UpdateAIMovementModeForOrder(
	ESoccerAIOrder CurrentOrder,
	const FVector& DesiredMoveLocation,
	bool bHasDesiredMoveLocation
)
{
	if (
		ShouldKeepCurrentAIMovementDecision(
			CurrentOrder,
			DesiredMoveLocation,
			bHasDesiredMoveLocation
		)
		)
	{
		return;
	}

	ESoccerAIMovementMode DesiredMode =
		ESoccerAIMovementMode::Run;

	ESoccerAIMovementReason DesiredReason =
		ESoccerAIMovementReason::NormalPlay;

	ChooseAIMovementModeAndReasonForOrder(
		CurrentOrder,
		DesiredMoveLocation,
		bHasDesiredMoveLocation,
		DesiredMode,
		DesiredReason
	);

	DesiredMode =
		LimitAIMovementModeByEnergy(
			DesiredMode,
			DesiredReason
		);

	ApplyAIMovementDecision(
		DesiredMode,
		DesiredReason,
		CurrentOrder,
		DesiredMoveLocation,
		bHasDesiredMoveLocation
	);
}

bool ASoccerAICharacter::ShouldKeepCurrentAIMovementDecision(
	ESoccerAIOrder CurrentOrder,
	const FVector& DesiredMoveLocation,
	bool bHasDesiredMoveLocation
) const
{
	if (bAIMovementReevaluationRequested)
	{
		return false;
	}

	UWorld* World = GetWorld();

	const float CurrentTime =
		World != nullptr
		? World->GetTimeSeconds()
		: 0.0f;

	if (
		CurrentTime - LastAIMovementDecisionTime >=
		AIMovementPassiveReviewInterval
		)
	{
		return false;
	}

	if (LastAIMovementOrderAtDecision != CurrentOrder)
	{
		return false;
	}

	if (bHadAIMovementTargetAtDecision != bHasDesiredMoveLocation)
	{
		return false;
	}

	if (bHasDesiredMoveLocation)
	{
		const float TargetShiftDistance =
			FVector::Dist2D(
				LastAIMovementTargetLocation,
				DesiredMoveLocation
			);

		if (
			TargetShiftDistance >=
			AIMovementTargetShiftReevaluationDistance
			)
		{
			return false;
		}

		const float DistanceToTarget =
			FVector::Dist2D(
				GetActorLocation(),
				DesiredMoveLocation
			);

		if (
			DistanceToTarget <= AIMovementTargetReachedDistance &&
			CurrentAIMovementMode != ESoccerAIMovementMode::Walk &&
			CurrentAIMovementMode != ESoccerAIMovementMode::Jog
			)
		{
			return false;
		}
	}

	if (
		CurrentAIMovementMode == ESoccerAIMovementMode::FastRun &&
		!IsAIMovementEmergencyReason(CurrentAIMovementReason) &&
		GetAIPlayerEnergyPercent() < AINormalFastRunMinimumEnergyPercent
		)
	{
		return false;
	}

	return true;
}

void ASoccerAICharacter::ApplyAIMovementDecision(
	ESoccerAIMovementMode NewMovementMode,
	ESoccerAIMovementReason NewMovementReason,
	ESoccerAIOrder CurrentOrder,
	const FVector& DesiredMoveLocation,
	bool bHasDesiredMoveLocation
)
{
	CurrentAIMovementMode = NewMovementMode;
	CurrentAIMovementReason = NewMovementReason;

	LastAIMovementOrderAtDecision = CurrentOrder;
	LastAIMovementTargetLocation = DesiredMoveLocation;
	bHadAIMovementTargetAtDecision = bHasDesiredMoveLocation;

	LastAIMovementDecisionTime =
		GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;

	bAIMovementReevaluationRequested = false;

	UpdateAIMovementSpeed();
}

void ASoccerAICharacter::ChooseAIMovementModeAndReasonForOrder(
	ESoccerAIOrder CurrentOrder,
	const FVector& DesiredMoveLocation,
	bool bHasDesiredMoveLocation,
	ESoccerAIMovementMode& OutMovementMode,
	ESoccerAIMovementReason& OutMovementReason
) const
{
	const float DistanceToTarget =
		bHasDesiredMoveLocation
		? FVector::Dist2D(
			GetActorLocation(),
			DesiredMoveLocation
		)
		: 0.0f;

	const bool bShortMove =
		bHasDesiredMoveLocation &&
		DistanceToTarget <= AIMovementShortDistance;

	const bool bMediumMove =
		bHasDesiredMoveLocation &&
		DistanceToTarget <= AIMovementMediumDistance;

	const bool bLongMove =
		bHasDesiredMoveLocation &&
		DistanceToTarget >= AIMovementLongDistance;

	if (bAIAutoPassActive)
	{
		OutMovementMode = ESoccerAIMovementMode::FastRun;
		OutMovementReason = ESoccerAIMovementReason::ChaseOwnAutoPass;
		return;
	}

	if (GetPlayerRole() == ESoccerPlayerRole::Goalkeeper)
	{
		if (
			CurrentOrder == ESoccerAIOrder::ChaseBall ||
			CurrentOrder == ESoccerAIOrder::PressBall
			)
		{
			OutMovementMode =
				bShortMove
				? ESoccerAIMovementMode::Run
				: ESoccerAIMovementMode::FastRun;

			OutMovementReason =
				ESoccerAIMovementReason::GoalkeeperEmergency;

			return;
		}
	}

	switch (CurrentOrder)
	{
	case ESoccerAIOrder::ChaseBall:
	case ESoccerAIOrder::AttackRecoverBall:
		OutMovementMode =
			bShortMove
			? ESoccerAIMovementMode::Run
			: ESoccerAIMovementMode::FastRun;

		OutMovementReason =
			ESoccerAIMovementReason::FreeBallRace;

		return;

	case ESoccerAIOrder::PressBall:
		OutMovementMode =
			bShortMove
			? ESoccerAIMovementMode::Run
			: ESoccerAIMovementMode::FastRun;

		OutMovementReason =
			ESoccerAIMovementReason::PressBallCarrier;

		return;

	case ESoccerAIOrder::AttackRunIntoSpace:
		OutMovementMode =
			bMediumMove
			? ESoccerAIMovementMode::Run
			: ESoccerAIMovementMode::FastRun;

		OutMovementReason =
			ESoccerAIMovementReason::AttackRunIntoSpace;

		return;

	case ESoccerAIOrder::AttackSupportForward:
	case ESoccerAIOrder::AttackWideSupport:
		OutMovementMode =
			bShortMove
			? ESoccerAIMovementMode::Jog
			: ESoccerAIMovementMode::Run;

		OutMovementReason =
			ESoccerAIMovementReason::NormalPlay;

		return;

	case ESoccerAIOrder::DefendProtectGoalLane:
	case ESoccerAIOrder::DefendCoverCenter:
	case ESoccerAIOrder::DefendCompactShape:
	case ESoccerAIOrder::DefendMarkDangerousReceiver:
		if (bLongMove)
		{
			OutMovementMode =
				ESoccerAIMovementMode::FastRun;

			OutMovementReason =
				ESoccerAIMovementReason::DefensiveEmergencyRecovery;

			return;
		}

		if (bMediumMove)
		{
			OutMovementMode =
				ESoccerAIMovementMode::Run;

			OutMovementReason =
				ESoccerAIMovementReason::NormalPlay;

			return;
		}

		OutMovementMode =
			bShortMove
			? ESoccerAIMovementMode::Walk
			: ESoccerAIMovementMode::Jog;

		OutMovementReason =
			ESoccerAIMovementReason::ShapeSupport;

		return;

	case ESoccerAIOrder::AttackSupportShort:
	case ESoccerAIOrder::AttackRestDefense:
	case ESoccerAIOrder::AttackCompensateCover:
	case ESoccerAIOrder::SupportBall:
	case ESoccerAIOrder::MaintainTeamShape:
	case ESoccerAIOrder::ReturnHome:
		if (bShortMove)
		{
			OutMovementMode =
				ESoccerAIMovementMode::Walk;

			OutMovementReason =
				ESoccerAIMovementReason::NearbyReposition;

			return;
		}

		if (bMediumMove)
		{
			OutMovementMode =
				ESoccerAIMovementMode::Jog;

			OutMovementReason =
				ESoccerAIMovementReason::ShapeSupport;

			return;
		}

		OutMovementMode =
			ESoccerAIMovementMode::Run;

		OutMovementReason =
			ESoccerAIMovementReason::NormalPlay;

		return;

	default:
		break;
	}

	if (bShortMove)
	{
		OutMovementMode =
			ESoccerAIMovementMode::Walk;

		OutMovementReason =
			ESoccerAIMovementReason::NearbyReposition;

		return;
	}

	if (bMediumMove)
	{
		OutMovementMode =
			ESoccerAIMovementMode::Jog;

		OutMovementReason =
			ESoccerAIMovementReason::ShapeSupport;

		return;
	}

	OutMovementMode =
		ESoccerAIMovementMode::Run;

	OutMovementReason =
		ESoccerAIMovementReason::NormalPlay;
}

bool ASoccerAICharacter::IsAIMovementEmergencyReason(
	ESoccerAIMovementReason MovementReason
) const
{
	return
		MovementReason == ESoccerAIMovementReason::FreeBallRace ||
		MovementReason == ESoccerAIMovementReason::PressBallCarrier ||
		MovementReason == ESoccerAIMovementReason::DefensiveEmergencyRecovery ||
		MovementReason == ESoccerAIMovementReason::ChaseOwnAutoPass ||
		MovementReason == ESoccerAIMovementReason::GoalkeeperEmergency;
}

ESoccerAIMovementMode ASoccerAICharacter::LimitAIMovementModeByEnergy(
	ESoccerAIMovementMode DesiredMode,
	ESoccerAIMovementReason DesiredReason
) const
{
	if (DesiredMode != ESoccerAIMovementMode::FastRun)
	{
		return DesiredMode;
	}

	const float EnergyPercent =
		GetAIPlayerEnergyPercent();

	const bool bEmergency =
		IsAIMovementEmergencyReason(DesiredReason);

	if (bEmergency)
	{
		if (EnergyPercent < AIEmergencyFastRunMinimumEnergyPercent)
		{
			return ESoccerAIMovementMode::Run;
		}

		return ESoccerAIMovementMode::FastRun;
	}

	if (EnergyPercent < AINormalFastRunMinimumEnergyPercent)
	{
		return ESoccerAIMovementMode::Run;
	}

	return ESoccerAIMovementMode::FastRun;
}

void ASoccerAICharacter::ApplyPlayerProfilePhysicalTuning()
{
	if (!bPlayerProfilePhysicalBaselineCaptured)
	{
		PlayerProfileBaselineWalkSpeed = WalkSpeed;
		PlayerProfileBaselineJogSpeed = JogSpeed;
		PlayerProfileBaselineRunSpeed = RunSpeed;
		PlayerProfileBaselineFastRunSpeed = FastRunSpeed;
		PlayerProfileBaselineFastRunMinimumSpeed = AIFastRunMinimumSpeed;
		bPlayerProfilePhysicalBaselineCaptured = true;
	}

	const float PaceMultiplier = GetPlayerProfilePaceSpeedMultiplier();

	WalkSpeed = PlayerProfileBaselineWalkSpeed * PaceMultiplier;
	JogSpeed = PlayerProfileBaselineJogSpeed * PaceMultiplier;
	RunSpeed = PlayerProfileBaselineRunSpeed * PaceMultiplier;
	FastRunSpeed = PlayerProfileBaselineFastRunSpeed * PaceMultiplier;
	AIFastRunMinimumSpeed =
		PlayerProfileBaselineFastRunMinimumSpeed * PaceMultiplier;

	if (UCharacterMovementComponent* ProfileCharacterMovement = GetCharacterMovement())
	{
		ProfileCharacterMovement->bRequestedMoveUseAcceleration = true;
		const bool bRunning = CurrentAIMovementMode == ESoccerAIMovementMode::Run ||
			CurrentAIMovementMode == ESoccerAIMovementMode::FastRun;
		ProfileCharacterMovement->MaxWalkSpeed =
			GetAIBaseSpeedForMode(CurrentAIMovementMode) *
			(bRunning ? TrainingRunSpeedMultiplier6AL63 : 1.0f);
	}

	if (HasPlayerProfile())
	{
		UE_LOG(
			LogTemp,
			Display,
			TEXT("[PlayerProfile] AI %s applied: Pace=%d Acceleration=%d Stamina=%d Recovery=%d Strength=%d Agility=%d Balance=%d BallControl=%d Dribbling=%d Pass=%d ShotAcc=%d ShotPower=%d Tackling=%d Aerial=%d Composure=%d OffBall=%d Decision=%d DefReaction=%d Anticipation=%d DefPosition=%d Marking=%d GKReflex=%d GKPosition=%d GKHandling=%d GKDiving=%d GKDistribution=%d, FastRun=%.1f, MaxAcceleration=%.1f."),
			*GetPlayerProfileId().ToString(),
			GetPlayerProfile()->Attributes.Physical.Pace,
			GetPlayerProfile()->Attributes.Physical.Acceleration,
			GetPlayerProfile()->Attributes.Physical.Stamina,
			GetPlayerProfile()->Attributes.Physical.StaminaRecovery,
			GetPlayerProfile()->Attributes.Physical.Strength,
			GetPlayerProfile()->Attributes.Physical.Agility,
			GetPlayerProfile()->Attributes.Physical.Balance,
			GetPlayerProfile()->Attributes.Technical.BallControl,
			GetPlayerProfile()->Attributes.Technical.Dribbling,
			GetPlayerProfile()->Attributes.Technical.PassingAccuracy,
			GetPlayerProfile()->Attributes.Technical.ShootingAccuracy,
			GetPlayerProfile()->Attributes.Technical.ShotPower,
			GetPlayerProfile()->Attributes.Technical.Tackling,
			GetPlayerProfile()->Attributes.Technical.AerialAbility,
			GetPlayerProfile()->Attributes.Tactical.Composure,
			GetPlayerProfile()->Attributes.Tactical.OffBallPositioning,
			GetPlayerProfile()->Attributes.Tactical.DecisionMaking,
			GetPlayerProfile()->Attributes.Tactical.DefensiveReaction,
			GetPlayerProfile()->Attributes.Tactical.Anticipation,
			GetPlayerProfile()->Attributes.Tactical.DefensivePositioning,
			GetPlayerProfile()->Attributes.Tactical.Marking,
			GetPlayerProfile()->Attributes.Goalkeeper.Reflexes,
			GetPlayerProfile()->Attributes.Goalkeeper.Positioning,
			GetPlayerProfile()->Attributes.Goalkeeper.Handling,
			GetPlayerProfile()->Attributes.Goalkeeper.Diving,
			GetPlayerProfile()->Attributes.Goalkeeper.Distribution,
			FastRunSpeed,
			GetCharacterMovement() != nullptr ? GetCharacterMovement()->MaxAcceleration : 0.0f
		);
	}
}

void ASoccerAICharacter::OnPlayerProfileChangedForMatch()
{
	ApplyPlayerProfilePhysicalTuning();
}

float ASoccerAICharacter::GetAIBaseSpeedForMode(
	ESoccerAIMovementMode MovementMode
) const
{
	switch (MovementMode)
	{
	case ESoccerAIMovementMode::Walk:
		return WalkSpeed;

	case ESoccerAIMovementMode::Jog:
		return JogSpeed;

	case ESoccerAIMovementMode::Run:
		return RunSpeed;

	case ESoccerAIMovementMode::FastRun:
		return FastRunSpeed;

	default:
		return RunSpeed;
	}
}


float ASoccerAICharacter::GetEnergyAdjustedAIFastRunSpeed() const
{
	const float SafeMaxEnergy =
		FMath::Max(
			1.0f,
			MaxAIPlayerEnergy
		);

	const float FullSpeedEnergy =
		FMath::Clamp(
			AIFastRunFullSpeedEnergy,
			0.0f,
			SafeMaxEnergy
		);

	const float MinimumSpeedEnergy =
		FMath::Clamp(
			AIFastRunMinimumSpeedEnergy,
			0.0f,
			FullSpeedEnergy
		);

	if (AIPlayerEnergy >= FullSpeedEnergy)
	{
		return FastRunSpeed;
	}

	if (AIPlayerEnergy <= MinimumSpeedEnergy)
	{
		return AIFastRunMinimumSpeed;
	}

	const float EnergyRange =
		FMath::Max(
			0.01f,
			FullSpeedEnergy - MinimumSpeedEnergy
		);

	const float Alpha =
		(AIPlayerEnergy - MinimumSpeedEnergy) / EnergyRange;

	return FMath::Lerp(
		AIFastRunMinimumSpeed,
		FastRunSpeed,
		Alpha
	);
}

void ASoccerAICharacter::UpdateAIMovementSpeed()
{
	if (GetCharacterMovement() == nullptr)
	{
		return;
	}

	float NewMaxWalkSpeed =
		GetAIBaseSpeedForMode(CurrentAIMovementMode);

	if (CurrentAIMovementMode == ESoccerAIMovementMode::FastRun)
	{
		NewMaxWalkSpeed =
			GetEnergyAdjustedAIFastRunSpeed();
	}

	// Keep the training-only advantage when stamina or AI movement mode
	// recalculates speed each tick. Walk/Jog, tackling and kick physics
	// retain their usual values.
	if (CurrentAIMovementMode == ESoccerAIMovementMode::Run ||
		CurrentAIMovementMode == ESoccerAIMovementMode::FastRun)
	{
		NewMaxWalkSpeed *= TrainingRunSpeedMultiplier6AL63;
	}
	GetCharacterMovement()->MaxWalkSpeed = NewMaxWalkSpeed;
}

void ASoccerAICharacter::UpdateAIPlayerEnergy(float DeltaTime)
{
	if (DeltaTime <= 0.0f || MaxAIPlayerEnergy <= 0.0f)
	{
		return;
	}

	const bool bIsMoving =
		GetVelocity().Size2D() > AIEnergyMovingSpeedThreshold;

	float EnergyChangePerSecond =
		AIIdleEnergyRecoveryPerSecond;

	if (bIsMoving)
	{
		switch (CurrentAIMovementMode)
		{
		case ESoccerAIMovementMode::FastRun:
			EnergyChangePerSecond =
				-AIFastRunEnergyDrainPerSecond;
			break;

		case ESoccerAIMovementMode::Run:
			EnergyChangePerSecond =
				-AIRunEnergyDrainPerSecond;
			break;

		case ESoccerAIMovementMode::Jog:
			EnergyChangePerSecond =
				AIJogEnergyRecoveryPerSecond;
			break;

		case ESoccerAIMovementMode::Walk:
			EnergyChangePerSecond =
				AIWalkEnergyRecoveryPerSecond;
			break;

		default:
			break;
		}
	}

	if (EnergyChangePerSecond < 0.0f)
	{
		EnergyChangePerSecond *= GetPlayerProfileStaminaDrainMultiplier();
	}
	else if (EnergyChangePerSecond > 0.0f)
	{
		EnergyChangePerSecond *= GetPlayerProfileStaminaRecoveryMultiplier();
	}

	AIPlayerEnergy =
		FMath::Clamp(
			AIPlayerEnergy + EnergyChangePerSecond * DeltaTime,
			0.0f,
			MaxAIPlayerEnergy
		);

	UpdateAIMovementSpeed();

	if (
		CurrentAIMovementMode == ESoccerAIMovementMode::FastRun &&
		CurrentAIMovementReason != ESoccerAIMovementReason::ChaseOwnAutoPass
		)
	{
		const ESoccerAIMovementMode LimitedMode =
			LimitAIMovementModeByEnergy(
				CurrentAIMovementMode,
				CurrentAIMovementReason
			);

		if (LimitedMode != CurrentAIMovementMode)
		{
			CurrentAIMovementMode = LimitedMode;
			UpdateAIMovementSpeed();
		}
	}
}

//arquero
bool ASoccerAICharacter::IsGoalkeeperActionActive() const
{
	return bGoalkeeperActionActive;
}

ESoccerGoalkeeperAction ASoccerAICharacter::GetCurrentGoalkeeperAction() const
{
	return CurrentGoalkeeperAction;
}

void ASoccerAICharacter::ClearGoalkeeperAction()
{
	ResetGoalkeeperSaveCurveMotion();

	GoalkeeperSaveAdaptiveLateralScale = 1.0f;
	GoalkeeperSaveAdaptiveLateralMaximumExtraDistance = 0.0f;
	ClearGoalkeeperSaveNearPerfectContactCorrection();

	bGoalkeeperActionActive = false;

	CurrentGoalkeeperAction =
		ESoccerGoalkeeperAction::None;

	GoalkeeperActionEndTime = -1000.0f;
}

void ASoccerAICharacter::UpdateGoalkeeperActionState()
{
	if (!bGoalkeeperActionActive)
	{
		return;
	}

	const float CurrentTime =
		GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;

	if (CurrentTime >= GoalkeeperActionEndTime)
	{
		/*
		 * Aplicamos una ï¿½ltima evaluaciï¿½n para evitar
		 * perder el pequeï¿½o desplazamiento existente
		 * entre el ï¿½ltimo Tick y el final del montage.
		 */
		CommitGoalkeeperSaveCurveMotionToEnd();

		ClearGoalkeeperAction();
	}
}

//Reemplazada para Debug

void ASoccerAICharacter::SetGoalkeeperSaveAdaptiveLateralScale(
	float NewScale,
	float MaximumExtraDistance
)
{
	// El controller puede ampliar o acortar el traslado lateral. El minimo
	// absoluto es 0.0 para que nunca se invierta la direccion de la animacion.
	GoalkeeperSaveAdaptiveLateralScale =
		FMath::Max(0.0f, NewScale);

	GoalkeeperSaveAdaptiveLateralMaximumExtraDistance =
		FMath::Max(0.0f, MaximumExtraDistance);
}

float ASoccerAICharacter::GetGoalkeeperSaveAdaptiveLateralScale() const
{
	return GoalkeeperSaveAdaptiveLateralScale;
}

void ASoccerAICharacter::SetGoalkeeperSaveNearPerfectContactCorrection(
	const FVector& NewLocalCorrection,
	float ContactMontageTime,
	float BlendInTime,
	float ReleaseTime
)
{
	GoalkeeperSaveNearPerfectContactCorrectionLocal =
		NewLocalCorrection;

	GoalkeeperSaveNearPerfectContactMontageTime =
		FMath::Max(0.0f, ContactMontageTime);

	GoalkeeperSaveNearPerfectCorrectionBlendInTime =
		FMath::Max(0.01f, BlendInTime);

	GoalkeeperSaveNearPerfectCorrectionReleaseTime =
		FMath::Max(0.01f, ReleaseTime);

	bGoalkeeperSaveNearPerfectCorrectionConfigured =
		!NewLocalCorrection.IsNearlyZero();
}

void ASoccerAICharacter::ClearGoalkeeperSaveNearPerfectContactCorrection()
{
	GoalkeeperSaveNearPerfectContactCorrectionLocal =
		FVector::ZeroVector;

	GoalkeeperSaveNearPerfectContactMontageTime = 0.0f;
	GoalkeeperSaveNearPerfectCorrectionBlendInTime = 0.18f;
	GoalkeeperSaveNearPerfectCorrectionReleaseTime = 0.22f;
	bGoalkeeperSaveNearPerfectCorrectionConfigured = false;
}

bool ASoccerAICharacter::StartGoalkeeperAction(
	ESoccerGoalkeeperAction NewGoalkeeperAction,
	float MontagePlayRate
)
{
	if (NewGoalkeeperAction == ESoccerGoalkeeperAction::None)
	{
		ClearGoalkeeperAction();
		return false;
	}

	if (bGoalkeeperActionActive)
	{
		ASoccerDebugManager::Message(
			this,
			ESoccerDebugCategory::GoalkeeperSave,
			TEXT(
				"Accion bloqueada: ya hay otra atajada activa"
			),
			FColor::Yellow,
			1001
		);

		return false;
	}

	ASoccerDebugManager* DebugManager =
		ASoccerDebugManager::Get(this);

	if (IsValid(DebugManager))
	{
		DebugManager->ClearGoalkeeperDebugMessages();
	}

	const UEnum* GoalkeeperActionEnum =
		StaticEnum<ESoccerGoalkeeperAction>();

	const FString GoalkeeperActionName =
		GoalkeeperActionEnum != nullptr
		? GoalkeeperActionEnum->GetNameStringByValue(
			static_cast<int64>(
				NewGoalkeeperAction
				)
		)
		: FString::FromInt(
			static_cast<int32>(
				NewGoalkeeperAction
				)
		);

	ASoccerDebugManager::SetPersistentLine(
		this,
		ESoccerDebugCategory::GoalkeeperSave,
		0,
		TEXT("ATAJADA DE ARQUERO"),
		FColor::Cyan,
		1.1f
	);

	ASoccerDebugManager::SetPersistentLine(
		this,
		ESoccerDebugCategory::GoalkeeperSave,
		10,
		FString::Printf(
			TEXT("Accion: %s"),
			*GoalkeeperActionName
		),
		FColor::White
	);

	ASoccerDebugManager::SetPersistentLine(
		this,
		ESoccerDebugCategory::GoalkeeperSave,
		90,
		TEXT("Resultado: PREPARANDO"),
		FColor::Cyan
	);

	UAnimMontage* MontageToPlay =
		GetGoalkeeperMontageForAction(NewGoalkeeperAction);

	if (MontageToPlay == nullptr)
	{
		ASoccerDebugManager::SetPersistentLine(
			this,
			ESoccerDebugCategory::GoalkeeperSave,
			20,
			TEXT("Montage: NULL"),
			FColor::Red
		);

		ASoccerDebugManager::SetPersistentLine(
			this,
			ESoccerDebugCategory::GoalkeeperSave,
			90,
			TEXT(
				"Resultado: CONFIGURACION INVALIDA"
			),
			FColor::Red
		);

		return false;
	}

	if (GetMesh() == nullptr)
	{
		ASoccerDebugManager::SetPersistentLine(
			this,
			ESoccerDebugCategory::GoalkeeperSave,
			90,
			TEXT("Resultado: GET MESH ES NULL"),
			FColor::Red
		);

		return false;
	}

	UAnimInstance* AnimInstance =
		GetMesh()->GetAnimInstance();

	if (AnimInstance == nullptr)
	{
		ASoccerDebugManager::SetPersistentLine(
			this,
			ESoccerDebugCategory::GoalkeeperSave,
			90,
			TEXT("Resultado: ANIM INSTANCE ES NULL"),
			FColor::Red
		);

		return false;
	}

	StopGoalkeeperRetreatBackpedalAnimation(0.05f);

	const float SafeMontagePlayRate =
		FMath::Clamp(MontagePlayRate, 0.1f, 4.0f);

	const float MontagePlayResult =
		AnimInstance->Montage_Play(
			MontageToPlay,
			SafeMontagePlayRate
		);

	const float MontageDuration =
		MontagePlayResult > 0.0f
		? MontageToPlay->GetPlayLength() / SafeMontagePlayRate
		: 0.0f;

	ASoccerDebugManager::SetPersistentLine(
		this,
		ESoccerDebugCategory::GoalkeeperSave,
		20,
		FString::Printf(
			TEXT("Montage: %s | %.3f s | rate x%.3f"),
			*MontageToPlay->GetName(),
			MontageDuration,
			SafeMontagePlayRate
		),
		MontageDuration > 0.0f
		? FColor::Green
		: FColor::Red
	);

	if (MontageDuration <= 0.0f)
	{
		return false;
	}

	ASoccerDebugManager::SetPersistentLine(
		this,
		ESoccerDebugCategory::GoalkeeperSave,
		90,
		TEXT("Resultado: ESPERANDO CONTACTO"),
		FColor::Cyan
	);

	bGoalkeeperActionActive = true;

	CurrentGoalkeeperAction =
		NewGoalkeeperAction;

	GoalkeeperActionEndTime =
		GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds() +
		MontageDuration
		: MontageDuration;

	/*
	 * Eliminamos cualquier velocidad anterior de navegaciï¿½n.
	 * Desde este punto el movimiento horizontal serï¿½ controlado
	 * por la CurveTable de la atajada.
	 */
	if (GetCharacterMovement() != nullptr)
	{
		GetCharacterMovement()->
			StopMovementImmediately();
	}

	/*
	 * Que no exista una curva no impide reproducir la animaciï¿½n.
	 * Simplemente se ejecutarï¿½ como una animaciï¿½n in place.
	 */
	InitializeGoalkeeperSaveCurveMotion();

	return true;
}

UAnimMontage* ASoccerAICharacter::GetGoalkeeperMontageForAction(
	ESoccerGoalkeeperAction GoalkeeperAction
) const
{
	switch (GoalkeeperAction)
	{
		// Nuevas acciones.

	case ESoccerGoalkeeperAction::BodyBlockCatchToLeft:
		return GoalkeeperBodyBlockCatchToLeftMontage;

	case ESoccerGoalkeeperAction::BodyBlockCatchToRight:
		return GoalkeeperBodyBlockCatchToRightMontage;

	case ESoccerGoalkeeperAction::BodyBlockDeflectToLeft:
		return GoalkeeperBodyBlockDeflectToLeftMontage;

	case ESoccerGoalkeeperAction::BodyBlockDeflectToRight:
		return GoalkeeperBodyBlockDeflectToRightMontage;

	case ESoccerGoalkeeperAction::CatchAbdomen:
		return GoalkeeperCatchAbdomenMontage;

	case ESoccerGoalkeeperAction::CatchFaceToLeft:
		return GoalkeeperCatchFaceToLeftMontage;

	case ESoccerGoalkeeperAction::CatchFaceToRight:
		return GoalkeeperCatchFaceToRightMontage;

	case ESoccerGoalkeeperAction::CatchOverHeadJumpToLeft:
		return GoalkeeperCatchOverHeadJumpToLeftMontage;

	case ESoccerGoalkeeperAction::CatchOverHeadJumpToRight:
		return GoalkeeperCatchOverHeadJumpToRightMontage;

	case ESoccerGoalkeeperAction::CatchOverHeadRunJump:
		return GoalkeeperCatchOverHeadRunJumpMontage;

	case ESoccerGoalkeeperAction::DivingSaveFloorToLeft:
		return GoalkeeperDivingSaveFloorToLeftMontage;

	case ESoccerGoalkeeperAction::DivingSaveFloorToRight:
		return GoalkeeperDivingSaveFloorToRightMontage;

	case ESoccerGoalkeeperAction::DivingSaveOneMeterToLeft:
		return GoalkeeperDivingSaveOneMeterToLeftMontage;

	case ESoccerGoalkeeperAction::DivingSaveOneMeterToRight:
		return GoalkeeperDivingSaveOneMeterToRightMontage;

	case ESoccerGoalkeeperAction::ScoopToLeft:
		return GoalkeeperScoopToLeftMontage;

	case ESoccerGoalkeeperAction::ScoopToRight:
		return GoalkeeperScoopToRightMontage;

	case ESoccerGoalkeeperAction::Miss:
		return GoalkeeperMissMontage;

		/*
		 * Casos legacy temporales.
		 *
		 * Estos se eliminarï¿½n cuando el selector automï¿½tico y la lï¿½gica
		 * de contacto ya no produzcan ninguna acciï¿½n anterior.
		 */
	case ESoccerGoalkeeperAction::CatchLow:
		return GoalkeeperCatchLowMontage;

	case ESoccerGoalkeeperAction::CatchChest:
		return GoalkeeperCatchChestMontage;

	case ESoccerGoalkeeperAction::CatchHighForward:
		return GoalkeeperCatchHighForwardMontage;

	case ESoccerGoalkeeperAction::CatchHighRight:
		return GoalkeeperCatchHighRightMontage;

	case ESoccerGoalkeeperAction::BodyBlockLeft:
		return GoalkeeperBodyBlockLeftMontage;

	case ESoccerGoalkeeperAction::BodyBlockRight:
		return GoalkeeperBodyBlockRightMontage;

	case ESoccerGoalkeeperAction::BodyBlockLeftAlt:
		return GoalkeeperBodyBlockLeftAltMontage;

	case ESoccerGoalkeeperAction::DivingSaveLeft:
		return GoalkeeperDivingSaveLeftMontage;

	case ESoccerGoalkeeperAction::DivingSaveRight:
		return GoalkeeperDivingSaveRightMontage;

	default:
		return nullptr;
	}
}

UCurveTable*
ASoccerAICharacter::
GetGoalkeeperSaveMotionCurveTable(
	ESoccerGoalkeeperAction GoalkeeperAction
) const
{
	UCurveTable* const* FoundCurveTable =
		GoalkeeperSaveMotionCurveTables.Find(
			GoalkeeperAction
		);

	return
		FoundCurveTable != nullptr
		? *FoundCurveTable
		: nullptr;
}

bool ASoccerAICharacter::
EvaluateGoalkeeperSaveLocalDisplacement(
	ESoccerGoalkeeperAction GoalkeeperAction,
	float MontageTime,
	FVector2D& OutLocalDisplacement
) const
{
	OutLocalDisplacement =
		FVector2D::ZeroVector;

	UCurveTable* CurveTable =
		GetGoalkeeperSaveMotionCurveTable(
			GoalkeeperAction
		);

	if (CurveTable == nullptr)
	{
		return false;
	}

	static const FName ForwardRowName(
		TEXT("Forward")
	);

	static const FName LateralRowName(
		TEXT("Lateral")
	);

	const FString ContextString =
		TEXT("GoalkeeperSaveCurveMotion");

	const FRealCurve* ForwardCurve =
		CurveTable->FindCurve(
			ForwardRowName,
			ContextString,
			false
		);

	const FRealCurve* LateralCurve =
		CurveTable->FindCurve(
			LateralRowName,
			ContextString,
			false
		);

	if (
		ForwardCurve == nullptr ||
		LateralCurve == nullptr
		)
	{
		return false;
	}

	const float SafeMontageTime =
		FMath::Max(
			0.0f,
			MontageTime
		);

	OutLocalDisplacement.X =
		ForwardCurve->Eval(
			SafeMontageTime
		);

	OutLocalDisplacement.Y =
		LateralCurve->Eval(
			SafeMontageTime
		);

	return true;
}

bool ASoccerAICharacter::
TryGetGoalkeeperSaveCurveMotionLocalOffset(
	ESoccerGoalkeeperAction GoalkeeperAction,
	float MontageTime,
	FVector2D& OutLocalOffset
) const
{
	OutLocalOffset =
		FVector2D::ZeroVector;

	/*
	 * Si el movimiento por curvas estï¿½ apagado,
	 * la cï¿½psula realmente no se desplazarï¿½.
	 *
	 * Por lo tanto, un desplazamiento cero es una
	 * evaluaciï¿½n vï¿½lida.
	 */
	if (!bUseGoalkeeperSaveCurveMotion)
	{
		return true;
	}

	if (
		GoalkeeperAction ==
		ESoccerGoalkeeperAction::None
		)
	{
		return false;
	}

	FVector2D InitialLocalDisplacement =
		FVector2D::ZeroVector;

	FVector2D LocalDisplacementAtTime =
		FVector2D::ZeroVector;

	if (
		!EvaluateGoalkeeperSaveLocalDisplacement(
			GoalkeeperAction,
			0.0f,
			InitialLocalDisplacement
		)
		)
	{
		return false;
	}

	if (
		!EvaluateGoalkeeperSaveLocalDisplacement(
			GoalkeeperAction,
			FMath::Max(
				0.0f,
				MontageTime
			),
			LocalDisplacementAtTime
		)
		)
	{
		return false;
	}

	/*
	 * Debe coincidir exactamente con la lï¿½gica utilizada
	 * al mover la cï¿½psula durante el montage.
	 */
	OutLocalOffset =
		(
			LocalDisplacementAtTime -
			InitialLocalDisplacement
			) *
		GoalkeeperSaveCurveMotionScale;

	return true;
}

bool ASoccerAICharacter::
InitializeGoalkeeperSaveCurveMotion()
{
	ResetGoalkeeperSaveCurveMotion();

	if (
		!bUseGoalkeeperSaveCurveMotion ||
		!bGoalkeeperActionActive ||
		CurrentGoalkeeperAction ==
		ESoccerGoalkeeperAction::None
		)
	{
		return false;
	}

	FVector2D InitialLocalDisplacement;

	if (
		!EvaluateGoalkeeperSaveLocalDisplacement(
			CurrentGoalkeeperAction,
			0.0f,
			InitialLocalDisplacement
		)
		)
	{
		return false;
	}

	GoalkeeperSaveMotionStartLocation =
		GetActorLocation();

	if (GetMesh() != nullptr)
	{
		GoalkeeperSaveMotionInitialMeshRelativeLocation =
			GetMesh()->GetRelativeLocation();
	}

	GoalkeeperSaveMotionForwardDirection =
		GetActorForwardVector();

	GoalkeeperSaveMotionForwardDirection.Z =
		0.0f;

	GoalkeeperSaveMotionForwardDirection =
		GoalkeeperSaveMotionForwardDirection.
		GetSafeNormal();

	GoalkeeperSaveMotionRightDirection =
		GetActorRightVector();

	GoalkeeperSaveMotionRightDirection.Z =
		0.0f;

	GoalkeeperSaveMotionRightDirection =
		GoalkeeperSaveMotionRightDirection.
		GetSafeNormal();

	if (
		GoalkeeperSaveMotionForwardDirection.
		IsNearlyZero() ||
		GoalkeeperSaveMotionRightDirection.
		IsNearlyZero()
		)
	{
		ResetGoalkeeperSaveCurveMotion();
		return false;
	}

	/*
	 * Aunque los CSV comienzan en cero, guardamos la
	 * primera muestra para evitar cualquier salto si una
	 * tabla futura comienza con un valor diferente.
	 */
	GoalkeeperSaveMotionInitialLocalDisplacement =
		InitialLocalDisplacement;

	bGoalkeeperSaveCurveMotionInitialized =
		true;

	return true;
}

float ASoccerAICharacter::
GetGoalkeeperSaveNearPerfectContactCorrectionAlpha(
	float MontageTime
) const
{
	if (!bGoalkeeperSaveNearPerfectCorrectionConfigured)
	{
		return 0.0f;
	}

	const float ContactTime =
		FMath::Max(0.0f, GoalkeeperSaveNearPerfectContactMontageTime);

	UAnimMontage* GoalkeeperMontage =
		GetGoalkeeperMontageForAction(CurrentGoalkeeperAction);

	const float MontageLength =
		IsValid(GoalkeeperMontage)
		? GoalkeeperMontage->GetPlayLength()
		: ContactTime + GoalkeeperSaveNearPerfectCorrectionReleaseTime;

	const float BlendInStart =
		FMath::Max(
			0.0f,
			ContactTime - GoalkeeperSaveNearPerfectCorrectionBlendInTime
		);

	if (MontageTime <= BlendInStart)
	{
		return 0.0f;
	}

	if (MontageTime < ContactTime)
	{
		const float Denominator =
			FMath::Max(KINDA_SMALL_NUMBER, ContactTime - BlendInStart);

		const float Alpha =
			FMath::Clamp((MontageTime - BlendInStart) / Denominator, 0.0f, 1.0f);

		return Alpha * Alpha * (3.0f - 2.0f * Alpha);
	}

	const float ReleaseEnd =
		FMath::Min(
			MontageLength,
			ContactTime + GoalkeeperSaveNearPerfectCorrectionReleaseTime
		);

	if (ReleaseEnd <= ContactTime + KINDA_SMALL_NUMBER)
	{
		return MontageTime <= ContactTime ? 1.0f : 0.0f;
	}

	if (MontageTime >= ReleaseEnd)
	{
		return 0.0f;
	}

	const float ReleaseAlpha =
		FMath::Clamp(
			(MontageTime - ContactTime) / (ReleaseEnd - ContactTime),
			0.0f,
			1.0f
		);

	const float SmoothRelease =
		ReleaseAlpha * ReleaseAlpha * (3.0f - 2.0f * ReleaseAlpha);

	return 1.0f - SmoothRelease;
}

bool ASoccerAICharacter::
ApplyGoalkeeperSaveCurveMotionAtTime(
	float MontageTime
)
{
	if (
		!bUseGoalkeeperSaveCurveMotion ||
		!bGoalkeeperSaveCurveMotionInitialized ||
		!bGoalkeeperActionActive
		)
	{
		return false;
	}

	FVector2D LocalDisplacement;

	if (
		!EvaluateGoalkeeperSaveLocalDisplacement(
			CurrentGoalkeeperAction,
			MontageTime,
			LocalDisplacement
		)
		)
	{
		return false;
	}

	LocalDisplacement -=
		GoalkeeperSaveMotionInitialLocalDisplacement;

	LocalDisplacement *=
		GoalkeeperSaveCurveMotionScale;

	// La adaptacion conserva exactamente la forma temporal de la curva y solo
	// escala su componente lateral. Forward y Z permanecen sin cambios.
	const float BaseLateralDisplacement =
		LocalDisplacement.Y;

	const float ScaledLateralDisplacement =
		BaseLateralDisplacement *
		GoalkeeperSaveAdaptiveLateralScale;

	const float RequestedExtraLateral =
		ScaledLateralDisplacement -
		BaseLateralDisplacement;

	const float ClampedExtraLateral =
		FMath::Clamp(
			RequestedExtraLateral,
			-GoalkeeperSaveAdaptiveLateralMaximumExtraDistance,
			GoalkeeperSaveAdaptiveLateralMaximumExtraDistance
		);

	LocalDisplacement.Y =
		BaseLateralDisplacement +
		ClampedExtraLateral;

	const float NearPerfectCorrectionAlpha =
		GetGoalkeeperSaveNearPerfectContactCorrectionAlpha(MontageTime);

	const FVector EffectiveNearPerfectCorrectionLocal =
		GoalkeeperSaveNearPerfectContactCorrectionLocal *
		NearPerfectCorrectionAlpha;

	const FVector DesiredHorizontalOffset =
		GoalkeeperSaveMotionForwardDirection *
		(LocalDisplacement.X + EffectiveNearPerfectCorrectionLocal.X)
		+
		GoalkeeperSaveMotionRightDirection *
		(LocalDisplacement.Y + EffectiveNearPerfectCorrectionLocal.Y);

	FVector DesiredActorLocation =
		GoalkeeperSaveMotionStartLocation +
		DesiredHorizontalOffset;

	// La capsula conserva su altura. La correccion Up mueve solamente el Mesh
	// alrededor del contacto: asi una pequena correccion hacia abajo puede existir
	// aunque la capsula este apoyada sobre el piso.
	DesiredActorLocation.Z = GetActorLocation().Z;

	if (GetMesh() != nullptr)
	{
		FVector DesiredMeshRelativeLocation =
			GoalkeeperSaveMotionInitialMeshRelativeLocation;

		DesiredMeshRelativeLocation.Z +=
			EffectiveNearPerfectCorrectionLocal.Z;

		GetMesh()->SetRelativeLocation(DesiredMeshRelativeLocation);
	}

	FVector MovementDelta =
		DesiredActorLocation -
		GetActorLocation();

	MovementDelta.Z = 0.0f;

	if (!MovementDelta.IsNearlyZero())
	{
		FHitResult MovementHit;

		AddActorWorldOffset(
			MovementDelta,
			true,
			&MovementHit,
			ETeleportType::None
		);
	}

	if (
		ASoccerDebugManager::IsWorldDrawingEnabled(this, ESoccerDebugCategory::GoalkeeperSave) &&
		bDebugGoalkeeperSaveCurveMotion &&
		GetWorld() != nullptr
		)
	{
		DrawDebugLine(
			GetWorld(),
			GoalkeeperSaveMotionStartLocation,
			DesiredActorLocation,
			FColor::Magenta,
			false,
			0.06f,
			0,
			2.0f
		);
	}

	return true;
}

void ASoccerAICharacter::
UpdateGoalkeeperSaveCurveMotion()
{
	if (
		!bUseGoalkeeperSaveCurveMotion ||
		!bGoalkeeperSaveCurveMotionInitialized ||
		!bGoalkeeperActionActive
		)
	{
		return;
	}

	float MontagePosition = 0.0f;
	float MontageLength = 0.0f;

	/*
	 * Este mï¿½todo ya fue agregado para el tester.
	 * No vuelvas a declararlo ni a implementarlo.
	 */
	if (
		!GetGoalkeeperActionMontagePlaybackState(
			CurrentGoalkeeperAction,
			MontagePosition,
			MontageLength
		)
		)
	{
		return;
	}

	const float SafeMontagePosition =
		FMath::Clamp(
			MontagePosition,
			0.0f,
			MontageLength
		);

	ApplyGoalkeeperSaveCurveMotionAtTime(
		SafeMontagePosition
	);
}

void ASoccerAICharacter::
CommitGoalkeeperSaveCurveMotionToEnd()
{
	if (
		!bGoalkeeperSaveCurveMotionInitialized ||
		CurrentGoalkeeperAction ==
		ESoccerGoalkeeperAction::None
		)
	{
		return;
	}

	UAnimMontage* GoalkeeperMontage =
		GetGoalkeeperMontageForAction(
			CurrentGoalkeeperAction
		);

	if (GoalkeeperMontage == nullptr)
	{
		return;
	}

	ApplyGoalkeeperSaveCurveMotionAtTime(
		GoalkeeperMontage->GetPlayLength()
	);
}

void ASoccerAICharacter::
ResetGoalkeeperSaveCurveMotion()
{
	if (GetMesh() != nullptr && bGoalkeeperSaveCurveMotionInitialized)
	{
		GetMesh()->SetRelativeLocation(
			GoalkeeperSaveMotionInitialMeshRelativeLocation
		);
	}

	bGoalkeeperSaveCurveMotionInitialized =
		false;

	GoalkeeperSaveMotionStartLocation =
		FVector::ZeroVector;

	GoalkeeperSaveMotionInitialMeshRelativeLocation =
		FVector::ZeroVector;

	GoalkeeperSaveMotionForwardDirection =
		FVector::ForwardVector;

	GoalkeeperSaveMotionRightDirection =
		FVector::RightVector;

	GoalkeeperSaveMotionInitialLocalDisplacement =
		FVector2D::ZeroVector;

}

bool ASoccerAICharacter::
GetGoalkeeperActionMontagePlaybackState(
	ESoccerGoalkeeperAction GoalkeeperAction,
	float& OutMontagePosition,
	float& OutMontageLength
) const
{
	OutMontagePosition = 0.0f;
	OutMontageLength = 0.0f;

	if (GetMesh() == nullptr)
	{
		return false;
	}

	UAnimMontage* GoalkeeperMontage =
		GetGoalkeeperMontageForAction(
			GoalkeeperAction
		);

	if (GoalkeeperMontage == nullptr)
	{
		return false;
	}

	UAnimInstance* AnimInstance =
		GetMesh()->GetAnimInstance();

	if (AnimInstance == nullptr)
	{
		return false;
	}

	if (
		!AnimInstance->Montage_IsActive(
			GoalkeeperMontage
		)
		)
	{
		return false;
	}

	OutMontagePosition =
		AnimInstance->Montage_GetPosition(
			GoalkeeperMontage
		);

	OutMontageLength =
		GoalkeeperMontage->GetPlayLength();

	return
		OutMontageLength >
		KINDA_SMALL_NUMBER;
}

void ASoccerAICharacter::
StopGoalkeeperActionMontage(
	float BlendOutTime
)
{
	if (GetMesh() != nullptr)
	{
		UAnimInstance* AnimInstance =
			GetMesh()->GetAnimInstance();

		UAnimMontage* GoalkeeperMontage =
			GetGoalkeeperMontageForAction(
				CurrentGoalkeeperAction
			);

		if (
			AnimInstance != nullptr &&
			GoalkeeperMontage != nullptr &&
			AnimInstance->Montage_IsActive(
				GoalkeeperMontage
			)
			)
		{
			AnimInstance->Montage_Stop(
				FMath::Max(
					0.0f,
					BlendOutTime
				),
				GoalkeeperMontage
			);
		}
	}

	ClearGoalkeeperAction();
}

UAnimMontage*
ASoccerAICharacter::GetGoalkeeperDistributionMontage(
	ESoccerGoalkeeperDistributionType DistributionType
) const
{
	switch (DistributionType)
	{
	case ESoccerGoalkeeperDistributionType::OverhandThrow:
		return GoalkeeperOverhandThrowMontage;

	case ESoccerGoalkeeperDistributionType::DropKick:
		return GoalkeeperDropKickMontage;

	case ESoccerGoalkeeperDistributionType::PlacingBallShort:
		return GoalkeeperPlacingBallShortMontage;

	case ESoccerGoalkeeperDistributionType::PlacingBallLong:
		return GoalkeeperPlacingBallLongMontage;

	default:
		return nullptr;
	}
}

void ASoccerAICharacter::ResetAISharedApproach34310537()
{
    AIApproachAxis34310537=FVector::ZeroVector;
    bAIApproachBrake34310537=bAIApproachRecover34310537=false;
    bAIApproachOvershot34310537=bAIApproachEmergency34310537=false;
    AIApproachLast34310537=AIApproachLog34310537=-1000.f;
    AIApproachFrame34310537=0;
}

bool ASoccerAICharacter::DriveAISharedApproach34310537(ASoccerMatchManager* Manager,bool bRecoveryApproach)
{
    using namespace SoccerAutoPassApproach34310537;
    auto* Move=GetCharacterMovement();
    ASoccerBall* Ball=AIAutoPassBall;
    if (!bUseAISharedReception34310537 || !bAISharedDestination34310535 || !bAIAutoPassActive ||
        !GetWorld() || !Move || !Move->IsMovingOnGround() || !IsValid(Ball) || !IsValid(Manager) ||
        Manager->GetSoccerBall()!=Ball || Manager->GetMatchPlayState()!=ESoccerMatchPlayState::Playing ||
        !Manager->IsMatchPeriodGameplayActive() || Manager->IsHalfTimeFieldTransitionActive() ||
        Manager->IsOffsideRestartActive() || Manager->IsPenaltyKickRestartActive() || Manager->IsGoalLineRestartActive() ||
        Manager->IsThrowInRestartActive() || Manager->IsCharacterInVisualSubstitution(this) || !Manager->CanCharacterTouchBallNow(this) ||
        bAIIsPossessingBall || bAIDribbleTurnAutoPassActive || bAIKickMontageActive || bScriptedLocomotionVelocityActive ||
        IsTackleActive() || IsTackleEvasionActive() || IsTackleFallReactionActive() || IsAerialActionQueuedOrPlaying() ||
        (bAIRecoveryActive34310536 && !bRecoveryApproach))
    { ResetAISharedApproach34310537(); return false; }
    const auto* Capsule=GetCapsuleComponent();
    const FVector Origin=GetActorLocation(), BallLocation=Ball->GetActorLocation();
    FVector Offset=BallLocation-Origin; Offset.Z=0.f;
    FVector BallVel=Ball->GetBallPhysicsVelocity(); BallVel.Z=0.f;
    FVector PlayerVel=GetVelocity(); PlayerVel.Z=0.f;
    const float Distance=Offset.Size2D(), Speed=PlayerVel.Size2D(), Cap=Move->GetMaxSpeed();
    const float Height=Capsule?BallLocation.Z-(Origin.Z-Capsule->GetScaledCapsuleHalfHeight()):TNumericLimits<float>::Max();
    if (Offset.ContainsNaN() || BallVel.ContainsNaN() || PlayerVel.ContainsNaN() || !FMath::IsFinite(Height) ||
        !FMath::IsFinite(Cap) || Cap<=1.f || Distance>350.f ||
        Height<AIPendingKickMinimumPhysicalContactHeight || Height>AIPendingKickMaximumPhysicalContactHeight)
    { ResetAISharedApproach34310537(); return false; }
    const float Now=GetWorld()->GetTimeSeconds(), Delta=GetWorld()->GetDeltaSeconds();
    if (AIApproachFrame34310537==GFrameCounter && Now==AIApproachLast34310537) return true;
    if (Now-AIApproachLast34310537>.25f || Now<AIApproachLast34310537) ResetAISharedApproach34310537();
    const FVector ToMark=(AIAutoPassTargetLocation-BallLocation).GetSafeNormal2D();
    const float BallDistance=FVector::Dist2D(BallLocation,AIAutoPassTargetLocation);
    const float BallToward=FVector::DotProduct(BallVel,ToMark);
    // Terminal preparation starts up to 100 ms before entering the mark.
    // This does not authorize an early collection outside the arrival zone.
    // Keep the terminal governor engaged when a nearby ball has passed the
    // intended mark and a correction is required. Do not promote back to
    // cruise merely because the arrival zone was exited.
    const bool bPassedMark34310538=bUseAIInitialRollingLaunch34310538 && AISharedDestination34310535.bNeedsCorrection &&
        BallToward<=0.f && BallDistance<=350.f;
    const bool bTerminal=bRecoveryApproach || bAISharedDestinationZone34310535 || bPassedMark34310538 ||
        (BallToward>0.f && BallDistance<=FMath::Max(10.f,AISharedDestinationArrival34310535)+BallToward*.10f);
    const bool bNeedContact=bTerminal || AISharedDestination34310535.bNeedsCorrection;
    if (bRecoveryApproach && AIApproachAxis34310537.IsNearlyZero())
    {
        AIApproachAxis34310537=AIRecoveryDirection34310536;
        bAIApproachRecover34310537=true;
    }
    float LaunchScale=0.f,Damping=0.f;
    if (!Ball->GetRollingDribbleModel34391(LaunchScale,Damping)) Damping=0.f;
    const float Friction=Move->bUseSeparateBrakingFriction?Move->BrakingFriction:Move->GroundFriction;
    const auto R=Evaluate(Offset,BallVel,PlayerVel,GetActorForwardVector().GetSafeNormal2D(),ToMark,
        Cap,FMath::Clamp(Delta,.008f,.10f),38.f,Move->GetMaxBrakingDeceleration(),Friction,
        Move->BrakingFrictionFactor,Move->MinAnalogWalkSpeed,900.f,Damping,true,bTerminal,false,bNeedContact,
        AIApproachAxis34310537,bAIApproachBrake34310537,bAIApproachRecover34310537,
        bAIApproachOvershot34310537,bAIApproachEmergency34310537);
    if (!R.bValid || !R.bOwn || R.Direction.ContainsNaN() || !FMath::IsFinite(R.Wanted))
    { ResetAISharedApproach34310537(); return false; }
    const float Wanted=bRecoveryApproach?FMath::Min(220.f,R.Wanted):R.Wanted;
    const float Scale=Wanted<FMath::Max(25.f,Move->MinAnalogWalkSpeed)?0.f:FMath::Clamp(Wanted/Cap,0.f,1.f);
    const auto* Field=Manager->GetSoccerField();
    FVector Step=Origin+R.Direction*FMath::Max(30.f,Wanted*.15f),Legal;
    if (!IsValid(Field) || !Field->IsWorldLocationInsidePitch(BallLocation) ||
        !Field->IsWorldLocationInsidePitch(Step) ||
        (Manager->TryAdjustGoalAreaAttackerBallChaseLocation(this,Step,Legal) && FVector::DistSquared2D(Step,Legal)>1.f))
    { ResetAISharedApproach34310537(); return false; }
    auto* ApproachController=Cast<ASoccerAIController>(GetController());
    auto* Path=ApproachController?ApproachController->GetPathFollowingComponent():nullptr;
    if (!IsValid(Path)) { ResetAISharedApproach34310537(); return false; }
    const uint32 Serial=AISharedDestinationSerial34310535, Id=AISharedDestinationId34310535;
    const int32 ApproachRevision34310537=Ball->GetTrajectoryRevision();
    if (Path->GetStatus()!=EPathFollowingStatus::Idle)
        Path->AbortMove(*this,FPathFollowingResultFlags::ForcedScript,FAIRequestID::CurrentRequest,EPathFollowingVelocityMode::Keep);
    // A navigation callback can invalidate the order. Do not write a stale command.
    if (!bAISharedDestination34310535 || !bAIAutoPassActive || AIAutoPassBall!=Ball || !IsValid(Ball) ||
        AISharedDestinationId34310535!=Id || Ball->GetTargetKickLaunchSerial()!=Serial ||
        Ball->GetTrajectoryRevision()!=ApproachRevision34310537 || !IsValid(Manager) ||
        (IsValid(Manager->GetPossessingCharacter()) && Manager->GetPossessingCharacter()!=this) ||
        (IsValid(Manager->GetLastTouchCharacter()) && Manager->GetLastTouchCharacter()!=this) ||
        !IsValid(ApproachController) || GetController()!=ApproachController || !IsValid(Path) ||
        Path->GetStatus()!=EPathFollowingStatus::Idle || GetCharacterMovement()!=Move ||
        FVector::DistSquared2D(GetActorLocation(),Origin)>1.f || FVector::DistSquared2D(GetVelocity(),PlayerVel)>1.f)
    { ResetAISharedApproach34310537(); return true; }
    ConsumeMovementInputVector();
    if (Speed>Wanted+1.f && (bTerminal || bAIApproachBrake34310537 || bAIApproachRecover34310537 ||
        bAIApproachEmergency34310537 || R.bCloseControl))
    {
        const FVector Braked=PlayerVel.GetSafeNormal2D()*BoundedBrake(Speed,Wanted,900.f,Delta);
        Move->Velocity.X=Braked.X; Move->Velocity.Y=Braked.Y;
    }
    if (Scale>0.f && !R.Direction.IsNearlyZero())
    {
        AddMovementInput(R.Direction,Scale);
        if (!Move->bOrientRotationToMovement)
        {
            const float Yaw=GetActorRotation().Yaw;
            const float MaxYaw=FMath::Clamp(Move->RotationRate.Yaw,0.f,540.f)*FMath::Clamp(Delta,.008f,.10f);
            const float Change=FMath::FindDeltaAngleDegrees(Yaw,R.Direction.Rotation().Yaw);
            SetActorRotation(FRotator(0.f,Yaw+FMath::Clamp(Change,-MaxYaw,MaxYaw),0.f));
        }
    }
    AIApproachLast34310537=Now; AIApproachFrame34310537=GFrameCounter;
    if (bLogAISharedDestination34310535 && Now-AIApproachLog34310537>=.12f)
    {
        AIApproachLog34310537=Now;
        UE_LOG(LogTemp,Display,TEXT("[AIReceive34310537] APPROACH id=%u d=%.0f p=%.0f b=%.0f"),Id,Distance,Speed,BallVel.Size2D());
        UE_LOG(LogTemp,Display,TEXT("[AIReceive34310537] GOV id=%u term=%d rec=%d want=%.0f"),Id,bTerminal?1:0,bRecoveryApproach?1:0,Wanted);
        if (bPassedMark34310538 && bLogAIInitialRollingLaunch34310538)
        {
            UE_LOG(LogTemp,Display,TEXT("[AILaunch34310538] GOV id=%u away=1 want=%.0f"),Id,Wanted);
        }
        UE_LOG(LogTemp,Display,TEXT("[AIReceive34310537] POS id=%u f=%.0f l=%.0f in=%.2f"),Id,R.FacingLong,R.FacingLat,Scale);
    }
    return true;
}

void ASoccerAICharacter::ResetAISharedReception34310537(const TCHAR* Reason)
{
    if (bAISharedReception34310537 && bLogAISharedDestination34310535)
    {
        UE_LOG(LogTemp,Display,TEXT("[AIReceive34310537] END id=%u why=%s p=%.0f"),AIReceptionId34310537,Reason,GetVelocity().Size2D());
    }
    bAISharedReception34310537=false;
    AIReceptionBall34310537.Reset();
    AIReceptionDirection34310537=FVector::ZeroVector;
    AIReceptionStart34310537=AIReceptionSpeed34310537=0.f;
    AIReceptionId34310537=AIReceptionSerial34310537=0;
}

bool ASoccerAICharacter::DriveAISharedReception34310537(ASoccerMatchManager* Manager)
{
    if (!bAISharedReception34310537) return false;
    auto* Move=GetCharacterMovement();
    ASoccerBall* Ball=AIReceptionBall34310537.Get();
    if (!bUseAISharedReception34310537 || !GetWorld() || !Move || !Move->IsMovingOnGround() ||
        !IsValid(Ball) || !bAIIsPossessingBall || ControlledBall!=Ball ||
        Ball->GetTargetKickLaunchSerial()!=AIReceptionSerial34310537 || bAIKickMontageActive ||
        bAIDribbleTurnAutoPassActive || bScriptedLocomotionVelocityActive || IsTackleActive() ||
        IsTackleEvasionActive() || IsTackleFallReactionActive() || IsAerialActionQueuedOrPlaying() ||
        !IsValid(Manager) || Manager->GetSoccerBall()!=Ball ||
        Manager->GetMatchPlayState()!=ESoccerMatchPlayState::Playing || !Manager->IsMatchPeriodGameplayActive() ||
        Manager->IsHalfTimeFieldTransitionActive() || Manager->IsOffsideRestartActive() || Manager->IsPenaltyKickRestartActive() ||
        Manager->IsGoalLineRestartActive() || Manager->IsThrowInRestartActive() || Manager->IsCharacterInVisualSubstitution(this) ||
        !Manager->CanCharacterTouchBallNow(this) ||
        (IsValid(Manager->GetPossessingCharacter()) && Manager->GetPossessingCharacter()!=this) ||
        (IsValid(Manager->GetLastTouchCharacter()) && Manager->GetLastTouchCharacter()!=this) ||
        FVector::Dist2D(GetActorLocation(),Ball->GetActorLocation())>145.f)
    { ResetAISharedReception34310537(TEXT("ACTION")); return false; }
    constexpr float Duration=.18f;
    const float Elapsed=GetWorld()->GetTimeSeconds()-AIReceptionStart34310537;
    if (Elapsed<0.f || Elapsed>=Duration)
    { ResetAISharedReception34310537(TEXT("TIME")); return false; }
    auto* ReceptionController=Cast<ASoccerAIController>(GetController());
    auto* Path=ReceptionController?ReceptionController->GetPathFollowingComponent():nullptr;
    if (!IsValid(Path)) { ResetAISharedReception34310537(TEXT("NAV")); return false; }
    const FVector ReceptionBeforeVelocity34310537=GetVelocity();
    const int32 ReceptionRevision34310537=Ball->GetTrajectoryRevision();
    if (Path->GetStatus()!=EPathFollowingStatus::Idle)
        Path->AbortMove(*this,FPathFollowingResultFlags::ForcedScript,FAIRequestID::CurrentRequest,EPathFollowingVelocityMode::Keep);
    if (!bAISharedReception34310537 || !bAIIsPossessingBall || ControlledBall!=Ball || !IsValid(Ball) ||
        Ball->GetTargetKickLaunchSerial()!=AIReceptionSerial34310537 ||
        Ball->GetTrajectoryRevision()!=ReceptionRevision34310537 ||
        FVector::DistSquared2D(GetVelocity(),ReceptionBeforeVelocity34310537)>1.f || !IsValid(Manager) ||
        (IsValid(Manager->GetPossessingCharacter()) && Manager->GetPossessingCharacter()!=this) ||
        (IsValid(Manager->GetLastTouchCharacter()) && Manager->GetLastTouchCharacter()!=this) ||
        !IsValid(ReceptionController) || GetController()!=ReceptionController || !IsValid(Path) || Path->GetStatus()!=EPathFollowingStatus::Idle ||
        GetCharacterMovement()!=Move)
    { ResetAISharedReception34310537(TEXT("NAV_CHANGED")); return true; }
    const float Wanted=SoccerAutoPassApproach34310537::CarrySpeed(AIReceptionSpeed34310537,Elapsed,Duration);
    ConsumeMovementInputVector();
    const FVector Velocity=AIReceptionDirection34310537*Wanted;
    Move->Velocity.X=Velocity.X; Move->Velocity.Y=Velocity.Y;
    return true;
}
