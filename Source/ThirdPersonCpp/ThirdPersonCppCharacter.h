// ThirdPersonCppCharacter.h

#pragma once

#include "CoreMinimal.h"
#include "SoccerCharacterBase.h"
#include "SoccerTurnPlanner3422.h"
#include "SoccerAutoPassPreparation34310532.h"
#include "SoccerAutoPassDestination34310535.h"
#include "SoccerTurnFramePredictionUC55.h"
#include "SoccerHumanCollisionAuditUC63.h"
#include "SoccerStrideAuditUC71.h"
#include "SoccerStepPredictionUC73.h"
#include "SoccerStepAuditUC731.h"
#include "SoccerStrideChoiceUC743.h"
#include "SoccerStrideDriveUC75.h"
#include "SoccerStrideSequenceUC76.h"
#include "ThirdPersonCppCharacter.generated.h"

class ASoccerBall;
class USpringArmComponent;
class UCameraComponent;
class UAnimMontage;
class UAnimSequence;
class UAnimInstance;
class USkeletalMeshComponent;
class AActor;
class UStaticMeshComponent;
class UPrimitiveComponent;

class ASoccerAICharacter;
class ASoccerMatchManager;
class USoccerLocomotionContact34223Component;
namespace SoccerTurnApproachPlanner343101 { struct FInput; }

enum class ESoccerPlayerControlState : uint8
{
	Manual,
	ChasingBall,
	PossessingBall,
	DribbleTurning,
	Kicking
};

enum class ESoccerPendingKickMode : uint8
{
	None,
	KickAndFollow,
	KickAndRelease
};

UCLASS(config = Game)
class THIRDPERSONCPP_API AThirdPersonCppCharacter : public ASoccerCharacterBase
{
	GENERATED_BODY()

public:
	AThirdPersonCppCharacter();
    // Called only from the AnimInstance game-thread pre-update.
    float ReadStrideNodeUC75(bool& bBody752) { bBody752=(Stride75.Mode==1 || Stride75.Mode==3); Stride75.Seen=true; return Stride75.Amount; }
	void BindRondoBall(ASoccerBall* NewBall);

	virtual void Tick(float DeltaTime) override;
    virtual void NotifyHit(UPrimitiveComponent* SelfCompUC63,AActor* OtherActorUC63,
        UPrimitiveComponent* OtherCompUC63,bool bSelfMovedUC63,FVector HitLocationUC63,
        FVector HitNormalUC63,FVector NormalImpulseUC63,const FHitResult& HitUC63) override;
    virtual void MoveBlockedBy(const FHitResult& ImpactUC63) override;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    bool ReadFootUC76610(int32& Id610,int32& Profile610,int32& Phase610,
        float& At610,float& Dt610,float& Radius610,FVector& Target610,bool& Apply610,bool& Lift7673,bool& LiftEnabled7673);
    bool ReadPlantUC7667(int32& Instance67,int32 Previous67,float Before67,float After67,
        float Move67,FVector& Anchor67,int32& Side67,float& Alpha67,bool& Apply67);
    FString DescribeBallAuditUC64(const ASoccerBall* ObservedBallUC64) const;
#endif
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    // Observer of the match manager's existing body contest decision.
    void TraceHumanBodyContestUC63(const ASoccerCharacterBase* OtherPlayer,bool bHumanDisplaced,bool bPushResolved,
        float OwnDrive,float OtherDrive,float NetTowardOther,bool bRearPressure,bool bRearSurprise,
        const FVector& PushDirection,float RequestedSpeedChange,float RequestedPersistence,float PushAlpha);
#endif

    // Same native branching point already installed in the bot turn montages.
    void HandleHumanTurnContactNotify34(USkeletalMeshComponent* NotifyMesh,
        UAnimMontage* NotifyMontage, int32 NotifyInstanceId, bool bDeferredUC1 = false, bool bPoseReadyUC1 = true);

	void AddScore(int32 Amount);

	int32 GetScore() const;

	bool GetAimCursorScreenPosition(float& OutScreenX, float& OutScreenY) const;

	// World-space movement intent, using the same axes as manual locomotion.
	// Magnitude preserves analog input; zero means no valid manual input.
	FVector GetRequestedPassMovementInputWorld() const;

	// Read-only diagnostics: values used by the normal physical dribble system.
	FString GetPhysicalDribbleDiagnostics6E() const;


	UFUNCTION(BlueprintPure, Category = "Soccer|Control")
		bool IsPossessingBall() const;

	// Includes the short interval between the start of a physical kick/turn
	// animation and its real ball-contact result. It never pins or moves the ball.
	UFUNCTION(BlueprintPure, Category = "Soccer|Control")
		bool HasHumanLogicalBallControl() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Control")
		bool IsChasingBall() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Control")
		bool IsKicking() const;

	// True only while a left/right click has explicitly reserved the next
	// playable ball action for the human. The MatchManager uses this intent to
	// keep a slower teammate from duplicating the same recovery run.
	UFUNCTION(BlueprintPure, Category = "Soccer|Control")
		bool HasActiveHumanBallClaim() const;

	// Only suppress an incidental body deflection in the low-ball strike zone.
	bool ShouldDeferPassiveBallBodyContact6AO2(const ASoccerBall* Ball) const;

	/** True while the human has an assisted jump-header request armed, queued, or playing. */
	UFUNCTION(BlueprintPure, Category = "Soccer|Aerial|Human")
		bool IsHumanJumpHeaderRequestActive() const;

	/** Small HUD status for the human jump-header request. */
	bool GetHumanJumpHeaderHUDStatus(
		FString& OutText,
		FLinearColor& OutColor
	) const;

	/** Base turn rate, in deg/sec. Other scaling may affect final turn rate. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Camera)
		float BaseTurnRate;

	/** Returns CameraBoom subobject **/
	/** Returns FollowCamera subobject **/
	bool GetKickChargePercent(float& OutPercent) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Energy")
		float GetPlayerEnergyPercent() const;

	virtual void ResetRuntimeStateForIncomingSubstitute() override;

	UFUNCTION(BlueprintPure, Category = "Soccer|Animation")
		bool ShouldForceDribbleTurnLocomotion() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Animation")
		float GetForcedDribbleTurnLocomotionSpeed() const;

	void ReleaseBallForAISteal();

	void ReleaseBallForMatchRestart(bool bShowFeedback = true);

	// Clears direct ball-control intent without changing ownership of the ball.
	// Match restarts and goalkeeper hand protection use this so a click, chase,
	// steal attempt or charged kick cannot survive the restricted window and
	// fire later when play becomes legal again.
	void ClearBallActionsForMatchRestriction();

	// Human throw-in support. This is deliberately owned by the human class
	// instead of sharing the AI throw-in implementation, so player input and
	// AI execution can evolve independently.
	bool HoldThrowInBall(ASoccerBall* SoccerBall);
	bool IsHoldingThrowInBall() const;
	void CancelHeldThrowInBall();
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
	void SetThrowInScriptedMovementVelocity(const FVector& WorldVelocity);
	void ClearThrowInScriptedMovementVelocity();

protected:
	virtual void BeginPlay() override;

    // Observer only; no contact authorization or movement changes.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soccer|Locomotion Contact 34223")
    USoccerLocomotionContact34223Component* LocomotionContact34223 = nullptr;

	virtual bool ResolveAerialActiveHeaderTarget(
		FVector& OutTargetLocation
	) const override;

	virtual bool ResolveAerialStandingHeaderRedirectTarget(
		FVector& OutTargetLocation
	) const override;

	virtual float ResolveAerialActiveHeaderSpeedOverride() const override;

	virtual void OnAerialBallContactResolved(
		const FSoccerAerialContactResult& ContactResult
	) override;

	// APawn interface
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	// End of APawn interface

	/** Debug tester: starts an OpponentTeam penalty (NumPad 6). */
	void DebugStartOpponentPenalty();

	/** Debug tester: starts a PlayerTeam penalty (NumPad 7). */
	void DebugStartPlayerTeamPenalty();

	/** Temporary Stage 9K substitution selector (NumPad 1 through 5). */
	void DebugCyclePlayerTeamOutgoingSubstitute();
	void DebugCyclePlayerTeamIncomingSubstitute();
	void DebugConfirmPlayerTeamSubstitution();
	void DebugCancelPlayerTeamSubstitution();
	void DebugRequestOpponentTeamSubstitution();
	void DebugForceOpponentCoachSubstitutionDecision();

	/** Opens the coach menu from gameplay. Bound to M and Gamepad Menu/Options. */
	void ToggleFormationMenu();
    void ToggleMatchPause5M();
    void HandlePauseKeyP9();

	/** Opens the four-slot quick tactics selector. Bound to Tab and Gamepad View/Back. */
	void ToggleQuickTacticsMenu();

	/** Opens the in-match human substitution screen. Bound to N. */
	void ToggleSubstitutionMenu();

	/** Resets HMD orientation in VR. */
	void OnResetVR();

	/** Called for forwards/backward input */
	void MoveForward(float Value);

	/** Called for side to side input */
	void MoveRight(float Value);

	/**
	 * Called via input to turn at a given rate.
	 * @param Rate This is a normalized rate, i.e. 1.0 means 100% of desired turn rate
	 */
	void TurnAtRate(float Rate);

	/**
	 * Called via input to turn look up/down at a given rate.
	 * @param Rate This is a normalized rate, i.e. 1.0 means 100% of desired turn rate
	 */
	/** Handler for when a touch input begins. */
	void TouchStarted(ETouchIndex::Type FingerIndex, FVector Location);

	/** Handler for when a touch input stops. */
	void TouchStopped(ETouchIndex::Type FingerIndex, FVector Location);

	// SelecciÃ³n de velocidad con teclas 1, 2, 3, 4.
	void SelectWalkSpeed();
	void SelectJogSpeed();
	void SelectRunSpeed();
	void SelectFastRunSpeed();

	void SetSelectedMovementSpeed(float NewSpeed, const FString& SpeedLabel);

	// Control de pelota.
	void StartBallControl();
	void HandleLeftClickTarget();

	void HandleTackleInput();

	void HandleHumanRunningJump();
	bool FindHumanRunningJumpTackleThreat(
		ASoccerCharacterBase*& OutThreat,
		float& OutTimeToCrossing,
		bool& bOutAmbiguous
	) const;

	void RequestNormalPassFromTeammate();
	void RequestAerialPassFromTeammate();
	void RequestPassFromTeammate(
		ESoccerHumanPassRequestType RequestType
	);

    void ReplaceGroundShotUC76132();
    bool UsePowerVisualUC7614() const;
    bool UnifiedShotUC7663() const;
    UAnimMontage* PowerVisualUC7614(const FVector& Aim7614,const FVector& Ball7614,
        const FVector& Forward7614,bool Moving7614,float Effective7614,bool VisualOnly7614) const;
	void MoveTowardBall();
	void MoveTowardAerialPreparation();
	bool TryStartHumanAerialApproach(
		ESoccerAerialActionIntent Intent
	);

	bool TryStartOrUpdateHumanJumpHeaderRequest(
		const FVector& TargetLocation,
		float ChargedHorizontalSpeed
	);

	bool HasPendingHumanAerialPass6AO1() const;
	bool HasHumanAirborneBall6AO1() const;
	void RetryHumanAerialReception6AO1();
	void LogHumanAerialPhase6AO1();
	bool ShouldArmHumanJumpHeaderFromCurrentBall() const;
	bool ArmHumanJumpHeaderRequestFromCurrentInput();
	void UpdateHumanJumpHeaderRequestLifecycle(float DeltaTime);
	void ClearHumanJumpHeaderRequest(
		bool bClearPendingKick,
		bool bHideTargetMarker
	);

	void PossessBall();

