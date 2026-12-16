//SoccerAICharacter.h

#pragma once

#include "CoreMinimal.h"
#include "SoccerCharacterBase.h"
#include "SoccerKickDiag1.h"
#include "SoccerTeamTypes.h"
#include "SoccerAutoPassPreparation34310532.h"
#include "SoccerAutoPassDestination34310535.h"
#include "SoccerTurnFramePredictionUC55.h"
#include "SoccerAICharacter.generated.h"

class ASoccerMatchManager;
class UAnimMontage;
class UAnimInstance;
class UAnimSequence;
class USkeletalMeshComponent;
class UCurveTable;

UENUM(BlueprintType)
enum class ESoccerAIMovementMode : uint8
{
	Walk UMETA(DisplayName = "Walk"),
	Jog UMETA(DisplayName = "Jog"),
	Run UMETA(DisplayName = "Run"),
	FastRun UMETA(DisplayName = "Fast Run")
};

UENUM(BlueprintType)
enum class ESoccerAIMovementReason : uint8
{
	None UMETA(DisplayName = "None"),

	NearbyReposition UMETA(DisplayName = "Nearby Reposition"),
	ShapeSupport UMETA(DisplayName = "Shape Support"),
	NormalPlay UMETA(DisplayName = "Normal Play"),

	FreeBallRace UMETA(DisplayName = "Free Ball Race"),
	PressBallCarrier UMETA(DisplayName = "Press Ball Carrier"),
	DefensiveEmergencyRecovery UMETA(DisplayName = "Defensive Emergency Recovery"),
	AttackRunIntoSpace UMETA(DisplayName = "Attack Run Into Space"),
	ChaseOwnAutoPass UMETA(DisplayName = "Chase Own Auto Pass"),
	ReceivePass UMETA(DisplayName = "Receive Pass"),

	LowEnergyRecovery UMETA(DisplayName = "Low Energy Recovery"),
	GoalkeeperEmergency UMETA(DisplayName = "Goalkeeper Emergency")
};

UENUM(BlueprintType)
enum class ESoccerAIAerialHeaderTactic : uint8
{
	None UMETA(DisplayName = "None"),
	ShotAtGoal UMETA(DisplayName = "Shot At Goal"),
	PassToTeammate UMETA(DisplayName = "Pass To Teammate"),
	ProlongAttack UMETA(DisplayName = "Prolong Attack"),
	DefensiveClearance UMETA(DisplayName = "Defensive Clearance"),
	DefensivePass UMETA(DisplayName = "Defensive Pass")
};

class AActor;
class ASoccerBall;
class UAnimMontage;

UCLASS(Blueprintable)
class THIRDPERSONCPP_API ASoccerAICharacter : public ASoccerCharacterBase
{
	GENERATED_BODY()

public:
	ASoccerAICharacter();

	virtual void Tick(float DeltaTime) override;
    virtual void NotifyHit(UPrimitiveComponent* SelfComponentUC551,AActor* OtherActorUC551,
        UPrimitiveComponent* OtherComponentUC551,bool bSelfMovedUC551,FVector HitLocationUC551,
        FVector HitNormalUC551,FVector NormalImpulseUC551,const FHitResult& HitUC551) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// During scripted movements (for example, leaving the NavMesh for a
	// throw-in or corner), CharacterMovement is not the component that
	// changes the actor location. Expose the real scripted velocity so the
	// Animation Blueprint does not fall back to idle.
	virtual FVector GetVelocity() const override;

	void SetScriptedLocomotionVelocity(
		const FVector& WorldVelocity,
		ESoccerAIMovementMode MovementMode,
		ESoccerAIMovementReason MovementReason
	);

	void ClearScriptedLocomotionVelocity();

	// Mantiene la pelota en el punto de conduccion mientras una decision
	// tactica ordena al poseedor desplazarse sin soltarla. No bloquea robos.
	void SetAIPossessionCarryActive(bool bNewActive);

	UFUNCTION(BlueprintPure, Category = "Soccer|AI")
		AActor* GetHomePositionActor() const;

	void SetAIChasingBall(bool bNewAIChasingBall);

	void PossessAIBall(ASoccerBall* NewControlledBall);

	void ReleaseAIBall(bool bStartRecoveryCooldown = true);

	// Executes the already chosen recovery intention at the actual defensive
	// contact. It deliberately does not require or create dribble possession.
	void ExecuteImmediateAIContactKick(
		ASoccerBall* SoccerBall,
		const FVector& TargetLocation,
		float HorizontalSpeed,
		float MinTravelTime,
		float MaxTravelTime,
		bool bUseAirTarget,
		bool bTreatAsShot,
		bool bTreatAsControlledTouch,
		bool bForceGroundPass = false,
        bool bControlledTouchPrepared22 = false
	);

    // Raw tactical preflight must not consume profile random numbers.
    bool WouldAutoPassCrossOwnBody22(const ASoccerBall* Ball, const FVector& Target,
        float Speed, float MinTime, float MaxTime, bool* bOutPredictiveOnly = nullptr) const;
    bool IsAutoPassOwnBodyGuard22Enabled() const { return bUseAutoPassOwnBodyGuard22; }
    // Defensive contact: sample the execution target/speed exactly once,
    // before the referee or the previous carrier is notified.
    bool PrepareDefensiveAutoPass22(const ASoccerBall* Ball, FVector& InOutTarget,
        float& InOutSpeed, float MinTime, float MaxTime) const;

	bool IsAIPossessingBall() const;

	// Changes once for every newly acquired logical possession. Controllers use
	// this id to roll one decision episode instead of randomizing every frame.
	uint32 GetAIPossessionSequence() const
	{
		return AIPossessionSequence;
	}

	UFUNCTION(BlueprintPure, Category = "Soccer|Goalkeeper")
		bool IsGoalkeeperHoldingBall() const;

	bool HoldGoalkeeperBallInHands(
		ASoccerBall* SoccerBall
	);

	ASoccerBall* GetControlledAIBall() const;

	float PlayGoalkeeperDistributionMontage(
		ESoccerGoalkeeperDistributionType DistributionType
	);

	bool GetGoalkeeperDistributionMontagePlaybackState(
		ESoccerGoalkeeperDistributionType DistributionType,
		float& OutMontagePosition,
		float& OutMontageLength
	) const;

	bool MoveGoalkeeperDistributionByWorldDelta(
		const FVector& WorldDelta
	);

	// Saque lateral: la misma arquitectura in-place usada por las
	// distribuciones del arquero, pero disponible para jugadores de campo.
	bool HoldThrowInBall(ASoccerBall* SoccerBall);

	float PlayThrowInMontage();

	bool GetThrowInMontagePlaybackState(
		float& OutMontagePosition,
		float& OutMontageLength
	) const;

	bool MoveThrowInByWorldDelta(const FVector& WorldDelta);

	bool ReleaseHeldThrowInBallToAirTarget(
		const FVector& TargetLocation,
		float HorizontalSpeed,
		float MinTravelTime,
		float MaxTravelTime
	);

	bool ReleaseHeldGoalkeeperBallToAirTarget(
		const FVector& TargetLocation,
		float HorizontalSpeed,
		float MinTravelTime,
		float MaxTravelTime
	);

	bool ReleaseHeldGoalkeeperBallForDrop(
		float ForwardSpeed,
		float LateralSpeed,
		float UpwardSpeed
	);

	bool PlaceHeldGoalkeeperBallForDistribution();

	bool KickReleasedGoalkeeperDistributionBall(
		ASoccerBall* SoccerBall,
		const FVector& TargetLocation,
		float HorizontalSpeed,
		float MinTravelTime,
		float MaxTravelTime,
		bool bUseGroundPass
	);

	// Same montage selection/timing as the actual open-play kick, without starting it.
	void EstimateOpenPlayKickPreparation(const FVector& TargetLocation, float RequestedSpeed,
		float& OutContactDelay, float& OutNominalSpeed) const;

    bool IsReadyForOpenPlayPass52(const ASoccerBall* Ball) const;
    float GetAIKickPhysicalContactRadius52() const { return FMath::Max(1.0f, AIPendingKickMaxPhysicalContactDistance); }
    // Returns true only when this exact pending immediate pass was dispatched.
    bool DispatchRegisteredImmediatePass52(ASoccerBall* Ball, const FVector& Target);

