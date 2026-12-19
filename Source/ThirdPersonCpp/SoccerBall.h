//SoccerBall.h

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/EngineBaseTypes.h"
#include "SoccerInterceptionTypes.h"
#include "SoccerKickDiag1.h"
#include "SoccerRollingPrediction343105382.h"
#include "SoccerBallAuditUC64.h"
#include "SoccerSelfContactAuditUC65.h"
#include "SoccerPassExitUC66.h"
#include "SoccerBall.generated.h"

class UStaticMeshComponent;
class UPrimitiveComponent;
class ASoccerCharacterBase;
class ASoccerMatchManager;
class USoundBase;
class USoundAttenuation;
class ASoccerBall;
class AThirdPersonCppCharacter;

// Explicit game-thread launch context, scoped to a single human call.
// Never infer the kicker from a previous possession or rule touch.
struct FSoccerHumanKickScope34222
{
    FSoccerHumanKickScope34222(AThirdPersonCppCharacter* InKicker, ASoccerBall* InBall,
        const TCHAR* InIntent, const TCHAR* InRoute, float InReach, float InSelectedSpeed)
        : Kicker(InKicker), Ball(InBall), Intent(InIntent), Route(InRoute), Reach(InReach),
          SelectedSpeed(InSelectedSpeed), Previous(Current()) { Current() = this; }
    ~FSoccerHumanKickScope34222() { Current() = Previous; }
    FSoccerHumanKickScope34222(const FSoccerHumanKickScope34222&) = delete;
    FSoccerHumanKickScope34222& operator=(const FSoccerHumanKickScope34222&) = delete;
    static const FSoccerHumanKickScope34222* Get() { return Current(); }
    AThirdPersonCppCharacter* const Kicker;
    ASoccerBall* const Ball;
    const TCHAR* const Intent;
    const TCHAR* const Route;
    const float Reach, SelectedSpeed;
private:
    const FSoccerHumanKickScope34222* const Previous;
    static const FSoccerHumanKickScope34222*& Current()
    {
        static const FSoccerHumanKickScope34222* Active = nullptr;
        return Active;
    }
};

struct FHumanKickSnapshot34222
{
    TWeakObjectPtr<AThirdPersonCppCharacter> Kicker;
    const TCHAR* Intent = TEXT("OTHER");
    const TCHAR* Route = TEXT("UNKNOWN");
    FString MontageName;
    FVector BallPosition = FVector::ZeroVector, PlayerPosition = FVector::ZeroVector;
    FVector BallVelocity = FVector::ZeroVector, PlayerVelocity = FVector::ZeroVector;
    FVector Forward = FVector::ZeroVector;
    float Left = -1.f, Right = -1.f, Reach = -1.f, SelectedSpeed = -1.f;
    float Center = -1.f, Height = -1.f;
    bool bFoot = true;
    // -2: observer unavailable/disabled; -1: no recent window; 0/1: callback age.
    int32 LocoLeftAge34223 = -2, LocoRightAge34223 = -2;
    uint64 LocoFrame34223 = 0;
};

// Dedicated game-thread tick: only the passive contact sweep and its samples.
USTRUCT()
struct THIRDPERSONCPP_API FSoccerBallPostPhysicsTick24 : public FTickFunction
{
    GENERATED_BODY()

    ASoccerBall* Target = nullptr;
    virtual void ExecuteTick(float DeltaTime, ELevelTick TickType,
        ENamedThreads::Type CurrentThread, const FGraphEventRef& MyCompletionGraphEvent) override;
    virtual FString DiagnosticMessage() override;
    virtual FName DiagnosticContext(bool bDetailed) override;
};

template<>
struct TStructOpsTypeTraits<FSoccerBallPostPhysicsTick24> : public TStructOpsTypeTraitsBase2<FSoccerBallPostPhysicsTick24>
{
    enum { WithCopy = false };
};

UCLASS()
class THIRDPERSONCPP_API ASoccerBall : public AActor
{
    GENERATED_BODY()

public:
    ASoccerBall();

    virtual void Tick(float DeltaTime) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // Observer only: one pre-impact turn window, tied to owner and turn id.
    void BeginTurnBallTrace34221(AActor* Owner, uint32 Id, const TCHAR* Intent,
        float StartTime, float ExpectedHit, const TArray<FSoccerBallTrajectorySample>& Baseline);
    void EndTurnBallTrace34221(const AActor* Owner, uint32 Id, const TCHAR* Reason);

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    void ArmShotUC68(ASoccerCharacterBase* Shooter68,const TCHAR* Path68,const FVector& Aim68,
        float Input68,float Delay68,float Charge68=-1.f,const FVector* Pose68=nullptr,
        const FVector* Contact68=nullptr,float Impact68=-1.f);
    void TurnSourceUC68(ASoccerCharacterBase* Shooter68,bool bNotify68);
    void CancelShotUC681(const ASoccerCharacterBase* Shooter681,const TCHAR* Why681);
    bool CanAuditBallUC64() const;
    uint32 GetChargedLaunchCountUC6861() const { return ChargedLaunchCountUC6861; }
    void ArmPassAuditUC662(ASoccerAICharacter* PasserUC662,ASoccerCharacterBase* ReceiverUC662,
        const FVector& TargetUC662,const TCHAR* RouteUC662,bool bRetryUC662);
    void RecordBallLaunchUC64(const ASoccerCharacterBase* ExplicitKicker,const TCHAR* IntentUC64,
        const TCHAR* RouteUC64,const TCHAR* MethodUC64,float RequestedUC64,const FVector& Before,
        const FVector& Origin,int32 RevisionBefore,uint32 SerialBefore,const FVector& ExecTargetUC68,const FVector& CalculatedUC68,float FlightUC68,const TArray<FSoccerBallTrajectorySample>& NoKick681);
#endif
    FHumanKickSnapshot34222 CaptureHumanKick34222() const;
    void RecordHumanKick34222(const FHumanKickSnapshot34222& Snapshot,
        float RequestedSpeed, bool bLaunchCalled, const TCHAR* Method);