	void StartAutoPassFollow(const FVector& TargetLocation);
	void ClearAutoPassFollowState();
	void ResetChainedAutoPass3439();
	void ResetPreBrakeTurn34310();
	bool DiagnoseTurnApproach343101(UAnimMontage* Montage, float Marker, float AuthoredHit,
        const FVector& Direction, const TCHAR* Route, bool bStrong = true);
    bool BuildTurnApproachInput343102(UAnimMontage* Montage, float Marker, float AuthoredHit,
        const FVector& Direction, SoccerTurnApproachPlanner343101::FInput& In, const TCHAR** OutFailure = nullptr, bool bStrong = true, bool bPlanTargetExitUC433 = true);
    bool IsFirstReverseAutoPass34310538521() const;
    void ResetFirstReverseOrder34310538522();
    // Native order state: preserve the original reverse intent across a failed
    // preparation, not across a new click or a completed follow.
    bool bFirstReverseIntent34310538522 = false;
    bool bFirstReverseRetryPending34310538522 = false;
    bool bFirstReverseRetried34310538522 = false;
    TWeakObjectPtr<ASoccerBall> FirstReverseBall34310538522;
    FVector FirstReverseTarget34310538522 = FVector::ZeroVector;
    uint32 FirstReversePredictedTurn34310538522 = 0;
    float FirstReversePredictedFoot34310538522 = -1.f;
    bool TryPlanFirstReverseAutoPass34310538521(bool bAtContact);
    bool CanPrepareTurn343102(const TCHAR** OutFailure = nullptr);
    bool UseUC432TurnPlanning() const;
    bool UseUC433TurnExitPlanning() const;
    bool FindUC432DribbleRate(UAnimMontage* Montage, float Marker, float AuthoredHit,
        const FVector& Direction, bool bStrong, float& OutRate);
    void FinishUC432RejectedTurn();
    bool UpdateTurnPreparation343102();
    bool IsNormalTurnSpeed343104(float Speed) const;
    bool UseSelectedRunFamily34310538524() const;
    float GetNormalAutoPassTurnMaxExclusive34310538524() const;
    bool IsStrongAutoPassTurnSpeed34310538524(float Speed) const;
    void ReportPostNotifyPose34310538524();
    uint32 LastPreparedTurn34310538524 = 0;
    uint32 PoseProbeTurn34310538524 = 0;
    float PoseProbeTime34310538524 = -1.f;
    FVector PoseProbeLocalBall34310538524 = FVector::ZeroVector;
    TWeakObjectPtr<UAnimMontage> PoseProbeMontage34310538524;
    float PoseProbeLeft34310538524 = -1.f, PoseProbeRight34310538524 = -1.f;
    bool TryPlanNormalAutoPass343104(const TCHAR* Route);
    void CommitPreparedTurn343104(bool bStrong, const FVector& Direction, UAnimMontage* Montage, float Rate);
    void ApplyHumanTurnTargetImpact343104(const FVector& SafeDirection, bool bStrong);
    bool CanUseHumanTwoPhase343105384() const;
    bool CanUseHumanStrictTurn343105385() const;
    float PlanHumanTurnRolling343105384(const FVector& Target, const FVector& Executed,
        float OriginalInput, float AdjustedInput, bool bStrong);
    void ClearHumanTurnTarget343104();
    void CancelTurnPreparation343102(const TCHAR* Reason);

	bool EvaluatePreBrakeTurn34310(float Wanted, bool bNeedContact);
	bool ApplyChainedAutoPassApproach3439(const FVector& FallbackDirection, bool bPending, bool bNeedContact);
	float GetBasePhysicalDribbleTouchSpeed34391(float PlayerSpeed) const;
	bool BuildChainedAutoPassTouch34391(const FVector& Target, bool bRedirect,
		float LegacyInput, float ProfileFactor, float& OutTouchInput);
    void ResetLateralAutoPass3431053853();
    void CaptureLateralAutoPass3431053853(bool bForceSelfPathUC131 = false);
    bool BeginUC131SelfPathPreparation(const TCHAR* Route);
    bool TryLateralAutoPass3431053853();
    bool UpdateLateralAutoPass3431053853();
    bool IsUC11ReverseOrder(const FVector& Target) const;
    bool IsUC11FinalAligned(const FVector& Target) const;
    bool IsUC41FinalCooldownReady() const;
    float GetUC41PreparationCap(float Distance, float Reserve, float Terminal, const FVector& Direction) const;
    void ReportUC41Drive(const TCHAR* Phase, float Cap, float Gap, float Facing, float Travel);
    void UpdateUC42KickCarry();
    void UpdateUC43KickCarry();
    bool UpdateUC11ReversePreparation();
    float GetUC431FirstTouchCooldownRemaining(float Now) const;
    void DriveUC431FirstTouch(const FVector& Ball, const FVector& Player, float Now, bool bReapproach);
    void ReportUC431FirstTouch(const TCHAR* Phase, float Now, float Distance, float Along);
    bool CanPlanUC12FinalTurn() const;
    bool TryPlanUC12FinalTurn();
    void DriveUC12PreparationPoint(const FVector& Point, float MaximumSpeed);
    void DriveUC12AfterLateral();
	void ResetAutoPassRecovery34392(const TCHAR* Reason);
	bool CanRecoverAutoPass34392();
	bool CanCorrectAutoPassDestination34393();
	bool QueueAutoPassRecovery34392(const TCHAR* Reason);
	bool BeginAutoPassRecovery34392(const FVector& Target, const TCHAR* Reason);
	void EndAutoPassRecovery34392(const TCHAR* Reason, bool bCollect);
	void UpdateAutoPassRecovery34392();
	void CancelReceptionCarryForAction34392(const TCHAR* Reason);
	void UpdateAutoPassFollowTargetState();
	void ResetAutoPassDestination34393();
	bool UpdateAutoPassDestination34393();
	bool TryCorrectAutoPassDestination34393(float DistanceToBall);
	void CollectAutoPassBallWithoutCollision();
	bool RedirectAutoPassBallTowardTargetIfNeeded(float DistanceToBall);
	bool IsAutoPassTouchCooldownReady3433() const;
	bool CheckHumanFootGeometry3433(const TCHAR* Route, bool bEnforce);
	void LogAutoPassCooldownWait3433();
    void PursueInitialBallUC76742(const FVector& Goal742,bool Within742);
    FVector BeginReceptionMotionUC76742(float CarryDuration,float CarryStartSpeedMultiplier,
        float CarryMinSpeed,float SoftTouchSpeed,const TCHAR* Route742);
    void DriveReceptionUC76742(const FVector& Direction742,float Speed742,float Age742,float Duration742);
    void ApplyReceptionTouchUC76741(ASoccerBall* Ball741,const FVector& Direction741,float Input741,const TCHAR* Route741);
	void StartControlledReceptionCarry(
		float CarryDuration,
		float CarryStartSpeedMultiplier,
		float CarryMinSpeed,
		float SoftTouchSpeed,
		const TCHAR* ReceptionReason
	);
	void UpdateControlledReceptionCarry();
	void ClearControlledReceptionCarryState();

	bool HasAutoPassBallReachedTarget(
		const FVector& PreviousBallLocation,
		const FVector& CurrentBallLocation
	) const;


	bool GetMouseFieldLocation(FVector& OutLocation) const;
	void StoreKickTarget(ESoccerPendingKickMode KickMode);
	void ExecutePendingKick();


	void MoveAimCursorVertical(float Value);

	void SetCameraRightSide();
	void SetCameraLeftSide();
	void SetCameraFront();

	void ResetCameraBehind();
	void UpdateCameraQuickView(float DeltaTime);
	void StartCameraRotationToRelativeYaw(float RelativeYawDegrees);
	void ApplyCameraYaw(float NewYaw);

	UAnimMontage* SelectKickMontageForTarget(
		const FVector& TargetLocation,
		float& OutHorizontalSpeed
	) const;

	void TurnCameraWithAcceleration(float Value);