	void KickAIBallToTarget(
		const FVector& TargetLocation,
		float HorizontalSpeed,
		float MinTravelTime,
		float MaxTravelTime
	);

	void KickAIBallToAirTarget(
		const FVector& TargetLocation,
		float HorizontalSpeed,
		float MinTravelTime,
		float MaxTravelTime,
        bool bRecordShotForStatistics5E = false
	);

	// Legacy generic restart kick animation. Kept as fallback when no authored
	// montage is assigned or a montage cannot be started.
	void PlayAIKickAnimationForRestart();

	// Starts one of the AI-owned pass/strike montages for a stationary restart
	// ball without giving the character normal dribble possession. The ball is
	// frozen until the authored impact delay and then launched by the montage.
	bool StartAIKickMontageForRestart(
		ASoccerBall* BallToKick,
		const FVector& TargetLocation,
		float HorizontalSpeed,
		float MinTravelTime,
		float MaxTravelTime,
		bool bUseAirTarget
	);

	// Training/gameplay callers can start the SAME open-play kick montage used
	// by KickAIBallToTarget, but receive an explicit success flag and NEVER
	// invoke its immediate-kick fallback if the montage cannot start.
	// Requires normal AI possession of BallToKick. Physical proximity at the
	// authored foot-impact time is enforced by the existing kick machinery.
	bool TryStartAIKickMontageForOpenPlay(
		ASoccerBall* BallToKick,
		const FVector& TargetLocation,
		float HorizontalSpeed,
		float MinTravelTime,
		float MaxTravelTime,
		bool bUseAirTarget = false,
		bool bForceGroundPass6AN = false,
		bool bResolveAtContact = false
	);

	// True while an AI pass/shot/restart montage is still active.
	bool IsAIKickMontageActive() const;

	// Restart state machines use this to complete the restart only after the
	// actual timed foot impact has launched the ball.
	bool HasAIKickMontageImpactedBall() const;

	// For normal kicks the controller remains locked through montage blend-out.
	// For an autopass it may resume the chase immediately after ball impact.
	bool ShouldAIKickMontageLockController() const;

	FVector GetPendingAIKickTarget() const;

	// Cancels only a montage that has not reached foot contact yet. Used by
	// restart cancellation paths so an obsolete timer cannot kick the ball later.
	void CancelAIKickMontageBeforeImpact();

	void StartAIAutoPassToLocation(
		const FVector& TargetLocation,
		float HorizontalSpeed,
		float MinTravelTime,
		float MaxTravelTime
	);

	// 6AM.7.2: training-only *physical* dribble touch. Bypasses kick and
	// turn montages (and their stop-motion lock), but retains the match's
	// profile-adjusted target/speed, ball impulse and autopass follow state.
	// Never invoked by the normal match tactical controller.
	bool StartTrainingRunningAutoPass6AM72(
		const FVector& TargetLocation,
		float HorizontalSpeed,
		float MinTravelTime,
		float MaxTravelTime
	);

	// 6AM.10: only use the match turn montage when its existing selector
	// accepts the actual target and running speed. No ordinary kick fallback.
	bool TryStartTrainingDribbleTurn6AM10(
		const FVector& TargetLocation,
		float HorizontalSpeed,
		float MinTravelTime,
		float MaxTravelTime
	);
	void CancelTrainingDribbleTurn6AM10();

	bool IsAIAutoPassActive() const;

	ASoccerBall* GetAIAutoPassBall() const;

	FVector GetAIAutoPassTargetLocation() const;

	FVector GetAIAutoPassStartBallLocation() const;

	float GetTimeSinceAIAutoPassStarted() const;

	void ClearAIAutoPassState();

	bool TryCollectAIAutoPassIfClose(float CollectDistance, ASoccerMatchManager* DestinationManager = nullptr);

    bool HasAISharedDestination34310535() const { return bAISharedDestination34310535; }
    bool UpdateAISharedDestination34310535(ASoccerMatchManager* DestinationManager);
    bool DriveAISharedApproach34310537(ASoccerMatchManager* Manager, bool bRecoveryApproach);
    bool DriveAISharedReception34310537(ASoccerMatchManager* Manager);
    bool OwnsAISharedReception34310537() const { return bAISharedReception34310537; }
    void ResetAISharedApproach34310537();

    void CancelAISharedRecovery34310536(const TCHAR* Reason);
    bool GetAISharedRecoveryMove34310536(FVector& Target, bool& bApproach) const
    {
        if (!bAISharedDestination34310535 || !bAIRecoveryActive34310536) return false;
        Target=AIRecoveryMove34310536; bApproach=bAIRecoveryApproach34310536; return true;
    }
    bool NeedsAISharedDestinationContact34310535() const
    { return bAISharedDestinationZone34310535 || AISharedDestination34310535.bNeedsCorrection; }

	float GetTimeSinceAIPossessionStarted() const;

	float GetTimeSinceAIBallReleased() const;

	bool IsAIPossessionProtected(float ProtectionTime) const;

	bool IsAIStealRecoveryActive(float RecoveryTime) const;

	void ConfigureAIAerialHeaderDecision(
		ESoccerAIAerialHeaderTactic NewTactic,
		const FVector& TargetLocation,
		float HorizontalSpeedOverride = -1.0f
	);

	void ClearAIAerialHeaderDecision();

	UFUNCTION(BlueprintPure, Category = "Soccer|AI Aerial")
	bool HasAIAerialHeaderTarget() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|AI Aerial")
	FVector GetAIAerialHeaderTargetLocation() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|AI Movement")
		float GetAIPlayerEnergyPercent() const;

	virtual void ResetRuntimeStateForIncomingSubstitute() override;

	void UpdateAIMovementModeForOrder(
		ESoccerAIOrder CurrentOrder,
		const FVector& DesiredMoveLocation,
		bool bHasDesiredMoveLocation
	);

	void RequestAIMovementReevaluation();

	void RequestAIMovementMode(
		ESoccerAIMovementMode NewMovementMode,
		ESoccerAIMovementReason NewMovementReason,
		bool bForceUpdate = false
	);

	// 6AL.6.3: opt-in boost for the three AvoidTackle training defenders.
	// 1.0 is the default everywhere else (including regular matches).
	void SetTrainingRunSpeedMultiplier6AL63(float Multiplier);

	//arquero
	UFUNCTION(BlueprintPure, Category = "Soccer|Goalkeeper")
		bool IsGoalkeeperActionActive() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Goalkeeper")
		ESoccerGoalkeeperAction GetCurrentGoalkeeperAction() const;

	bool StartGoalkeeperAction(
		ESoccerGoalkeeperAction NewGoalkeeperAction,
		float MontagePlayRate = 1.0f
	);

	void ClearGoalkeeperAction();

	UAnimMontage* GetGoalkeeperMontageForAction(
		ESoccerGoalkeeperAction GoalkeeperAction
	) const;

	bool GetGoalkeeperActionMontagePlaybackState(
		ESoccerGoalkeeperAction GoalkeeperAction,
		float& OutMontagePosition,
		float& OutMontageLength
	) const;

	bool TryGetGoalkeeperSaveCurveMotionLocalOffset(
		ESoccerGoalkeeperAction GoalkeeperAction,
		float MontageTime,
		FVector2D& OutLocalOffset
	) const;

	// Se configura inmediatamente antes de comenzar una atajada seleccionada.
	// Solo escala la fila Lateral de la CurveTable de movimiento; un valor menor
	// que 1.0 acorta el traslado y nunca se permiten valores negativos.
	void SetGoalkeeperSaveAdaptiveLateralScale(
		float NewScale,
		float MaximumExtraDistance
	);

	float GetGoalkeeperSaveAdaptiveLateralScale() const;

	// Correccion procedural congelada por el selector al comenzar la atajada.
	// El vector es local al arquero: X Forward, Y Lateral, Z Up.
	void SetGoalkeeperSaveNearPerfectContactCorrection(
		const FVector& NewLocalCorrection,
		float ContactMontageTime,
		float BlendInTime,
		float ReleaseTime
	);

	void ClearGoalkeeperSaveNearPerfectContactCorrection();