    bool IsKickDiag1Enabled() const { return bLogKickDiag1; }
    void LogKickMissDiag1(const ASoccerAICharacter* Kicker, ESoccerKickIntentDiag1 Intent,
        const TCHAR* Reason);
    void NotifyKickContactDiag1(ASoccerCharacterBase* Character, bool bPhysical, bool bEngineHit = false);
    // Gameplay tracking is independent of the diagnostic logging switch.
    void BeginKickDiag2RelativeSweep(ASoccerAICharacter* Kicker, ESoccerKickIntentDiag1 Intent);
    void RecordKickDiag1(ASoccerAICharacter* Kicker, ESoccerKickIntentDiag1 Intent,
        float RequestedSpeed, const FVector& PlayerLocation, const FVector& PlayerVelocity,
        bool bLaunchCalled, const TCHAR* Method);

    UFUNCTION(BlueprintPure, Category = "Ball")
    float GetBallRadiusCm() const;

    /*
     * Etapa 3: construye una trayectoria general para pelota libre.
     * Incluye vuelo, gravedad, damping, suelo, rebotes y obstaculos.
     */
    bool BuildPredictedTrajectory(
        float MaxPredictionTime,
        float SampleInterval,
        TArray<FSoccerBallTrajectorySample>& OutSamples
    ) const;

    // Fresh diagnostic prediction; never reads or replaces the live trajectory cache.
    bool BuildDiagnosticTrajectory34224(float MaxPredictionTime, float SampleInterval,
        TArray<FSoccerBallTrajectorySample>& OutSamples) const
    {
        return BuildPredictedTrajectoryInternal(MaxPredictionTime, SampleInterval, OutSamples, nullptr, false);
    }

    /* Compatibilidad con las etapas 1 y 2. Solo acepta inicio terrestre. */
    bool BuildPredictedGroundTrajectory(
        float MaxPredictionTime,
        float SampleInterval,
        TArray<FSoccerBallTrajectorySample>& OutSamples
    ) const;

    UFUNCTION(BlueprintPure, Category = "Ball|Prediction")
    FVector GetBallPhysicsVelocity() const;
    void RememberFootClearanceUC67(ASoccerAICharacter* KeeperUC67,uint32 BeforeUC67);
    bool ContinueFootClearanceUC67(ASoccerAICharacter* KeeperUC67,const FVector& OutfieldUC67,const TCHAR* RouteUC67);
    void TraceClearanceOrderUC67(ASoccerAICharacter* BotUC67,const TCHAR* RouteUC67,
        const FVector& TargetUC67,float SpeedUC67,float MinUC67,float MaxUC67);

    // Diagnostic sequence: increments only when a target kick applies launch velocity.
    uint32 GetTargetKickLaunchSerial() const { return TargetKickLaunchSerial; }

    UFUNCTION(BlueprintPure, Category = "Ball|Prediction")
    bool IsNearGroundForPrediction() const;

    UFUNCTION(BlueprintPure, Category = "Ball|Prediction")
    int32 GetTrajectoryRevision() const;

    UFUNCTION(BlueprintPure, Category = "Ball|Prediction")
    bool IsAvailableForTrajectoryPrediction() const;

    /*
     * Predice cuándo la pelota cruzará un plano vertical.
     *
     * Sin PlaneNormalOverride, el plano es perpendicular a la
     * dirección horizontal actual de la pelota, como antes.
     *
     * Con PlaneNormalOverride se puede predecir el cruce de un
     * plano fijo, por ejemplo la línea del arco.
     */
    bool PredictCrossingOfHorizontalPlane(
        const FVector& PlaneLocation,
        float MaxPredictionTime,
        float& OutCrossingTime,
        FVector& OutCrossingLocation,
        const FVector& PlaneNormalOverride = FVector::ZeroVector
    ) const;

    void Kick(const FVector& Direction, float ForwardStrength, float UpwardStrength, bool bPlayKickSound = true);

    // Read-only prediction of the same nominal launch used by KickToTarget / KickToAirTarget.
    // Does not release possession, touch physics, play audio or change the live trajectory cache.
    SoccerPassExitUC66::FExit PreviewPassExitUC66(const ASoccerAICharacter* Bot,
        const FVector& Target,float Speed,float MinTime,float MaxTime,
        SoccerPassExitUC66::FPlan* PlanUC661=nullptr,float RemainingUC661=.28f,bool bClearanceUC67=false) const;
    bool EstimateTargetKickTravelTime(const FVector& TargetLocation, float HorizontalSpeed,
        float MinTravelTime, float MaxTravelTime, bool bAirTarget, float& OutTravelTime) const;
    bool BuildPredictedTargetKickTrajectory(const FVector& TargetLocation, float HorizontalSpeed,
        float MinTravelTime, float MaxTravelTime, bool bAirTarget, float MaxPredictionTime,
        float SampleInterval, TArray<FSoccerBallTrajectorySample>& OutSamples) const;

    // KickDiag2.2/2.3: read-only static and moving-capsule launch preview.
    // PredictiveOnly identifies a rejection introduced by the new guard.
    bool WouldTargetKickCrossOwnBody22(const ASoccerCharacterBase* Kicker,
        const FVector& TargetLocation, float HorizontalSpeed,
        float MinTravelTime, float MaxTravelTime, bool* bOutPredictiveOnly = nullptr) const;
    // UC4.3.3: evaluate the existing launch guard at hypothetical contact
    // positions. Read-only; nominal target speed/direction, not profile RNG.
    bool IsPredictedTargetKickExitClearUC433(const ASoccerCharacterBase* Kicker,
        const FVector& PredictedBall, const FVector& PredictedPlayer,
        const FVector& PredictedVelocity, const FVector& TargetLocation,
        float HorizontalSpeed, float MinTravelTime, float MaxTravelTime) const;
    bool WouldDribbleTouchCrossOwnBody341(const ASoccerCharacterBase* Kicker,
        const FVector& Direction, float TouchSpeed, float UpwardSpeed) const;
    bool WouldChargedKickCrossOwnBody341(const ASoccerCharacterBase* Kicker,
        const FVector& Target, float HorizontalSpeed) const;
    bool IsKickDiag23PredictiveGuardEnabled() const { return bUseKickDiag23PredictiveGuard; }

    // Explicit rolling target launch, with the same serial contract as KickToTarget.
    // Uses the dribble scale and the exact grounded rolling preview.
    bool KickRollingAutoPass34310538(const FVector& Direction, float Input);

    // Observational only, armed after a confirmed rolling initial launch.
    void BeginRollingCalibration343105381(ASoccerCharacterBase* Kicker, uint32 Turn, const FVector& Mark);
    void EndRollingCalibration343105381(const TCHAR* Reason);