    // UC6.8.2 owns only the interval before a charged open-play montage impact.
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    struct FMeasuredPose76683
    {
        float Age=-1.f,Cursor=0.f,Half=0.f,Gap=0.f;
        uint64 Frame813=0;
        uint32 Touch813=0;
        int32 Revision813=INDEX_NONE;
        bool Known813=false;
        FVector Heel=FVector::ZeroVector,Toe=FVector::ZeroVector;
        FVector Body=FVector::ZeroVector,Front=FVector::ZeroVector;
        FVector Ball=FVector::ZeroVector,Vel=FVector::ZeroVector;
    };
#endif
    struct FShotWaitUC682
    {
        TWeakObjectPtr<ASoccerBall> Ball;
        TWeakObjectPtr<UAnimMontage> Montage;
        int32 Instance=INDEX_NONE;
        uint32 Serial=0;
        FVector ReachBall781=FVector::ZeroVector;
        float ReachCursor78=-1.f;
        bool bLateral852=false;
        float Margin761=-1.f;
        int32 WindowLeg85=INDEX_NONE;
        float First85=-1.f, Last85=-1.f, InitialKick85=-999.f;
        FVector Origin85=FVector::ZeroVector;
        int32 RunningLeg7613=INDEX_NONE;
        int32 Profile7662=INDEX_NONE;
        bool Calibrated7662=false;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        TArray<FSoccerBallTrajectorySample> Path103;
        float Lead103=0.f;
        FMeasuredPose76683 Previous683;
        int32 LowCount66=0;
        float LastMs66=-1.f;
        FVector Anchor66=FVector::ZeroVector, RawAnchor66=FVector::ZeroVector;
        bool RollingWait766=false,FastWait7664=false;
        int32 Profile765=INDEX_NONE;
        uint32 Charge765=0;
        FVector Origin765=FVector::ZeroVector;
        float Base765=0.f,Applied765=0.f,Before765=0.f,Expected765=0.f;
        bool Borrow765=false,Used765=false,Deferred765=false;
#endif
        uint32 Touch17=0;
        float Age17=-1.f, Gap17=0.f;
        FVector Heel17=FVector::ZeroVector, Toe17=FVector::ZeroVector, Ball17=FVector::ZeroVector;
        int32 ReachSide78=INDEX_NONE;
        float StandCursor77=-1.f;
        float FootAge75=-1.f;
        float ReserveAge73=-1.f, ReserveGap73=-999.f, ReserveCm73=0.f;
        float Start=0.f, InitialGap=0.f;
        bool Active=false;
    };
    FShotWaitUC682 ShotWaitUC682;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    void ArmTimingUC765();
    bool TimingLiveUC765(float BeforePhysics7661=0.f);
    void TickTimingUC765(float Dt765);
    void RestoreTimingUC765();
    bool DeferTimingUC765(float Age765,float Dt765,float Gap765);
#endif
    struct FShotGate7616
    {
        TWeakObjectPtr<ASoccerBall> Ball;
        uint32 Serial=0,Last=0;
        float Adjust=-1.f,Retry=-1.f;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        float FirstAdjust681=-1.f;
        float ChaseStart7671=-1.f;
        uint32 ChaseCharge7671=0;
        bool Near7672=false;
        float ReadyAge75=-1.f;
        bool PositionStand76=false;
        float ReceiveUntil742=-1.f,CarryDuration742=-1.f,CarrySpeed742=0.f;
        FVector CarryDirection742=FVector::ZeroVector;
        bool Settling74=false;
        int32 MissLeg7672=INDEX_NONE;
        FVector MissOffset7672=FVector::ZeroVector;
        float MissYaw7672=0.f;
        bool Resumed681=false;
#endif
        TWeakObjectPtr<UAnimMontage> Clip17;
        FVector Offset17=FVector::ZeroVector, Velocity17=FVector::ZeroVector;
        float Yaw17=0.f;
    };
    FShotGate7616 Gate7616;
    int32 RunningProfileUC7662(UAnimMontage* Clip7662) const;
    void RememberShotUC7616();
    void ArmShotRetryUC7616();
    bool StopStaleShotUC7616(bool CanResume75=false);
    bool PrepareShotUC7616(UAnimMontage*& Clip16,bool KeepLeg7653);
    bool RepeatedShotUC7617(UAnimMontage* Clip17) const;
    bool AdjustShotUC7617(const FVector& At16,const FVector* Goal7662=nullptr);
    bool bRetriedRunning7613=false;
    bool bLimitShotRetry76131=false;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    struct FBackstep761
    {
        TWeakObjectPtr<UAnimMontage> Clip;
        TWeakObjectPtr<ASoccerBall> Ball;
        FVector At=FVector::ZeroVector,Previous=FVector::ZeroVector,Aim=FVector::ZeroVector;
        uint32 Order=0,Charge=0,Serial=0,Touch=0;
        uint64 Frame=0;
        float Start=0.f,Sign=1.f,Travel=0.f;
        bool Active=false,Tried=false,Predict=false,Retried=false;
    };
    FBackstep761 Backstep761;
    struct FSetup811
    {
        TWeakObjectPtr<UAnimMontage> Clip;
        TWeakObjectPtr<ASoccerBall> Ball;
        FVector Aim=FVector::ZeroVector,At=FVector::ZeroVector,Previous=FVector::ZeroVector;
        uint32 Charge=0,Serial=0;
        uint64 Frame=0;
        float Start=0.f,Travel=0.f,Flank=1.f;
        float Limit812=130.f;
        bool Behind812=false;
        bool Rolling82=false;
        uint32 Touch82=0;
        FVector Velocity82=FVector::ZeroVector;
        float Measured82=0.f;
        bool Retry=false;
    };
    FSetup811 Setup811;
    bool PositionUC76811(UAnimMontage*& Ready811);
    TWeakObjectPtr<UAnimMontage> FollowClip768;
    void SyncBackstepUC7681();
    bool TryBackstepUC76761(float Dt761,bool Predict768=false);
    void StopBackstepUC76761(const TCHAR* Reason761);
    int32 GuardStandLeg76=INDEX_NONE;
    bool PositionStandUC7676();
#endif
    float SetupUntil76131=-1.f;
    const TCHAR* CheckWindowUC68785(UAnimMontage* Clip85,int32 Leg85,float Initial85,float Live85,
        float Age85,float Step85,float& First85,float& Last85,float TrialMargin851=-1.f,
        bool bLateral852=false,bool bAdaptive761=false) const;
    bool BeginShotWaitUC682(UAnimMontage* Montage682);
    int32 FootTimingUC6875(UAnimMontage* Clip75,const float* Gaps75,float Age75,float Step75,bool bStart75,
        bool bAfterRisk7811=false) const;
    void ArmSideReachUC687811(UAnimMontage* Clip7811,float Cursor7811,float Age7811);
    float ReserveUC6873(UAnimMontage* Clip73,float Gap73,float Age73,float Step73,bool bStart73,
        const FVector* PreviewAim73=nullptr) const;
    bool CanWaitForSideUC6878(const FVector& Next78) const;
    bool SideExitUC687853(float Step853,bool bRecheck853) const;
    void ApplyPendingImpactUC6878(bool bSideReach78);
    bool CanWaitForShotUC682(float Step682,float TrialMargin851=-1.f,bool bLateral852=false) const;
    void PollShotUC682();
    void ResolveShotUC682(bool bFinishing682);
    void ResetShotWaitUC682(const TCHAR* Reason682);
	void PerformPendingKickImpact();
	void FinishPendingKickAnimation();
	// Approach a free ground ball without running through its center.
	void MoveTowardFreeChargedShot6AO2(const FVector& PursuitLocation, bool bCanKick);
	// Immediate right-button foot strike: actual live contact, not a prepared pose.
	void MoveTowardImmediateChargedShot6AO54(const FVector& PursuitLocation, bool bCanKick);
	bool CanExecuteImmediateChargedFootShot6AO54() const;
    struct FLeadUC68791
    {
        TWeakObjectPtr<ASoccerBall> Ball;
        TWeakObjectPtr<UAnimMontage> Clip;
        FVector Aim=FVector::ZeroVector,Center=FVector::ZeroVector,V=FVector::ZeroVector;
        FVector Start=FVector::ZeroVector,Run=FVector::ZeroVector;
        float Time=0.f,Lead=0.f,Limit=0.f;
        float Base92=0.f,Estimate92=0.f;
        int32 Instance=INDEX_NONE,Revision=0,Leg=0;
        uint32 Serial=0,Charged=0;
    };
    struct FStrideSample92
    {
        float Time=-1.f,RightMinusLeft=0.f;
        uint64 Frame=0;
        TWeakObjectPtr<ASoccerBall> Ball;
    };
    FStrideSample92 Stride92;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    int32 PostInstance92=INDEX_NONE;
    uint64 PostFrame92=0;
    float PostCursor92=-1.f;
    FVector PostLocal92=FVector::ZeroVector;
    void TraceStrideClock92(bool Post92);
#endif
    FLeadUC68791 Early91;
    float BlockUntil91=-1.f;
    void UpdateLeadUC68791(bool bReady91,bool bAllowed91);
    void EndLeadUC68791(const TCHAR* Why91);
    bool ValidLeadUC68791() const;
    bool bEarlyBlocked91=false;
    uint64 CheckedFrame91=0;
    struct FShotSteerUC6842
    {
        TWeakObjectPtr<ASoccerBall> Ball;
        FVector Target = FVector::ZeroVector;
        float Last=-1.f, Start=-1.f, Retry=-1.f, Sign=1.f, PreviousMax=0.f, Cap=0.f;
        bool bEnabled=false, bActive=false, bBorrowed=false, bOrient=false, bDesired=false;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        float LastSpeed=-1.f, LastYaw=0.f, PrevTurn=0.f, SampleTime=-1.f;
        int32 Changes=0, Stops=0, Flips=0;
#endif
    };
    FShotSteerUC6842 ShotSteerUC6842;
    void ReleaseSteeringUC6842();
    bool SteerRearShotUC6842(const FVector& Aim6842, bool bFoot6842, bool bAligned6842,
        bool bCanKick6842, bool bReady6842);
	bool CanExecuteImmediateAutoPass6AO55() const;
	bool bFreeChargedShotFastRun6AO3 = false;
	float HumanShotNextSpeedLog6AO4 = -1.f;
	// Shared open-play charged foot shot: a fixed preparation pose and an
	// absolute predicted impact time, independent of the exercise GameMode.
	void ResetFreeShotPlan6AO5(bool bResetAttempt = true);
	bool BuildFreeShotPlan6AO5(float Now);
	bool PredictFreeShotBall6AO5(float Seconds, FVector& OutLocation) const;
	bool IsFreeShotContactAtPose6AO5(const FVector& BallLocation, const FVector& Pose,
		const FVector& Aim, float Margin, float SideAllowance78=0.f,bool bLateral852=false) const;
	UAnimMontage* SelectKickMontageForPose6AO5(const FVector& TargetLocation,
		const FVector& BallLocation, const FVector& Forward, bool bMoving, float& OutHorizontalSpeed) const;
	float ResolveKickImpactDelay6AO5(float AuthoredDelay, float AuthoredLength, float PlayRate) const;
	bool bFreeShotPlanValid6AO5 = false;
	bool bFreeShotPrepared6AO5 = false;
	bool bFreeShotCommit6AO5 = false;
	int32 FreeShotDetourPhase6AO5 = 0;
	FVector FreeShotDetourAnchor6AO5 = FVector::ZeroVector;
	FVector FreeShotDetourBehind6AO5 = FVector::ZeroVector;
	int32 FreeShotBallRevision6AO5 = 0;
	int32 FreeShotSide6AO5 = 0;
	int32 FreeShotPlans6AO5 = 0;
	int32 FreeShotStops6AO5 = 0;
	FVector FreeShotAim6AO5 = FVector::ZeroVector;
	FVector FreeShotPose6AO5 = FVector::ZeroVector;
	FVector FreeShotFacing6AO5 = FVector::ZeroVector;
	FVector FreeShotContact6AO5 = FVector::ZeroVector;
	FVector FreeShotDetour6AO5 = FVector::ZeroVector;
	float FreeShotImpactTime6AO5 = 0.f;
	float FreeShotDelay6AO5 = 0.f;
	float FreeShotNextCheck6AO5 = -1.f;
	float FreeShotNextPlan6AO5 = -1.f;
	UAnimMontage* FreeShotMontage6AO5 = nullptr;
	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing|Free Shot Planning", meta = (ClampMin = "2.0"))
	float FreeShotPreparationEnterCm6AO5 = 8.f;
	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing|Free Shot Planning", meta = (ClampMin = "5.0"))
	float FreeShotPreparationExitCm6AO5 = 20.f;
	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing|Free Shot Planning", meta = (ClampMin = "5.0"))
	float FreeShotPredictionDriftCm6AO5 = 24.f;
	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing|Free Shot Planning", meta = (ClampMin = "0.05", ClampMax = "0.5"))
	float FreeShotRecheckSeconds6AO5 = 0.12f;
	float GetHumanFootImpactMaxDistance3432() const;
	bool IsBallWithinHumanFootPhysicalContact(
		const ASoccerBall* SoccerBall
	) const;
	bool IsBallWithinHumanDribbleTurnContact(
		const ASoccerBall* SoccerBall,
		const FVector& IntendedDirection
	) const;
	// The right-button shot must have a plausible contact now AND when the
	// montage reaches the foot strike. Unlike restarts, open play stays physical.
	bool IsChargedKickBallPositionAligned(
		const FVector& BallLocation,
		const FVector& KickTarget,
		float SafetyMarginCm = 0.0f
	) const;
	bool CanHumanChargedKickContactBallAtImpact(
		const ASoccerBall* SoccerBall,
		const FVector& KickTarget,
		float ImpactDelaySeconds, float TrialMargin851=-1.f
	) const;

	float BuildHumanKickMontagePhysicalPlayRate(
		const ASoccerBall* SoccerBall,
		float AuthoredImpactDelay,
		bool bTreatAsRestart
	) const;
	void ReleaseHumanPhysicalPossession(
		bool bContinueChasing,
		const TCHAR* Reason
	);

	float GetKickImpactDelayForMontage(UAnimMontage* KickMontage, float MontageDuration) const;

	void CancelBallChaseByManualInput();
	bool IsHumanBallActionAllowedNow();

	void EnterManualControl();
	void EnterChasingBall();
	void ActivateHumanBallClaim();
	void ClearHumanBallClaim();

	void RegisterDribbleInput(const FVector& Direction, float Value);
	void UpdatePhysicalDribbleControl();
	void ClearHumanDribbleRepositionState();
	void StartHumanDribbleReposition(
		const FVector& IntendedDirection,
		const FVector& BallLocation,
		const TCHAR* Reason
	);
	bool UpdateHumanDribbleRepositionMovement(
		const FVector& BallLocation,
		float MaximumControlDistance
	);
	bool CanHumanDribbleTurnMaintainContactAtImpact(
		const ASoccerBall* SoccerBall,
		const FVector& IntendedDirection,
		UAnimMontage* TurnMontage,
		bool bStrongRunTurn,
		float AuthoredImpactDelay,
		float MontagePlayRate
	) const;

	void StartChargedKickRelease();
	void FinishChargedKickRelease();

	float GetCurrentKickChargePercent() const;

	FVector2D GetCurrentMovementInputVector() const;
	bool ShouldMovementInputCancelChase();

	void ArmChaseCancelIgnoreForCurrentMovementInput();
	void UpdateChaseCancelIgnoreAfterInputChanged();

	bool TryStartStrongRunDribbleTurnForDirection(
		const FVector& DesiredDirection
	);

	void StartStrongRunDribbleTurn(
		const FVector& DesiredDirection,
		UAnimMontage* TurnMontage,
		float TouchSpeed,
		float UpwardSpeed,
		bool bShouldKickToTargetAfterTurn = false,
		const FVector& KickTarget = FVector::ZeroVector,
		ESoccerPendingKickMode KickMode = ESoccerPendingKickMode::None,
		float KickHorizontalSpeed = 0.0f,
		bool bUsesChargedTrajectory = false,
		float MinimumPhysicalMontagePlayRate = 1.0f
	);

	void PerformStrongRunDribbleTurnImpact();

	void FinishStrongRunDribbleTurnAnimation();

	UAnimMontage* SelectStrongRunDribbleTurnMontageForDirection(
		const FVector& DesiredDirection,
		float& OutAngleDegrees
	) const;

	bool TryStartStrongRunDribbleTurnForPendingKick();

	bool TryStartNormalRunDribbleTurnForDirection(
		const FVector& DesiredDirection
	);

	void StartNormalRunDribbleTurn(
		const FVector& DesiredDirection,
		UAnimMontage* TurnMontage,
		float TouchSpeed,
		float UpwardSpeed,
		float MinimumPhysicalMontagePlayRate = 1.0f,
        const FVector* AutoPassTarget343104 = nullptr,
        float AutoPassSpeed343104 = 0.f
	);

	void PerformNormalRunDribbleTurnImpact();

	void FinishNormalRunDribbleTurnAnimation();

	UAnimMontage* SelectNormalRunDribbleTurnMontageForDirection(
		const FVector& DesiredDirection,
		float& OutAngleDegrees
	) const;

	void ResumeDribbleMovementAfterTurn(const FVector& Direction, float ResumeSpeed);

	void StartStrongRunDribbleTurnActorRotation(
		const FVector& DesiredDirection,
		float Duration
	);

	void UpdateStrongRunDribbleTurnActorRotation(float DeltaTime);

	void UpdateStrongRunDribbleTurnMovement(float DeltaTime);

	void StartNormalRunDribbleTurnActorRotation(
		const FVector& DesiredDirection,
		float Duration
	);

	void UpdateNormalRunDribbleTurnActorRotation(float DeltaTime);

	void UpdateNormalRunDribbleTurnMovement(float DeltaTime);

	void ShowAutoPassTargetMarker(const FVector& TargetLocation);
	void HideAutoPassTargetMarker();

	void ShowReleaseTargetMarker(const FVector& TargetLocation);
	void HideReleaseTargetMarker();

	AActor* SpawnTargetMarker(TSubclassOf<AActor> MarkerClass, const FVector& TargetLocation);

	void DisableMarkerCollision(AActor* MarkerActor) const;

	void UpdatePossessionIndicator();
	void UpdateHumanPossessionDebugSnapshot();
	void LogHumanPossessionDebugEvent(
		const TCHAR* Event,
		const TCHAR* Reason,
		const FVector& ReferenceDirection = FVector::ZeroVector
	);

	void UpdatePlayerEnergy(float DeltaTime);
	void UpdateEnergyAdjustedMovementSpeed();
	void ApplyPlayerProfilePhysicalTuning();
	virtual void OnPlayerProfileChangedForMatch() override;

	float GetEnergyAdjustedFastRunSpeed() const;
	bool IsSelectedMovementSpeed(float Speed) const;