	void StopGoalkeeperActionMontage(
		float BlendOutTime = 0.08f
	);

	// Carrera hacia atras del arquero. La reproduccion ya no depende
	// del estado tactico Retreat: se activa cuando la velocidad real
	// de la capsula tiene componente negativa respecto del Forward
	// del personaje y se corta automaticamente al dejar de retroceder.
	bool StartGoalkeeperRetreatBackpedalAnimation();

	void StopGoalkeeperRetreatBackpedalAnimation(
		float BlendOutTime = -1.0f
	);

protected:
	void UpdateGoalkeeperRetreatBackpedalAnimationFromVelocity();

	virtual void BeginPlay() override;

	virtual void UpdateSoccerAnimationState() override;

	virtual bool ResolveAerialActiveHeaderTarget(
		FVector& OutTargetLocation
	) const override;

	virtual bool ResolveAerialDefensiveBlockTarget(
		FVector& OutTargetLocation
	) const override;

	virtual float ResolveAerialActiveHeaderSpeedOverride() const override;

	virtual float ResolveAerialDefensiveBlockSpeedOverride() const override;

	virtual void OnAerialBallContactResolved(
		const FSoccerAerialContactResult& ContactResult
	) override;

private:
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Timing|KickDiag2.2")
        bool bUseAutoPassOwnBodyGuard22 = true;

    bool RejectAutoPassImpact22(ASoccerBall* Ball, const FVector& Target,
        float Speed, float MinTime, float MaxTime, const TCHAR* Phase);

    bool bKickDiagContactMissLogged = false;
    bool bTurnDiagMissLogged = false;
    TWeakObjectPtr<ASoccerBall> TurnDiagBall;

    // KickDiag3: read-only instrumentation of the shared AI turn action.
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|KickDiag3")
        bool bLogKickDiag3 = true;

    // 34310.5.2: shadow prediction only. Never changes the AI turn decision.
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Approach 3431052")
    bool bLogAITurnApproach3431052 = true;
    float LastAITurnApproach3431052 = -1000.f;
    uint32 AITurnApproachId3431052 = 0;
    uint32 AITurnApproachPossession3431052 = 0;
    TWeakObjectPtr<ASoccerBall> AITurnApproachBall3431052;
    FVector AITurnApproachTarget3431052 = FVector::ZeroVector;
    void ObserveAITurnApproach3431052(const FVector& Target, UAnimMontage* LegacyMontage,
        const TCHAR* Via, int32 LegacyReady, float LegacyDelay, float LegacyMargin, float LegacyDistance);

    // Experimental progressive execution, only on a freshly viable immediate
    // plan. Legacy preparation/follow remain the fallback. No prep steering yet.
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Physics 34310531")
    bool bUseAIProgressiveTurn34310531 = true;
    // UC5: open-play field-player turns must have a valid predicted contact.
    // Disable to compare with UC4.3.3's AI behavior; training/Rondo unchanged.
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|UC5")
    bool bUseUC5PlannedAITurnContact = true;
    bool UseUC5PlannedAITurnContact() const;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|UC5.1")
    bool bUseUC51FrameContactPrediction = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|UC5.2")
    bool bUseUC52PreparedFramePrediction = true;
    bool HasAppliedAISharedPreparationUC52() const;
    // UC5.3 is read-only diagnostics, independent of the UC5.2 switch.
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|UC5.3")
    bool bLogAIReachUC53 = true;
    // UC5.4: executable, frame-aligned short approach for match field bots.
    // Disable to compare against UC5.3.1 without changing the contact model.
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|UC5.4")
    bool bUseUC54PredictivePreparation = true;
    // UC5.4.1: one earlier-time recovery per short AI reservation.
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|UC5.4.1")
    bool bUseUC541EarlierRecovery = true;
    // UC5.5: world-frame history + actual ground-braking parameters.
    // Disable to restore UC5.4.1's contact predictor without affecting execution.
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|UC5.5")
    bool bUseUC55VariableFramePrediction = true;
    // Opt-out returns the exact UC5.5 distance; UC5.5.1 observation is read-only.
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|UC5.5.1")
    bool bUseUC551FirstFollowPrediction = true;
    SoccerTurnFramePredictionUC55::FFrameHistory AIUC55FrameHistory;
    uint64 AIUC55HistoryFrame = static_cast<uint64>(-1);
    SoccerTurnFramePredictionUC55::FModel MakeAIFrameModelUC55(float LaunchFrame) const;
    bool bAIUC55Active = false;
    SoccerTurnFramePredictionUC55::FModel AIUC55LaunchModel;
    // Read-only reconstruction using the actual subsequent frame durations;
    // never used to accept a candidate (these intervals are not yet known).
    bool bAIUC55ReplayValid = false;
    uint64 AIUC55ReplayFrame = 0;
    int32 AIUC55ReplayCount = 0;
    float AIUC55ReplayElapsed = 0.f;
    float AIUC55ReplayTravel = 0.f;
    void ObserveAIFrameUC55(float Elapsed);
    void TraceAIPositionUC55(bool bReachAccepted);
    SoccerTurnFramePredictionUC55::FProgressUC551 AIUC551Progress;
    float AIUC551FirstObservedFrame = -1.f;
    int32 AIUC551BlockingHits = 0;
    int32 AIUC551CapsuleHits = 0;
    bool bAIUC551ContactReported = false;
    void TraceAIProgressEndUC551(const TCHAR* Reason);
    bool bAIUC541RecoveryMode = false;
    bool bAIUC54TraceReservation = false;
    bool bAIUC54PreparedMode = false;
    bool bAIUC53ObservedLaunch = false;
    int32 AIUC53LaunchRevision = -1;
    uint32 AIUC53LaunchSerial = 0;
    // Snapshot at montage launch for diagnostics only.
    bool bAIUC51Active = false;
    float AIUC51LaunchFrame = 0.f;
    bool bAIUC52PreparedLaunch = false;
    bool bAIUC52CorrectionActive = false;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Physics 34310531")
    bool bLogAIProgressiveTurn34310531 = true;
    // Post-contact movement is opt-out independently of preparation/braking.
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Resume 34310534")
    bool bUseAISharedTurnResume34310534 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Resume 34310534")
    bool bLogAISharedTurnResume34310534 = true;
    bool bAIProgressiveResume34310534 = false;
    bool bAIResumeInterrupted34310534 = false;
    float AIResumeDuration34310534 = 0.f;
    float AIResumeHit34310534 = 0.f;
    float AIResumeSpeed34310534 = 0.f;
    float AIResumeRetention34310534 = 1.f;
    uint32 AIResumeLaunchSerial34310534 = 0;
    UFUNCTION()
    void OnAIResumeBlendOut34310534(UAnimMontage* Montage, bool bInterrupted);
    void ArmAIProgressiveResume34310534(ASoccerBall* Ball, uint32 PreviousSerial);
    bool bAIProgressiveTurn34310531 = false;
    bool bAIProgressiveRotationOwned34310531 = false;
    bool bAIProgressiveStrong34310531 = false;
    bool bAIProgressiveReady34310531 = false;
    bool bAIProgressiveOldOrient34310531 = false;
    bool bAIProgressiveOldDesired34310531 = false;
    bool bAIProgressiveOldControllerYaw34310531 = false;
    float AIProgressiveStart34310531 = 0.f;
    float AIProgressiveBrake34310531 = .18f;
    float AIProgressiveSpeed34310531 = 0.f;
    float AIProgressiveFoot34310531 = -1.f;
    float AIProgressiveLastProbe34310531 = -1000.f;
    float AIProgressiveLastStep34310531 = -1000.f;
    FVector AIProgressiveOrigin34310531 = FVector::ZeroVector;
    FVector AIProgressiveIncoming34310531 = FVector::ZeroVector;
    bool FindImmediateProgressiveTurn34310531(const FVector& Target, float KickSpeed, float MinTime, float MaxTime,
        UAnimMontage*& Montage,
        FVector& Direction, float& Forced, float& Rate, float& Foot);
    void UpdateAIProgressiveMovement34310531();
    void RestoreAIProgressiveRotation34310531();
    void ResetAIProgressiveTurn34310531();
    void CancelAIProgressiveTurn34310531(const TCHAR* Reason);
    void ReportAIProgressiveImpact34310531();