    void KickToTarget(
        const FVector& TargetLocation,
        float HorizontalSpeed,
        float MinTravelTime,
        float MaxTravelTime
    );

    void KickGroundToTarget(
        const FVector& TargetLocation,
        float HorizontalSpeed
    );

    // Reuse the original 6AN ground-pass calibration with this ball's scale.
    float CalculateGroundPassInput6AN(float DistanceCm, bool* bWithinCalibration = nullptr) const;

    // bPlayKickSound=false for throw-ins and goalkeeper hand releases.
    void KickToAirTarget(
        const FVector& TargetLocation,
        float HorizontalSpeed,
        float MinTravelTime,
        float MaxTravelTime,
        bool bPlayKickSound = true
    );

    void ChargedKickToTarget(
        const FVector& TargetLocation,
        float HorizontalSpeed
    );

    void SetPossessed(bool bNewPossessed);

    // Training-only parity: override effective runtime values observed in a match.
    // Does not modify the BP_SoccerBall asset or any match instance.
    void ApplyTrainingBallParity6G(float InHorizontalLaunchScale, float InAirLinearDamping);

    // Per-instance mode tuning. Does not alter the calibrated pass/shot scale.
    void SetSessionDribbleHorizontalScale(float InScale);
    // Reuse existing kick playback and assets; optional explicit session overrides.
    void ConfigureSessionKickAudio(USoundBase* InShortSound, USoundBase* InStrongSound,
        TSubclassOf<ASoccerBall> ReferenceBallClass);

    /*
     * Applies a deterministic velocity after a head/chest contact.
     * The ball remains free and its trajectory revision changes immediately.
     */
    void ApplyAerialContactVelocity(
        const FVector& NewVelocity,
        float AngularVelocityRetention = 0.35f,
        const ASoccerCharacterBase* ContactPlayerUC64 = nullptr
    );

    /*
     * Continuous contact can be detected after the physics body has already
     * advanced beyond the animated head/chest during the current frame.
     * Rewinds the ball center to the calculated contact point before applying
     * the outgoing velocity, preventing a visible pass-through.
     */
    void ApplyAerialContactAtLocation(
        const FVector& ContactBallLocation,
        const FVector& NewVelocity,
        float AngularVelocityRetention = 0.35f,
        const ASoccerCharacterBase* ContactPlayerUC64 = nullptr
    );

    /*
     * Gameplay-owned sliding-tackle contact. Like aerial contact, the temporal
     * detector owns the swept contact point, but the ball may remain on the
     * grass, so damping is selected from the resulting trajectory instead of
     * being forced to the aerial values.
     */
    void ApplyTackleContactAtLocation(
        const FVector& ContactBallLocation,
        const FVector& NewVelocity,
        float AngularVelocityRetention = 0.55f,
        const ASoccerCharacterBase* ContactPlayerUC64 = nullptr
    );

    void StopBallKeepingPhysics();

    // Read-only calibration of the same horizontal scaling used by DribbleTouch.
    // Grounded rolling approximation only; no physics or session state changes.
    bool GetRollingDribbleModel34391(float& OutScale, float& OutDamping) const
    {
        OutScale = GetScaledHorizontalLaunchSpeed(1000.f, 0.f, SessionDribbleHorizontalScale) / 1000.f;
        OutDamping = GroundLinearDamping;
        return IsNearGroundForPrediction() && FMath::IsFinite(OutScale) && OutScale > .01f &&
            FMath::IsFinite(OutDamping) && OutDamping >= .1f && OutDamping <= 5.f;
    }

    float GetRollingStopSpeed34393() const { return FMath::Max(0.f, StopRollingSpeedThreshold); }

    // Same launch velocity and physical predictor as DribbleTouch, without a live kick.
    bool BuildPredictedRollingAutoPass34393(const FVector& Direction, float Input,
        float Horizon, float Step, TArray<FSoccerBallTrajectorySample>& OutSamples) const
    {
        const FVector Launch = Direction.GetSafeNormal2D() *
            GetScaledHorizontalLaunchSpeed(Input, 0.f, SessionDribbleHorizontalScale);
        if (Launch.ContainsNaN() || Launch.IsNearlyZero()) return false;
        return BuildPredictedTrajectoryInternal(Horizon, Step, OutSamples, &Launch, false);
    }

    // Opt-in straight ground model. The default general predictor stays intact.
    bool BuildPredictedTwoPhaseAutoPass343105383(const FVector& Direction, float Input, bool bResetSpin,
        float Horizon, float Step, TArray<FSoccerBallTrajectorySample>& OutSamples) const;
    bool BuildPredictedTwoPhaseLive343105383(float Horizon, float Step,
        TArray<FSoccerBallTrajectorySample>& OutSamples) const;
    bool FindTwoPhaseAutoPassInput343105383(const FVector& Direction, float Distance, float MaxInput,
        bool bResetSpin, float& OutInput) const;

