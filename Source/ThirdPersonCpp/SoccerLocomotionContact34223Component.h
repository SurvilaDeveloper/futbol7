#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AnimNotifyState_SoccerLocomotionContact.h"
#include "SoccerLocomotionGeometry34224.h"
#include "SoccerLocomotionTiming342241.h"
#include "SoccerLocomotionMovePlanner3431.h"
#include "SoccerLocomotionContact34223Component.generated.h"

class ASoccerBall;
class ACharacter;
class USkeletalMeshComponent;
class UAnimSequenceBase;

// Per-character observer and bounded steering advice. No direct movement or impulses.
UCLASS(ClassGroup=(Soccer), meta=(BlueprintSpawnableComponent))
class THIRDPERSONCPP_API USoccerLocomotionContact34223Component : public UActorComponent
{
    GENERATED_BODY()
public:
    USoccerLocomotionContact34223Component();

    UPROPERTY(EditAnywhere, Category = "Soccer|Locomotion Contact 34223")
    bool bLogLocomotionContact34223 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Locomotion Contact 34223", meta=(ClampMin="50.0"))
    float LogBallDistance34223 = 400.f;

    // Shadow calibration only. Existing 34223 diagnostics remain independently useful.
    UPROPERTY(EditAnywhere, Category = "Soccer|Locomotion Geometry 34224")
    bool bLogLocomotionGeometry34224 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Locomotion Geometry 34224", meta=(ClampMin="0.1", ClampMax="1.0"))
    float ForecastInterval34224 = .20f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Locomotion Geometry 34224", meta=(ClampMin="0.25", ClampMax="2.0"))
    float AssumedPlayRate34224 = 1.f;

    // Diagnostic only. False selects the previous 34224 geometric phase estimator.
    UPROPERTY(EditAnywhere, Category = "Soccer|Locomotion Timing 342241")
    bool bUseLocomotionTiming342241 = true;

    // Read-only candidate search and observed-motion validation. No gameplay control.
    UPROPERTY(EditAnywhere, Category = "Soccer|Locomotion Move Planner 3431")
    bool bLogLocomotionMovePlanner3431 = true;

    // Gameplay rollout is deliberately limited to montage-free self passes.
    UPROPERTY(EditAnywhere, Category = "Soccer|Foot Contact 3434")
    bool bRequireDirectAutoPassGeometry3434 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Foot Contact 3434")
    bool bUseDirectAutoPassSteering3434 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Foot Contact 3434")
    bool bLogFootContact3434 = true;

    // 0 = current callback, 1 = previous completed post-physics sample,
    // -1 = no synchronized evidence. Neither value authorizes an impulse.
    int32 ReadSynchronizedPhase3434(int32 Side, int32 CallbackAge) const;

    UPROPERTY(EditAnywhere, Category = "Soccer|Foot Contact 3437")
    bool bUseDirectAutoPassSpeed3437 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Foot Contact 3438")
    bool bUseDynamicBlend3438 = true;
    // Called only when normal gameplay actually requests pending auto-pass pursuit.
    bool RequestDirectAutoPassSteering3435(ASoccerBall* Ball, const FVector& Target,
        const FVector& Fallback, FVector& OutDirection, uint32& OutId, float& OutInputScale3437);
    void ReportDirectAutoPassContact3435(const ASoccerBall* Ball, const FVector& Target);

    void SetObservedBall34223(ASoccerBall* InBall);
    void ObserveWindow34223(USkeletalMeshComponent* InMesh, UAnimSequenceBase* Animation,
        UAnimNotifyState_SoccerLocomotionContact* Notify, ESoccerLocomotionContactFoot Foot, bool bBegin);
    void CloseWindow34223(USkeletalMeshComponent* InMesh, UAnimSequenceBase* Animation,
        UAnimNotifyState_SoccerLocomotionContact* Notify);

    // Ages of callback evidence in frames: -1 means no recent active window.
    // Age 1 is deliberately exposed as uncertain, not treated as contact authorization.
    void ReadWindowEvidence34223(int32& OutLeftAge, int32& OutRightAge) const;