    uint32 TurnDiag3Id = 0;
    uint32 TurnDiag3StartPossession = 0;
    uint32 TurnDiag3Attempt = 0;
    float TurnDiag3StartTime = 0.0f;
    float TurnDiag3ExpectedDelay = -1.0f;
    float TurnDiag3FirstOutsideMs = -1.0f;
    float TurnDiag3LastInsideMs = -1.0f;
    FVector TurnDiag3StartPlayer = FVector::ZeroVector;
    FVector TurnDiag3StartBall = FVector::ZeroVector;
    TWeakObjectPtr<UAnimMontage> TurnDiag3Montage;
    bool bTurnDiag3FinishFallback = false;
    bool bTurnDiag3PlayFailed = false;
    bool bTurnDiag3InImpact = false;
    const TCHAR* TurnDiag3LastResult = TEXT("NONE");

    void BeginTurnDiag3(UAnimMontage* Montage, float Angle, const FVector& Target, float ForcedSpeed);
    void SampleTurnDiag3(const TCHAR* Phase, const ASoccerBall* SampleBall, bool bDetail);
    void ResultTurnDiag3(const TCHAR* Result);
    void EndTurnDiag3();

    // KickDiag3.2: observe the real montage lifecycle without replacing
    // any existing per-montage delegates or controlling playback.
    TWeakObjectPtr<UAnimInstance> TurnDiag32AnimInstance;
    TWeakObjectPtr<UAnimMontage> TurnDiag32LastLiveMontage;
    bool bTurnDiag32Observing = false;
    int32 TurnDiag32LastState = -1;
    float TurnDiag32LastPositionMs = -1.f;
    void BeginTurnMontageDiag32(UAnimMontage* Montage, float RequestedRate);
    void SampleTurnMontageDiag32(const TCHAR* Phase);
    void EndTurnMontageDiag32();
    UFUNCTION()
    void OnTurnMontageBlendOut32(UAnimMontage* Montage, bool bInterrupted);
    UFUNCTION()
    void OnTurnMontageEnded32(UAnimMontage* Montage, bool bInterrupted);
    ESoccerKickIntentDiag1 PendingKickIntentDiag1 = ESoccerKickIntentDiag1::Other;
    ESoccerKickIntentDiag1 PendingTurnIntentDiag1 = ESoccerKickIntentDiag1::Auto;

	UAnimMontage* GetGoalkeeperDistributionMontage(
		ESoccerGoalkeeperDistributionType DistributionType
	) const;

	UPROPERTY(EditAnywhere, Category = "Soccer|Movement")
		float WalkSpeed = 180.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Movement")
		float JogSpeed = 350.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Movement")
		float RunSpeed = 600.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Movement")
		float FastRunSpeed = 800.0f;

	// Runtime-only: applied AFTER profile/energy movement speed selection.
	float TrainingRunSpeedMultiplier6AL63 = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI")
		AActor* HomePositionActor = nullptr;

	bool bAIIsChasingBall = false;

	bool bScriptedLocomotionVelocityActive = false;

	FVector ScriptedLocomotionVelocity = FVector::ZeroVector;

	void UpdateAIPossessedBallLocation();

	UPROPERTY()
		ASoccerBall* ControlledBall = nullptr;

	bool bAIIsPossessingBall = false;

	bool bAIPossessionCarryActive = false;

	bool bAICarryEntryBlendActive = false;

	FVector AICarryEntryBlendStartLocation = FVector::ZeroVector;

	float AICarryEntryBlendStartTime = -1000.0f;

	ESoccerAIAerialHeaderTactic AIAerialHeaderTactic =
		ESoccerAIAerialHeaderTactic::None;

	bool bHasAIAerialHeaderTarget = false;

	FVector AIAerialHeaderTargetLocation = FVector::ZeroVector;

	float AIAerialHeaderHorizontalSpeedOverride = -1.0f;