    void DribbleTouch(
        const FVector& Direction,
        float TouchSpeed,
        float UpwardSpeed,
        bool bUsePreLaunchSeparation = false
    );

protected:
    virtual void BeginPlay() override;

private:
    friend struct FSoccerBallPostPhysicsTick24;
    SoccerSelfContactAuditUC65::FInput BuildExitInputUC671(const ASoccerAICharacter* Bot,const FVector& Launch) const;
    void AdjustFieldClearanceUC671(ASoccerAICharacter* BotUC671,FVector& LaunchUC671);
    TWeakObjectPtr<ASoccerAICharacter> FootKeeperUC67;
    FVector FootOriginUC67=FVector::ZeroVector;
    float FootStartUC67=0.f;
    uint32 FootSerialUC67=0;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    struct FShotOrderUC68
    {
        TWeakObjectPtr<ASoccerCharacterBase> Shooter;
        FString Path;
        uint32 Id=0;
        float Start=0.f, Delay=0.f, Input=-1.f, Charge=-1.f, Impact=-1.f;
        int32 Notify=-1;
        FVector Aim=FVector::ZeroVector, Pose=FVector::ZeroVector, Contact=FVector::ZeroVector;
    };
    struct FShotSampleUC68
    {
        TWeakObjectPtr<ASoccerCharacterBase> Shooter;
        FVector Pos=FVector::ZeroVector, Vel=FVector::ZeroVector;
        FVector BallPos=FVector::ZeroVector, BallVel=FVector::ZeroVector;
        float At=0.f;
        uint32 Id=0;
        int32 Next=0;
    };
    TArray<FShotOrderUC68> OrdersUC68;
    TArray<FShotSampleUC68> HistoryUC68, FollowUC68;
    uint32 OrderSequenceUC68=0;
    float LastSampleUC68=-1.f;
    struct FReachUC681
    {
        float First=-1.f, BestAt=-1.f, Gap=0.f, EarlyAt=-1.f, EarlyGap=0.f;
        int32 Count=0;
        void Observe(float Age681,float Gap681)
        {
            ++Count;
            if (First<0.f && Gap681<=0.f) First=Age681;
            if (BestAt<0.f || Gap681<Gap) { Gap=Gap681; BestAt=Age681; }
            if (Age681<=0.1201f && (EarlyAt<0.f || Gap681<EarlyGap))
            { EarlyGap=Gap681; EarlyAt=Age681; }
        }
    };
    struct FWindowUC681
    {
        TWeakObjectPtr<ASoccerCharacterBase> Shooter;
        TArray<FSoccerBallTrajectorySample> Path;
        FReachUC681 Fixed[2], Moving[2];
        FVector Origin=FVector::ZeroVector;
        uint32 Id=0;
        float Start=0.f, Radius=0.f, Last=-1.f, Initial=-999.f;
        int32 Instance=INDEX_NONE;
        bool bMontage=false, bObstacle=false;
    };
    FWindowUC681 ReachUC681;
    void BeginReachUC681(const FVector& Incoming681,const FVector& Origin681,
        const TArray<FSoccerBallTrajectorySample>& Path681);
    void SampleReachUC681(const TCHAR* Phase681);
    void EndReachUC681(const TCHAR* Why681);
    void TickShotsUC68();
    void ShotLaunchUC68(const FVector& Exec68,const FVector& Calc68,float Flight68,float Requested68);
    void CloseOrdersUC68(bool bAll68);
    TWeakObjectPtr<ASoccerAICharacter> ClearActorUC67;
    FString ClearRouteUC67;
    uint32 ClearSerialUC67=0;
    float ClearOrderTimeUC67=0.f;
    struct FPassAuditUC662
    {
        TWeakObjectPtr<ASoccerAICharacter> Passer;
        TWeakObjectPtr<ASoccerCharacterBase> Receiver;
        FVector Target=FVector::ZeroVector;
        FString Route;
        float Start=0.f;
        uint32 Serial=0,Id=0;
        uint64 Frame=0;
        bool bRetry=false,bActive=false,bReleased=false,bTouch=false;
    };
    FPassAuditUC662 PendingPassUC662,LivePassUC662;
    void SamplePassAuditUC662(bool bNextUC662,const ASoccerCharacterBase* NextUC662);
    struct FBallObservationUC64
    {
        bool bValid=false;
        uint64 Frame=0;
        float Time=0.f;
        int32 Revision=0;
        FVector Position=FVector::ZeroVector, Velocity=FVector::ZeroVector;
        FString Basis=TEXT("NONE");
    };
    struct FSelfWindowUC65
    {
        bool bTracked=false,bResolved=false,bSampleValid=false,bSelfHit=false;
        SoccerSelfContactAuditUC65::FInput Input;
        SoccerSelfContactAuditUC65::FPrediction Static,Moving;
        float LastObserved=0.f,MaxGap=0.f,SampleTime=-1.f,BallError=-1.f,PlayerError=-1.f;
        float SelfTime=-1.f,BeforeSpeed=-1.f,AfterSpeed=-1.f,SelfDot=-2.f;
        float ObservedClearance=0.f;
        int32 SampleCount=0;
        FVector SampleBall=FVector::ZeroVector,SampleCapsule=FVector::ZeroVector;
        FVector InitialCapsule=FVector::ZeroVector;
        FString HitSource=TEXT("NONE"),Other=TEXT("None");
        uint64 SelfFrame=0;
        bool bHitExact=false,bBeforeValid=false;
    };
    struct FBallWindowUC64
    {
        SoccerBallAuditUC64::FWindow Timeline;
        FSelfWindowUC65 SelfUC65;
        TWeakObjectPtr<ASoccerCharacterBase> Kicker;
        FString KickerPath=TEXT("None"), Intent=TEXT("UNKNOWN"), Route=TEXT("UNKNOWN"), Method=TEXT("None");
        FVector Origin=FVector::ZeroVector, LaunchVelocity=FVector::ZeroVector;
        uint64 Frame=0;
        uint32 Serial=0;
        int32 Revision=0;
        FString LastImpact=TEXT("None"), LastImpactKind=TEXT("NONE");
        bool bKickerKnown=false;
    };
    FBallObservationUC64 ObservationUC64;
    FBallWindowUC64 WindowUC64;
    SoccerBallAuditUC64::FHitBudget HitBudgetUC64;
    uint32 LaunchSequenceUC64=0;
    uint32 ChargedLaunchCountUC6861=0;
    TWeakObjectPtr<ASoccerCharacterBase> TransportUC64;
    ASoccerCharacterBase* GetBallAuditTransportUC64(const AActor* Preferred=nullptr);
    FString BallAuditContextUC64(const ASoccerCharacterBase* Transport,const FVector& PositionUC64) const;
    void BeginSelfAuditUC65();
    void SampleSelfAuditUC65();
    void FinishSelfAuditUC65(const TCHAR* Status,const TCHAR* Reason);
    void ImpactSelfAuditUC65(const TCHAR* Source,const AActor* OtherActorUC65,bool bGround,
        bool bExactIncoming,bool bBeforeValid,const FVector& Incoming,const FVector& Outgoing);
    void FollowSelfAuditUC65(const TCHAR* Reason,const FVector& PositionUC65,const FVector& VelocityUC65,
        const ASoccerCharacterBase* NextKickerUC65);
    void ObserveBallUC64(const TCHAR* Basis);
    void SampleBallUC64(const TCHAR* Basis);
    void EndBallAuditUC64(const TCHAR* Reason,const FVector& PositionUC64,const FVector& VelocityUC64,int32 RevisionUC64,
        const ASoccerCharacterBase* NextKickerUC65=nullptr);
    void InterruptBallAuditUC64(const TCHAR* Reason);
    void TraceBallImpactUC64(const TCHAR* Source,const AActor* OtherActorUC64,const UPrimitiveComponent* OtherCompUC64,
        bool bGround,bool bMeaningful,bool bExactIncoming,const FVector& Incoming,const FVector& Outgoing,
        const FVector& Contact,const FVector& Normal,const FVector& Impulse,bool bImpulseProvided,
        int32 RevisionBefore,bool bBeforeValid,const FBallObservationUC64& Previous,
        float Fraction,bool bPenetrating,const FVector& SweepStart,const FVector& SweepEnd,
        float SweepRadius,bool bRelativeSweep,const FVector& CapsuleDelta,const FVector& EngineResolved);
    void TraceBallActionUC64(const TCHAR* Action,const ASoccerCharacterBase* ContactPlayerUC64,
        const FVector& Before,const FVector& PreviousPosition,int32 RevisionBefore);
#endif