    // Training 6F - opt-in, read-only diagnostics (F6 in game).
    void ToggleDribbleComparison6F();
    void UpdateDribbleComparison6F(float DeltaSeconds);
    bool bDribbleComparisonRecording6F = false;
    float DribbleComparisonStartedAt6F = 0.f;
    float DribbleComparisonSampleAccum6F = 0.f;
    FString DribbleComparisonCsvPath6F;
    FString DribbleComparisonMode6F;

private:
    SoccerStrideDriveUC75::FDrive Stride75;
    void UpdateCadenceUC72(float Dt72);

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Camera, meta = (AllowPrivateAccess = "true"))
		USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Camera, meta = (AllowPrivateAccess = "true"))
		UCameraComponent* FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player", meta = (AllowPrivateAccess = "true"))
		int32 Score = 0;

	// Pelota controlada.
	UPROPERTY()
		ASoccerBall* ControlledBall = nullptr;

	ESoccerPlayerControlState SoccerControlState = ESoccerPlayerControlState::Manual;

	// A physical action may temporarily use DribbleTurning/Kicking while the
	// human still owns the chance to make the authored contact. This is logical
	// ownership only: ball simulation, collision and transform remain untouched.
	bool bHumanPhysicalActionRetainsLogicalPossession = false;

	// Event-only diagnostics for human control of the live physical ball. It
	// records acquisitions, touches, repositioning, action-state changes and the
	// exact condition that releases control without producing one line per frame.
	UPROPERTY(EditAnywhere, Category = "Soccer|Debug|Human Possession")
		bool bDebugHumanPossession = false;

	bool bHumanPossessionDebugSnapshotInitialized = false;
	ESoccerPlayerControlState HumanPossessionDebugLastControlState =
		ESoccerPlayerControlState::Manual;
	bool bHumanPossessionDebugLastManagerOwnedByHuman = false;
	bool bHumanPossessionDebugLastIndicatorExpected = false;
	int32 HumanPossessionDebugEventSequence = 0;

	// This is deliberately separate from ChasingBall: that control state is
	// also entered by automatic aerial follow-ups and other non-click systems.
	bool bHumanBallClaimActive = false;

	ESoccerPendingKickMode PendingKickMode = ESoccerPendingKickMode::None;

	FVector PendingKickTarget = FVector::ZeroVector;

	bool bCameraQuickViewActive = false;

	float CameraQuickViewRelativeYaw = 0.0f;

	float CameraQuickViewBaseYaw = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Camera")
		float CameraQuickViewTransitionTime = 0.2f;

	bool bCameraRotationTransitionActive = false;

	float CameraRotationStartYaw = 0.0f;

	float CameraRotationTargetYaw = 0.0f;

	float CameraRotationElapsedTime = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Camera|Manual Turn")
		float CameraTurnAccelerationTime = 0.4f;

	UPROPERTY(EditAnywhere, Category = "Camera|Manual Turn")
		float CameraTurnInputDeadZone = 0.02f;

	float CameraTurnAccelerationAlpha = 0.0f;

	float LastCameraTurnInputSign = 0.0f;

	// Movimiento manual.
	UPROPERTY(EditAnywhere, Category = "Soccer|Movement")
		float WalkSpeed = 180.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Movement")
		float JogSpeed = 350.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Movement")
		float RunSpeed = 600.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Movement")
		float FastRunSpeed = 800.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Energy")
		float MaxPlayerEnergy = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soccer|Energy", meta = (AllowPrivateAccess = "true"))
		float PlayerEnergy = 100.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Energy")
		float FastRunEnergyDrainPerSecond = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Energy")
		float RunEnergyDrainPerSecond = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Energy")
		float JogEnergyRecoveryPerSecond = 2.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Energy")
		float WalkEnergyRecoveryPerSecond = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Energy")
		float IdleEnergyRecoveryPerSecond = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Energy")
		float EnergyMovingSpeedThreshold = 10.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Energy|Fast Run")
		float FastRunMinimumSpeed = 640.0f;

	// Unmodified movement values used to reapply a different runtime PlayerProfile
	// without multiplying already-tuned speeds.
	bool bPlayerProfilePhysicalBaselineCaptured = false;
	float PlayerProfileBaselineWalkSpeed = 0.0f;
	float PlayerProfileBaselineJogSpeed = 0.0f;
	float PlayerProfileBaselineRunSpeed = 0.0f;
	float PlayerProfileBaselineFastRunSpeed = 0.0f;
	float PlayerProfileBaselineFastRunMinimumSpeed = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Energy|Fast Run")
		float FastRunFullSpeedEnergy = 80.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Energy|Fast Run")
		float FastRunMinimumSpeedEnergy = 30.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Control")
		float BallPossessionDistance = 70.0f; /////////

	UPROPERTY(EditAnywhere, Category = "Soccer|Control")
		float RepossessDelayAfterKick = 0.45f;

	float LastKickTime = -1000.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Control|Initial Reception", meta = (ClampMin = "0.0"))
		float InitialReceptionSoftTouchSpeed = 120.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Control|Initial Reception", meta = (ClampMin = "0.0"))
		float InitialReceptionCarryDuration = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Control|Initial Reception", meta = (ClampMin = "0.0"))
		float InitialReceptionCarryStartSpeedMultiplier = 0.65f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Control|Initial Reception", meta = (ClampMin = "0.0"))
		float InitialReceptionCarryMinSpeed = 180.0f;

	bool bInitialClickControlledReceptionPending = false;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass")
		float AutoPassTargetArrivalRadius = 120.0f;

	// Target arrival or a loose-ball slowdown opens the terminal recovery phase.
	// Possession still requires the post-kick delay plus real foot contact.
	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass")
		float AutoPassLooseBallCollectSpeed = 120.0f;

	bool bIsAutoPassFollowActive = false;

	bool bAutoPassRedirectFinished = false;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Destination 34393")
		bool bUseAutoPassDestination34393 = true;

    // Match-only: use the validated ball model for human self-pass prediction.
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Two Phase Prediction 343105384")
        bool bUseHumanTwoPhasePrediction343105384 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Two Phase Prediction 343105384")
        bool bLogHumanTwoPhasePrediction343105384 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Two Phase Prediction 343105384", meta=(ClampMin="100.0", ClampMax="1800.0"))
        float HumanInitialRollingMaxSpeed343105384 = 1800.f;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Physical Turn 343105385")
        bool bUseHumanStrictTurn343105385 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Physical Turn 343105385")
        bool bLogHumanStrictTurn343105385 = true;
    // Diagnostic only: shadow search, never an impact or movement gate.
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Physical Turn 343105385")
        bool bLogHumanTurnWindow3431053851 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Physical Turn 343105385")
        bool bUseFirstReverseTurnPreparation34310538521 = true;
    // Match-only human autopass: selected Running owns its own montage family.
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Physical Turn 343105385")
        bool bUseSelectedRunTurnFamily34310538524 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Lateral Preparation 3431053853")
        bool bUseLateralAutoPass3431053853 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Lateral Preparation 3431053853")
        bool bLogLateralAutoPass3431053853 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Lateral Preparation 3431053853", meta=(ClampMin="100.0", ClampMax="150.0"))
        float LateralAutoPassDistance3431053853 = 125.f;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Lateral Preparation 3431053853", meta=(ClampMin="1", ClampMax="5"))
        int32 AutoPassRecoveryOrderLimit3431053853 = 3;
    // UC1.1: bounded preparation only for long, near-reverse human orders.
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|UC1.1")
        bool bUseUC11LongReversePreparation = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|UC4.1")
        bool bUseUC41AgilePreparation = true;
    // UC4.2: independent experimental switches; no asset changes.
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|UC4.2")
        bool bUseUC42KickInertia = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|UC4.2")
        bool bUseUC42ExtendedLateralTouch = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|UC4.2", meta=(ClampMin="0.0", ClampMax="100.0"))
        float UC42ExtraLateralDistance = 100.f;
    // UC4.3: let a verified kick hand off to ordinary pursuit before the
    // old montage-finish timer, including when the montage is blending out.
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|UC4.3")
        bool bUseUC43ContinuousFollow = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|UC4.3.1")
        bool bUseUC431KeepFirstTouchOrder = true;
    // UC4.3.2: use authored foot planning before open-play human turns.
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|UC4.3.2")
        bool bUseUC432PlannedTurnContact = true;
    // UC4.3.3: opt-in nominal launch feasibility and faster SELF_PATH recovery.
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|UC4.3.3")
        bool bUseUC433TurnExitPlanning = true;
    uint32 UC432EarlyRecoveryTurn = 0;
    bool bUC431Reapproach = false;
    FVector UC431RecoveryAxis = FVector::ZeroVector;
    float UC431NextReport = -1.f;
    int32 UC43CarryMontageInstance = INDEX_NONE;
    TWeakObjectPtr<ASoccerBall> UC42CarryBall;
    uint32 UC42CarrySerial = 0;
    FVector UC42CarryDirection = FVector::ZeroVector;
    float UC42CarryInitialSpeed = 0.f;
    float UC42CarryStart = -1.f;
    float UC41NextDriveReport = -1.f;
    TWeakObjectPtr<UAnimMontage> UC41ExpectedKickMontage;
    TWeakObjectPtr<UAnimMontage> UC41EarlyRecoveryMontage;
    bool bUC11LongReverse = false;
    bool bUC131SelfPathPreparation = false;
    TWeakObjectPtr<ASoccerBall> UC131BlockedMontageBall;
    float UC11OrderStart = -1.f;
    float UC11NextReport = -1.f;
    float UC11SideSign = 1.f;
    float UC11MaxPrepTravel = 0.f;
    float UC12DriveCap = -1.f;
    float UC12NearStart = -1.f;
    float UC12NextGateReport = -1.f;
    FVector UC12PassPoint = FVector::ZeroVector;
    bool bUC12PassedPoint = false;
    TWeakObjectPtr<ASoccerBall> LateralOrderBall3431053853;
    FVector LateralOrderTarget3431053853 = FVector::ZeroVector;
    FVector LateralIncoming3431053853 = FVector::ZeroVector;
    FVector LateralLaunch3431053853 = FVector::ZeroVector;
    FVector LateralDirection3431053853 = FVector::ZeroVector;
    bool bLateralEligible3431053853 = false;
    bool bLateralUsed3431053853 = false;
    bool bLateralFlight3431053853 = false;
    float LateralStartTime3431053853 = -1.f;
    float LateralNextAttempt3431053853 = -1.f;
    TWeakObjectPtr<ASoccerBall> RecoveryOrderBall3431053853;
    FVector RecoveryOrderTarget3431053853 = FVector::ZeroVector;
    int32 RecoveryOrderCount3431053853 = 0;
    // Forecast only; impact authorization stays in the live contact gates.
	TWeakObjectPtr<ASoccerBall> DestinationBall34393;
	SoccerAutoPassDestination34310535::FState Destination34310535;

	FVector AutoPassTargetLocation = FVector::ZeroVector;

	FVector LastAutoPassBallLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass")
		float AutoPassPreKickBallDistanceFromPlayer = 105.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass")
		float AutoPassRedirectDistance = 115.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass")
		float AutoPassRedirectCooldown = 0.12f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass")
		float AutoPassRedirectMinSpeed = 700.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass")
		float AutoPassRedirectMaxSpeed = 1500.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass")
		float AutoPassRedirectPlayerSpeedMultiplier = 0.85f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass")
		float AutoPassCollectSoftTouchSpeed = 120.0f;

	float LastAutoPassRedirectTime = -1000.0f;
	float LastAutoPassWaitLog3433 = -1000.f;

	// Only the follow of an already executed self-pass and its next pending
	// self-pass use this governor. It never authorizes a ball touch.
	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Chained 3439")
		bool bUseChainedAutoPassApproach3439 = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Chained 3439")
		bool bLogChainedAutoPass3439 = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Chained 3439", meta = (ClampMin = "15.0", ClampMax = "60.0"))
		float ChainedAutoPassLead3439 = 38.f;

	FVector ChainedAutoPassAxis3439 = FVector::ZeroVector;
	bool bChainedAutoPassBrake3439 = false;
	bool bChainedAutoPassRecover3439 = false;
	bool bChainedAutoPassOvershot3439 = false;
	float LastChainedAutoPassUpdate3439 = -1000.f;
	float LastChainedAutoPassLog3439 = -1000.f;
	uint32 ChainedAutoPassSequence3439 = 0;

	// Experimental continuity: rolling self-pass touches plus emergency-only braking.
	// Turning this off restores the complete 3439 governor and kick routes.
	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Chained 34391")
		bool bUseChainedAutoPassFlow34391 = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Chained 34391", meta = (ClampMin = "150.0", ClampMax = "1000.0"))
		float ChainedAutoPassMaxTouchDistance34391 = 750.f;

	bool bChainedAutoPassEmergency34391 = false;

	// Before the chained governor reduces speed, evaluate a real turn from
	// the live physical state. The snapshot is context/telemetry, not a speed override.
	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Pre Brake Turn 34310")
		bool bUsePreBrakeTurn34310 = true;
	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Pre Brake Turn 34310")
		bool bLogPreBrakeTurn34310 = true;
	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Pre Brake Turn 34310", meta = (ClampMin = "0.0", ClampMax = "80.0"))
		float PreBrakeTurnExtraReach34310 = 65.f;
	TWeakObjectPtr<ASoccerBall> PreBrakeBall34310;
	FVector PreBrakeVelocity34310 = FVector::ZeroVector;
	FVector PreBrakeTarget34310 = FVector::ZeroVector;
	FVector PreBrakeBallLocation34310 = FVector::ZeroVector;
	FVector PreBrakeBallVelocity34310 = FVector::ZeroVector;
	float PreBrakeYaw34310 = 0.f;
	float PreBrakeTime34310 = -1.f;
	float NextPreBrakeEval34310 = -1.f;
	int32 PreBrakeRevision34310 = -1;
	uint32 PreBrakeSequence34310 = 0;
	bool bPreBrakeLateLogged34310 = false;

	// Independent diagnostic logging for the preparation search.
	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Turn Approach 343101")
		bool bLogTurnApproach343101 = true;
	float NextTurnApproachDiag343101 = -1.f;
	uint32 TurnApproachDiagId343101 = 0;

    // Experimental active preparation, one reservation per explicit order.
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Turn Approach 343102")
        bool bUseTurnPreparation343102 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Turn Approach 343102")
        bool bLogTurnPreparation343102 = true;
    SoccerAutoPassPreparation34310532::FComponent AutoPassPreparation34310532;

    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Turn Approach 343103")
        bool bUseDynamicTurnPreparation343103 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Turn Approach 343103")
        bool bLogDynamicTurnPreparation343103 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Turn Approach 343104")
        bool bUseNormalRunAutoPassTurn343104 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Turn Approach 343104")
        bool bLogNormalRunAutoPassTurn343104 = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Chained 34392")
		bool bUseAutoPassRecovery34392 = true;
	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Chained 34392", meta = (ClampMin = "0.05", ClampMax = "0.35"))
		float AutoPassQuickCollectDuration34392 = .18f;
	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Chained 34392", meta = (ClampMin = "0.0", ClampMax = "1800.0"))
		float AutoPassExtraBrake34392 = 900.f;
	bool bAutoPassCarry34392 = false;
	bool bAutoPassRetryQueued34392 = false;
	TWeakObjectPtr<ASoccerBall> AutoPassRetryBall34392;
	TWeakObjectPtr<ASoccerBall> AutoPassMontageBall34392;
	float AutoPassRetryUntil34392 = -1.f;
	int32 AutoPassRetryCount34392 = 0;
	float AutoPassGeometryWait34392 = -1.f;
	float AutoPassGeometryLast34392 = -1.f;
	float LastAutoPassBrakeLog34392 = -1000.f;

	// First live rollout: only automatic intermediate self-pass touches use the
	// geometry as a gate. Other direct touches are observed, not restricted.
	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Foot Contact 3433")
		bool bRequireAutoPassRedirectGeometry3433 = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Foot Contact 3433", meta = (ClampMin = "0.0", ClampMax = "15.0"))
		float HumanFootSegmentTolerance3433 = 10.f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass|Foot Contact 3433")
		bool bLogHumanFootGeometry3433 = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass")
		float AutoPassCollectCarryDuration = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass")
		float AutoPassCollectCarryStartSpeedMultiplier = 0.65f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Auto Pass")
		float AutoPassCollectCarryMinSpeed = 180.0f;

	bool bIsControlledReceptionCarrying = false;

	float ControlledReceptionCarryDuration = 0.0f;

	float ControlledReceptionCarryEndTime = 0.0f;

	float ControlledReceptionCarryStartTime = 0.0f;

	float ControlledReceptionCarryStartSpeed = 0.0f;

	FVector ControlledReceptionCarryDirection = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Soccer|Control")
		float PossessedBallForwardOffset = 60.0f; ////////////

	UPROPERTY(EditAnywhere, Category = "Soccer|Control")
		float PossessedBallHeight = 11.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Control")
		float BallPossessionMaxHeight = 180.0f;

	// Logical foot possession is released when the live simulated ball escapes
	// this radius. This mirrors the physical-possession contract used by bots.
	UPROPERTY(EditAnywhere, Category = "Soccer|Control|Physical", meta = (ClampMin = "1.0"))
		float HumanPhysicalPossessionMaxDistance = 145.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Control|Physical Contact", meta = (ClampMin = "1.0"))
		float HumanFootContactMaxDistance = 92.0f;

	// HumanTurn34.2.3.2: independent impact ceiling, including Blueprint overrides.
	UPROPERTY(EditAnywhere, Category = "Soccer|Control|Physical Contact", meta = (ClampMin = "1.0", ClampMax = "100.0"))
		float HumanFootImpactMaxDistance3432 = 92.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Control|Physical Contact")
		float HumanFootContactMinimumHeight = -15.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Control|Physical Contact", meta = (ClampMin = "10.0"))
		float HumanFootContactMaximumHeight = 82.0f;

	bool IsBallAtPlayablePossessionHeight(const ASoccerBall* SoccerBall) const;

	// Patada hacia punto seleccionado.
	UPROPERTY(EditAnywhere, Category = "Soccer|Kick")
		float TargetKickHorizontalSpeed = 2200.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick")
		float TargetKickMinTravelTime = 0.7f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick")
		float TargetKickMaxTravelTime = 2.5f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick")
		float KickExecutionDistance = 55.0f;


	UPROPERTY(EditAnywhere, Category = "Soccer|Aim")
		float AimCursorScreenYPercent = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Aim")
		float AimCursorVerticalSensitivity = 0.01f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Aim")
		float AimCursorMinScreenYPercent = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Aim")
		float AimCursorMaxScreenYPercent = 0.90f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Aim")
		float AimCursorAccelerationTime = 0.4f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Aim")
		float AimCursorInputDeadZone = 0.02f;

	float AimCursorAccelerationAlpha = 0.0f;

	float LastAimCursorInputSign = 0.0f;

	// Animaciones de patada.
	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Animations")
		UAnimMontage* RunningLeftLegPassMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Animations")
		UAnimMontage* RunningLeftLegSidePassMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Animations")
		UAnimMontage* RunningRightLegPassMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Animations")
		UAnimMontage* RunningRightLegSidePassMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Animations")
		UAnimMontage* StandLeftLegPassMontage = nullptr;

    UPROPERTY(EditDefaultsOnly, Category="Soccer|Backstep", meta=(DisplayName="Retroceso UC76761"))
    UAnimSequence* BackstepAnimationUC76761 = nullptr;

    UPROPERTY(EditDefaultsOnly, Category="Soccer|Backstep", meta=(ClampMin="1.0", DisplayName="Velocidad base retroceso UC76761"))
    float BackstepReferenceSpeedUC76761 = 250.f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Animations")
		UAnimMontage* StandLeftLegSidePassMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Animations")
		UAnimMontage* StandRightLegPassMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Animations")
		UAnimMontage* StandRightLegSidePassMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Animations")
		UAnimMontage* StrikeLeftLegForwardJogMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Animations")
		UAnimMontage* StrikeRightLegForwardJogMontage = nullptr;

	// Human throw-in uses the same authored throw_in_in_place montage as the AI,
	// but keeps a separate Blueprint assignment and runtime.
	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Animation")
		UAnimMontage* ThrowInMontage = nullptr;

	// May be either a socket or a bone. The default matches the socket already
	// used by the goalkeeper/AI throw-in setup in this project.
	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Ball")
		FName ThrowInBallHoldSocketName = TEXT("GK_BallHold_R");

	bool bHumanThrowInHoldingBall = false;
	bool bHumanThrowInScriptedMovementActive = false;
	float HumanThrowInSavedMaxWalkSpeed = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Selection")
		float ShortKickMaxDistance = 2000.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Selection")
		float LongKickMinDistance = 6000.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Selection")
		float SideKickMinAngleDegrees = 45.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Selection")
		float RunningKickMinSpeed = 120.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Selection")
		float ForcedLongAnglePassSpeed = 1300.0f;

	FTimerHandle KickImpactTimerHandle;
	FTimerHandle KickFinishTimerHandle;

	FVector ActiveKickTarget = FVector::ZeroVector;

	float ActiveKickHorizontalSpeed = 0.0f;

	// Saved unadjusted right-click charge for a physical-contact retry.
	float ActiveKickRawChargedHorizontalSpeed = 0.0f;

	ESoccerPendingKickMode ActiveKickMode = ESoccerPendingKickMode::None;

	bool bActiveKickHasImpactedBall = false;
	bool bActiveKickPhysicalContactMissed = false;

	bool bActiveKickUsesChargedTrajectory = false;

	// Captured when a kick animation starts so the restart-specific behavior
	// survives the first-touch transition that immediately ends the context.
	bool bActiveKickWasHumanRestartExecution = false;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing")
		float PassKickImpactDelay = 0.25f;

	// Pass assets trimmed to contact at montage start; false restores authored delay.
	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing")
		bool bImmediatePassKickImpact6AO55 = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing")
		float StrikeKickImpactDelay = 0.35f;

	// The trimmed forward-jog strike assets contact at montage time zero.
	// Disable for Blueprints that still use the original, untrimmed assets.
	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing")
		bool bStrikeKickImpactAtMontageStart6AO53 = true;

	// Right-button charged foot kicks in open play use contact at montage start.
	// Disable to compare against the previous 6AO.5.3 preparation planner.
	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing")
		bool bImmediateChargedFootShot6AO54 = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing")
		float KickAnimationFinishExtraDelay = 0.05f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing|Physical Contact")
		bool bUseHumanKickMontagePhysicalTiming = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing|Physical Contact", meta = (ClampMin = "1.0", ClampMax = "3.0"))
		float HumanKickMontageMaximumPhysicalPlayRate = 2.10f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing|Physical Contact", meta = (ClampMin = "0.10", ClampMax = "1.0"))
		float HumanKickMontageContactWindowSafetyFraction = 0.72f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing|Physical Contact", meta = (ClampMin = "0.01", ClampMax = "0.20"))
		float HumanKickMontageMinimumPhysicalImpactDelay = 0.05f;

	// Charged open-play shots only. Unreal units are centimetres.
	// A normal foot-contact radius (92 cm) is too generous for a visible shot.
	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing|Physical Contact", meta = (ClampMin = "15.0", ClampMax = "120.0"))
	float ChargedKickAlignedMaxDistance = 76.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing|Physical Contact", meta = (ClampMin = "5.0", ClampMax = "100.0"))
	float ChargedKickAlignedMaxLateralOffset = 55.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing|Physical Contact", meta = (ClampMin = "0.0", ClampMax = "60.0"))
	float ChargedKickAlignedRearTolerance = 12.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Timing|Physical Contact", meta = (ClampMin = "0.0", ClampMax = "30.0"))
	float ChargedKickPredictionSafetyMargin = 6.0f;

	float SelectedMovementSpeed = 350.0f;
	
	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling")
		float DribbleMinSpeed = 30.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling")
		float DribbleForwardExtraOffset = 30.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling")
		float DribbleSideOffset = 6.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling")
		float DribbleFrequency = 4.0f;
	
	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling")
		float DribbleTouchDistance = 10.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling")
		float DribbleTouchCooldown = 0.20f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling")
		float DribbleTouchSpeed = 520.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling")
		float DribbleTouchUpwardSpeed = 200.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling")
		float DribbleMaxPossessionDistance = 550.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling")
		float DribbleNoInputStopSpeed = 20.0f;

	// Close to the ball, the human circles around it before touching whenever
	// the ball is not safely ahead of the requested dribble direction.
	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling|Physical Reposition", meta = (ClampMin = "1.0"))
		float HumanDribbleRepositionActivationDistance = 90.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling|Physical Reposition", meta = (ClampMin = "0.0"))
		float HumanDribbleRepositionEnterForwardDistance = 18.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling|Physical Reposition", meta = (ClampMin = "0.0"))
		float HumanDribbleRepositionEnterLateralOffset = 45.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling|Physical Reposition", meta = (ClampMin = "1.0"))
		float HumanDribbleRepositionBehindDistance = 65.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling|Physical Reposition", meta = (ClampMin = "1.0"))
		float HumanDribbleRepositionSideClearance = 58.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling|Physical Reposition", meta = (ClampMin = "1.0"))
		float HumanDribbleRepositionSetupAcceptanceRadius = 18.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling|Physical Reposition", meta = (ClampMin = "0.1", ClampMax = "1.0"))
		float HumanDribbleRepositionInputScale = 0.85f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling|Physical Reposition", meta = (ClampMin = "1.0", ClampMax = "180.0"))
		float HumanDribbleRepositionDirectionResetAngleDegrees = 35.0f;

	FVector PendingDribbleInputDirection = FVector::ZeroVector;
	FVector DesiredDribbleDirection = FVector::ZeroVector;
	FVector CurrentDribbleDirection = FVector::ZeroVector;

	bool bHasDesiredDribbleDirection = false;

	float LastDribbleTouchTime = -1000.0f;
	float LastPhysicalDribbleCommandedSpeed6E = -1.0f;


	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling")
		float DribbleTouchPlayerSpeedMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling")
		float DribbleTouchMaxSpeed = 1350.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling")
		float DribbleRearmDistance = 150.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling")
		float DribbleMaxTouchWaitTime = 0.55f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribbling")
		float DribbleStuckBallSpeed = 60.0f;

	bool bCanDribbleTouch = true;

	FVector LastDribbleTouchBallLocation = FVector::ZeroVector;

	bool bHumanDribbleRepositioningBehindBall = false;
	float HumanDribbleRepositionSideSign = 0.0f;
	FVector HumanDribbleRepositionDirection = FVector::ZeroVector;
	bool bHumanDribbleRepositionPreparedTouch = false;
	FVector HumanDribbleRepositionPreparedDirection = FVector::ZeroVector;

	bool bForceDribbleTurnLocomotion = false;

	float ForcedDribbleTurnLocomotionSpeed = 0.0f;

	float ForcedDribbleTurnLocomotionEndTime = 0.0f;
	
    UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Human Notify 34")
        bool bUseHumanTurnContactNotify34 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Human Notify 34")
        bool bLogHumanTurnContactNotify34 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Geometry 3421")
        bool bLogHumanTurnGeometry3421 = true;
    bool bHumanTurnGeometryReported3421 = false;

    UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Planner 3422")
        bool bLogHumanTurnPlanner3422 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Planner 3422", meta=(ClampMin="0.0", ClampMax="20.0"))
        float HumanTurnPlannerFootExtra3422 = 10.f;
    UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Planner 3422")
        bool bLogHumanTurnBallTrace34221 = true;
    SoccerTurnPlanner3422::FSnapshot HumanTurnPlan3422;
    void CaptureHumanTurnPlan3422(UAnimMontage* Montage, bool bStrong, float Marker,
        float Rate, float ImpactDelay, const FVector& Direction);

    UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Human Physics 341")
        bool bUseHumanTurnPhysics341 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Human Physics 341", meta=(ClampMin="1.0", ClampMax="2.1"))
        float HumanTurnMaxPlayRate341 = 1.6f;
    UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Human Physics 341", meta=(ClampMin="0.0", ClampMax="40.0"))
        float HumanTurnFootRescueDistance341 = 30.f;
    UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Human Physics 341")
        bool bSyncHumanTurnBrakeToContact3431053852 = true;
    // UC6: exporter-only shadow model; never used to select or execute a turn.
    UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|UC6 Diagnostics")
        bool bLogHumanPositionUC6 = true;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    struct FFeetUC684
    {
        FVector P[4]={FVector::ZeroVector,FVector::ZeroVector,FVector::ZeroVector,FVector::ZeroVector};
        float Time=-1.f;
    };
    struct FPoseClock93
    {
        uint64 Frame=0;
        int32 Id=INDEX_NONE;
        float Cursor=-1.f;
        FFeetUC684 Feet;
    };
    struct FComparison93
    {
        FPoseClock93 Before;
        FFeetUC684 Estimate;
        FTransform Body=FTransform::Identity;
        FVector Center=FVector::ZeroVector;
        TWeakObjectPtr<UAnimMontage> Clip;
        FString Phase,Method;
        uint32 Attempt=0,Order=0;
        float Radius=0.f,Step=0.f,Previous=-1.f;
        int32 Leg=INDEX_NONE;
    };
    FPoseClock93 Older93,Last93;
    TArray<FComparison93> Pending93;
    void SamplePose93(UAnimMontage* Clip93,const TCHAR* Phase93,uint32 Attempt93,uint32 Order93);
    void ComparePose93();
    struct FApproachUC6879
    {
        FFeetUC684 Feet;
        FTransform Body;
        FVector Velocity, Center, BallVelocity;
        uint32 Serial=0, Charged=0;
        int32 Revision=0;
        uint64 Frame=0;
    };
    TArray<FApproachUC6879> ApproachUC6879;
    TWeakObjectPtr<ASoccerBall> ApproachBallUC6879;
    void RecordApproachUC6879(const FFeetUC684& Feet79);
    void AuditApproachUC6879(UAnimMontage* Clip79,int32 Family79,int32 Leg79,float Rate79,const FVector& Target79);
    // First high-confidence start recommendation, frozen before knowing the outcome.
    struct FLeadUC687
    {
        uint32 Scan=0, Serial=0, Charged=0;
        TWeakObjectPtr<UAnimMontage> Clip;
        float Start=-1.f, Hit=-1.f, Gap=-999.f;
        FVector Player=FVector::ZeroVector, Ball=FVector::ZeroVector, Forward=FVector::ZeroVector;
    };
    struct FReplayUC687
    {
        FLeadUC687 Lead;
        FTransform ArmTransform;
        FVector ArmBall=FVector::ZeroVector;
        FFeetUC684 Previous;
        float Age=-1.f, PrevAge=-1.f, Actual=-999.f, Replay=-999.f;
        bool bDone=false;
    };
    struct FBlendUC684
    {
        FReplayUC687 Replay687, Replay6871;
        TArray<FVector> Chain68711;
        FFeetUC684 Base, Drift;
        TWeakObjectPtr<UAnimMontage> Clip;
        TWeakObjectPtr<ASoccerBall> Ball;
        TArray<FSoccerBallTrajectorySample> Path;
        FVector Aim=FVector::ZeroVector;
        uint32 Attempt=0;
        int32 Instance=INDEX_NONE;
        int32 Mask=0;
        float ExpectedCursor76=-1.f;
        float Decision=-1.f, DecisionGap=-999.f;
        float Start=-1.f, Duration=0.f, Radius=0.f, Last=-1.f;
    };
    FFeetUC684 PrevFeetUC684, LastFeetUC684, StartPoseUC684;
    FBlendUC684 BlendUC684;
    // UC7 editor-only, passive measurements. No animation or movement inputs.
    struct FStrideTraceUC7
    {
        float Next=-1.f, Last=-1.f, RigTime=-1.f;
        bool RigOK=false;
        FName Bones[9];
        uint32 Sample=0;
    };
    FStrideTraceUC7 StrideTraceUC7;
    struct FFlightProbeUC7
    {
        uint32 Attempt=0;
        uint64 Frame=0;
        int32 Instance=INDEX_NONE;
        float Start=0.f, Radius=0.f;
        FVector Center=FVector::ZeroVector, Velocity=FVector::ZeroVector;
        FVector Aim=FVector::ZeroVector, Body=FVector::ZeroVector;
        float Yaw=0.f;
        TWeakObjectPtr<UAnimMontage> Clip;
    };
    FFlightProbeUC7 FlightProbeUC7;
    SoccerStrideAuditUC71::FTracker TrackerUC71;
    SoccerStepPredictionUC73::FTracker StepTrackerUC73;
    SoccerStepAuditUC731::FTracker StepAuditUC731;
    void TraceStepUC73(const SoccerStrideAuditUC71::FSample& In73,
        const SoccerStrideAuditUC71::FResult& Step73,float Clock73,float Rate73,int32 Match73);
    float BlockedUntilUC71=-1.f;
    float CadenceTargetUC72=1.f, CadenceCheckStartUC72=-1.f, CadenceSampleTimeUC72=-1.f;
    int32 CadenceReasonUC72=7, CadenceCheckLastUC72=-1, CadenceReportedUC72=-1;
    void TraceStrideUC71(const FVector* Bones71,float GroundZ71,int32 Left71,int32 Right71,bool bAction71);
    SoccerStrideChoiceUC743::FTracker ChoiceUC743;
    // Passive editor observations only. No references to actors or montages.
    struct FCalibrationUC753
    {
        uint32 Flat=0,LandId=0,StartOrder=0,StartBall=0;
        int32 LandLeg=-1,StartStage=0,StartLeg=-1;
        float Previous=-1.f,LandTime=-1.f,StartTime=-1.f,Delay=0.f;
        uint64 Frame=0;
        uint32 ImpactOrder=0;
        int32 ImpactStage=0,ImpactLeg=-1,ImpactRev=-1;
        float Radius=0.f,ImpactTime=0.f;
        FVector Center=FVector(0.f,0.f,0.f);
    };
    struct FObservationUC755
    {
        uint32 Source=0,Order=0,BallId=0;
        int32 Revision=-1,Intent=0,Pick=0,Expected=-1;
        float Time=0.f,Duration=0.f,AimX=0.f,AimY=0.f;
        SoccerStepPredictionUC73::P73 Axis,Body,Ball;
    };
    FObservationUC755 ObservationsUC755[8];
    uint32 CursorUC755=0;
    FCalibrationUC753 CalibrationUC753;
    SoccerStrideSequenceUC76::FSequence Sequence76;
    float InitialPhase761=-1.f;
    bool bLinkedShot761=false;
    uint32 OrderUC741=0, ActiveOrderUC741=0;
    int32 LegUC741(UAnimMontage* Clip741) const;
    void PlanUC741(const SoccerStepPredictionUC73::FInput& I741,float Damping741,float Stop741);
    void TraceBoundaryUC741(int32 Stage741,UAnimMontage* Clip741,const FVector& Aim741,float Delay741);
    void TracePostUC7();
    FDelegateHandle PreHandleUC7651;
    void PreShotUC7651(UWorld* World7651,ELevelTick Kind7651,float Dt7651);
    FDelegateHandle PostHandleUC684;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    struct FContactUC7612
    {
        TWeakObjectPtr<UAnimMontage> Clip;
        TWeakObjectPtr<ASoccerBall> Ball;
        uint32 Id=0, Order=0, Charge=0, Flat=0;
        int32 Instance=INDEX_NONE, Leg=-1;
        float Start=-1.f, Hit=-1.f, Speed=0.f, Radius=0.f;
        FVector Point=FVector::ZeroVector, Incoming=FVector::ZeroVector;
    };
    FContactUC7612 Contact7612;
    uint32 Serial7612=0, Charge7612=0;
    bool UsedCushion74=false;
    bool TryCushionUC7674(bool Adjust74);
    bool SharedShotUC76742(const FVector* Stable742,bool Live742);
    bool ReceiveUC76741(const FVector* Stable741);
    bool bLoggedHold7612=false;
    void BeginContact7612(UAnimMontage* Clip7612,const TCHAR* Reason7612,float Lead7612);
    void ObserveContact7612();
    struct FPlantUC7667
    {
        TWeakObjectPtr<UAnimMontage> Clip;
        int32 Instance=INDEX_NONE,Profile=INDEX_NONE,Mode=0;
        uint32 Charge=0;
        float Start=0.f,Lock=-1.f,Last=0.f;
        bool Seen=false;
        FVector Anchor=FVector::ZeroVector;
        uint64 Frame610=0;
        FVector StartBall610=FVector::ZeroVector;
        int32 Mode69=0;
        float Spent69=0.f,Cursor69=-1.f;
        FVector Origin69=FVector::ZeroVector,Applied69=FVector::ZeroVector;
        FVector Front69=FVector::ZeroVector,Right69=FVector::ZeroVector;
    };
    FPlantUC7667 Plant67;
    void BeginPlantUC7667();
    void TickCapsuleUC7669(float Dt69);
    bool LivePlantUC7667(float& Ms67) const;
    void ObservePlantUC7667();
    int32 ClipIndex7665=0, SampleIndex7665=0;
    void AuditSupportUC7666(int32 Profile66,float Cursor66,float Age66,const FVector* Feet66,bool Eligible66);
    void SampleFeetUC7665();
    void PostShotUC684(UWorld* World684,ELevelTick Tick684,float Dt684);
    bool CaptureFeetUC684(FFeetUC684& Out684) const;
    FFeetUC684 FootDriftUC684() const;
    void BeginBlendUC684(UAnimMontage* Clip684);
    void ObserveBlendUC684(bool bContact684);
    void TrialUC684(float Age684,const FFeetUC684& Seen684);
    void AuditMarginsUC687851(UAnimMontage* Clip851,int32 Instance851,int32 Leg851,
        float Initial851,float Live851,float Age851,float Step851,bool bPoll851,bool bEligible851,
        const TCHAR* Actual851);
    void MarginsUC684(float Gap684,float Speed684,float Age684,float Step684,bool bWait684);
    // Editor-only shot forecasts. No references from the impact decision.
    struct FShotForecastUC683
    {
        uint32 Id=0, Serial=0;
        float Time=0.f;
        FVector Player=FVector::ZeroVector, Velocity=FVector::ZeroVector;
        TArray<FSoccerBallTrajectorySample> Path;
    };
    struct FContactAudit7615
    {
        uint32 Sequence=0, Id=0, Charge=0, Touch=0, ScanCharge=0;
        float Time=-1.f, ScanTime=-1.f;
        int32 Instance=INDEX_NONE;
        TWeakObjectPtr<ASoccerBall> Ball;
        TWeakObjectPtr<UAnimMontage> Clip;
        FVector Start=FVector::ZeroVector;
        TArray<FSoccerBallTrajectorySample> Path;
    };
    struct FApproach764
    {
        bool Meeting767=false,Rejected767=false,Committed767=false;
        bool Accelerate743=false;
        float StepLimit744=0.f;
        float StartSpeed743=0.f,MaxSpeed743=0.f,Accel743=0.f,Mean743=0.f;
        float Entry767=0.f,Deadline767=0.f,Cut767=0.f,Period767=0.f;
        FVector Support767=FVector::ZeroVector;
        bool FinalTurn7663=false,Fast7664=false;
        bool Roll766=false,Delivered766=false;
        FVector V766=FVector::ZeroVector,Hit766=FVector::ZeroVector;
        uint32 Serial766=0,Touch766=0,Contact766=0;
        int32 Count766=0;
        float Eta766=0.f,Lead7661=0.f;
        TArray<FSoccerBallTrajectorySample> Path766;
        int32 Profile=INDEX_NONE;
        uint32 Order=0;
        bool Done=false;
        float Start=0.f,Last=0.f;
        FVector At=FVector::ZeroVector,Aim=FVector::ZeroVector,Center=FVector::ZeroVector;
        TWeakObjectPtr<ASoccerBall> Ball;
        TWeakObjectPtr<UAnimMontage> Clip;
    };
    FApproach764 Run764;
    UAnimMontage* Commit764=nullptr;
    int32 StepsTaken76682=0;
    int32 StepsAway103=0;
    float AwayTravel103=0.f;
    struct FStepAudit104
    {
        FVector Start=FVector::ZeroVector,Request=FVector::ZeroVector;
        uint64 Frame=0;
        uint32 Charge=0;
        bool Pending=false;
    } StepAudit104;
    uint64 LastAwayFrame103=0;
    bool WindowUC7668(UAnimMontage* Selected68,UAnimMontage** OutClip103=nullptr);
    bool MeetUC767(bool Allowed767);
    bool ApproachUC764(bool CanKick764);
    uint32 InverseId763=0, LastCharge763=0;
    float LastScan763=-1.f;
    FVector InverseBall763=FVector::ZeroVector;
    void PreviewInverseUC763(int32 Stage763,UAnimMontage* Clip763,const FVector& Aim763);
    FContactAudit7615 ContactAudit7615;
    void AuditShotUC7615(const FVector& Target15,UAnimMontage* Selected15,bool Direct15,
        const FShotForecastUC683* Approach15);
    void BindShotUC7615(UAnimMontage* Played15);
    void ObserveShotUC7615();
    struct FShotAuditUC683
    {
        TWeakObjectPtr<ASoccerBall> Ball;
        TWeakObjectPtr<UAnimMontage> Montage;
        FVector Target=FVector::ZeroVector;
        uint32 Attempt=0;
        float Last=-1.f, Arm=-1.f;
        // Read only by the editor pre-launch comparison, reset with the audit.
        uint32 Scan84=0;
        int32 Leg84=-1, PickMs84=-1;
        float PickGap84=-999.f;
        FLeadUC687 First687, First6871;
        TArray<FShotForecastUC683> Forecasts;
    };
    uint32 ShotSeqUC683=0, ScanSeqUC683=0;
    FShotAuditUC683 ShotAuditUC683;
    // Editor only. Separate lifetime so the post-tick sample survives launch.
    struct FFootPredictionUC6874
    {
        uint32 Order=0;
        int32 Instance=INDEX_NONE;
        float Age=0.f, Step=0.f, Chain=-999.f, Cal=-999.f;
        FVector Center=FVector::ZeroVector;
    };
    struct FWindowUC6872
    {
        TWeakObjectPtr<ASoccerBall> Ball;
        TWeakObjectPtr<UAnimMontage> Clip;
        FVector Aim=FVector::ZeroVector;
        FFootPredictionUC6874 Prediction74;
        uint32 Attempt=0, Order=0;
        float Start=-1.f;
        bool Closed=false;
    };
    FWindowUC6872 WindowUC6872;
    TWeakObjectPtr<USceneComponent> WatchUC6872[2];
    FDelegateHandle HandlesUC6872[2];
    void WatchShotUC6872(bool bAttach);
    void MarkShotUC6872(const TCHAR* Phase72,const TCHAR* Reason72,float Gap72=-999.f);
    void ForecastShotUC6872(const FShotForecastUC683& Scan72,bool bReady72);
    void GeometryUC6872(const FVector& Player72,const FVector& Ball72,const FVector& Velocity72,
        const FVector& Target72,float Step72,uint32 Scan72,int32 Lead72,bool bReady72);
    void AuditWindowUC68784(const FShotForecastUC683& Scan84,UAnimMontage* Clip84,
        float PlayRate84,bool bPath84,const FVector& Target84);
    void AuditLegsUC68783(const FShotForecastUC683& Scan83,UAnimMontage* Selected83,
        float PlayRate83,bool bPath83,const FVector& AimTarget83);
    void ScanShotUC683(const FVector& Target683,UAnimMontage* Actual683,bool bArm683,bool bReady683,float ArmRate83);
    void ScanLeadUC6871(const FShotForecastUC683& F,const FVector& AimTarget,
        const FVector& Facing,const FFeetUC684& Feet,const FFeetUC684& Drift,float Ground,float Radius);
    void VerifyLeadUC687(float Now687,UAnimMontage* Clip687,bool bFine6871);
    void ReplayLeadUC687(float Age687,const FFeetUC684& Seen687,bool bContact687,bool bFine6871);
    void CheckShotUC683(bool bImpact683);
    SoccerTurnFramePredictionUC55::FFrameHistory HumanFrameHistoryUC6;
    uint64 HumanHistoryFrameUC6 = static_cast<uint64>(-1);
    struct FHumanPositionUC6
    {
        bool bActive=false, bReplayValid=true, bStrong=false, bArmObserved=false;
        uint32 Turn=0;
        int32 Instance=INDEX_NONE;
        uint64 ArmFrame=0, LastFrame=0;
        FVector Origin=FVector::ZeroVector, Incoming=FVector::ZeroVector;
        FVector LastObserved=FVector::ZeroVector;
        float Initial=0.f, Hit=0.f, Brake=0.f, Reference=0.f, Rate=0.f;
        float ArmPose=0.f, Replay=0.f, LastElapsed=0.f, LastCommand=0.f;
        float FirstObserved=0.f, NominalDistance=0.f, MarkerFrame=0.f;
        SoccerTurnFramePredictionUC55::FModel Model;
        SoccerTurnFramePredictionUC55::FProgressUC551 Progress;
        // UC6.3: per-turn observation only, discarded with this replay.
        bool bCollisionAuditUC63=false;
        SoccerHumanCollisionAuditUC63::FTurnEvidence CollisionUC63;
        int64 LastCollisionFrameUC63=INDEX_NONE;
        FString LastCollisionActorUC63=TEXT("None"), LastCollisionComponentUC63=TEXT("None"), LastCollisionSourceUC63=TEXT("None");
        FString ArmQueryActorUC63=TEXT("None"), ArmQueryComponentUC63=TEXT("None");
        int64 LastContestFrameUC63=INDEX_NONE;
        FString LastContestActorUC63=TEXT("None");
    };
    FHumanPositionUC6 HumanPositionUC6;
    SoccerHumanCollisionAuditUC63::FFrameBudget CollisionBudgetUC63;
    bool CanAuditHumanCollisionUC63() const;
    void UpdateHumanCollisionFrameUC63();
    void RecordHumanCollisionUC63(bool bMoveBlocked,UPrimitiveComponent* SelfCompUC63,
        AActor* OtherActorUC63,UPrimitiveComponent* OtherCompUC63,bool bSelfMovedUC63,
        const FVector& HitLocationUC63,const FVector& HitNormalUC63,const FVector& ImpulseUC63,
        const FHitResult& HitUC63);
    void TraceHumanCollisionSweepUC63(bool bArm,const FVector& ActorStart,const FVector& ActorEnd);
    void TraceHumanCollisionStepUC63(const SoccerTurnFramePredictionUC55::FProgressStepUC551& Step,
        float Elapsed,float Dt,const FVector& Actual,float Along);
    void TraceHumanCollisionSummaryUC63(const TCHAR* Reason,bool bContact,float Elapsed,
        float UniformError,float ReplayError);
    // Separate causal snapshot of the selected immediate candidate (also
    // at the end of a preparation), not the observational UC3422 search.
    struct FHumanCommitUC61
    {
        bool bValid=false, bActiveModel=false, bFullWindow=false, bPrepared=false;
        uint32 Turn=0, PlanId=0, Order=0;
        uint64 Frame=0;
        int32 Revision=INDEX_NONE, Side=INDEX_NONE;
        float Time=0.f, Marker=0.f, Limit=0.f, WorstFoot=-1.f, WorstReach=-1.f;
        float Reach=0.f, MinHeight=0.f, MaxHeight=0.f, Rear=0.f, Lateral=0.f;
        FVector Target=FVector::ZeroVector, BallStart=FVector::ZeroVector, BallVelocity=FVector::ZeroVector;
        TWeakObjectPtr<ASoccerBall> Ball;
        TWeakObjectPtr<UAnimMontage> Montage;
        SoccerTurnPlanner3422::FInput Input;
        SoccerTurnPlanner3422::FCandidate TurnCandidate;
        SoccerTurnFramePredictionUC55::FModel Model;
        TArray<FSoccerBallTrajectorySample> Samples;
        // UC6.2 diagnostic extension, separate from the actual search prefix.
        bool bPoseAuditUC62=false, bActivePoseUC62=false, bExtendedUC62=false;
        float AssetRateUC62=1.f, HorizonUC62=0.f;
        float ForecastPoseUC62=-1.f, ForecastTimeUC62=-1.f;
        float ForecastStaticUC62=-1.f, ForecastDynamicUC62=-1.f;
        TArray<FSoccerBallTrajectorySample> ExtendedSamplesUC62;
    };
    FHumanCommitUC61 HumanCommitUC61;
    SoccerTurnFramePredictionUC55::FModel MakeHumanFrameModelUC61(float Frame) const;
    void TraceHumanSearchUC61(const SoccerTurnApproachPlanner343101::FInput& In,
        const TArray<FSoccerBallTrajectorySample>& Samples,
        const SoccerTurnApproachPlanner343101::FResult& Result,uint32 PlanId,
        const TCHAR* Route,const TCHAR* Stage,float Remaining,
        const SoccerAutoPassPreparation34310532::FStep* Step=nullptr,double LiveMsUC62=-1.0);
    void TraceHumanCommitUC61(const SoccerTurnApproachPlanner343101::FInput& In,
        const TArray<FSoccerBallTrajectorySample>& Samples,
        const SoccerTurnApproachPlanner343101::FCandidate& Candidate,
        UAnimMontage* Montage,float Marker,uint32 PlanId,bool bPrepared);
    void TraceHumanContactUC61();
    void TraceHumanCommitCancelUC61(const TCHAR* Reason);

    void UpdateHumanHistoryUC6(float DeltaTime);
    void ArmHumanPositionUC6();
    void ObserveHumanPositionUC6();
    void FinishHumanPositionUC6(const TCHAR* Reason,bool bContact);