	// Indica que la posesión actual no es con los pies:
	// la pelota está físicamente adjunta a las manos del arquero.
	bool bGoalkeeperHoldingBall = false;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Ball"
	)
		FName GoalkeeperBallHoldSocketName =
		TEXT("GK_BallHold_R");

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Possession")
		float AIPossessedBallForwardOffset = 60.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Possession")
		float AIPossessedBallHeight = 11.0f;

	// Legacy compatibility only. Ordinary open-play carry no longer blends or
	// repositions the ball; animated pre-contact actions may still author it.
	UPROPERTY(EditAnywhere, Category = "Soccer|AI Possession", meta = (ClampMin = "0.0", ClampMax = "0.5"))
		float AICarryEntryBlendDuration = 0.12f;

	float LastAIPossessionStartTime = -1000.0f;

	uint32 AIPossessionSequence = 0;

	float LastAIBallReleasedTime = -1000.0f;

	UPROPERTY()
		ASoccerBall* AIAutoPassBall = nullptr;

	bool bAIAutoPassActive = false;

    UPROPERTY(EditAnywhere, Category = "Soccer|AI Auto Pass|Shared Destination 34310535")
        bool bUseAISharedDestination34310535 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Auto Pass|Shared Destination 34310535")
        bool bLogAISharedDestination34310535 = true;
    // Same default arrival/collection policy as the human. The AI still
    // supplies its own kick strength and travel-time range.
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Auto Pass|Shared Destination 34310535")
        float AISharedDestinationArrival34310535 = 120.f;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Auto Pass|Shared Destination 34310535")
        float AISharedDestinationStopSpeed34310535 = 120.f;
    SoccerAutoPassDestination34310535::FState AISharedDestination34310535;
    bool bAISharedDestination34310535 = false;
    bool bAISharedDestinationZone34310535 = false;
    uint32 AISharedDestinationId34310535 = 0;
    uint32 AISharedDestinationSerial34310535 = 0;
    float AISharedDestinationLastKick34310535 = -1000.f;
    float AISharedDestinationWaitLog34310535 = -1000.f;
    float AISharedDestinationInput34310535 = 0.f;
    float AISharedDestinationMin34310535 = 0.f;
    float AISharedDestinationMax34310535 = 0.f;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Auto Pass|Shared Recovery 34310536")
        bool bUseAISharedRecovery34310536 = true;
    bool bAIRecoveryActive34310536 = false;
    bool bAIRecoveryApproach34310536 = false;
    FVector AIRecoveryDirection34310536 = FVector::ZeroVector;
    FVector AIRecoveryMove34310536 = FVector::ZeroVector;
    float AIRecoverySide34310536 = 0.f;
    float AIRecoveryUntil34310536 = -1.f;
    int32 AIRecoveryCount34310536 = 0;
    float AIRecoveryLog34310536 = -1000.f;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Auto Pass|Initial Launch 34310538")
        bool bUseAIInitialRollingLaunch34310538 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Auto Pass|Initial Launch 34310538")
        bool bLogAIInitialRollingLaunch34310538 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Auto Pass|Rolling Calibration 343105381")
        bool bLogAIRollingCalibration343105381 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Auto Pass|Rolling Calibration 343105381")
        bool bPreferAISettledRolling343105381 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Auto Pass|Two Phase Prediction 343105383")
        bool bUseAITwoPhasePrediction343105383 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Auto Pass|Two Phase Prediction 343105383")
        bool bLogAITwoPhasePrediction343105383 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Auto Pass|Two Phase Prediction 343105383", meta=(ClampMin="100.0", ClampMax="1800.0"))
        float AIInitialRollingMaxSpeed343105383 = 1800.f;
    float PlanAIInitialRollingLaunch34310538(ASoccerBall* Ball, const FVector& Target,
        const FVector& ExecutedTarget, float OriginalInput, float AdjustedInput) const;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Auto Pass|Shared Reception 34310537")
        bool bUseAISharedReception34310537 = true;
    FVector AIApproachAxis34310537=FVector::ZeroVector;
    bool bAIApproachBrake34310537=false, bAIApproachRecover34310537=false;
    bool bAIApproachOvershot34310537=false, bAIApproachEmergency34310537=false;
    float AIApproachLast34310537=-1000.f, AIApproachLog34310537=-1000.f;
    uint64 AIApproachFrame34310537=0;
    bool bAISharedReception34310537=false;
    TWeakObjectPtr<ASoccerBall> AIReceptionBall34310537;
    FVector AIReceptionDirection34310537=FVector::ZeroVector;
    float AIReceptionStart34310537=0.f, AIReceptionSpeed34310537=0.f;
    uint32 AIReceptionId34310537=0, AIReceptionSerial34310537=0;
    void ResetAISharedReception34310537(const TCHAR* Reason);
    void ResetAISharedRecovery34310536();
    bool BeginAISharedRecovery34310536(const FVector& BallLocation, float Now, const TCHAR* Reason);
    void ResetAISharedDestination34310535(const TCHAR* Reason);
    void StartAISharedDestination34310535(ASoccerBall* Ball, const FVector& Target,
        float Speed, float MinTime, float MaxTime);
    bool HasAISharedDestinationFoot34310535(const ASoccerBall* Ball, float& Left, float& Right) const;


	FVector AIAutoPassTargetLocation = FVector::ZeroVector;

	float AIAutoPassStartTime = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Auto Pass")
		float AIAutoPassMinCollectDelay = 0.18f;

	FVector AIAutoPassStartBallLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Auto Pass")
		float AIAutoPassMinBallTravelDistanceBeforeCollect = 80.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Auto Pass")
		float AIAutoPassMaxCollectBallHeight = 180.0f;

	bool bAIIsKickingForAnimation = false;

	float AIKickingAnimationEndTime = -1000.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Animation")
		float AIKickAnimationDuration = 0.45f;

	// AI-only kick montage set. These intentionally remain separate from the
	// human character configuration so both systems can evolve independently.
	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Animations")
		UAnimMontage* RunningLeftLegPassMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Animations")
		UAnimMontage* RunningLeftLegSidePassMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Animations")
		UAnimMontage* RunningRightLegPassMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Animations")
		UAnimMontage* RunningRightLegSidePassMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Animations")
		UAnimMontage* StandLeftLegPassMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Animations")
		UAnimMontage* StandLeftLegSidePassMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Animations")
		UAnimMontage* StandRightLegPassMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Animations")
		UAnimMontage* StandRightLegSidePassMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Animations")
		UAnimMontage* StrikeLeftLegForwardJogMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Animations")
		UAnimMontage* StrikeRightLegForwardJogMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Selection")
		float AIShortKickMaxDistance = 2000.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Selection")
		float AILongKickMinDistance = 6000.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Selection")
		float AISideKickMinAngleDegrees = 45.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Selection")
		float AIRunningKickMinSpeed = 120.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Selection")
		float AIForcedLongAnglePassSpeed = 1300.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Timing")
		float AIPassKickImpactDelay = 0.25f;

	// Ordinary pass montages contact at their start, including ground/air passes.
	// Disable if the Blueprint still uses assets with an authored wind-up.
	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Timing")
		bool bAIImmediatePassKickImpact6AO55 = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Timing")
		float AIStrikeKickImpactDelay = 0.35f;

	// Set false if this AI Blueprint still uses the untrimmed strike assets.
	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Timing")
		bool bAIStrikeKickImpactAtMontageStart6AO53 = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Timing")
		float AIKickAnimationFinishExtraDelay = 0.05f;

	// If another possession or animation moves the frozen ball this far before
	// impact, the pending kick is cancelled instead of kicking a stolen ball.
	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Timing")
		float AIPendingKickMaxBallDriftDistance = 80.0f;

	// Open-play montages no longer freeze their ball. At the authored impact
	// instant the real simulated ball must still be physically kickable.
	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Timing|Physical Contact", meta = (ClampMin = "1.0"))
		float AIPendingKickMaxPhysicalContactDistance = 92.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Timing|Physical Contact")
		float AIPendingKickMinimumPhysicalContactHeight = -15.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Timing|Physical Contact", meta = (ClampMin = "10.0"))
		float AIPendingKickMaximumPhysicalContactHeight = 82.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Timing|Physical Contact")
		bool bUseAIKickMontagePhysicalTiming = true;

	// Maximum animation acceleration used to reach a live ball before it exits
	// the physical contact radius. A miss remains possible beyond this limit.
	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Timing|Physical Contact", meta = (ClampMin = "1.0", ClampMax = "3.0"))
		float AIKickMontageMaximumPhysicalPlayRate = 2.10f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Timing|Physical Contact", meta = (ClampMin = "0.10", ClampMax = "1.0"))
		float AIKickMontageContactWindowSafetyFraction = 0.72f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Timing|Physical Contact", meta = (ClampMin = "0.01", ClampMax = "0.20"))
		float AIKickMontageMinimumPhysicalImpactDelay = 0.05f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Kick Animations|Defensive Contact")
		bool bPlayImmediateDefensiveContactAnimation = true;

	UPROPERTY()
		ASoccerBall* PendingAIKickBall = nullptr;

	UAnimMontage* ActiveAIKickMontage = nullptr;

	FVector PendingAIKickTarget = FVector::ZeroVector;
	FVector PendingAIKickStartBallLocation = FVector::ZeroVector;

	float PendingAIKickHorizontalSpeed = 0.0f;
	float PendingAIKickMinTravelTime = 0.0f;
	float PendingAIKickMaxTravelTime = 0.0f;

	bool bAIKickMontageActive = false;
	bool bPendingAIKickUsesAirTarget = false;
	bool bPendingAIKickForceGround6AN = false;
	bool bPendingAIKickHasImpactedBall = false;
    bool bPendingAIKickImmediateDispatch52 = false;
	bool bLastAIKickMontageEndedAfterImpact = false;
	bool bPendingAIKickIsAutoPass = false;
	bool bPendingAIKickIsRestart = false;
    bool bPendingAIKickIsShotForStatistics5E = false;

	FTimerHandle AIKickImpactTimerHandle;
	FTimerHandle AIKickFinishTimerHandle;

	void StartAIKickAnimation();

	UAnimMontage* SelectAIKickMontageForTarget(
		const FVector& TargetLocation,
		float& OutHorizontalSpeed
	) const;

	UAnimMontage* SelectAIKickMontageForBallLocation(
		const FVector& BallLocation,
		const FVector& TargetLocation,
		float& OutHorizontalSpeed,
		bool bAllowShortPassMontage6AN1 = false
	) const;

	bool StartAIKickMontage(
		UAnimMontage* KickMontage,
		const FVector& TargetLocation,
		float HorizontalSpeed,
		float MinTravelTime,
		float MaxTravelTime,
		bool bUseAirTarget,
		bool bTreatAsAutoPass = false
	);

	bool StartAIKickMontageWithBall(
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
	);

	float GetAIKickImpactDelayForMontage(
		UAnimMontage* KickMontage,
		float MontageDuration
	) const;

	float CalculateAIKickImpactDelay(float AuthoredImpactDelay, float MontageDuration, float MontagePlayRate) const;
	void PerformPendingAIKickImpact();
	void FinishPendingAIKickAnimation();
	void CancelPendingAIKickAnimation(bool bReleaseFrozenBall);
	bool ShouldCancelPendingAIKickAnimation() const;
	bool IsPendingAIKickBallWithinPhysicalContact() const;
	bool IsBallWithinAIKickPhysicalContact(const ASoccerBall* SoccerBall) const;
	float BuildAIKickMontagePhysicalPlayRate(
		const ASoccerBall* SoccerBall,
		float AuthoredImpactDelay,
		bool bTreatAsRestart
	) const;

	bool TryStartAIDribbleTurnAutoPassToLocation(
		const FVector& TargetLocation,
		float HorizontalSpeed,
		float MinTravelTime,
		float MaxTravelTime
	);

	void StartAIDribbleTurnAutoPass(
		const FVector& DesiredDirection,
		UAnimMontage* TurnMontage,
		const FVector& TargetLocation,
		float HorizontalSpeed,
		float MinTravelTime,
		float MaxTravelTime,
		float ForcedLocomotionSpeed,
        float ProgressiveRate34310531 = 0.f, float ProgressiveFoot34310531 = -1.f,
        bool bPreparedLaunchUC52 = false
	);

	void PerformAIDribbleTurnAutoPassImpact();

	void FinishAIDribbleTurnAutoPassAnimation();

	void ExecuteAIAutoPassImmediate(
		const FVector& TargetLocation,
		float HorizontalSpeed,
		float MinTravelTime,
		float MaxTravelTime,
		bool bPlayGenericKickAnimation
	);

	UAnimMontage* SelectAIDribbleTurnMontageForDirection(
		const FVector& DesiredDirection,
		float CurrentSpeed,
		float& OutAngleDegrees,
		float& OutForcedLocomotionSpeed
	) const;

	void StartAIDribbleTurnActorRotation(
		const FVector& DesiredDirection,
		float Duration
	);

	void UpdateAIDribbleTurnActorRotation(float DeltaTime);