    // Set before playing a match; the tick is registered once at BeginPlay.
    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact|KickDiag2.4")
        bool bUseKickDiag24PostPhysics = true;
    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact|KickDiag2.4")
        bool bUseKickDiag24AllFootKicks = true;
    UPROPERTY(EditAnywhere, Category = "Ball|Debug|KickDiag2.4")
        bool bLogKickDiag24 = true;

    FSoccerBallPostPhysicsTick24 PostPhysicsContactTick24;
    bool bKickDiag24PostPhysicsActive = false;
    bool bKickDiag24FirstSamplePending = false;
    uint64 KickDiag24LaunchFrame = 0;
    uint64 KickDiag24LastPrimaryFrame = MAX_uint64, KickDiag24LastPostFrame = MAX_uint64;
    void TickPassiveContactPostPhysics24(float DeltaTime);

    struct FTurnBallTrace34221
    {
        bool bActive = false;
        TWeakObjectPtr<AActor> Owner;
        uint32 Id = 0;
        float Start = 0.f, Hit = 0.f, LastTime = 0.f, RefreshTime = 0.f;
        uint64 LastFrame = MAX_uint64;
        FVector LastPosition = FVector::ZeroVector, LastVelocity = FVector::ZeroVector;
        int32 LastRevision = 0, Samples = 0, BodyHits = 0, EngineHits = 0, Revisions = 0;
        TArray<FSoccerBallTrajectorySample> Baseline, Refreshed;
    };
    FTurnBallTrace34221 TurnBallTrace34221;
    // Shadow only: never feeds the real physics or gameplay predictors.
    UPROPERTY(EditAnywhere, Category = "Ball|Debug|Rolling Shadow 343105382")
        bool bLogRollingShadow343105382 = true;
    UPROPERTY(EditAnywhere, Category = "Ball|Debug|Rolling Shadow 343105382", meta=(ClampMin="1.0", ClampMax="2000.0"))
        float RollingShadowSlideAcceleration343105382 = 520.f;
    UPROPERTY(EditAnywhere, Category = "Ball|Debug|Rolling Shadow 343105382", meta=(ClampMin="0.1", ClampMax="10.0"))
        float RollingShadowSpinGain343105382 = 2.5f;
    UPROPERTY(EditAnywhere, Category = "Ball|Debug|Rolling Shadow 343105382", meta=(ClampMin="0.1", ClampMax="10.0"))
        float RollingShadowDamping343105382 = 2.17f;

    struct FRollingCalibration343105381
    {
        bool bActive = false, bReferenced = false;
        TWeakObjectPtr<ASoccerCharacterBase> Kicker;
        uint32 Turn = 0, Serial = 0;
        int32 Revision = 0, GroundHits = 0, Samples = 0;
        uint64 LaunchFrame = 0, LastFrame = 0;
        float LaunchTime = 0.f, ReferenceTime = 0.f, LastTime = 0.f;
        FVector LaunchLocation = FVector::ZeroVector, LaunchVelocity = FVector::ZeroVector;
        FVector ReferenceLocation = FVector::ZeroVector, LastVelocity = FVector::ZeroVector;
        FVector Mark = FVector::ZeroVector;
        TArray<FSoccerBallTrajectorySample> Baseline;
        bool bShadowValid = false, bSameFrameLogged = false;
        float ShadowRadius = 0.f, ShadowObservedTransition = -1.f;
        FVector ShadowDirection = FVector::ZeroVector;
        SoccerRollingPrediction343105382::FModel ShadowModel;
        SoccerRollingPrediction343105382::FState ShadowState;
        // Game-clock estimates for the launch frame are diagnostic only.
        bool bOriginValid343105383=false;
        float LaunchFrameDelta343105383=0.f;
        SoccerRollingPrediction343105382::FModel OriginModel343105383;
        SoccerRollingPrediction343105382::FState OriginState343105383;
    };
    FRollingCalibration343105381 RollingCalibration343105381;
    void SampleRollingCalibration343105381(const TCHAR* Phase);
    // Last actual DribbleTouch, retained even before the trace is armed.
    float LastDribbleTime34221 = -1000.f, LastDribbleInput34221 = 0.f;
    float LastDribbleScale34221 = 0.f, LastDribbleActual34221 = 0.f;
    int32 LastDribbleRevision34221 = 0;
    void SampleTurnBallTrace34221(const TCHAR* Phase, bool bRefresh);
    void TraceTurnBallEvent34221(const TCHAR* Kind, const AActor* Other,
        const FVector& Before, const FVector& After);

    // Human foot-kick observer (including immediate/locomotion kicks).
    UPROPERTY(EditAnywhere, Category = "Ball|Debug|HumanKick34222")
        bool bLogHumanKickDiag34222 = true;
    struct FHumanKickSample34222
    {
        TWeakObjectPtr<AThirdPersonCppCharacter> Kicker;
        FVector BallStart = FVector::ZeroVector, PlayerStart = FVector::ZeroVector;
        float Start = 0.f;
        uint32 Id = 0, Next = 0, Self = 0, Other = 0;
        int32 Revision = 0;
    };
    uint32 HumanKickSerial34222 = 0;
    TArray<FHumanKickSample34222> HumanKickSamples34222;
    void UpdateHumanKickSamples34222(bool bClosing = false);

    // Observer only: one independent window per launched bot kick.
    UPROPERTY(EditAnywhere, Category = "Ball|Debug|KickDiag1")
        bool bLogKickDiag1 = true;