    // Live 3D ball-center to foot/toe segment distances. -1 means unavailable.
    // Geometry does not depend on the observer's logging switch.
    void ReadLiveFootDistances3433(const ASoccerBall* Ball, float& OutLeft, float& OutRight) const;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;

private:
    struct FWindow34223
    {
        TWeakObjectPtr<UAnimSequenceBase> Animation;
        TWeakObjectPtr<UAnimNotifyState_SoccerLocomotionContact> Notify;
        ESoccerLocomotionContactFoot Foot = ESoccerLocomotionContactFoot::Left;
        uint64 LastFrame = 0;
        float FirstTime = 0.f;
        uint32 Id = 0;
        bool bReported = false;
        bool bSawBegin = false;
        int32 SampleCount = 0;
    };
    struct FFootSample34223
    {
        FVector MidWorld = FVector::ZeroVector;
        FVector MidLocal = FVector::ZeroVector;
        float Time = 0.f;
        bool bValid = false;
    };
    struct FSweepHistory34224
    {
        FVector Foot = FVector::ZeroVector, Toe = FVector::ZeroVector, Ball = FVector::ZeroVector;
        uint64 Frame = 0;
        float Time = 0.f;
        int32 Revision = 0;
        uint32 Window = 0;
        bool bValid = false;
    };
    struct FForecast34224
    {
        uint32 Id = 0;
        TWeakObjectPtr<UAnimSequenceBase> Source;
        TArray<FSoccerBallTrajectorySample> BallSamples;
        FTransform MeshWorld = FTransform::Identity;
        FVector ActorPosition = FVector::ZeroVector, Velocity = FVector::ZeroVector;
        float Time = 0.f, Phase = 0.f, Rate = 1.f;
        int32 Revision = 0;
        bool bValid = false;
    };
    struct FTimingForecast342241
    {
        uint32 Id = 0;
        SoccerLocomotionTiming342241::FClock Clock;
        TArray<FSoccerBallTrajectorySample> BallSamples;
        FTransform MeshWorld = FTransform::Identity;
        FVector ActorPosition = FVector::ZeroVector, Velocity = FVector::ZeroVector;
        int32 Revision = 0;
        uint8 Pending = 7; // 50, 100, 200 ms
        int32 PoseReason = 0;
        bool bBallChanged = false;
        bool bMotion3431 = false;
        uint8 MotionChanges3431 = 0;
        SoccerLocomotionMovePlanner3431::FInput Motion3431;
    };
    SoccerLocomotionTiming342241::FClock PreviousClock342241;
    TArray<FTimingForecast342241> TimingForecasts342241;
    float LastTimingLog342241 = -10.f, LastTimingForecast342241 = -10.f;
    uint32 TimingSerial342241 = 0;
    void ResetTiming342241(const TCHAR* Reason);
    void ObserveTiming342241(ACharacter* Character342241, ASoccerBall* Ball342241,
        USkeletalMeshComponent* InMesh, float Now, float FloorZ, bool bMontage);
    bool ResolveTimingClips342241(const SoccerLocomotionTiming342241::FClock& Clock,
        TArray<SoccerLocomotionTiming342241::FWeightedClip>& Out) const;
    // Calibrated speed anchors (no borrowed clip pointers survive a tick).
    struct FObservedBlend3438
    {
        float Speed=0.f;
        SoccerLocomotionTiming342241::FClock Clock;
    };
    TArray<FObservedBlend3438> BlendAnchors3438;
    float PreviousBlendSpeed3438=-1.f;
    bool MakeBlendAnchor3438(const SoccerLocomotionTiming342241::FClock& Clock,float Speed,
        SoccerLocomotionMovePlanner3431::FBlendAnchor3438& Out,float& Cycle) const;
    bool BuildBlendProfile3438(const SoccerLocomotionTiming342241::FClock& Clock,float Speed,float Delay,
        SoccerLocomotionMovePlanner3431::FBlendProfile3438& Out) const;
    FSweepHistory34224 SweepHistory34224[2];
    // Independent continuous history, including frames outside Notify windows.
    FSweepHistory34224 ContinuousHistory3434[2];
    uint64 LastPostFrame3434 = 0;
    bool PostPhase3434[2] = {false, false};
    struct FSteering3434
    {
        TWeakObjectPtr<ASoccerBall> Ball;
        FVector Direction = FVector::ZeroVector;
        FVector Origin = FVector::ZeroVector;
        FVector Velocity = FVector::ZeroVector;
        FVector BallPosition = FVector::ZeroVector;
        FVector BallVelocity = FVector::ZeroVector;
        float Time = -1.f, ContactTime = -1.f, Yaw = 0.f, MaxSpeed = 0.f, Distance = -1.f;
        float InputScale3437 = 1.f;
        int32 Revision = 0, Side = INDEX_NONE;
        uint32 Id = 0;
        bool bValid = false;
        // Immutable generation snapshot used for actual-time trajectory comparison.
        SoccerLocomotionMovePlanner3431::FInput Motion3436;
        SoccerLocomotionTiming342241::FClock Clock3436;
        FTransform MeshWorld3436 = FTransform::Identity;
        TArray<FSoccerBallTrajectorySample> BallSamples3436;
        TArray<SoccerLocomotionMovePlanner3431::FBlendFrame3438> Blend3438;
        float Delay3438=0.f;
    };
    FSteering3434 Steering3434;
    // A request expires when gameplay stops asking for this pursuit. No component
    // dependency on the private state or header of ThirdPersonCppCharacter.
    TWeakObjectPtr<ASoccerBall> IntentBall3435;
    FVector IntentTarget3435 = FVector::ZeroVector, IntentDirection3435 = FVector::ZeroVector;
    uint64 IntentFrame3435 = 0;
    float LastRejectTime3435 = -10.f;
    const TCHAR* LastRejectReason3435 = nullptr;
    uint32 LastRejectId3435 = 0;
    float NextReducedTime3437 = -1.f;
    struct FApplied3435
    {
        TWeakObjectPtr<ASoccerBall> Ball;
        FVector Target = FVector::ZeroVector;
        uint32 Id = 0;
        int32 Revision = 0, Frames = 0, Side = INDEX_NONE;
        uint64 LastFrame = 0;
        float Deadline = 0.f, Start = 0.f, Predicted = -1.f, Closest = -1.f;
        bool bActive = false;
        // An accepted plan owns its snapshot. Proposal expiry/reset cannot silently
        // suspend it while leaving a later kick attributed to that intervention.
        FSteering3434 Plan3436;
        float LastSample3436 = -1.f;
    };
    FApplied3435 Applied3435;
    bool RejectSteering3435(const TCHAR* Reason, uint32 Id, float Age=-1.f, float Remaining=-1.f);
    void FinishSteering3435(const TCHAR* Reason, float Distance=-1.f);
    void ObserveAppliedSteering3435(const ASoccerBall* Ball, float Now);
    bool SampleActiveSteering3436(const ASoccerBall* Ball, float Now, bool bPreKick, float& OutDistance);
    const TCHAR* ActiveContextFailure3436(const ASoccerBall* Ball) const;
    bool HasDirectIntent3435(const ASoccerBall* Ball) const;
    FForecast34224 Forecast34224;
    TArray<SoccerLocomotionGeometry34224::FClip> Clips34224;
    TWeakObjectPtr<UAnimSequenceBase> RecentSource34224;
    float RecentSourceTime34224 = -10.f, LastForecastTime34224 = -10.f;
    uint32 ForecastSerial34224 = 0;
    void ResetPrediction34224();
    void ObservePrediction34224(ACharacter* Character34224, ASoccerBall* Ball34224,
        USkeletalMeshComponent* InMesh, float Now, float FloorZ, bool bMontage);
    TWeakObjectPtr<USkeletalMeshComponent> ObservedMesh34223;
    TWeakObjectPtr<ASoccerBall> ObservedBall34223;
    TArray<FWindow34223> Windows34223;
    FFootSample34223 PreviousFeet34223[2];
    uint32 Serial34223 = 0;
    bool IsNearObservedBall34223() const;
    void ReportOpen34223(FWindow34223& Window);
    void CloseAt34223(int32 Index, const TCHAR* Reason);
    void Clear34223(const TCHAR* Reason);
};