public:
	UFUNCTION(BlueprintPure, Category = "Soccer|AI Animation")
		bool IsAIDribbleTurnAutoPassActive() const;

    // 0: normal decision; 1: preparation owns movement; 2: unsafe/replan.
    int32 PlanTurnPreparation31(const FVector& Target, float Speed, float MinTime,
        float MaxTime, ESoccerKickIntentDiag1 Intent, bool bTraining = false);
    // 0: inactive/ended; 1: move to OutApproach; 2: ready for rule gate + commit;
    // 3: shared component already supplied analog movement; no navigation.
    int32 UpdateTurnPreparation31(FVector& OutApproach);
    bool CommitTurnPreparation31();
    void CancelTurnPreparation31(const TCHAR* Reason);
    bool IsTurnPreparation31Active() const { return bTurnPrep31Active; }
    bool OwnsAISharedPreparation34310533() const
    { return bTurnPrep31Active && bAISharedTurn34310533; }
    bool OwnsAIProgressiveTurnMovement34310531() const
    { return bAIProgressiveTurn34310531 && bAIDribbleTurnAutoPassActive &&
        (!bAIDribbleTurnAutoPassHasImpactedBall || bAIProgressiveResume34310534); }
    // Called from both ticks: whichever executes first releases movement on interruption.
    void ValidateAIProgressiveResume34310534(bool bDebugIsolation = false);
    bool UsesTurnPreparationContinuity32() const { return bUseTurnPreparationContinuity32; }
    void ObserveTurnPreparationOwner32(ASoccerCharacterBase* GlobalOwner);

    // Only the native branching point of the actual running turn may request contact.
    void HandleTurnContactNotify34(USkeletalMeshComponent* NotifyMesh,
        UAnimMontage* NotifyMontage, int32 NotifyInstanceId, bool bDeferredUC1 = false, bool bPoseReadyUC1 = true);