    // KickDiag2.1: diagnostic snapshots only; never used by gameplay.
    UPROPERTY(EditAnywhere, Category = "Ball|Debug|KickDiag2.1")
        bool bLogKickDiag21 = true;

    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact|KickDiag2.3")
        bool bUseKickDiag23PredictiveGuard = true;
    UPROPERTY(EditAnywhere, Category = "Ball|Debug|KickDiag2.3")
        bool bLogKickDiag23 = true;

    struct FOwnBodyPreview23
    {
        bool bValid = false, bStaticBlocked = false, bRelativeBlocked = false;
        bool bStartsInside = false;
        float StartGap = 0.f, RelativeHitMs = -1.f, RelativeApproach = 0.f;
        float MinRelativeGap = 0.f;
    };
    FOwnBodyPreview23 EvaluateOwnBodyPath23(const ASoccerCharacterBase* Kicker,
        const FVector& LaunchVelocity, const FVector& PlayerVelocity,
        bool bShortGround, const FVector* StartInLiveCapsuleFrameUC433 = nullptr) const;

    struct FKickSampleDiag1
    {
        uint32 Id = 0;
        TWeakObjectPtr<ASoccerAICharacter> Kicker;
        float StartTime = 0.f;
        FVector BallStart = FVector::ZeroVector;
        FVector PlayerStart = FVector::ZeroVector;
        uint32 NextLaunch = 0, PhysicalOther = 0, PhysicalSelf = 0;
        uint32 RuleOther = 0, RuleSelf = 0;
        uint32 EngineSelf = 0, SweepSelf = 0, SweepRejected = 0;
        uint32 RivalPhysical = 0, RivalRule = 0;
        TWeakObjectPtr<ASoccerCharacterBase> LastOther;
        uint32 Hold = 0, Reset = 0, Redirect = 0, Obstacle = 0;

        // Independent history, including when the KickDiag2 guard is inactive.
        bool bDiag21History = false;
        FVector Diag21LaunchCapsule = FVector::ZeroVector;
        FVector Diag21LaunchBallVelocity = FVector::ZeroVector;
        FVector Diag21LaunchPlayerVelocity = FVector::ZeroVector;
        FVector Diag21PreviousCapsule = FVector::ZeroVector;
        FVector Diag21CurrentCapsule = FVector::ZeroVector;
        FVector Diag21PreviousBall = FVector::ZeroVector;
        FVector Diag21CurrentBall = FVector::ZeroVector;
        float Diag21PreviousTime = 0.f, Diag21CurrentTime = 0.f;
        uint64 Diag24LaunchFrame = 0, Diag24PreviousFrame = 0, Diag24CurrentFrame = 0;
        bool bDiag24FirstSampleLogged = false;
    };
    TArray<FKickSampleDiag1> KickSamplesDiag1;
    uint32 KickSerialDiag1 = 0;
    void UpdateKickSamplesDiag1(bool bClosing = false);
    void UpdateKickDiag21History(const FVector& BallLocation);
    void LogKickDiag21SelfSweep(ASoccerCharacterBase* Character,
        const FVector& SweepStart, const FVector& SweepEnd,
        const FVector& UsedCapsuleDelta, bool bRelativeSweep,
        float SweepRadius, float HitAlpha, float DeltaTime,
        const FVector& Normal, const FVector& ContactLocation,
        const FVector& IncomingVelocity, const FVector& PlayerVelocity,
        const FVector& OutgoingVelocity) const;

    // Recent explicit bot foot-kick owner; KickDiag2.4 optionally covers all foot intents.
    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact|KickDiag2")
        bool bUseKickDiag2RelativeSweep = true;
    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact|KickDiag2", meta = (ClampMin = "0.0", ClampMax = "1.0"))
        float KickDiag2RelativeSweepSeconds = 0.30f;

    TWeakObjectPtr<ASoccerAICharacter> KickDiag2Kicker;
    FVector KickDiag2PreviousCapsuleLocation = FVector::ZeroVector;
    float KickDiag2StartTime = 0.0f;

    uint32 TargetKickLaunchSerial = 0;

    UPROPERTY(VisibleAnywhere, Category = "Ball")
        UStaticMeshComponent* BallMesh;

    // Ball contact audio. Assign imported mono WAVs on the ball Blueprint.
    // Volume is calculated from the ball to the local human player's pawn;
    // a built-in spatialization setting provides directional placement.
    UPROPERTY(EditAnywhere, Category = "Ball|Audio")
        bool bEnableKickAudio = true;

    UPROPERTY(EditAnywhere, Category = "Ball|Audio")
        USoundBase* ShortKickSound = nullptr;

    UPROPERTY(EditAnywhere, Category = "Ball|Audio")
        USoundBase* StrongKickSound = nullptr;

    UPROPERTY(EditAnywhere, Category = "Ball|Audio", meta = (ClampMin = "0.0", ClampMax = "2.0"))
        float KickAudioVolume = 0.85f;

    UPROPERTY(EditAnywhere, Category = "Ball|Audio", meta = (ClampMin = "0.0"))
        float KickAudioNearDistanceCm = 300.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Audio", meta = (ClampMin = "1.0"))
        float KickAudioMaxDistanceCm = 9000.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Audio", meta = (ClampMin = "0.0"))
        float KickAudioStrongSpeedCmPerSec = 2200.0f;

    // Guard against duplicate launch calls in the same simulation instant.
    UPROPERTY(EditAnywhere, Category = "Ball|Audio", meta = (ClampMin = "0.0", ClampMax = "0.5"))
        float KickAudioCooldownSeconds = 0.07f;

    UPROPERTY(Transient)
        USoundAttenuation* KickAudioSpatialization = nullptr;

    float LastKickAudioWorldTime = -1000.0f;
    void PlayKickAudio(float LaunchSpeedCmPerSec);

    UPROPERTY(EditAnywhere, Category = "Ball|Debug")
        bool bDebugBallHitEvents = false;

    UPROPERTY(EditAnywhere, Category = "Ball|Kick")
        float GroundPassDistanceThreshold = 300.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Kick")
        float GroundPassSpeed = 1100.0f;

    UFUNCTION()
        void OnBallHit(
            UPrimitiveComponent* HitComponent,
            AActor* OtherActor,
            UPrimitiveComponent* OtherComp,
            FVector NormalImpulse,
            const FHitResult& Hit
        );