#endif
    bool bHumanTurnResumeLogged3431053852 = false;
    bool bHumanTurnPhysicsActive341 = false;
    bool bUC4RotationOwned = false;
    bool bUC4OldOrient = false;
    bool bUC4OldDesired = false;
    bool bUC4OldControllerYaw = false;
    bool bHumanTurnContactSucceeded341 = false;
    float HumanTurnExpectedHit341 = 0.f;
    float HumanTurnHitElapsed341 = 0.f;
    float ChooseHumanTurnRate341(const ASoccerBall* Ball, const FVector& Direction,
        UAnimMontage* Montage, bool bStrong, float Authored) const;
    bool IsHumanTurnContactAllowed341(const ASoccerBall* Ball, const FVector& Direction) const;
    bool UpdateHumanTurnMovement341(bool bStrong);
    void MarkHumanTurnSucceeded341();
    float ResolveHumanTurnImpactDelay34(UAnimMontage* Montage, bool bStrong,
        bool& bOutNotify, float& OutMarkerTime) const;
    void ArmHumanTurnContact34(UAnimMontage* Montage, bool bStrong, bool bNotify,
        float MarkerTime, float PlayRate);
    void ResetHumanTurnContact34();
    void AbortHumanTurnContact34();
    void CancelHumanTurnContact34(const TCHAR* Reason);
    bool IsHumanTurnInstanceLive34() const;
    bool GuardHumanTurnImpact34(bool bStrong);
    void LogHumanTurnResult34(const TCHAR* Result) const;
    bool bHumanTurnNotifyMode34 = false;
    bool bHumanTurnStrong34 = false;
    bool bHumanTurnFromNotify34 = false;
    bool bHumanTurnAborting34 = false;
    int32 HumanTurnInstance34 = INDEX_NONE;
    uint32 HumanTurnId34 = 0;
    float HumanTurnMarker34 = -1.f;
    float HumanTurnStartTime34 = 0.f;
    TWeakObjectPtr<UAnimMontage> HumanTurnMontage34;
    TWeakObjectPtr<UAnimInstance> HumanTurnAnim34;
    TWeakObjectPtr<ASoccerBall> HumanTurnBall34;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Strong Run Animations")
		UAnimMontage* StrongRunDribbleTurnLeft45To90Montage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Strong Run Animations")
		UAnimMontage* StrongRunDribbleTurnRight45To90Montage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Strong Run Animations")
		UAnimMontage* StrongRunDribbleTurnLeftOver90Montage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Strong Run Animations")
		UAnimMontage* StrongRunDribbleTurnRightOver90Montage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Strong Run")
		float StrongRunDribbleTurnMinPlayerSpeed = 700.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Strong Run")
		float StrongRunDribbleTurnMinAngleDegrees = 40.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Strong Run")
		float StrongRunDribbleTurnHardAngleDegrees = 120.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Strong Run")
		float StrongRunDribbleTurnImpactDelay = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Physical Contact")
		bool bRequireDirectionalDribbleTurnContact = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Physical Contact", meta = (ClampMin = "0.0"))
		float HumanDribbleTurnContactRearTolerance = 10.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Physical Contact", meta = (ClampMin = "1.0"))
		float HumanDribbleTurnContactMaxLateralOffset = 65.0f;

	// Extra room required by the preflight prediction before a turn montage is
	// allowed to start. It absorbs frame integration and rigid-body damping
	// differences without making the real contact test more permissive.
	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Physical Contact", meta = (ClampMin = "0.0"))
		float HumanDribbleTurnPredictionSafetyMargin = 12.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Strong Run")
		float StrongRunDribbleTurnFinishExtraDelay = 0.05f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Strong Run")
		float StrongRunDribbleTurnQuickRotationDegrees = 90.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Strong Run")
		float StrongRunDribbleTurnQuickRotationDuration = 0.05f;

	float StrongRunDribbleTurnActorTotalYawDelta = 0.0f;

	bool bIsStrongRunDribbleTurnActorRotating = false;

	FRotator StrongRunDribbleTurnActorStartRotation = FRotator::ZeroRotator;
	FRotator StrongRunDribbleTurnActorTargetRotation = FRotator::ZeroRotator;

	float StrongRunDribbleTurnActorRotationElapsedTime = 0.0f;
	float StrongRunDribbleTurnActorRotationCurrentDuration = 0.35f;

	FTimerHandle StrongRunDribbleTurnImpactTimerHandle;
	FTimerHandle StrongRunDribbleTurnFinishTimerHandle;

	FVector ActiveStrongRunDribbleTurnDirection = FVector::ZeroVector;

	float ActiveStrongRunDribbleTurnTouchSpeed = 0.0f;
	float ActiveStrongRunDribbleTurnUpwardSpeed = 0.0f;

	bool bActiveStrongRunDribbleTurnHasImpactedBall = false;
	bool bActiveStrongRunDribbleTurnPhysicalContactMissed = false;


	bool bActiveHumanTurnShouldKickToTarget343104 = false;

	FVector ActiveHumanTurnKickTarget343104 = FVector::ZeroVector;

	ESoccerPendingKickMode ActiveHumanTurnKickMode343104 =
		ESoccerPendingKickMode::None;

	float ActiveHumanTurnKickHorizontalSpeed343104 = 0.0f;

	bool bActiveHumanTurnUsesChargedTrajectory343104 = false;

	float ActiveStrongRunDribbleTurnResumeSpeed = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Strong Run")
		float StrongRunDribbleTurnZeroSpeedTime = 0.18f;

	float ActiveStrongRunDribbleTurnDuration = 0.0f;
	float ActiveStrongRunDribbleTurnElapsedTime = 0.0f;
	float ActiveStrongRunDribbleTurnInitialSpeed = 0.0f;
	FVector ActiveStrongRunDribbleTurnInitialDirection = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Normal Run Animations")
		UAnimMontage* NormalRunDribbleTurnLeft45To90Montage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Normal Run Animations")
		UAnimMontage* NormalRunDribbleTurnRight45To90Montage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Normal Run Animations")
		UAnimMontage* NormalRunDribbleTurnLeftOver90Montage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Normal Run Animations")
		UAnimMontage* NormalRunDribbleTurnRightOver90Montage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Normal Run")
		float NormalRunDribbleTurnMinPlayerSpeed = 450.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Normal Run")
		float NormalRunDribbleTurnMaxPlayerSpeed = 700.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Normal Run")
		float NormalRunDribbleTurnMinAngleDegrees = 40.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Normal Run")
		float NormalRunDribbleTurnHardAngleDegrees = 120.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Normal Run")
		float NormalRunDribbleTurnImpactDelay = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Normal Run")
		float NormalRunDribbleTurnFinishExtraDelay = 0.05f;

	FTimerHandle NormalRunDribbleTurnImpactTimerHandle;
	FTimerHandle NormalRunDribbleTurnFinishTimerHandle;

	FVector ActiveNormalRunDribbleTurnDirection = FVector::ZeroVector;

	float ActiveNormalRunDribbleTurnTouchSpeed = 0.0f;
	float ActiveNormalRunDribbleTurnUpwardSpeed = 0.0f;

	bool bActiveNormalRunDribbleTurnHasImpactedBall = false;
	bool bActiveNormalRunDribbleTurnPhysicalContactMissed = false;

	float ActiveNormalRunDribbleTurnResumeSpeed = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Normal Run")
		float NormalRunDribbleTurnQuickRotationDegrees = 45.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dribble Turn|Normal Run")
		float NormalRunDribbleTurnQuickRotationDuration = 0.07f;

	// Tiempo de desaceleracion antes de adoptar la nueva direccion.
	// Se conserva el nombre historico de la variable para no romper valores guardados en Blueprint,
	// pero el giro ya no llega a velocidad cero.
	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Dribble Turn|Normal Run",
		meta = (DisplayName = "Normal Run Dribble Turn Slowdown Time", ClampMin = "0.01")
	)
		float NormalRunDribbleTurnZeroSpeedTime = 0.18f;

	// Velocidad minima fisica (cm/s) durante un cambio de direccion de dribble normal.
	// Mantenerla por encima de la zona de Idle evita la secuencia Run -> Idle -> Run.
	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Dribble Turn|Normal Run",
		meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "700.0")
	)
		float NormalRunDribbleTurnMinimumSpeed = 300.0f;

	bool bIsNormalRunDribbleTurnActorRotating = false;

	FRotator NormalRunDribbleTurnActorStartRotation = FRotator::ZeroRotator;
	FRotator NormalRunDribbleTurnActorTargetRotation = FRotator::ZeroRotator;

	float NormalRunDribbleTurnActorRotationElapsedTime = 0.0f;
	float NormalRunDribbleTurnActorRotationCurrentDuration = 0.35f;
	float NormalRunDribbleTurnActorTotalYawDelta = 0.0f;

	float ActiveNormalRunDribbleTurnDuration = 0.0f;
	float ActiveNormalRunDribbleTurnElapsedTime = 0.0f;
	float ActiveNormalRunDribbleTurnInitialSpeed = 0.0f;
	FVector ActiveNormalRunDribbleTurnInitialDirection = FVector::ZeroVector;

	bool bIsChargingKickRelease = false;

	float KickChargeStartTime = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Charge")
		float KickChargeFullTime = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Charge")
		float KickChargeMinHorizontalSpeed = 350.0f; //700

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Charge")
		float KickChargeMaxHorizontalSpeed = 4000.0f; //3200

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Charge")
		float KickChargeDistanceReference = 10000.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kick Charge")
		float KickChargeDistanceMultiplier = 2.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Aerial|Contact", meta = (ClampMin = "0.0"))
		float ChargedHeaderSpeedMultiplier = 0.50f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Aerial|Contact", meta = (ClampMin = "0.0"))
		float ChargedHeaderMinimumSpeed = 700.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Aerial|Contact", meta = (ClampMin = "0.0"))
		float ChargedHeaderMaximumSpeed = 2200.0f;

	/*
	 * Stage 3: this state is separate from the generic pending ground kick.
	 * It survives the assisted approach, but is cleared if the predictive plan
	 * is lost before contact or if manual movement cancels the approach.
	 */
	// ============================================================
	// HUMAN RUNNING JUMP / TACKLE EVASION
	// ============================================================

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Running Jump")
	ESoccerTackleEvasionSide DefaultHumanRunningJumpSide =
		ESoccerTackleEvasionSide::Left;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Running Jump|Threat", meta = (ClampMin = "1.0"))
	float HumanRunningJumpThreatHalfWidth = 140.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Running Jump|Threat", meta = (ClampMin = "1.0"))
	float HumanRunningJumpMinimumIncomingSlideSpeed = 140.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Running Jump|Threat", meta = (ClampMin = "0.05"))
	float HumanRunningJumpMaximumThreatTime = 0.80f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Running Jump|Threat", meta = (ClampMin = "0.0"))
	float HumanRunningJumpThreatTieTime = 0.04f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Running Jump|Threat", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HumanRunningJumpMaximumTacklerNormalizedTime = 0.72f;

	// Shared by matches and training. No changes to collision radii or tracks.
	UPROPERTY(EditAnywhere, Category = "Soccer|Aerial|Human|Calibration")
	bool bHumanAerialCalibrationLog6AO1 = true;
	UPROPERTY(EditAnywhere, Category = "Soccer|Aerial|Human|Calibration", meta = (ClampMin = "0.02"))
	float HumanAerialReceptionRetryInterval6AO1 = 0.08f;
	float HumanAerialNextRetry6AO1 = -1.f;
	float HumanAerialNextLog6AO1 = -1.f;
	float HumanAerialNextContactLog6AO1 = -1.f;
	ESoccerAerialActionPhase HumanAerialLastPhase6AO1 = ESoccerAerialActionPhase::None;
	bool bHumanAerialContactSeen6AO1 = false;
	bool bHumanStandingHeaderFallback6AO1 = false;

	bool bHumanJumpHeaderRequestActive = false;
	bool bHumanJumpHeaderMontageStarted = false;
	float HumanJumpHeaderRequestStartWorldTime = -1.0f;
	float HumanJumpHeaderPlanSearchAccumulator = 0.0f;

	/** How long an armed right-click keeps searching for a synchronized jump. */
	UPROPERTY(EditAnywhere, Category = "Soccer|Aerial|Human", meta = (ClampMin = "0.1"))
		float HumanJumpHeaderPlanSearchTimeout = 4.0f;

	/** Retry interval while the ball is airborne but no valid plan exists yet. */
	UPROPERTY(EditAnywhere, Category = "Soccer|Aerial|Human", meta = (ClampMin = "0.01"))
		float HumanJumpHeaderPlanSearchInterval = 0.03f;

	/** A non-requested airborne ball can arm the header above this height. */
	UPROPERTY(EditAnywhere, Category = "Soccer|Aerial|Human", meta = (ClampMin = "0.0"))
		float HumanJumpHeaderArmMinimumBallHeight = 90.0f;

	/** Or when its vertical speed already indicates a meaningful aerial ball. */
	UPROPERTY(EditAnywhere, Category = "Soccer|Aerial|Human", meta = (ClampMin = "0.0"))
		float HumanJumpHeaderArmMinimumVerticalSpeed = 80.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Aerial|Human")
		bool bReturnToManualControlWhenHumanJumpHeaderPlanIsLost = true;

	float GetDistanceAdjustedChargedKickSpeed(
		float ChargedSpeed,
		const FVector& TargetLocation
	) const;

	bool bHasPendingKickHorizontalSpeedOverride = false;

	float PendingKickHorizontalSpeedOverride = 0.0f;

	float LastMoveForwardInputValue = 0.0f;
	float LastMoveRightInputValue = 0.0f;

	bool bIgnoreChaseCancelUntilMovementInputChanges = false;

	FVector2D IgnoredMovementInputForChaseCancel = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Soccer|Input")
		float MovementInputCancelDeadZone = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Input")
		float MovementInputChangeCancelThreshold = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Markers")
		TSubclassOf<AActor> AutoPassTargetCrossMarkerClass;

	UPROPERTY(EditAnywhere, Category = "Soccer|Markers")
		TSubclassOf<AActor> ReleaseTargetCrossMarkerClass;

	UPROPERTY(EditAnywhere, Category = "Soccer|Markers")
		float KickTargetMarkerLifeTime = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Markers")
		float KickTargetMarkerGroundOffset = 1.0f;

	UPROPERTY()
		AActor* ActiveAutoPassTargetMarker = nullptr;

	UPROPERTY()
		AActor* ActiveReleaseTargetMarker = nullptr;

	FTimerHandle AutoPassTargetMarkerTimerHandle;

	FTimerHandle ReleaseTargetMarkerTimerHandle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soccer|Possession Indicator", meta = (AllowPrivateAccess = "true"))
		UStaticMeshComponent* PossessionIndicator = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Possession Indicator")
		float PossessionIndicatorHeight = 130.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Possession Indicator")
		FVector PossessionIndicatorBaseScale = FVector(0.25f, 0.25f, 0.25f);

	UPROPERTY(EditAnywhere, Category = "Soccer|Possession Indicator")
		float PossessionIndicatorPulseAmount = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Possession Indicator")
		float PossessionIndicatorPulseSpeed = 2.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Possession Indicator")
		float PossessionIndicatorBobHeight = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Possession Indicator")
		float PossessionIndicatorBobSpeed = 1.5f;

	void FindMatchManager();

	bool TryRegisterHumanKickTouchForRules();

	ASoccerAICharacter* GetOpponentPossessingAICharacter();

	void StartHumanStealAttempt(ASoccerAICharacter* TargetAICharacter);

	void UpdateHumanStealAttempt();

	void MoveTowardHumanStealTarget();

	void CompleteHumanStealAttempt(ASoccerAICharacter* TargetAICharacter, ASoccerBall* SoccerBall);

	void FailHumanStealAttempt(const TCHAR* Reason = TEXT("StealFailed"));

	// Rondo: one deadline for the released shot, independent of any carrier
	// or aerial-plan changes. Reuse the configured target marker lifetime.
	bool HasRondoReleasedKick10() const;
	void UpdateRondoReleasedKick10();
	float RondoReleasedKickDeadline10 = -1.f;
	float RondoNextStealRetry10 = -1.f;

	void ClearHumanStealAttemptOnly();

	void ClearPendingKickAfterFailedSteal();

	UPROPERTY()
		ASoccerMatchManager* MatchManager = nullptr;

	UPROPERTY()
		ASoccerAICharacter* HumanStealTargetAICharacter = nullptr;

	bool bIsHumanStealAttemptActive = false;

	float HumanStealAttemptStartTime = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Steal")
		float HumanStealSuccessDistance = 95.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Steal")
		float HumanStealMaxAttemptTime = 2.5f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Steal")
		float HumanStealSuccessChance = 0.75f;
};