private:
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|KickDiag3.1")
    bool bUseTurnPreparation31 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|KickDiag3.1", meta=(ClampMin="0.10", ClampMax="1.50"))
    float TurnPreparationMaxSeconds31 = 0.75f;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|KickDiag3.1", meta=(ClampMin="0.0", ClampMax="0.15"))
    float TurnPreparationMinFrameMargin31 = 0.025f;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|KickDiag3.1", meta=(ClampMin="0.0", ClampMax="15.0"))
    float TurnPreparationReachMargin31 = 4.f;

    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|KickDiag3.2")
    bool bUseTurnPreparationContinuity32 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|KickDiag3.2", meta=(ClampMin="0.0", ClampMax="2.0"))
    float TurnPreparationExtraPhysicsFrames32 = 1.f;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|KickDiag3.2")
    bool bLogTurnMontage32 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|KickDiag3.4")
    bool bUseTurnContactNotify34 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|KickDiag3.4")
    bool bLogTurnContactNotify34 = true;

    bool bTurnContactNotifyMode34 = false;
    bool bTurnContactFromNotify34 = false;
    int32 TurnContactInstanceId34 = INDEX_NONE;
    uint32 TurnContactPossession34 = 0;
    TWeakObjectPtr<UAnimInstance> TurnContactAnim34;
    TWeakObjectPtr<UAnimMontage> TurnContactMontage34;
    float ResolveTurnImpactDelay34(UAnimMontage* Montage, bool bStrong,
        bool& bOutNotify, float& OutMarkerTime) const;
    float GetTurnContactWatchdogMargin34() const;
    bool IsTurnContactInstanceLive34() const;
    const TCHAR* GetTurnContactCancelReason34() const;
    void CancelTurnContactImpact34(const TCHAR* Reason);
    void ResetTurnContact34();

    int32 TurnPrep32LastGlobalOwnerState = -1;
    TWeakObjectPtr<ASoccerCharacterBase> TurnPrep32LastGlobalOwner;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Shared Preparation 34310533")
    bool bUseAISharedPreparation34310533 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Shared Preparation 34310533")
    bool bLogAISharedPreparation34310533 = true;
    SoccerAutoPassPreparation34310532::FComponent AISharedPreparation34310533;
    bool bAISharedTurn34310533 = false;
    uint32 AISharedId34310533 = 0;
    int32 AISharedRevision34310533 = -1;
    uint64 AISharedMoveFrame34310533 = static_cast<uint64>(-1);
    float AISharedLastSearch34310533 = -1000.f;
    TWeakObjectPtr<UAnimMontage> AISharedMontage34310533;
    bool BuildAIProgressiveInput34310533(const FVector& Target, float KickSpeed, float MinTime, float MaxTime,
        UAnimMontage*& Montage,
        FVector& Direction, float& Forced, SoccerTurnApproachPlanner343101::FInput& In,
        bool bPreparing, const TCHAR** OutFailure = nullptr);
    void TraceAIReachUC53(const SoccerTurnApproachPlanner343101::FInput& In,
        const TArray<FSoccerBallTrajectorySample>& Samples, const SoccerTurnApproachPlanner343101::FResult& Result,
        const UAnimMontage* Montage, const TCHAR* Route,
        const SoccerTurnApproachPlanner343101::FReachAuditUC53* Alternative = nullptr);
    void TraceAILiveReachUC53(bool bWithinReach);
    bool ValidateAIProgressiveEarly34310533(const SoccerTurnApproachPlanner343101::FInput& In,
        const TArray<FSoccerBallTrajectorySample>& Samples,
        const SoccerTurnApproachPlanner343101::FCandidate& Candidate, float& Foot);
    bool TryReserveAISharedPreparation34310533(const FVector& Target, float KickSpeed, float MinTime, float MaxTime);
    int32 UpdateAISharedPreparation34310533();
    void ClearAISharedPreparation34310533(const TCHAR* Reason);
    bool bTurnPrep31Active = false;
    bool bTurnPrep31Training = false;
    bool bTurnPrep31Tried = false;
    bool bTurnPrep31RetryLogged = false;
    uint32 TurnPrep31Sequence = 0;
    uint32 TurnPrep31Id = 0;
    uint32 TurnPrep31CommitId = 0;
    TWeakObjectPtr<ASoccerBall> TurnPrep31Ball;
    FVector TurnPrep31Target = FVector::ZeroVector;
    float TurnPrep31Speed = 0.f, TurnPrep31Min = 0.f, TurnPrep31Max = 0.f;
    float TurnPrep31Start = 0.f, TurnPrep31LastLog = -1000.f;
    ESoccerKickIntentDiag1 TurnPrep31Intent = ESoccerKickIntentDiag1::Auto;
    UAnimMontage* SelectTurnCandidate31(const FVector& Target, float SelectionSpeed,
        FVector& OutDirection, float& OutAngle, float& OutForced) const;
    bool IsTurnWindowViable31(UAnimMontage* Montage, float ForcedSpeed,
        float& OutDelay, float& OutMargin, float& OutPredictedDistance) const;
    UAnimMontage* SelectPreparedTurn31(FVector& OutDirection, float& OutAngle, float& OutForced) const;
    bool IsTurnPrepOwner31() const;
    void LogTurnPrep31(const TCHAR* Phase, float Delay, float Margin, float Predicted) const;

	bool bAIDribbleTurnAutoPassActive = false;

	// Training-only ownership: cancellation must not change match turns.
	bool bTrainingDribbleTurn6AM10 = false;
	UPROPERTY(Transient)
	UAnimMontage* TrainingDribbleTurnMontage6AM10 = nullptr;
	bool ShouldCancelTrainingDribbleTurn6AM10() const;

	bool bAIDribbleTurnAutoPassHasImpactedBall = false;

	FVector AIDribbleTurnCurrentDirection = FVector::ZeroVector;

	FVector ActiveAIDribbleTurnDirection = FVector::ZeroVector;

	FVector ActiveAIDribbleTurnAutoPassTargetLocation = FVector::ZeroVector;

	float ActiveAIDribbleTurnAutoPassHorizontalSpeed = 0.0f;

	float ActiveAIDribbleTurnAutoPassMinTravelTime = 0.0f;

	float ActiveAIDribbleTurnAutoPassMaxTravelTime = 0.0f;

	float ActiveAIDribbleTurnForcedLocomotionSpeed = 0.0f;

	FTimerHandle AIDribbleTurnImpactTimerHandle;

	FTimerHandle AIDribbleTurnFinishTimerHandle;

	bool bIsAIDribbleTurnActorRotating = false;

	FRotator AIDribbleTurnActorStartRotation = FRotator::ZeroRotator;

	FRotator AIDribbleTurnActorTargetRotation = FRotator::ZeroRotator;

	float AIDribbleTurnActorRotationElapsedTime = 0.0f;

	float AIDribbleTurnActorRotationCurrentDuration = 0.0f;

	float AIDribbleTurnActorTotalYawDelta = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Strong Run Animations")
		UAnimMontage* AIStrongRunDribbleTurnLeft45To90Montage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Strong Run Animations")
		UAnimMontage* AIStrongRunDribbleTurnRight45To90Montage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Strong Run Animations")
		UAnimMontage* AIStrongRunDribbleTurnLeftOver90Montage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Strong Run Animations")
		UAnimMontage* AIStrongRunDribbleTurnRightOver90Montage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Normal Run Animations")
		UAnimMontage* AINormalRunDribbleTurnLeft45To90Montage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Normal Run Animations")
		UAnimMontage* AINormalRunDribbleTurnRight45To90Montage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Normal Run Animations")
		UAnimMontage* AINormalRunDribbleTurnLeftOver90Montage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Normal Run Animations")
		UAnimMontage* AINormalRunDribbleTurnRightOver90Montage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Strong Run")
		float AIStrongRunDribbleTurnMinPlayerSpeed = 700.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Strong Run")
		float AIStrongRunDribbleTurnMinAngleDegrees = 40.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Strong Run")
		float AIStrongRunDribbleTurnHardAngleDegrees = 120.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Strong Run")
		float AIStrongRunDribbleTurnImpactDelay = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Strong Run")
		float AIStrongRunDribbleTurnFinishExtraDelay = 0.05f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Strong Run")
		float AIStrongRunDribbleTurnQuickRotationDuration = 0.05f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Strong Run")
		float AIStrongRunDribbleTurnForcedSpeed = 800.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Normal Run")
		float AINormalRunDribbleTurnMinPlayerSpeed = 450.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Normal Run")
		float AINormalRunDribbleTurnMaxPlayerSpeed = 700.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Normal Run")
		float AINormalRunDribbleTurnMinAngleDegrees = 40.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Normal Run")
		float AINormalRunDribbleTurnHardAngleDegrees = 120.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Normal Run")
		float AINormalRunDribbleTurnImpactDelay = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Normal Run")
		float AINormalRunDribbleTurnFinishExtraDelay = 0.05f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Normal Run")
		float AINormalRunDribbleTurnQuickRotationDuration = 0.07f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Dribble Turn|Normal Run")
		float AINormalRunDribbleTurnForcedSpeed = 600.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Energy")
		float MaxAIPlayerEnergy = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soccer|AI Energy", meta = (AllowPrivateAccess = "true"))
		float AIPlayerEnergy = 100.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Energy")
		float AIFastRunEnergyDrainPerSecond = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Energy")
		float AIRunEnergyDrainPerSecond = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Energy")
		float AIJogEnergyRecoveryPerSecond = 2.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Energy")
		float AIWalkEnergyRecoveryPerSecond = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Energy")
		float AIIdleEnergyRecoveryPerSecond = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Energy")
		float AIEnergyMovingSpeedThreshold = 10.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Energy|Fast Run")
		float AIFastRunMinimumSpeed = 640.0f;

	// Unmodified movement values used to reapply a different runtime PlayerProfile
	// without multiplying already-tuned speeds.
	bool bPlayerProfilePhysicalBaselineCaptured = false;
	float PlayerProfileBaselineWalkSpeed = 0.0f;
	float PlayerProfileBaselineJogSpeed = 0.0f;
	float PlayerProfileBaselineRunSpeed = 0.0f;
	float PlayerProfileBaselineFastRunSpeed = 0.0f;
	float PlayerProfileBaselineFastRunMinimumSpeed = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Energy|Fast Run")
		float AIFastRunFullSpeedEnergy = 80.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Energy|Fast Run")
		float AIFastRunMinimumSpeedEnergy = 30.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Movement Decision")
		float AIMovementShortDistance = 220.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Movement Decision")
		float AIMovementMediumDistance = 700.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Movement Decision")
		float AIMovementLongDistance = 1300.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Movement Decision")
		float AIMovementTargetShiftReevaluationDistance = 420.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Movement Decision")
		float AIMovementTargetReachedDistance = 130.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Movement Decision")
		float AIMovementPassiveReviewInterval = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Movement Decision")
		float AINormalFastRunMinimumEnergyPercent = 0.28f;

	UPROPERTY(EditAnywhere, Category = "Soccer|AI Movement Decision")
		float AIEmergencyFastRunMinimumEnergyPercent = 0.08f;

	ESoccerAIMovementMode CurrentAIMovementMode =
		ESoccerAIMovementMode::Run;

	ESoccerAIMovementReason CurrentAIMovementReason =
		ESoccerAIMovementReason::NormalPlay;

	ESoccerAIOrder LastAIMovementOrderAtDecision =
		ESoccerAIOrder::ReturnHome;

	FVector LastAIMovementTargetLocation =
		FVector::ZeroVector;

	bool bHadAIMovementTargetAtDecision = false;

	bool bAIMovementReevaluationRequested = true;

	float LastAIMovementDecisionTime = -1000.0f;

	void UpdateAIPlayerEnergy(float DeltaTime);
	void ApplyPlayerProfilePhysicalTuning();
	virtual void OnPlayerProfileChangedForMatch() override;

	void UpdateAIMovementSpeed();

	float GetAIBaseSpeedForMode(
		ESoccerAIMovementMode MovementMode
	) const;


	float GetEnergyAdjustedAIFastRunSpeed() const;

	bool IsAIMovementEmergencyReason(
		ESoccerAIMovementReason MovementReason
	) const;

	ESoccerAIMovementMode LimitAIMovementModeByEnergy(
		ESoccerAIMovementMode DesiredMode,
		ESoccerAIMovementReason DesiredReason
	) const;

	bool ShouldKeepCurrentAIMovementDecision(
		ESoccerAIOrder CurrentOrder,
		const FVector& DesiredMoveLocation,
		bool bHasDesiredMoveLocation
	) const;

	void ChooseAIMovementModeAndReasonForOrder(
		ESoccerAIOrder CurrentOrder,
		const FVector& DesiredMoveLocation,
		bool bHasDesiredMoveLocation,
		ESoccerAIMovementMode& OutMovementMode,
		ESoccerAIMovementReason& OutMovementReason
	) const;

	void ApplyAIMovementDecision(
		ESoccerAIMovementMode NewMovementMode,
		ESoccerAIMovementReason NewMovementReason,
		ESoccerAIOrder CurrentOrder,
		const FVector& DesiredMoveLocation,
		bool bHasDesiredMoveLocation
	);

	//arquero
		// Nuevas animaciones in place de atajada.

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Save Animations"
	)
		UAnimMontage*
		GoalkeeperBodyBlockCatchToLeftMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Save Animations"
	)
		UAnimMontage*
		GoalkeeperBodyBlockCatchToRightMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Save Animations"
	)
		UAnimMontage*
		GoalkeeperBodyBlockDeflectToLeftMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Save Animations"
	)
		UAnimMontage*
		GoalkeeperBodyBlockDeflectToRightMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Save Animations"
	)
		UAnimMontage*
		GoalkeeperCatchAbdomenMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Save Animations"
	)
		UAnimMontage*
		GoalkeeperCatchFaceToLeftMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Save Animations"
	)
		UAnimMontage*
		GoalkeeperCatchFaceToRightMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Save Animations"
	)
		UAnimMontage*
		GoalkeeperCatchOverHeadJumpToLeftMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Save Animations"
	)
		UAnimMontage*
		GoalkeeperCatchOverHeadJumpToRightMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Save Animations"
	)
		UAnimMontage*
		GoalkeeperCatchOverHeadRunJumpMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Save Animations"
	)
		UAnimMontage*
		GoalkeeperDivingSaveFloorToLeftMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Save Animations"
	)
		UAnimMontage*
		GoalkeeperDivingSaveFloorToRightMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Save Animations"
	)
		UAnimMontage*
		GoalkeeperDivingSaveOneMeterToLeftMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Save Animations"
	)
		UAnimMontage*
		GoalkeeperDivingSaveOneMeterToRightMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Save Animations"
	)
		UAnimMontage*
		GoalkeeperScoopToLeftMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Save Animations"
	)
		UAnimMontage*
		GoalkeeperScoopToRightMontage = nullptr;
	//x///

	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Animations")
		UAnimMontage* GoalkeeperCatchLowMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Animations")
		UAnimMontage* GoalkeeperCatchChestMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Animations")
		UAnimMontage* GoalkeeperCatchHighForwardMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Animations")
		UAnimMontage* GoalkeeperCatchHighRightMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Animations")
		UAnimMontage* GoalkeeperBodyBlockLeftMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Animations")
		UAnimMontage* GoalkeeperBodyBlockRightMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Animations")
		UAnimMontage* GoalkeeperBodyBlockLeftAltMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Animations")
		UAnimMontage* GoalkeeperDivingSaveLeftMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Animations")
		UAnimMontage* GoalkeeperDivingSaveRightMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Animations")
		UAnimMontage* GoalkeeperMissMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Distribution Animations"
	)
		UAnimMontage* GoalkeeperOverhandThrowMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Distribution Animations"
	)
		UAnimMontage* GoalkeeperDropKickMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Distribution Animations"
	)
		UAnimMontage* GoalkeeperPlacingBallShortMontage = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Distribution Animations"
	)
		UAnimMontage* GoalkeeperPlacingBallLongMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Animation")
		UAnimMontage* ThrowInMontage = nullptr;

	// Puede ser un socket creado para la pelota o directamente un hueso.
	// Reutiliza por defecto el socket que ya sostiene la pelota del arquero.
	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Ball")
		FName ThrowInBallHoldSocketName = TEXT("GK_BallHold_R");

	// Animacion in-place de carrera hacia atras. Se reproduce como
	// Dynamic Montage cuando la velocidad real del arquero apunta en
	// sentido contrario a su Forward, independientemente de Retreat.
	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Retreat Animation"
	)
		UAnimSequence* GoalkeeperRetreatBackpedalAnimation = nullptr;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Retreat Animation"
	)
		FName GoalkeeperRetreatBackpedalSlotName = TEXT("DefaultSlot");

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Retreat Animation",
		meta = (ClampMin = "0.10", UIMin = "0.50", UIMax = "2.00")
	)
		float GoalkeeperRetreatBackpedalPlayRate = 1.0f;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Retreat Animation",
		meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "0.5")
	)
		float GoalkeeperRetreatBackpedalBlendInTime = 0.10f;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Retreat Animation",
		meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "0.5")
	)
		float GoalkeeperRetreatBackpedalBlendOutTime = 0.10f;

	// Un numero alto permite tratar la secuencia como loop mientras la
	// velocidad longitudinal del arquero siga siendo negativa.
	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Retreat Animation",
		meta = (ClampMin = "1", UIMin = "1", UIMax = "1000")
	)
		int32 GoalkeeperRetreatBackpedalLoopCount = 1000;

	// Histeresis de velocidad longitudinal (cm/s): entra en backpedal
	// cuando ForwardSpeed <= -StartSpeed y sale cuando
	// ForwardSpeed >= -StopSpeed. Start debe ser mayor que Stop.
	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Retreat Animation",
		meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "500.0")
	)
		float GoalkeeperBackpedalStartSpeed = 70.0f;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Goalkeeper|Retreat Animation",
		meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "300.0")
	)
		float GoalkeeperBackpedalStopSpeed = 20.0f;

	UPROPERTY(Transient)
		UAnimMontage* ActiveGoalkeeperRetreatBackpedalMontage = nullptr;

	bool bGoalkeeperActionActive = false;

	ESoccerGoalkeeperAction CurrentGoalkeeperAction =
		ESoccerGoalkeeperAction::None;

	float GoalkeeperActionEndTime = -1000.0f;

	void UpdateGoalkeeperActionState();

	// ============================================================
	// GOALKEEPER SAVE CURVE MOTION
	// ============================================================

	UPROPERTY(
		EditAnywhere,
		Category =
		"Soccer|Goalkeeper|Save Curve Motion"
	)
		bool bUseGoalkeeperSaveCurveMotion = true;

	UPROPERTY(
		EditAnywhere,
		Category =
		"Soccer|Goalkeeper|Save Curve Motion"
	)
		bool bDebugGoalkeeperSaveCurveMotion = false;

	UPROPERTY(
		EditAnywhere,
		Category =
		"Soccer|Goalkeeper|Save Curve Motion",
		meta = (
			ClampMin = "0.0",
			UIMin = "0.0",
			UIMax = "2.0"
			)
	)
		float GoalkeeperSaveCurveMotionScale = 1.0f;

	// Factor runtime congelado al iniciar el montage. No se expone como tuning
	// porque lo calcula el selector a partir de pelota, manos y curva lateral.
	float GoalkeeperSaveAdaptiveLateralScale = 1.0f;

	float GoalkeeperSaveAdaptiveLateralMaximumExtraDistance = 0.0f;

	// Runtime de Etapa 15B. Se configura justo antes del montage y se resetea
	// al terminar la accion; no son valores de tuning del Character.
	FVector GoalkeeperSaveNearPerfectContactCorrectionLocal = FVector::ZeroVector;
	float GoalkeeperSaveNearPerfectContactMontageTime = 0.0f;
	float GoalkeeperSaveNearPerfectCorrectionBlendInTime = 0.18f;
	float GoalkeeperSaveNearPerfectCorrectionReleaseTime = 0.22f;
	bool bGoalkeeperSaveNearPerfectCorrectionConfigured = false;

	UPROPERTY(
		EditAnywhere,
		Category =
		"Soccer|Goalkeeper|Save Curve Motion|Curves"
	)
		TMap<
		ESoccerGoalkeeperAction,
		UCurveTable*
		> GoalkeeperSaveMotionCurveTables;

	bool bGoalkeeperSaveCurveMotionInitialized =
		false;

	FVector GoalkeeperSaveMotionStartLocation =
		FVector::ZeroVector;

	// La correccion vertical 15B se aplica al Mesh, no a la capsula, para que
	// una correccion hacia abajo no quede bloqueada por el piso.
	FVector GoalkeeperSaveMotionInitialMeshRelativeLocation =
		FVector::ZeroVector;

	FVector GoalkeeperSaveMotionForwardDirection =
		FVector::ForwardVector;

	FVector GoalkeeperSaveMotionRightDirection =
		FVector::RightVector;

	FVector2D GoalkeeperSaveMotionInitialLocalDisplacement =
		FVector2D::ZeroVector;

	UCurveTable* GetGoalkeeperSaveMotionCurveTable(
		ESoccerGoalkeeperAction GoalkeeperAction
	) const;

	bool EvaluateGoalkeeperSaveLocalDisplacement(
		ESoccerGoalkeeperAction GoalkeeperAction,
		float MontageTime,
		FVector2D& OutLocalDisplacement
	) const;

	bool InitializeGoalkeeperSaveCurveMotion();

	bool ApplyGoalkeeperSaveCurveMotionAtTime(
		float MontageTime
	);

	float GetGoalkeeperSaveNearPerfectContactCorrectionAlpha(
		float MontageTime
	) const;

	void UpdateGoalkeeperSaveCurveMotion();

	void CommitGoalkeeperSaveCurveMotionToEnd();

	void ResetGoalkeeperSaveCurveMotion();

};