    // ============================================================
    // CONTINUOUS PASSIVE CHARACTER BODY CONTACT
    // ============================================================

    /*
     * The ball intentionally ignores Pawn/PhysicsBody collision so authored
     * kicks, controls, tackles and saves remain gameplay-owned. This sweep is
     * the passive-body fallback for a genuinely free ball: it checks the whole
     * travelled segment, so a powerful shot cannot skip a wall player between
     * two frames.
     */
    void UpdatePassiveCharacterBodyContact(float DeltaTime);

    void ResetPassiveCharacterBodyContactTracking(
        bool bSeedFromCurrentLocation
    );

    ASoccerMatchManager* ResolveMatchManager();

    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact")
        bool bEnablePassiveCharacterBodyContact = true;

    /* Low-speed dribbling/control stays under the existing authored systems. */
    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact", meta = (ClampMin = "0.0"))
        float PassiveCharacterBodyMinimumBallSpeed = 900.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact", meta = (ClampMin = "0.0"))
        float PassiveCharacterBodyMinimumApproachSpeed = 80.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact", meta = (ClampMin = "0.50", ClampMax = "1.25"))
        float PassiveCharacterBodyBallRadiusScale = 0.92f;

    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact", meta = (ClampMin = "0.0", ClampMax = "1.0"))
        float PassiveCharacterBodyNormalVelocityRetention = 0.28f;

    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact", meta = (ClampMin = "0.0", ClampMax = "1.0"))
        float PassiveCharacterBodyTangentialVelocityRetention = 0.78f;

    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact", meta = (ClampMin = "0.0", ClampMax = "1.0"))
        float PassiveCharacterBodyPlayerVelocityTransfer = 0.30f;

    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact", meta = (ClampMin = "0.0", ClampMax = "1.0"))
        float PassiveCharacterBodyAngularVelocityRetention = 0.60f;

    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact", meta = (ClampMin = "0.0"))
        float PassiveCharacterBodyMinimumOutgoingNormalSpeed = 80.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact", meta = (ClampMin = "1.0"))
        float PassiveCharacterBodyMaximumOutgoingSpeedMultiplier = 1.05f;

    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact", meta = (ClampMin = "0.0", ClampMax = "10.0"))
        float PassiveCharacterBodyContactSkin = 1.5f;

    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact", meta = (ClampMin = "0.0", ClampMax = "0.5"))
        float PassiveCharacterBodySamePlayerCooldown = 0.10f;

    /* Rejects discontinuous placement/reset movement without limiting shots. */
    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact", meta = (ClampMin = "1.0"))
        float PassiveCharacterBodySweepTravelMultiplier = 2.75f;

    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact", meta = (ClampMin = "0.0"))
        float PassiveCharacterBodyTeleportSlack = 75.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Character Body Contact|Debug")
        bool bDebugPassiveCharacterBodyContact = false;

    UPROPERTY(Transient)
        ASoccerMatchManager* CachedMatchManager = nullptr;

    UPROPERTY(Transient)
        ASoccerCharacterBase* LastPassiveCharacterBodyContact = nullptr;

    FVector PreviousPassiveCharacterBodyBallLocation = FVector::ZeroVector;
    bool bHasPreviousPassiveCharacterBodyBallLocation = false;
    float LastPassiveCharacterBodyContactWorldTime = -1000.0f;

    // ============================================================
// GLOBAL BALL LAUNCH TUNING
// ============================================================

/*
 * Multiplicador central de las velocidades horizontales
 * generadas por patadas, pases, autopases y conducción.
 *
 * 1.00 = velocidades originales configuradas.
 * 0.50 = aproximadamente la mitad.
 *
 * No modifica la componente vertical configurada
 * directamente en Kick() o DribbleTouch().
 */
    UPROPERTY(
        EditAnywhere,
        Category = "Ball|Tuning",
        meta = (
            ClampMin = "0.10",
            ClampMax = "2.00",
            UIMin = "0.10",
            UIMax = "2.00"
            )
    )
        float HorizontalLaunchSpeedScale =
        0.50f;

    float SessionDribbleHorizontalScale = -1.f; // negative: use normal ball scale
    float GetScaledHorizontalLaunchSpeed(
        float UnscaledHorizontalSpeed,
        float MinimumSpeed = 0.0f,
        float ScaleOverride = -1.f
    ) const;

    /*
     * Calcula la velocidad inicial necesaria para alcanzar un destino en un
     * tiempo conocido bajo gravedad y damping lineal. Usa el mismo modelo
     * exponencial que BuildPredictedTrajectory(), de modo que un pase aéreo
     * conserve su punto/altura de llegada aunque AirLinearDamping sea mayor
     * que cero.
     */
    bool CalculateTargetKickLaunch(const FVector& TargetLocation, float HorizontalSpeed,
        float MinTravelTime, float MaxTravelTime, bool bAirTarget, FVector& OutLaunchVelocity,
        float& OutTravelTime, float& OutBaseHorizontalSpeed, bool& bOutShortGround,
        const FVector* PredictedStartUC433 = nullptr) const;
    bool CaptureTwoPhaseModel343105383(const FVector& Direction, bool bResetSpin,
        SoccerRollingPrediction343105382::FModel& Model, double& Spin) const;
    bool BuildTwoPhaseGroundPath343105383(const FVector& Direction, float Speed, bool bResetSpin,
        float Horizon, float Step, TArray<FSoccerBallTrajectorySample>& OutSamples) const;
    bool BuildPredictedTrajectoryInternal(float MaxPredictionTime, float SampleInterval,
        TArray<FSoccerBallTrajectorySample>& OutSamples, const FVector* HypotheticalLaunchVelocity,
        bool bUseLiveCache = true) const;

    bool CalculateDampingAwareLaunchVelocity(
        const FVector& StartLocation,
        const FVector& TargetLocation,
        float TravelTime,
        float LinearDamping,
        FVector& OutLaunchVelocity
    ) const;

    UPROPERTY(EditAnywhere, Category = "Ball|Grass Feel")
        float GroundLinearDamping = 1.8f;

    UPROPERTY(EditAnywhere, Category = "Ball|Grass Feel")
        float GroundAngularDamping = 3.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Air Feel")
        float AirLinearDamping = 0.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Air Feel")
        float AirAngularDamping = 0.05f;

    UPROPERTY(EditAnywhere, Category = "Ball|Ground Check")
        float GroundCheckDistance = 25.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Grass Feel")
        float StopRollingSpeedThreshold = 20.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Grass Feel")
        float StopSpinningSpeedThreshold = 35.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Pre Launch Separation")
        float PreLaunchSeparationAtSlowSpeed = 50.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Pre Launch Separation")
        float PreLaunchSeparationAtFastSpeed = 15.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Pre Launch Separation")
        float PreLaunchSeparationSlowSpeed = 500.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Pre Launch Separation")
        float PreLaunchSeparationFastSpeed = 2500.0f;

    // Legacy positional correction. Disabled because it visibly moves the
    // ball 15-50 cm before velocity is applied.
    UPROPERTY(EditAnywhere, Category = "Ball|Pre Launch Separation")
        bool bEnablePreLaunchSeparation = false;

    float GetPreLaunchSeparationDistance(float LaunchSpeed) const;

    void ApplyPreLaunchSeparation(
        const FVector& Direction,
        float LaunchSpeed,
        float MaxSeparationDistance = -1.0f
    );

    UPROPERTY(EditAnywhere, Category = "Ball|Goal Net")
        bool bUseGoalNetSoftCollision = true;

    UPROPERTY(EditAnywhere, Category = "Ball|Goal Net")
        float GoalNetForwardVelocityRetention = 0.08f;

    UPROPERTY(EditAnywhere, Category = "Ball|Goal Net")
        float GoalNetSideVelocityRetention = 0.35f;

    UPROPERTY(EditAnywhere, Category = "Ball|Goal Net")
        float GoalNetUpVelocityRetention = 0.25f;

    UPROPERTY(EditAnywhere, Category = "Ball|Goal Net")
        float GoalNetMaxSpeedAfterHit = 420.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Goal Net")
        float GoalNetAngularVelocityRetention = 0.20f;

    UPROPERTY(EditAnywhere, Category = "Ball|Goal Net")
        float GoalNetMinimumHitSpeed = 80.0f;

    bool IsGoalNetComponent(
        const UPrimitiveComponent* OtherComp
    ) const;

    void ApplyGoalNetSoftCollision(
        const FHitResult& Hit
    );

    // ============================================================
    // BALL TRAJECTORY PREDICTION - ETAPA 3
    // ============================================================

    UPROPERTY(
        EditAnywhere,
        Category = "Ball|Prediction",
        meta = (ClampMin = "0.002", UIMin = "0.002", UIMax = "0.050")
    )
    float PredictionSimulationStep = 0.008333333f;

    UPROPERTY(
        EditAnywhere,
        Category = "Ball|Prediction",
        meta = (ClampMin = "100.0", UIMin = "100.0", UIMax = "10000.0")
    )
    float PredictionGroundProbeDistance = 5000.0f;

    // Prediction only: steady ground support is not a succession of rebounds.
    UPROPERTY(EditAnywhere, Category = "Ball|Prediction|Bounce")
    bool bUsePredictionRollingContact34222 = true;

    /* Retencion vertical de un rebote contra suelo. */
    UPROPERTY(
        EditAnywhere,
        Category = "Ball|Prediction|Bounce",
        meta = (ClampMin = "0.0", ClampMax = "1.0")
    )
    float PredictionGroundBounceVelocityRetention = 0.42f;

    /* Retencion de la velocidad paralela al suelo al rebotar. */
    UPROPERTY(
        EditAnywhere,
        Category = "Ball|Prediction|Bounce",
        meta = (ClampMin = "0.0", ClampMax = "1.0")
    )
    float PredictionGroundTangentialVelocityRetention = 0.82f;

    UPROPERTY(
        EditAnywhere,
        Category = "Ball|Prediction|Bounce",
        meta = (ClampMin = "0.0", ClampMax = "1.0")
    )
    float PredictionObstacleBounceVelocityRetention = 0.58f;

    UPROPERTY(
        EditAnywhere,
        Category = "Ball|Prediction|Bounce",
        meta = (ClampMin = "0.0", ClampMax = "1.0")
    )
    float PredictionObstacleTangentialVelocityRetention = 0.78f;

    UPROPERTY(EditAnywhere, Category = "Ball|Prediction|Bounce", meta = (ClampMin = "0.0"))
    float PredictionMinimumVerticalBounceSpeed = 85.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Prediction|Bounce", meta = (ClampMin = "0", ClampMax = "12"))
    int32 PredictionMaximumBounceCount = 6;

    UPROPERTY(EditAnywhere, Category = "Ball|Prediction|Collision", meta = (ClampMin = "0.0", ClampMax = "10.0"))
    float PredictionCollisionSkin = 1.5f;

    UPROPERTY(EditAnywhere, Category = "Ball|Prediction|Collision", meta = (ClampMin = "1", ClampMax = "6"))
    int32 PredictionMaximumCollisionIterationsPerStep = 3;

    /* Evita invalidar el objetivo por contactos suaves mientras rueda. */
    UPROPERTY(EditAnywhere, Category = "Ball|Prediction|Collision", meta = (ClampMin = "0.0"))
    float TrajectoryRevisionMinimumHitNormalSpeed = 70.0f;

    UPROPERTY(EditAnywhere, Category = "Ball|Prediction|Collision", meta = (ClampMin = "0.0"))
    float TrajectoryRevisionMinimumHitImpulse = 20.0f;

    /* Compatibilidad: indica cuando una trayectoria puede tratarse como rasante. */
    UPROPERTY(EditAnywhere, Category = "Ball|Prediction", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "500.0"))
    float GroundTrajectoryMaxVerticalSpeed = 120.0f;

    bool bHasCachedPredictionGround = false;
    bool bCachedBallIsNearGround = false;
    float CachedPredictionGroundZ = 0.0f;
    bool bPredictionPossessed = false;

    /* Cambia ante patadas, toques, posesion, teletransporte o impactos. */
    uint32 TrajectoryRevision = 1;

    void MarkTrajectoryChanged();

    mutable uint64 CachedTrajectoryFrame = TNumericLimits<uint64>::Max();
    mutable uint32 CachedTrajectoryRevision = 0;
    mutable float CachedTrajectoryMaxTime = -1.0f;
    mutable float CachedTrajectorySampleInterval = -1.0f;
    mutable bool bCachedTrajectoryValid = false;
    mutable TArray<FSoccerBallTrajectorySample> CachedTrajectorySamples;
};
