#include "SoccerLocomotionContact34223Component.h"
#include "SoccerBall.h"
#include "SoccerTurnPlanner3422.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimationAsset.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "CoreGlobals.h"

namespace
{
    int32 FootIndex34223(ESoccerLocomotionContactFoot Foot)
    {
        return Foot == ESoccerLocomotionContactFoot::Right ? 1 : 0;
    }
    const TCHAR* Side34223(int32 Index) { return Index == 0 ? TEXT("L") : TEXT("R"); }
    bool IsFresh34223(uint64 Now, uint64 Seen) { return Now >= Seen && Now - Seen <= 1; }
    bool ReadFoot34223(USkeletalMeshComponent* InMesh, int32 Index, FVector& OutFoot, FVector& OutToe)
    {
        FName Foot(Index == 0 ? TEXT("LeftFoot") : TEXT("RightFoot"));
        FName Toe(Index == 0 ? TEXT("LeftToeBase") : TEXT("RightToeBase"));
        if (InMesh->GetBoneIndex(Foot) == INDEX_NONE) Foot = FName(Index == 0 ? TEXT("foot_l") : TEXT("foot_r"));
        if (InMesh->GetBoneIndex(Toe) == INDEX_NONE) Toe = FName(Index == 0 ? TEXT("ball_l") : TEXT("ball_r"));
        if (InMesh->GetBoneIndex(Foot) == INDEX_NONE || InMesh->GetBoneIndex(Toe) == INDEX_NONE) return false;
        OutFoot = InMesh->GetBoneLocation(Foot);
        OutToe = InMesh->GetBoneLocation(Toe);
        return !OutFoot.ContainsNaN() && !OutToe.ContainsNaN();
    }
    float SegmentDistance34223(const FVector& Ball, const FVector& Foot, const FVector& Toe)
    {
        const FVector Axis = Toe - Foot;
        const float Denominator = Axis.SizeSquared();
        const float Alpha = Denominator > SMALL_NUMBER
            ? FMath::Clamp(FVector::DotProduct(Ball - Foot, Axis) / Denominator, 0.f, 1.f) : 0.f;
        return FVector::Dist(Ball, Foot + Axis * Alpha);
    }
}

USoccerLocomotionContact34223Component::USoccerLocomotionContact34223Component()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void USoccerLocomotionContact34223Component::BeginPlay()
{
    Super::BeginPlay();
    if (ACharacter* Character34223 = Cast<ACharacter>(GetOwner()))
    {
        ObservedMesh34223 = Character34223->GetMesh();
        if (ObservedMesh34223.IsValid()) AddTickPrerequisiteComponent(ObservedMesh34223.Get());
        if (bLogLocomotionContact34223)
            UE_LOG(LogTemp, Display, TEXT("[LocoContact34223] READY actor=%s mesh=%d"), *GetNameSafe(Character34223), ObservedMesh34223.IsValid() ? 1 : 0);
    }
}

void USoccerLocomotionContact34223Component::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Clear34223(TEXT("ENDPLAY"));
    if (ObservedMesh34223.IsValid()) RemoveTickPrerequisiteComponent(ObservedMesh34223.Get());
    Super::EndPlay(EndPlayReason);
}

void USoccerLocomotionContact34223Component::SetObservedBall34223(ASoccerBall* InBall)
{
    if (ObservedBall34223.Get() != InBall)
    {
        ResetPrediction34224();
        PreviousFeet34223[0].bValid = PreviousFeet34223[1].bValid = false;
    }
    ObservedBall34223 = InBall;
}

void USoccerLocomotionContact34223Component::ObserveWindow34223(USkeletalMeshComponent* InMesh,
    UAnimSequenceBase* Animation, UAnimNotifyState_SoccerLocomotionContact* Notify,
    ESoccerLocomotionContactFoot Foot, bool bBegin)
{
    if (!bLogLocomotionContact34223 || InMesh != ObservedMesh34223.Get() || !IsValid(Animation) || !IsValid(Notify)) return;
    for (int32 I = Windows34223.Num() - 1; I >= 0; --I)
    {
        auto& W = Windows34223[I];
        if (W.Notify.Get() != Notify || W.Animation.Get() != Animation) continue;
        if (!IsFresh34223(GFrameCounter, W.LastFrame) || W.Foot != Foot)
        {
            CloseAt34223(I, TEXT("STALE"));
            break;
        }
        W.LastFrame = GFrameCounter;
        W.bSawBegin |= bBegin;
        if (IsNearObservedBall34223()) ReportOpen34223(W);
        return; // same source: no duplicate window or per-frame sample
    }
    FWindow34223 W;
    W.Animation = Animation;
    W.Notify = Notify;
    W.Foot = Foot;
    W.Id = ++Serial34223;
    W.LastFrame = GFrameCounter;
    W.FirstTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
    W.bSawBegin = bBegin; // tick can recover a missing Begin (e.g. relevance change)
    if (IsNearObservedBall34223()) ReportOpen34223(W);
    Windows34223.Add(W);
}

void USoccerLocomotionContact34223Component::CloseWindow34223(USkeletalMeshComponent* InMesh,
    UAnimSequenceBase* Animation, UAnimNotifyState_SoccerLocomotionContact* Notify)
{
    if (InMesh != ObservedMesh34223.Get()) return;
    for (int32 I = Windows34223.Num() - 1; I >= 0; --I)
        if (Windows34223[I].Notify.Get() == Notify && Windows34223[I].Animation.Get() == Animation)
            CloseAt34223(I, TEXT("END"));
}

bool USoccerLocomotionContact34223Component::IsNearObservedBall34223() const
{
    const AActor* Character34223 = GetOwner();
    const ASoccerBall* Ball34223 = ObservedBall34223.Get();
    return IsValid(Character34223) && IsValid(Ball34223) &&
        FVector::DistSquared2D(Character34223->GetActorLocation(), Ball34223->GetActorLocation()) <= FMath::Square(FMath::Max(50.f, LogBallDistance34223));
}

void USoccerLocomotionContact34223Component::ReportOpen34223(FWindow34223& W)
{
    if (W.bReported) return;
    W.bReported = true;
    UE_LOG(LogTemp, Display, TEXT("[LocoContact34223] OPEN w=%u side=%s begin=%d"), W.Id, Side34223(FootIndex34223(W.Foot)), W.bSawBegin ? 1 : 0);
    UE_LOG(LogTemp, Display, TEXT("[LocoContact34223] ASSET w=%u %s"), W.Id, *GetNameSafe(W.Animation.Get()));
}

void USoccerLocomotionContact34223Component::CloseAt34223(int32 Index, const TCHAR* Reason)
{
    const auto& W = Windows34223[Index];
    if (W.bReported)
        UE_LOG(LogTemp, Display, TEXT("[LocoContact34223] CLOSE w=%u side=%s why=%s n=%d ms=%.1f"),
            W.Id, Side34223(FootIndex34223(W.Foot)), Reason, W.SampleCount,
            GetWorld() ? 1000.f * FMath::Max(0.f, GetWorld()->GetTimeSeconds() - W.FirstTime) : -1.f);
    Windows34223.RemoveAtSwap(Index, 1, false);
}

void USoccerLocomotionContact34223Component::Clear34223(const TCHAR* Reason)
{
    for (int32 I = Windows34223.Num() - 1; I >= 0; --I) CloseAt34223(I, Reason);
    PreviousFeet34223[0] = FFootSample34223();
    PreviousFeet34223[1] = FFootSample34223();
    ResetPrediction34224();
}

void USoccerLocomotionContact34223Component::ReadWindowEvidence34223(int32& OutLeftAge, int32& OutRightAge) const
{
    OutLeftAge = OutRightAge = -1;
    if (!bLogLocomotionContact34223 || !ObservedMesh34223.IsValid()) return;
    for (const auto& W : Windows34223)
    {
        if (!W.Notify.IsValid() || !W.Animation.IsValid() || !IsFresh34223(GFrameCounter, W.LastFrame)) continue;
        int32& Age = FootIndex34223(W.Foot) == 0 ? OutLeftAge : OutRightAge;
        const int32 ThisAge = static_cast<int32>(GFrameCounter - W.LastFrame);
        if (Age < 0 || ThisAge < Age) Age = ThisAge;
    }
}

int32 USoccerLocomotionContact34223Component::ReadSynchronizedPhase3434(int32 Side, int32 CallbackAge) const
{
    if (Side < 0 || Side > 1) return -1;
    if (CallbackAge == 0) return 0;
    if (CallbackAge == 1 && LastPostFrame3434 + 1 == GFrameCounter && PostPhase3434[Side]) return 1;
    return -1;
}

bool USoccerLocomotionContact34223Component::HasDirectIntent3435(const ASoccerBall* Ball) const
{
    return bUseDirectAutoPassSteering3434 && bRequireDirectAutoPassGeometry3434 &&
        IsValid(Ball) && IntentBall3435.Get()==Ball && IntentFrame3435==GFrameCounter &&
        !IntentDirection3435.IsNearlyZero();
}

bool USoccerLocomotionContact34223Component::RejectSteering3435(const TCHAR* Reason, uint32 Id, float Age, float Remaining)
{
    if (bLogFootContact3434 && GetWorld())
    {
        const float Now=GetWorld()->GetTimeSeconds();
        if (LastRejectReason3435!=Reason || LastRejectId3435!=Id || Now-LastRejectTime3435>=.20f)
        {
            UE_LOG(LogTemp, Display, TEXT("[HumanFoot3435] REJECT id=%u why=%s age=%.0f left=%.0f"),Id,Reason,Age*1000.f,Remaining*1000.f);
            LastRejectTime3435=Now; LastRejectReason3435=Reason; LastRejectId3435=Id;
        }
    }
    return false;
}

void USoccerLocomotionContact34223Component::FinishSteering3435(const TCHAR* Reason, float Distance)
{
    auto& A=Applied3435;
    if (!A.bActive) return;
    if (Distance>=0.f && (A.Closest<0.f || Distance<A.Closest)) A.Closest=Distance;
    const float Now=GetWorld()?GetWorld()->GetTimeSeconds():A.Start;
    if (bLogFootContact3434)
    {
        UE_LOG(LogTemp, Display, TEXT("[HumanFoot3435] RESULT id=%u why=%s n=%d side=%d pred=%.1f end=%.1f min=%.1f"),
            A.Id,Reason,A.Frames,A.Side,A.Predicted,Distance,A.Closest);
        UE_LOG(LogTemp, Display, TEXT("[HumanFoot3436] END id=%u why=%s n=%d ms=%.0f left=%.0f"),
            A.Id,Reason,A.Frames,(Now-A.Start)*1000.f,(A.Deadline-Now)*1000.f);
    }
    if (A.Plan3436.InputScale3437<.99f)
    {
        NextReducedTime3437=Now+.18f;
        if (bLogFootContact3434)
            UE_LOG(LogTemp,Display,TEXT("[HumanFoot3437] END id=%u why=%s frac=%.2f n=%d"),A.Id,Reason,A.Plan3436.InputScale3437,A.Frames);
    }
    if (A.Plan3436.Blend3438.Num()>0 && bLogFootContact3434)
        UE_LOG(LogTemp,Display,TEXT("[HumanFoot3438] END id=%u why=%s n=%d ms=%.0f"),A.Id,Reason,A.Frames,(Now-A.Start)*1000.f);
    A=FApplied3435();
    Steering3434.bValid=false;
}

const TCHAR* USoccerLocomotionContact34223Component::ActiveContextFailure3436(const ASoccerBall* Ball) const
{
    const auto& A=Applied3435;
    if (!bUseDirectAutoPassSteering3434 || !bRequireDirectAutoPassGeometry3434 ||
        !bLogLocomotionContact34223 || !bLogLocomotionGeometry34224 ||
        !bUseLocomotionTiming342241 || !bLogLocomotionMovePlanner3431) return TEXT("OBSERVER_OFF");
    if (!IsValid(Ball) || A.Ball.Get()!=Ball) return TEXT("BALL");
    if (Ball->GetTrajectoryRevision()!=A.Revision) return TEXT("REVISION");
    const auto* Player=Cast<ACharacter>(GetOwner());
    const auto* Move=Player?Player->GetCharacterMovement():nullptr;
    if (!Move || !Move->IsMovingOnGround()) return TEXT("GROUND");
    const auto* Anim=Player->GetMesh()?Player->GetMesh()->GetAnimInstance():nullptr;
    if (!Anim || Anim->IsAnyMontagePlaying()) return TEXT("MONTAGE");
    const auto& M=A.Plan3436.Motion3436;
    if (A.Plan3436.Blend3438.Num()>0 && !bUseDynamicBlend3438) return TEXT("BLEND_OFF");
    if (A.Plan3436.InputScale3437<.99f && (!bUseDirectAutoPassSpeed3437 ||
        FMath::Abs(Move->MinAnalogWalkSpeed-M.MinAnalogSpeed3437)>5.f)) return TEXT("SPEED_OFF");
    if (FMath::Abs(Move->GetMaxSpeed()-M.MaxSpeed)>5.f ||
        FMath::Abs(Move->GetMaxAcceleration()-M.MaxAcceleration)>5.f ||
        FMath::Abs(Move->GetMaxBrakingDeceleration()-M.Brake)>5.f ||
        FMath::Abs(FMath::Max(0.f,Move->GroundFriction)-M.Friction)>.05f ||
        FMath::Abs(FMath::Max(0.f,Move->bUseSeparateBrakingFriction?Move->BrakingFriction:Move->GroundFriction)*
            FMath::Max(0.f,Move->BrakingFrictionFactor)-M.BrakeFriction)>.05f ||
        Move->RotationRate.Yaw<0.f || FMath::Abs(Move->RotationRate.Yaw-M.TurnRate)>5.f ||
        Move->bOrientRotationToMovement!=M.bOrientToMovement) return TEXT("MOTION_CONFIG");
    return nullptr;
}

bool USoccerLocomotionContact34223Component::SampleActiveSteering3436(const ASoccerBall* Ball, float Now,
    bool bPreKick, float& OutDistance)
{
    using namespace SoccerLocomotionMovePlanner3431;
    using namespace SoccerLocomotionTiming342241;
    auto& A=Applied3435;
    OutDistance=-1.f;
    if (!A.bActive) return false;
    const auto& S=A.Plan3436;
    const auto* Player=Cast<ACharacter>(GetOwner());
    if (!Player || !IsValid(Ball) || A.Side<0 || A.Side>1) { FinishSteering3435(TEXT("SAMPLE_INVALID")); return false; }
    const float Dt=Now-S.Time;
    if (!FMath::IsFinite(Dt) || Dt<0.f || Dt>.42f) { FinishSteering3435(TEXT("TIME_GAP")); return false; }
    FCommand C; C.Mode=EMode::Steer; C.Direction=S.Direction;
    C.SpeedFraction=S.InputScale3437; C.bAnalog3437=S.InputScale3437<.99f;
    FBlendFrame3438 Dynamic;
    const bool bDynamic=S.Blend3438.Num()>0;
    if (bDynamic && !ReadBlendFrame3438(S.Blend3438,Dt,Dynamic))
    { FinishSteering3435(TEXT("BLEND_TIME")); return false; }
    const FState P=bDynamic?Dynamic.Motion:Simulate(S.Motion3436,C,Dt);
    FVector ExpectedBall;
    if (!SoccerTurnPlanner3422::SampleBall(S.BallSamples3436,Dt,ExpectedBall))
    { FinishSteering3435(TEXT("BALL_SAMPLE")); return false; }
    float L,R; ReadLiveFootDistances3433(Ball,L,R);
    OutDistance=A.Side==0?L:R;
    if (OutDistance<0.f) { FinishSteering3435(TEXT("NO_FEET")); return false; }
    if (A.Closest<0.f || OutDistance<A.Closest) A.Closest=OutDistance;
    const FVector Actual=Player->GetActorLocation();
    const float PosErr=FVector::Dist2D(P.Position,Actual);
    const float VelErr=FVector::Dist2D(P.Velocity,Player->GetVelocity());
    const float YawErr=FMath::Abs(YawDelta(P.Yaw,Player->GetActorRotation().Yaw));
    const float BallErr=FVector::Dist(ExpectedBall,Ball->GetActorLocation());
    // Compare both poses at the measured time, not just against the nominal hit.
    float ModelDistance=-1.f;
    TArray<FWeightedClip> W;
    SoccerLocomotionGeometry34224::FPose Pose; float LW,RW;
    if (bDynamic) Pose=Dynamic.Pose;
    if (bDynamic || (ResolveTimingClips342241(S.Clock3436,W) && BlendPose(W,Dt,Pose,LW,RW)))
    {
        const int32 J=2*A.Side;
        ModelDistance=SegmentDistance34223(ExpectedBall,
            MovePoint(S.Motion3436,P,S.MeshWorld3436.TransformPosition(Pose.Point[J])),
            MovePoint(S.Motion3436,P,S.MeshWorld3436.TransformPosition(Pose.Point[J+1])));
    }
    if (bLogFootContact3434 && C.bAnalog3437)
        UE_LOG(LogTemp,Display,TEXT("[HumanFoot3437] SPEED id=%u req=%.0f model=%.0f real=%.0f input=%.2f"),
            A.Id,FMath::Max(S.MaxSpeed*S.InputScale3437,S.Motion3436.MinAnalogSpeed3437),
            P.Velocity.Size2D(),Player->GetVelocity().Size2D(),Player->GetLastMovementInputVector().Size2D());
    if (bLogFootContact3434)
    {
        UE_LOG(LogTemp,Display,TEXT("[HumanFoot3436] TRACE id=%u ms=%.0f x=%.1f y=%.1f d=%.1f"),
            A.Id,Dt*1000.f,Actual.X-S.Origin.X,Actual.Y-S.Origin.Y,OutDistance);
        UE_LOG(LogTemp,Display,TEXT("[HumanFoot3436] TRACK id=%u pos=%.1f vel=%.1f yaw=%.1f ball=%.1f"),
            A.Id,PosErr,VelErr,YawErr,BallErr);
        UE_LOG(LogTemp,Display,TEXT("[HumanFoot3436] DIST id=%u model=%.1f real=%.1f pre=%d"),
            A.Id,ModelDistance,OutDistance,bPreKick?1:0);
    }
    // Do not continue an active plan when its predicted path is no longer credible.
    // A larger position budget than proposal admission accounts for one frame of
    // command latency; log the actual error rather than treating it as exact.
    const TCHAR* Failure=BallErr>30.f?TEXT("BALL_PATH"):
        PosErr>45.f?TEXT("POSITION") : VelErr>180.f?TEXT("VELOCITY"):
        YawErr>20.f?TEXT("YAW") : ModelDistance<0.f?TEXT("PROFILE"):nullptr;
    if (Failure && !bPreKick)
    { FinishSteering3435(Failure,OutDistance); return false; }
    if (Now>=A.Deadline && bLogFootContact3434)
    {
        UE_LOG(LogTemp,Display,TEXT("[HumanFoot3435] SAMPLE id=%u late=%.1f ms=%.1f"),A.Id,(Now-A.Deadline)*1000.f,Dt*1000.f);
        UE_LOG(LogTemp,Display,TEXT("[HumanFoot3436] SAMPLE id=%u late=%.1f model=%.1f real=%.1f pre=%d"),
            A.Id,(Now-A.Deadline)*1000.f,ModelDistance,OutDistance,bPreKick?1:0);
    }
    A.LastSample3436=Now;
    return true;
}

void USoccerLocomotionContact34223Component::ObserveAppliedSteering3435(const ASoccerBall* Ball, float Now)
{
    auto& A=Applied3435;
    if (!A.bActive) return;
    if (const TCHAR* Failure=ActiveContextFailure3436(Ball)) { FinishSteering3435(Failure); return; }
    if (!HasDirectIntent3435(Ball) || A.LastFrame!=GFrameCounter)
    { FinishSteering3435(TEXT("INTENT_END")); return; }
    if (A.LastSample3436>=0.f && (Now<A.LastSample3436 || Now-A.LastSample3436>.12f))
    { FinishSteering3435(TEXT("FRAME_GAP")); return; }
    float D;
    if (SampleActiveSteering3436(Ball,Now,false,D) && Now>=A.Deadline)
        FinishSteering3435(TEXT("TIME"),D);
}

void USoccerLocomotionContact34223Component::ReportDirectAutoPassContact3435(const ASoccerBall* Ball,const FVector& Target)
{
    auto& A=Applied3435;
    if (A.bActive)
    {
        if (!IsValid(Ball) || A.Ball.Get()!=Ball || FVector::DistSquared(A.Target,Target)>1.f ||
            Ball->GetTrajectoryRevision()!=A.Revision || !GetWorld()) FinishSteering3435(TEXT("KICK_MISMATCH"));
        else if (const TCHAR* Failure=ActiveContextFailure3436(Ball)) FinishSteering3435(Failure);
        else
        {
            const float Now=GetWorld()->GetTimeSeconds();
            float D;
            if (SampleActiveSteering3436(Ball,Now,true,D))
            {
                if (bLogFootContact3434)
                    UE_LOG(LogTemp,Display,TEXT("[HumanFoot3436] KICK id=%u early=%d same=%d d=%.1f"),A.Id,
                        Now<A.Deadline?1:0,D<=Ball->GetBallRadiusCm()+10.f?1:0,D);
                FinishSteering3435(TEXT("KICK"),D);
            }
        }
    }
    Steering3434.bValid=false;
    IntentFrame3435=0;
}

bool USoccerLocomotionContact34223Component::RequestDirectAutoPassSteering3435(
    ASoccerBall* Ball,const FVector& Target,const FVector& Fallback,FVector& OutDirection,uint32& OutId,float& OutInputScale3437)
{
    OutDirection=FVector::ZeroVector; OutId=0; OutInputScale3437=1.f;
    if (!bUseDirectAutoPassSteering3434 || !bRequireDirectAutoPassGeometry3434 || !IsValid(Ball) || !GetWorld())
    { FinishSteering3435(TEXT("REQUEST_OFF")); return false; }
    const FVector Direct=Fallback.GetSafeNormal2D();
    if (Direct.IsNearlyZero() || Target.ContainsNaN()) { FinishSteering3435(TEXT("DIRECTION")); return false; }
    const bool bSameIntent=IntentBall3435.Get()==Ball && FVector::DistSquared(IntentTarget3435,Target)<=1.f &&
        GFrameCounter>=IntentFrame3435 && GFrameCounter-IntentFrame3435<=1;
    if (!bSameIntent)
    {
        FinishSteering3435(TEXT("NEW_INTENT"));
        Steering3434.bValid=false;
        if (bLogFootContact3434) UE_LOG(LogTemp,Display,TEXT("[HumanFoot3435] INTENT t=%.3f d=%.1f"),GetWorld()->GetTimeSeconds(),FVector::Dist2D(GetOwner()->GetActorLocation(),Ball->GetActorLocation()));
    }
    IntentBall3435=Ball; IntentTarget3435=Target; IntentDirection3435=Direct; IntentFrame3435=GFrameCounter;
    auto& A=Applied3435;
    const float Now=GetWorld()->GetTimeSeconds();
    if (A.bActive)
    {
        const auto& S=A.Plan3436;
        const float Age=Now-S.Time, Left=A.Deadline-Now;
        const TCHAR* Failure=ActiveContextFailure3436(Ball);
        if (!Failure && (Age<0.f || Left<-.12f ||
            (A.LastSample3436>=0.f && Now-A.LastSample3436>.12f))) Failure=TEXT("TIME_GAP");
        if (!Failure && FVector::DotProduct(Direct,S.Direction)<.9396926f) Failure=TEXT("ANGLE");
        if (Failure)
        {
            RejectSteering3435(Failure,A.Id,Age,Left);
            FinishSteering3435(Failure);
            return false;
        }
        // The 100 ms admission age and the minimum lead are NOT active deadlines.
        // Keep issuing this command until the first post-physics sample at/after
        // its horizon, bounded by the gap guard and current pursuit direction.
        if (A.LastFrame!=GFrameCounter) { ++A.Frames; A.LastFrame=GFrameCounter; }
        OutDirection=S.Direction; OutId=A.Id; OutInputScale3437=S.InputScale3437;
        return true;
    }
    if (!bLogLocomotionContact34223 || !bLogLocomotionGeometry34224 || !bUseLocomotionTiming342241 || !bLogLocomotionMovePlanner3431)
        return RejectSteering3435(TEXT("OBSERVER_OFF"),0);
    const ACharacter* Player=Cast<ACharacter>(GetOwner());
    const UCharacterMovementComponent* Move=Player?Player->GetCharacterMovement():nullptr;
    if (!Move || !Move->IsMovingOnGround()) return RejectSteering3435(TEXT("GROUND"),0);
    const UAnimInstance* Anim=Player->GetMesh()?Player->GetMesh()->GetAnimInstance():nullptr;
    if (!Anim || Anim->IsAnyMontagePlaying()) return RejectSteering3435(TEXT("MONTAGE"),0);
    const auto& S=Steering3434;
    if (!S.bValid) return RejectSteering3435(TEXT("NO_PLAN"),0);
    const float Age=Now-S.Time, Left=S.ContactTime-Age;
    auto Reject=[&](const TCHAR* Why) { return RejectSteering3435(Why,S.Id,Age,Left); };
    if (Ball!=S.Ball.Get() || Ball->GetTrajectoryRevision()!=S.Revision) return Reject(TEXT("REVISION"));
    if (Age<0.f || Age>.10f) return Reject(TEXT("AGE"));
    if (S.Blend3438.Num()>0 && (!bUseDynamicBlend3438 || FMath::Abs(Age-S.Delay3438)>.030f))
        return Reject(TEXT("BLEND_DELAY"));
    const float Lead=FMath::Clamp(GetWorld()->GetDeltaSeconds()*.5f,.012f,.025f);
    if (Left<Lead || Left>.30f) return Reject(TEXT("LEAD"));
    if (FMath::Abs(Move->GetMaxSpeed()-S.MaxSpeed)>5.f) return Reject(TEXT("SPEED"));
    if (FVector::Dist2D(Player->GetVelocity(),S.Velocity)>180.f) return Reject(TEXT("VELOCITY"));
    if (FVector::Dist2D(Player->GetActorLocation(),S.Origin+S.Velocity*Age)>25.f) return Reject(TEXT("POSITION"));
    if (FVector::Dist(Ball->GetActorLocation(),S.BallPosition+S.BallVelocity*Age)>30.f) return Reject(TEXT("BALL_PATH"));
    if (FMath::Abs(SoccerLocomotionMovePlanner3431::YawDelta(S.Yaw,Player->GetActorRotation().Yaw))>20.f) return Reject(TEXT("YAW"));
    const float Dot=FVector::DotProduct(Direct,S.Direction);
    if (Dot<.9396926f) return Reject(TEXT("ANGLE"));
    const bool bReduced3437=S.InputScale3437<.99f;
    if (!FMath::IsFinite(S.InputScale3437) || S.InputScale3437<.75f || S.InputScale3437>1.f) return Reject(TEXT("INPUT_SCALE"));
    if (bReduced3437 && (!bUseDirectAutoPassSpeed3437 || Now<NextReducedTime3437)) return Reject(TEXT("SPEED_OFF"));
    if (Dot>=.9993908f && !bReduced3437) return Reject(TEXT("SAME_DIR"));
    A=FApplied3435(); A.Id=S.Id; A.Ball=Ball; A.Target=Target;
    A.Revision=S.Revision; A.Deadline=S.Time+S.ContactTime; A.Start=Now; A.Predicted=S.Distance; A.Side=S.Side;
    A.Plan3436=S;
    if (const TCHAR* Failure=ActiveContextFailure3436(Ball)) { A=FApplied3435(); return Reject(Failure); }
    A.bActive=true; A.Frames=1; A.LastFrame=GFrameCounter;
    Steering3434.bValid=false; // consumed; only the active snapshot may be used now
    if (bLogFootContact3434)
        UE_LOG(LogTemp,Display,TEXT("[HumanFoot3435] APPLY id=%u t=%.3f age=%.0f left=%.0f dot=%.3f"),S.Id,Now,Age*1000.f,Left*1000.f,Dot);
    OutDirection=A.Plan3436.Direction; OutId=A.Id; OutInputScale3437=A.Plan3436.InputScale3437;
    if (A.Plan3436.Blend3438.Num()>0 && bLogFootContact3434)
        UE_LOG(LogTemp,Display,TEXT("[HumanFoot3438] APPLY id=%u age=%.0f delay=%.0f"),A.Id,Age*1000.f,A.Plan3436.Delay3438*1000.f);
    if (bReduced3437 && bLogFootContact3434)
        UE_LOG(LogTemp,Display,TEXT("[HumanFoot3437] APPLY id=%u frac=%.2f cap=%.0f"),A.Id,OutInputScale3437,
            FMath::Max(S.MaxSpeed*OutInputScale3437,S.Motion3436.MinAnalogSpeed3437));
    return true;
}

void USoccerLocomotionContact34223Component::ReadLiveFootDistances3433(
    const ASoccerBall* Ball, float& OutLeft, float& OutRight) const
{
    OutLeft = OutRight = -1.f;
    const ACharacter* Character = Cast<ACharacter>(GetOwner());
    USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
    if (!IsValid(Ball) || !IsValid(Mesh)) return;
    const FVector BallPosition = Ball->GetActorLocation();
    if (BallPosition.ContainsNaN()) return;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        FVector Foot, Toe;
        if (!ReadFoot34223(Mesh, Side, Foot, Toe)) continue;
        if (FVector::DistSquared(Foot, Toe) <= SMALL_NUMBER) continue;
        const float Distance = SegmentDistance34223(BallPosition, Foot, Toe);
        if (!FMath::IsFinite(Distance)) continue;
        (Side == 0 ? OutLeft : OutRight) = Distance;
    }
}

void USoccerLocomotionContact34223Component::TickComponent(float DeltaTime, ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (!bLogLocomotionContact34223 || !ObservedMesh34223.IsValid() || !GetWorld())
    {
        Clear34223(TEXT("OFF"));
        return;
    }
    for (int32 I = Windows34223.Num() - 1; I >= 0; --I)
    {
        const auto& W = Windows34223[I];
        if (!W.Notify.IsValid() || !W.Animation.IsValid() || !IsFresh34223(GFrameCounter, W.LastFrame))
            CloseAt34223(I, TEXT("STALE"));
    }
    ACharacter* Character34223 = Cast<ACharacter>(GetOwner());
    ASoccerBall* Ball34223 = ObservedBall34223.Get();
    if (!IsValid(Character34223) || !IsValid(Ball34223) ||
        FVector::DistSquared2D(Character34223->GetActorLocation(), Ball34223->GetActorLocation()) > FMath::Square(FMath::Max(50.f, LogBallDistance34223)))
    {
        PreviousFeet34223[0].bValid = PreviousFeet34223[1].bValid = false;
        ResetPrediction34224();
        return;
    }
    USkeletalMeshComponent* LocoMesh34223 = ObservedMesh34223.Get();
    const float Now = GetWorld()->GetTimeSeconds();
    const FVector BallPosition = Ball34223->GetActorLocation();
    const UCapsuleComponent* Capsule34223 = Character34223->GetCapsuleComponent();
    const float FloorZ = Capsule34223 ? Capsule34223->GetComponentLocation().Z - Capsule34223->GetScaledCapsuleHalfHeight() : Character34223->GetActorLocation().Z;
    const UAnimInstance* Anim34223 = LocoMesh34223->GetAnimInstance();
    const bool bMontage = Anim34223 && Anim34223->IsAnyMontagePlaying();
    LastPostFrame3434 = GFrameCounter;
    PostPhase3434[0] = PostPhase3434[1] = false;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        FVector Foot, Toe;
        auto& Prev = PreviousFeet34223[Side];
        if (!ReadFoot34223(LocoMesh34223, Side, Foot, Toe)) { Prev.bValid = false; SweepHistory34224[Side].bValid = false; ContinuousHistory3434[Side].bValid = false; continue; }
        const FVector Mid = (Foot + Toe) * .5f;
        const FVector LocalMid = Character34223->GetActorTransform().InverseTransformPosition(Mid);
        const float Dt = Now - Prev.Time;
        const bool bVelocity = Prev.bValid && Dt > SMALL_NUMBER && Dt <= .25f;
        const float Advance = bVelocity ? (LocalMid.X - Prev.MidLocal.X) / Dt : 0.f;
        const float WorldForward = bVelocity ? FVector::DotProduct((Mid - Prev.MidWorld) / Dt, Character34223->GetActorForwardVector()) : 0.f;
        const float Distance = SegmentDistance34223(BallPosition, Foot, Toe);
        // Only a current-frame callback produces a pose sample; prior-frame evidence is
        // retained separately for kick correlation. Overlapping source windows are labelled.
        int32 Count = 0;
        uint32 FirstId = 0;
        for (auto& W : Windows34223)
        {
            if (FootIndex34223(W.Foot) != Side || W.LastFrame != GFrameCounter) continue;
            ReportOpen34223(W);
            ++W.SampleCount;
            if (Count == 0 || W.Id < FirstId) FirstId = W.Id;
            ++Count;
        }
        if (Count > 0)
        {
            UE_LOG(LogTemp, Display, TEXT("[LocoContact34223] SAMPLE w=%u side=%s f=%llu n=%d m=%d"), FirstId, Side34223(Side), static_cast<unsigned long long>(GFrameCounter), Count, bMontage ? 1 : 0);
            UE_LOG(LogTemp, Display, TEXT("[LocoContact34223] GEO w=%u d=%.1f rad=%.1f x=%.1f h=%.1f"), FirstId, Distance, Ball34223->GetBallRadiusCm(), LocalMid.X, FMath::Min(Foot.Z, Toe.Z) - FloorZ);
            UE_LOG(LogTemp, Display, TEXT("[LocoContact34223] HEIGHT w=%u foot=%.1f toe=%.1f"), FirstId, Foot.Z - FloorZ, Toe.Z - FloorZ);
            UE_LOG(LogTemp, Display, TEXT("[LocoContact34223] V w=%u p=%.0f adv=%.0f world=%.0f ok=%d"), FirstId, Character34223->GetVelocity().Size2D(), Advance, WorldForward, bVelocity ? 1 : 0);
        }
        PostPhase3434[Side] = Count > 0 && !bMontage;
        // Observe missed inter-frame contacts, but never apply a retrospective kick.
        auto& Continuous = ContinuousHistory3434[Side];
        if (bLogFootContact3434 && !bMontage)
        {
            const int32 Revision = Ball34223->GetTrajectoryRevision();
            const float DtSweep = Now - Continuous.Time;
            const float Limit = Ball34223->GetBallRadiusCm() + 10.f;
            if (Continuous.bValid && Continuous.Frame + 1 == GFrameCounter &&
                Continuous.Revision == Revision && DtSweep > SMALL_NUMBER && DtSweep <= .12f &&
                FVector::Dist(Continuous.Foot, Foot) < 200.f && FVector::Dist(Continuous.Toe, Toe) < 200.f &&
                FVector::Dist(Continuous.Ball, BallPosition) < 300.f)
            {
                const float Before = SegmentDistance34223(Continuous.Ball, Continuous.Foot, Continuous.Toe);
                const float RelativeSpan = FMath::Max(
                    ((Foot - BallPosition) - (Continuous.Foot - Continuous.Ball)).Size(),
                    ((Toe - BallPosition) - (Continuous.Toe - Continuous.Ball)).Size());
                // A conservative cheap rejection avoids sweeping remote feet each frame.
                if (Before > Limit && Distance > Limit && FMath::Min(Before, Distance) <= Limit + RelativeSpan)
                {
                    const auto Sweep = SoccerLocomotionGeometry34224::Sweep(Continuous.Ball, Continuous.Foot,
                        Continuous.Toe, BallPosition, Foot, Toe);
                    if (Sweep.Distance >= 0.f && Sweep.Distance <= Limit)
                    {
                        UE_LOG(LogTemp, Display, TEXT("[HumanFoot3434] BETWEEN t=%.3f side=%s d=%.1f end=%.1f"),
                            Now, Side34223(Side), Sweep.Distance, FMath::Min(Before, Distance));
                        UE_LOG(LogTemp, Display, TEXT("[HumanFoot3434] SWEEP ms=%.1f a=%.2f err=%.2f phase=%d/%d"),
                            DtSweep * 1000.f, Sweep.Alpha, Sweep.Bound, Continuous.Window != 0 ? 1 : 0, Count > 0 ? 1 : 0);
                    }
                }
            }
            Continuous.Foot = Foot; Continuous.Toe = Toe; Continuous.Ball = BallPosition;
            Continuous.Frame = GFrameCounter; Continuous.Time = Now; Continuous.Revision = Revision;
            Continuous.Window = Count > 0 ? 1u : 0u; Continuous.bValid = true;
        }
        else Continuous.bValid = false;
        auto& History = SweepHistory34224[Side];
        if (bLogLocomotionGeometry34224 && Count == 1 && !bMontage)
        {
            const int32 Revision = Ball34223->GetTrajectoryRevision();
            const float SweepDt = Now-History.Time;
            if (History.bValid && History.Window==FirstId && History.Frame+1==GFrameCounter &&
                History.Revision==Revision && SweepDt>SMALL_NUMBER && SweepDt<=.12f &&
                FVector::Dist(History.Foot,Foot)<200.f && FVector::Dist(History.Toe,Toe)<200.f &&
                FVector::Dist(History.Ball,BallPosition)<300.f)
            {
                const auto S=SoccerLocomotionGeometry34224::Sweep(History.Ball,History.Foot,History.Toe,BallPosition,Foot,Toe);
                const float Endpoint=FMath::Min(Distance,SegmentDistance34223(History.Ball,History.Foot,History.Toe));
                UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] SWEEP w=%u f=%llu d=%.1f end=%.1f"),FirstId,static_cast<unsigned long long>(GFrameCounter),S.Distance,Endpoint);
                UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] SWTIME w=%u ms=%.1f a=%.2f err=%.2f"),FirstId,SweepDt*1000.f,S.Alpha,S.Bound);
            }
            History.Foot=Foot; History.Toe=Toe; History.Ball=BallPosition; History.Frame=GFrameCounter;
            History.Revision=Revision; History.Time=Now; History.Window=FirstId; History.bValid=true;
        }
        else History.bValid=false;
        Prev.MidWorld = Mid;
        Prev.MidLocal = LocalMid;
        Prev.Time = Now;
        Prev.bValid = true;
    }
    ObservePrediction34224(Character34223,Ball34223,LocoMesh34223,Now,FloorZ,bMontage);
    ObserveAppliedSteering3435(Ball34223,Now);
}

void USoccerLocomotionContact34223Component::ResetPrediction34224()
{
    FinishSteering3435(TEXT("RESET"));
    ResetTiming342241(TEXT("RESET"));
    SweepHistory34224[0].bValid = SweepHistory34224[1].bValid = false;
    ContinuousHistory3434[0].bValid = ContinuousHistory3434[1].bValid = false;
    PostPhase3434[0] = PostPhase3434[1] = false;
    LastPostFrame3434 = 0;
    if (Forecast34224.bValid && bLogLocomotionGeometry34224)
        UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] CHECK_SKIP id=%u reset=1"),Forecast34224.Id);
    Forecast34224 = FForecast34224();
    RecentSource34224.Reset();
    RecentSourceTime34224 = -10.f;
    LastForecastTime34224 = -10.f;
}

void USoccerLocomotionContact34223Component::ObservePrediction34224(ACharacter* Character34224,
    ASoccerBall* Ball34224, USkeletalMeshComponent* InMesh, float Now, float FloorZ, bool bMontage)
{
    if (bUseLocomotionTiming342241 && bLogLocomotionGeometry34224)
    {
        // Do not keep the previous estimator's pending state when changing modes.
        Forecast34224=FForecast34224();
        ObserveTiming342241(Character34224,Ball34224,InMesh,Now,FloorZ,bMontage);
        return;
    }
    ResetTiming342241(TEXT("LEGACY"));
    using namespace SoccerLocomotionGeometry34224;
    if (!bLogLocomotionGeometry34224 || bMontage || Character34224->GetVelocity().Size2D()<60.f)
    {
        ResetPrediction34224();
        return;
    }
    UAnimSequenceBase* Source = nullptr;
    int32 RequiredMask=0;
    bool bMixed=false;
    // Cache every encountered source even during a blend. Distinct sources in the
    // current frame are ambiguous for phase estimation; never force a selection.
    for (const auto& W : Windows34223)
    {
        if (W.LastFrame!=GFrameCounter || !W.Animation.IsValid()) continue;
        UAnimSequenceBase* Candidate=W.Animation.Get();
        bool bKnown=false;
        for (const auto& C : Clips34224) if (C.Source.Get()==Candidate) { bKnown=true; break; }
        if (!bKnown && Clips34224.Num()<32)
        {
            FClip C;
            if (!Build(C,Candidate,InMesh,Character34224))
                UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] CLIP_SKIP %s"),*GetNameSafe(Candidate));
            Clips34224.Add(MoveTemp(C));
        }
        if (Source && Source!=Candidate) bMixed=true;
        Source=Candidate;
        RequiredMask |= 1 << FootIndex34223(W.Foot);
    }
    if (bMixed) { ResetPrediction34224(); return; }
    if (Source)
    {
        RecentSource34224=Source;
        RecentSourceTime34224=Now;
    }
    else if (Now-RecentSourceTime34224<=.35f) Source=RecentSource34224.Get();
    const FClip* Clip=nullptr;
    for (const auto& C:Clips34224) if (C.Source.Get()==Source && C.bValid) { Clip=&C; break; }
    if (!Clip) { ResetPrediction34224(); return; }
    FPose Live;
    const FTransform MeshWorld=InMesh->GetComponentTransform();
    for (int32 Side=0;Side<2;++Side)
    {
        FVector Foot,Toe;
        if (!ReadFoot34223(InMesh,Side,Foot,Toe)) { ResetPrediction34224(); return; }
        Live.Point[2*Side]=MeshWorld.InverseTransformPosition(Foot);
        Live.Point[2*Side+1]=MeshWorld.InverseTransformPosition(Toe);
    }
    // Validate one following post-physics sample from a fresh forecast, only if
    // no launch/revision or known source change intervened. No kick is issued.
    if (Forecast34224.bValid)
    {
        const auto& F=Forecast34224;
        const float Dt=Now-F.Time;
        FVector PredBall;
        FPose PredFeet;
        if (F.Source.Get()==Source && F.Revision==Ball34224->GetTrajectoryRevision() &&
            Dt>SMALL_NUMBER && Dt<=.12f && SoccerTurnPlanner3422::SampleBall(F.BallSamples,Dt,PredBall) &&
            Sample(*Clip,F.Phase+F.Rate*Dt,PredFeet))
        {
            const FVector Move=F.Velocity*Dt;
            float Sum=0.f;
            for (int32 P=0;P<4;++P)
                Sum+=(F.MeshWorld.TransformPosition(PredFeet.Point[P])+Move-MeshWorld.TransformPosition(Live.Point[P])).SizeSquared();
            UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] CHECK id=%u ms=%.1f ball=%.1f"),F.Id,Dt*1000.f,FVector::Dist(PredBall,Ball34224->GetActorLocation()));
            UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] CHECKPOSE id=%u feet=%.1f actor=%.1f"),F.Id,FMath::Sqrt(Sum*.25f),FVector::Dist(F.ActorPosition+Move,Character34224->GetActorLocation()));
        }
        else UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] CHECK_SKIP id=%u"),F.Id);
        Forecast34224=FForecast34224();
    }
    if (Now-LastForecastTime34224<FMath::Clamp(ForecastInterval34224,.1f,1.f)) return;
    LastForecastTime34224=Now;
    const FFit Phase=Fit(*Clip,Live,RequiredMask);
    const uint32 Id=++ForecastSerial34224;
    UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] FIT id=%u %s ms=%.1f"),Id,*GetNameSafe(Source),Phase.Phase*1000.f);
    UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] FITERR id=%u rms=%.1f alt=%.1f amb=%d"),Id,Phase.Error,Phase.Alternative,Phase.bAmbiguous?1:0);
    UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] SOURCE id=%u mask=%d age=%.1f"),Id,RequiredMask,(Now-RecentSourceTime34224)*1000.f);
    // Phase is inferred from geometry, not the actual asset player clock.
    // Do not invent a prediction if the observed pose has poor agreement.
    if (Phase.Phase<0.f || Phase.Error>15.f) return;
    constexpr float Horizon=.60f;
    TArray<FSoccerBallTrajectorySample> BallSamples;
    if (!Ball34224->BuildDiagnosticTrajectory34224(Horizon,.02f,BallSamples))
    {
        UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] NO_BALL id=%u"),Id);
        return;
    }
    const float Rate=FMath::Clamp(AssumedPlayRate34224,.25f,2.f);
    const FVector Vel=Character34224->GetVelocity();
    const auto O=Predict(*Clip,Phase.Phase,Rate,MeshWorld,Character34224->GetActorForwardVector(),Vel,FloorZ,BallSamples,Horizon,30.f,30.f);
    const float Limit=Ball34224->GetBallRadiusCm()+10.f;
    UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] PLAN id=%u rate=%.2f next=%.1f best=%.1f"),Id,Rate,O.Next*1000.f,O.BestTime*1000.f);
    UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] NEAR id=%u side=%d d=%.1f lim=%.1f adv=%.0f"),Id,O.Side,O.Distance,Limit,O.Advance);
    // Even ambiguous fits are diagnostic hypotheses, not an authorization.
    Forecast34224.Id=Id; Forecast34224.Source=Source;
    Forecast34224.BallSamples=MoveTemp(BallSamples); Forecast34224.MeshWorld=MeshWorld;
    Forecast34224.ActorPosition=Character34224->GetActorLocation(); Forecast34224.Velocity=Vel;
    Forecast34224.Time=Now; Forecast34224.Phase=Phase.Phase; Forecast34224.Rate=Rate;
    Forecast34224.Revision=Ball34224->GetTrajectoryRevision(); Forecast34224.bValid=true;
}

namespace
{
    bool ReadMotion3431(const ACharacter* Player3431,const ASoccerBall* Ball3431,
        SoccerLocomotionMovePlanner3431::FInput& Out)
    {
        const auto* Move=Player3431->GetCharacterMovement();
        const auto* Cap=Player3431->GetCapsuleComponent();
        if (!Move || !Cap || !Move->IsMovingOnGround()) return false;
        Out.Origin=Player3431->GetActorLocation(); Out.Velocity=Player3431->GetVelocity();
        Out.Acceleration=Move->GetCurrentAcceleration(); Out.Yaw=Player3431->GetActorRotation().Yaw;
        Out.MaxSpeed=Move->GetMaxSpeed(); Out.MaxAcceleration=Move->GetMaxAcceleration();
        Out.MinAnalogSpeed3437=FMath::Max(0.f,Move->MinAnalogWalkSpeed);
        Out.Brake=Move->GetMaxBrakingDeceleration(); Out.Friction=FMath::Max(0.f,Move->GroundFriction);
        Out.BrakeFriction=FMath::Max(0.f,Move->bUseSeparateBrakingFriction?Move->BrakingFriction:Move->GroundFriction)*FMath::Max(0.f,Move->BrakingFrictionFactor);
        Out.TurnRate=FMath::Abs(Move->RotationRate.Yaw); Out.bOrientToMovement=Move->bOrientRotationToMovement;
        Out.CapsuleRadius=Cap->GetScaledCapsuleRadius(); Out.HalfHeight=Cap->GetScaledCapsuleHalfHeight();
        Out.BallRadius=Ball3431->GetBallRadiusCm();
        // A negative rotation rate means an unlimited turn in the engine; do not
        // interpret it as one degree per second. This model only supports bounded turns.
        return Move->RotationRate.Yaw>=0.f && SoccerLocomotionMovePlanner3431::ValidInput(Out);
    }
    void LogCandidate3431(uint32 Id,const TCHAR* Name,const SoccerLocomotionMovePlanner3431::FCandidate& C)
    {
        UE_LOG(LogTemp,Display,TEXT("[LocoMove3431] %s id=%u d=%.1f ms=%.1f side=%d"),Name,Id,C.Distance,C.Time*1000.f,C.Side);
        UE_LOG(LogTemp,Display,TEXT("[LocoMove3431] QUAL id=%u %s near=%d risk=%d"),Id,Name,C.bNear?1:0,C.bBodyRisk?1:0);
    }
    float FeetRms342241(const SoccerLocomotionGeometry34224::FPose& A,const SoccerLocomotionGeometry34224::FPose& B)
    {
        float Sum=0.f;
        for (int32 P=0;P<4;++P) Sum+=(A.Point[P]-B.Point[P]).SizeSquared();
        return FMath::Sqrt(Sum*.25f);
    }
}

void USoccerLocomotionContact34223Component::ResetTiming342241(const TCHAR* Reason)
{
    FinishSteering3435(Reason);
    for (const auto& F:TimingForecasts342241)
        if (F.Pending) UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] DROP id=%u mask=%d why=%s"),F.Id,static_cast<int32>(F.Pending),Reason);
    TimingForecasts342241.Reset();
    Steering3434.bValid = false;
    PreviousClock342241=SoccerLocomotionTiming342241::FClock();
    PreviousBlendSpeed3438=-1.f;
    LastTimingForecast342241=-10.f;
}

bool USoccerLocomotionContact34223Component::ResolveTimingClips342241(
    const SoccerLocomotionTiming342241::FClock& Clock,
    TArray<SoccerLocomotionTiming342241::FWeightedClip>& Out) const
{
    Out.Reset();
    for (const auto& S:Clock.Samples)
    {
        if (!S.Source.IsValid() || S.Rate<=0.f) return false;
        const SoccerLocomotionGeometry34224::FClip* Clip=nullptr;
        for (const auto& C:Clips34224)
            if (C.bValid && C.Source==S.Source) { Clip=&C; break; }
        if (!Clip || FMath::Abs(Clip->Length-S.Length)>.001f) return false;
        SoccerLocomotionTiming342241::FWeightedClip W;
        W.Clip=Clip; W.Phase=S.Phase; W.Rate=S.Rate; W.Weight=S.Weight; W.bLoop=Clock.bLoop;
        Out.Add(W);
    }
    return Out.Num()>0;
}

bool USoccerLocomotionContact34223Component::MakeBlendAnchor3438(
    const SoccerLocomotionTiming342241::FClock& Clock,float Speed,
    SoccerLocomotionMovePlanner3431::FBlendAnchor3438& Out,float& Cycle) const
{
    using namespace SoccerLocomotionTiming342241;
    Out=SoccerLocomotionMovePlanner3431::FBlendAnchor3438();
    if (!Clock.bBlend || !Clock.bLoop || Clock.bPerBone || Clock.NodeWeight<.90f || Clock.OtherWeight>.10f ||
        !FMath::IsFinite(Speed) || Speed<60.f || !ResolveTimingClips342241(Clock,Out.Clips)) return false;
    const FClockSample* Dominant=nullptr;
    for (const auto& S:Clock.Samples) if (!Dominant || S.Weight>Dominant->Weight) Dominant=&S;
    if (!Dominant || Dominant->Length<=SMALL_NUMBER) return false;
    Cycle=Dominant->Phase/Dominant->Length;
    float Sum=0.f,Rate=0.f;
    for (const auto& S:Clock.Samples)
    {
        if (S.Index<0 || S.Length<=SMALL_NUMBER || S.Rate<=0.f || !FMath::IsFinite(S.Rate)) return false;
        const float Phase=S.Phase/S.Length, Frequency=S.Rate/S.Length;
        if (PhaseError(Cycle,Phase,1.f,true)>.025f ||
            FMath::Abs(Frequency-Dominant->Rate/Dominant->Length)>.12f) return false;
        Rate+=Frequency*S.Weight; Sum+=S.Weight;
        SoccerLocomotionMovePlanner3431::FBlendWeight3438 W; W.Index=S.Index; W.Weight=S.Weight; Out.Weights.Add(W);
    }
    if (Sum<.90f || Sum>1.10f) return false;
    for (const auto& C:Out.Clips) if (!C.Clip || !C.Clip->bLoopContinuous) return false;
    for (auto& W:Out.Weights) W.Weight/=Sum;
    Out.Speed=Speed; Out.CycleRate=Rate/Sum;
    return FMath::IsFinite(Out.CycleRate) && Out.CycleRate>.05f && Out.CycleRate<10.f;
}

bool USoccerLocomotionContact34223Component::BuildBlendProfile3438(
    const SoccerLocomotionTiming342241::FClock& Clock,float Speed,float Delay,
    SoccerLocomotionMovePlanner3431::FBlendProfile3438& Out) const
{
    using namespace SoccerLocomotionMovePlanner3431;
    using namespace SoccerLocomotionTiming342241;
    Out=FBlendProfile3438();
    FBlendAnchor3438 Origin;
    if (!MakeBlendAnchor3438(Clock,Speed,Origin,Out.Cycle)) return false;
    if (!FMath::IsFinite(Delay) || Delay<=0.f || Delay>.12f) return false;
    // Check the common-cycle approximation at the origin before using it.
    SoccerLocomotionGeometry34224::FPose ActualClockPose,SharedPhasePose;
    float L,R;
    auto Common=Origin.Clips;
    for (auto& C:Common) C.Phase=SoccerLocomotionGeometry34224::Wrap(Out.Cycle*C.Clip->Length,C.Clip->Length);
    if (!BlendPose(Origin.Clips,0.f,ActualClockPose,L,R) || !BlendPose(Common,0.f,SharedPhasePose,L,R) ||
        FeetRms342241(ActualClockPose,SharedPhasePose)>3.f) return false;
    Out.Delay=FMath::Clamp(Delay,.01f,.08f);
    Out.Anchors.Add(Origin);
    bool bLower=false;
    for (const auto& H:BlendAnchors3438)
    {
        if (!SamePlayer(H.Clock,Clock) || FMath::Abs(H.Clock.ConfiguredRate-Clock.ConfiguredRate)>.05f ||
            FMath::Abs(H.Speed-Speed)<15.f) continue;
        FBlendAnchor3438 Anchor; float Unused;
        if (!MakeBlendAnchor3438(H.Clock,H.Speed,Anchor,Unused)) continue;
        bLower|=H.Speed<Speed-15.f && Speed-H.Speed<=300.f;
        Out.Anchors.Add(MoveTemp(Anchor));
    }
    return bLower;
}

void USoccerLocomotionContact34223Component::ObserveTiming342241(ACharacter* Character342241,
    ASoccerBall* Ball342241,USkeletalMeshComponent* InMesh,float Now,float FloorZ,bool bMontage)
{
    using namespace SoccerLocomotionTiming342241;
    using SoccerLocomotionGeometry34224::FPose;
    const bool bIntent3435=HasDirectIntent3435(Ball342241) &&
        FVector::DistSquared2D(Character342241->GetActorLocation(),Ball342241->GetActorLocation())<=FMath::Square(350.f);
    if (bMontage || Character342241->GetVelocity().Size2D()<60.f)
    {
        if (bIntent3435 && bLogFootContact3434 && Now-LastTimingLog342241>=.20f)
        {
            UE_LOG(LogTemp,Display,TEXT("[HumanFoot3435] GEN_SKIP id=0 why=%s"),bMontage?TEXT("MONTAGE"):TEXT("SLOW"));
            LastTimingLog342241=Now;
        }
        ResetTiming342241(bMontage?TEXT("MONTAGE"):TEXT("SLOW"));
        return;
    }
    const float Interval=(bIntent3435 && !Applied3435.bActive)?.08f:FMath::Clamp(ForecastInterval34224,.1f,1.f);
    const bool bLogNow=Now-LastTimingLog342241>=Interval;
    if (bLogNow) LastTimingLog342241=Now;
    FClock Current;
    UAnimInstance* Instance=InMesh->GetAnimInstance();
    if (!ReadClock(Instance,GFrameCounter,Now,Current) || Instance!=InMesh->GetAnimInstance() || Instance->IsAnyMontagePlaying())
    {
        if (bLogNow) UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] UNAVAILABLE f=%llu"),static_cast<unsigned long long>(GFrameCounter));
        if (bLogNow && bIntent3435 && bLogFootContact3434) UE_LOG(LogTemp,Display,TEXT("[HumanFoot3435] GEN_SKIP id=0 why=NO_CLOCK"));
        ResetTiming342241(TEXT("NO_CLOCK"));
        return;
    }
    const float Step=Now-PreviousClock342241.Time;
    const bool bFrameContinuous=PreviousClock342241.Instance.IsValid() &&
        PreviousClock342241.Frame+1==GFrameCounter && Step>SMALL_NUMBER && Step<=.12f;
    const bool bConsecutive=bFrameContinuous && SamePlayer(PreviousClock342241,Current);
    int32 Rates=0;
    for (auto& S:Current.Samples)
    {
        const FClockSample* Old=bConsecutive?FindSample(PreviousClock342241,S):nullptr;
        if (Old) S.Rate=MeasuredRate(Old->Phase,S.Phase,S.Length,Step,Current.bLoop);
        if (S.Rate>0.f) ++Rates;
        // Pre-cache the real source sequence, even outside its Notify window.
        bool bKnown=false;
        for (const auto& C:Clips34224) if (C.Source==S.Source) { bKnown=true; break; }
        if (!bKnown && S.Source.IsValid() && Clips34224.Num()<32)
        {
            SoccerLocomotionGeometry34224::FClip C;
            if (!SoccerLocomotionGeometry34224::Build(C,S.Source.Get(),InMesh,Character342241))
                UE_LOG(LogTemp,Display,TEXT("[LocoGeo34224] CLIP_SKIP %s"),*GetNameSafe(S.Source.Get()));
            Clips34224.Add(MoveTemp(C));
        }
    }
    const bool bStableOrigin=bConsecutive && Continuity(PreviousClock342241,Current,Step)==0;
    const float Speed3438=Character342241->GetVelocity().Size2D();
    const float SpeedChange3438=PreviousBlendSpeed3438>=0.f?FMath::Abs(Speed3438-PreviousBlendSpeed3438):9999.f;
    PreviousBlendSpeed3438=Speed3438;
    PreviousClock342241=Current;
    const bool bDynamicActive3438=Applied3435.bActive && Applied3435.Plan3436.Blend3438.Num()>0;
    const bool bExpectedNode3438=bDynamicActive3438 && bUseDynamicBlend3438 && bConsecutive &&
        SamePlayer(Applied3435.Plan3436.Clock3436,Current) && Current.NodeWeight>=.90f && Current.OtherWeight<=.10f && !Current.bPerBone;
    if ((!bExpectedNode3438) && (!bStableOrigin || Rates != Current.Samples.Num() || Current.NodeWeight < .90f || Current.OtherWeight > .10f))
    {
        if (Applied3435.bActive && Applied3435.Plan3436.InputScale3437<.99f && bLogFootContact3434)
            UE_LOG(LogTemp,Display,TEXT("[HumanFoot3437] POSE_SKIP id=%u why=%s v=%.0f input=%.2f"),
                Applied3435.Id,!bStableOrigin?TEXT("TRANSITION"):TEXT("RATE_MIX"),Character342241->GetVelocity().Size2D(),
                Character342241->GetLastMovementInputVector().Size2D());
        Steering3434.bValid = false;
        FinishSteering3435(!bStableOrigin?TEXT("TRANSITION"):TEXT("RATE_MIX"));
    }
    // Read pose AFTER obtaining the synchronized game-thread proxy snapshot.
    // These are post-physics samples, never used to authorize a retroactive kick.
    FPose Live,LiveWorld;
    const FTransform MeshWorld=InMesh->GetComponentTransform();
    for (int32 Side=0;Side<2;++Side)
    {
        FVector Foot,Toe;
        if (!ReadFoot34223(InMesh,Side,Foot,Toe)) { ResetTiming342241(TEXT("NO_FEET")); return; }
        LiveWorld.Point[2*Side]=Foot; LiveWorld.Point[2*Side+1]=Toe;
        Live.Point[2*Side]=MeshWorld.InverseTransformPosition(Foot);
        Live.Point[2*Side+1]=MeshWorld.InverseTransformPosition(Toe);
    }
    // Learn only stable, well-fitted snapshots with nearly constant measured
    // speed. Keep a small bounded cache; no new UObject/AnimBP mutation.
    if (bUseDynamicBlend3438 && bStableOrigin && SpeedChange3438<=15.f && !Applied3435.bActive)
    {
        using namespace SoccerLocomotionMovePlanner3431;
        if (BlendAnchors3438.Num()>0 && !SamePlayer(BlendAnchors3438[0].Clock,Current)) BlendAnchors3438.Reset();
        bool bKnownSpeed=false;
        for (const auto& H:BlendAnchors3438) if (FMath::Abs(H.Speed-Speed3438)<25.f) { bKnownSpeed=true; break; }
        FBlendAnchor3438 Anchor; float Cycle;
        FPose P; float L,R;
        if (!bKnownSpeed && BlendAnchors3438.Num()<48 && MakeBlendAnchor3438(Current,Speed3438,Anchor,Cycle) &&
            BlendPose(Anchor.Clips,0.f,P,L,R) && FeetRms342241(P,Live)<=5.f)
        {
            FObservedBlend3438 H; H.Speed=Speed3438; H.Clock=Current; BlendAnchors3438.Add(MoveTemp(H));
            if (bLogFootContact3434)
            {
                UE_LOG(LogTemp,Display,TEXT("[HumanFoot3438] ANCHOR v=%.0f n=%d hz=%.2f"),Speed3438,Current.Samples.Num(),Anchor.CycleRate);
                for (const auto& W:Anchor.Weights) UE_LOG(LogTemp,Display,TEXT("[HumanFoot3438] WEIGHT v=%.0f i=%d w=%.2f"),Speed3438,W.Index,W.Weight);
            }
        }
    }
    const FVector ActorPosition=Character342241->GetActorLocation();
    const FVector BallPosition=Ball342241->GetActorLocation();
    const int32 Revision=Ball342241->GetTrajectoryRevision();
    // Validate each target at the first actual post-physics frame at/after it;
    // compare at that measured time, NOT at an invented 50/100/200 ms sample.
    SoccerLocomotionMovePlanner3431::FInput CurrentMotion3431;
    const bool bCurrentMotion3431=bLogLocomotionMovePlanner3431 && ReadMotion3431(Character342241,Ball342241,CurrentMotion3431);
    const float Horizons[3]={.05f,.10f,.20f};
    for (int32 I=TimingForecasts342241.Num()-1;I>=0;--I)
    {
        auto& F=TimingForecasts342241[I];
        const float Dt=Now-F.Clock.Time;
        if (Dt<=0.f || Dt>.34f || !bFrameContinuous)
        {
            UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] DROP id=%u mask=%d why=GAP"),F.Id,static_cast<int32>(F.Pending));
            TimingForecasts342241.RemoveAtSwap(I,1,false); continue;
        }
        if (!F.PoseReason) F.PoseReason=Continuity(F.Clock,Current,Dt);
        F.bBallChanged |= F.Revision!=Revision;
        if (F.bMotion3431 && bLogLocomotionMovePlanner3431)
        {
            if (!bCurrentMotion3431) F.MotionChanges3431 |= 4;
            else
            {
                if (FVector::Dist(CurrentMotion3431.Acceleration,F.Motion3431.Acceleration)>100.f) F.MotionChanges3431 |= 1;
                if (FMath::Abs(CurrentMotion3431.MaxSpeed-F.Motion3431.MaxSpeed)>5.f ||
                    FMath::Abs(CurrentMotion3431.MaxAcceleration-F.Motion3431.MaxAcceleration)>5.f ||
                    FMath::Abs(CurrentMotion3431.Brake-F.Motion3431.Brake)>5.f ||
                    FMath::Abs(CurrentMotion3431.Friction-F.Motion3431.Friction)>.05f ||
                    FMath::Abs(CurrentMotion3431.BrakeFriction-F.Motion3431.BrakeFriction)>.05f ||
                    FMath::Abs(CurrentMotion3431.TurnRate-F.Motion3431.TurnRate)>5.f ||
                    CurrentMotion3431.bOrientToMovement!=F.Motion3431.bOrientToMovement) F.MotionChanges3431 |= 2;
                if (FMath::Abs(SoccerLocomotionMovePlanner3431::YawDelta(F.Motion3431.Yaw,CurrentMotion3431.Yaw))>F.Motion3431.TurnRate*Dt+3.f) F.MotionChanges3431 |= 8;
            }
        }
        for (int32 H=0;H<3;++H)
        {
            const uint8 Bit=static_cast<uint8>(1<<H);
            if (!(F.Pending&Bit) || Dt+KINDA_SMALL_NUMBER<Horizons[H]) continue;
            F.Pending &= static_cast<uint8>(~Bit);
            FVector B;
            const float BallError=(!F.bBallChanged && SoccerTurnPlanner3422::SampleBall(F.BallSamples,Dt,B))?
                FVector::Dist(B,BallPosition):-1.f;
            float Feet=-1.f,Local=-1.f;
            TArray<FWeightedClip> W;
            FPose Pred,PredWorld; float LW,RW;
            if (!F.PoseReason && ResolveTimingClips342241(F.Clock,W) && BlendPose(W,Dt,Pred,LW,RW))
            {
                for (int32 P=0;P<4;++P) PredWorld.Point[P]=F.MeshWorld.TransformPosition(Pred.Point[P])+F.Velocity*Dt;
                Feet=FeetRms342241(PredWorld,LiveWorld);
                Local=FeetRms342241(Pred,Live);
            }
            else if (!F.PoseReason) F.PoseReason=3;
            const float ActorError=FVector::Dist(F.ActorPosition+F.Velocity*Dt,ActorPosition);
            UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] CHECK id=%u h=%.0f ms=%.1f b=%.1f"),F.Id,Horizons[H]*1000.f,Dt*1000.f,BallError);
            UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] POSE id=%u h=%.0f feet=%.1f local=%.1f"),F.Id,Horizons[H]*1000.f,Feet,Local);
            UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] STATUS id=%u h=%.0f actor=%.1f why=%d rev=%d"),F.Id,Horizons[H]*1000.f,ActorError,F.PoseReason,F.bBallChanged?1:0);
            if (bLogLocomotionMovePlanner3431 && F.bMotion3431)
            {
                using namespace SoccerLocomotionMovePlanner3431;
                FCommand Observed; Observed.Mode=EMode::Observed;
                const FState P3431=Simulate(F.Motion3431,Observed,Dt);
                const float ActualYaw=Character342241->GetActorRotation().Yaw;
                const float BaseYaw=FMath::Abs(YawDelta(F.Motion3431.Yaw,ActualYaw));
                const float ModelYaw=FMath::Abs(YawDelta(P3431.Yaw,ActualYaw));
                const float ModelActor=FVector::Dist(P3431.Position,ActorPosition);
                float ModelFeet=-1.f;
                if (!F.PoseReason && Feet>=0.f)
                {
                    FPose ModelWorld;
                    for (int32 P=0;P<4;++P) ModelWorld.Point[P]=MovePoint(F.Motion3431,P3431,F.MeshWorld.TransformPosition(Pred.Point[P]));
                    ModelFeet=FeetRms342241(ModelWorld,LiveWorld);
                }
                UE_LOG(LogTemp,Display,TEXT("[LocoMove3431] CHECK id=%u h=%.0f ms=%.1f"),F.Id,Horizons[H]*1000.f,Dt*1000.f);
                UE_LOG(LogTemp,Display,TEXT("[LocoMove3431] POS id=%u h=%.0f base=%.1f model=%.1f"),F.Id,Horizons[H]*1000.f,ActorError,ModelActor);
                UE_LOG(LogTemp,Display,TEXT("[LocoMove3431] YAW id=%u h=%.0f base=%.1f model=%.1f"),F.Id,Horizons[H]*1000.f,BaseYaw,ModelYaw);
                UE_LOG(LogTemp,Display,TEXT("[LocoMove3431] FEET id=%u h=%.0f base=%.1f model=%.1f"),F.Id,Horizons[H]*1000.f,Feet,ModelFeet);
                UE_LOG(LogTemp,Display,TEXT("[LocoMove3431] CHANGE id=%u h=%.0f mask=%d pose=%d"),F.Id,Horizons[H]*1000.f,static_cast<int32>(F.MotionChanges3431),F.PoseReason);
            }
        }
        if (!F.Pending) TimingForecasts342241.RemoveAtSwap(I,1,false);
    }
    if (Applied3435.bActive)
    {
        // Validate the current phase fit even on frames without a shadow forecast.
        TArray<FWeightedClip> CurrentClips3438; FPose Approx; float L,R;
        const auto& S=Applied3435.Plan3436;
        const int32 Drift=Continuity(S.Clock3436,Current,Now-S.Time);
        if (S.Blend3438.Num()>0)
        {
            using namespace SoccerLocomotionMovePlanner3431;
            FBlendFrame3438 Expected;
            if (!bExpectedNode3438 || !ReadBlendFrame3438(S.Blend3438,Now-S.Time,Expected))
                FinishSteering3435(TEXT("BLEND_NODE_TIME"));
            else
            {
                float Sum=0.f, WeightError=0.f, PhaseErrorMax=0.f;
                for (const auto& X:Current.Samples) Sum+=X.Weight;
                auto ActualWeight=[&](int32 Index) { for (const auto& X:Current.Samples) if (X.Index==Index) return Sum>0.f?X.Weight/Sum:0.f; return 0.f; };
                for (const auto& W:Expected.Weights) WeightError+=FMath::Abs(W.Weight-ActualWeight(W.Index));
                for (const auto& X:Current.Samples)
                {
                    bool bKnown=false; for (const auto& W:Expected.Weights) bKnown|=W.Index==X.Index;
                    if (!bKnown && Sum>0.f) WeightError+=X.Weight/Sum;
                    if (X.Weight>.05f && X.Length>SMALL_NUMBER)
                        PhaseErrorMax=FMath::Max(PhaseErrorMax,PhaseError(Expected.Cycle,X.Phase/X.Length,1.f,true));
                }
                const float Error=FeetRms342241(Expected.Pose,Live);
                TArray<FWeightedClip> Frozen; FPose FrozenPose; float FL,FR;
                const float FrozenError=ResolveTimingClips342241(S.Clock3436,Frozen) && BlendPose(Frozen,Now-S.Time,FrozenPose,FL,FR)?FeetRms342241(FrozenPose,Live):-1.f;
                if (bLogFootContact3434)
                {
                    UE_LOG(LogTemp,Display,TEXT("[HumanFoot3438] POSE id=%u dyn=%.1f fixed=%.1f mix=%.2f phase=%.3f"),Applied3435.Id,Error,FrozenError,WeightError,PhaseErrorMax);
                    UE_LOG(LogTemp,Display,TEXT("[HumanFoot3438] MOTION id=%u v=%.0f model=%.0f drift=%d"),Applied3435.Id,Speed3438,Expected.Motion.Velocity.Size2D(),Drift);
                    for (const auto& W:Expected.Weights) if (W.Weight>.05f || ActualWeight(W.Index)>.05f)
                        UE_LOG(LogTemp,Display,TEXT("[HumanFoot3438] MIX id=%u i=%d pred=%.2f real=%.2f"),Applied3435.Id,W.Index,W.Weight,ActualWeight(W.Index));
                }
                if (!FMath::IsFinite(Error) || Error>8.f || WeightError>.30f || PhaseErrorMax>.08f || Sum<.90f || Sum>1.10f)
                    FinishSteering3435(TEXT("BLEND_DRIFT"));
            }
        }
        else if (S.InputScale3437<.99f)
        {
            TArray<FWeightedClip> Frozen;
            FPose Predicted; float PL,PR;
            const float Error=ResolveTimingClips342241(S.Clock3436,Frozen) &&
                BlendPose(Frozen,Now-S.Time,Predicted,PL,PR)?FeetRms342241(Predicted,Live):-1.f;
            if (bLogFootContact3434) UE_LOG(LogTemp,Display,TEXT("[HumanFoot3437] POSE id=%u drift=%d rms=%.1f v=%.0f"),
                Applied3435.Id,Drift,Error,Character342241->GetVelocity().Size2D());
            // A reduction can change the blend itself. Until that response is
            // modeled, do not sustain a frozen-pose plan with a large mismatch.
            if (!Drift && (!FMath::IsFinite(Error) || Error<0.f || Error>8.f))
                FinishSteering3435(TEXT("SPEED_POSE"));
        }
        if (!Applied3435.bActive) { /* already ended by the reduced-pose guard */ }
        else if (S.Blend3438.Num()>0) { /* dynamic validation above replaces frozen continuity, not physical guards */ }
        else if (Drift!=0)
            FinishSteering3435(TEXT("POSE_DRIFT"));
        else if (!ResolveTimingClips342241(Current,CurrentClips3438) || !BlendPose(CurrentClips3438,0.f,Approx,L,R))
            FinishSteering3435(TEXT("PROFILE"));
        else
        {
            const float Error=FeetRms342241(Approx,Live);
            if (!FMath::IsFinite(Error) || Error>5.f) FinishSteering3435(TEXT("FIT"));
        }
    }
    if (!bLogNow) return;
    const uint32 Id=++TimingSerial342241;
    UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] CLOCK id=%u %s n=%d"),Id,*GetNameSafe(Current.Player.Get()),Current.Samples.Num());
    UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] MIX id=%u node=%.2f other=%.2f pb=%d"),Id,Current.NodeWeight,Current.OtherWeight,Current.bPerBone?1:0);
    UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] FRAME id=%u f=%llu dt=%.1f rate=%.2f"),Id,static_cast<unsigned long long>(GFrameCounter),Step*1000.f,Current.ConfiguredRate);
    for (const auto& S:Current.Samples)
    {
        UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] SRC id=%u i=%d %s"),Id,S.Index,*GetNameSafe(S.Source.Get()));
        UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] TIME id=%u i=%d ms=%.1f w=%.3f r=%.2f"),Id,S.Index,S.Phase*1000.f,S.Weight,S.Rate);
    }
    if (Rates!=Current.Samples.Num() || Current.NodeWeight<.90f || Current.OtherWeight>.10f)
    {
        UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] SKIP id=%u why=%s"),Id,Rates!=Current.Samples.Num()?TEXT("RATE"):TEXT("NODE_MIX"));
        if (bIntent3435 && bLogFootContact3434) UE_LOG(LogTemp,Display,TEXT("[HumanFoot3435] GEN_SKIP id=%u why=RATE_MIX"),Id);
        return;
    }
    if (!bStableOrigin)
    {
        UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] SKIP id=%u why=TRANSITION"),Id);
        if (bIntent3435 && bLogFootContact3434) UE_LOG(LogTemp,Display,TEXT("[HumanFoot3435] GEN_SKIP id=%u why=TRANSITION"),Id);
        return;
    }
    TArray<FWeightedClip> Weighted;
    FPose Approx; float LW,RW;
    if (!ResolveTimingClips342241(Current,Weighted) || !BlendPose(Weighted,0.f,Approx,LW,RW))
    {
        Steering3434.bValid = false;
        UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] SKIP id=%u why=PROFILE"),Id);
        if (bIntent3435 && bLogFootContact3434) UE_LOG(LogTemp,Display,TEXT("[HumanFoot3435] GEN_SKIP id=%u why=PROFILE"),Id);
        return;
    }
    const float FitError=FeetRms342241(Approx,Live);
    int32 LeftAge,RightAge; ReadWindowEvidence34223(LeftAge,RightAge);
    UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] FIT id=%u rms=%.1f L=%.2f R=%.2f"),Id,FitError,LW,RW);
    UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] NOTIFY id=%u L=%d R=%d"),Id,LeftAge,RightAge);
    if (!FMath::IsFinite(FitError) || FitError>15.f)
    {
        Steering3434.bValid = false;
        UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] SKIP id=%u why=FIT"),Id);
        if (bIntent3435 && bLogFootContact3434) UE_LOG(LogTemp,Display,TEXT("[HumanFoot3435] GEN_SKIP id=%u why=FIT"),Id);
        return;
    }
    if (Now-LastTimingForecast342241<Interval || TimingForecasts342241.Num()>=4) return;
    LastTimingForecast342241=Now;
    if (!Applied3435.bActive) Steering3434.bValid = false;
    TArray<FSoccerBallTrajectorySample> BallSamples;
    constexpr float Horizon=.60f;
    if (!Ball342241->BuildDiagnosticTrajectory34224(Horizon,.02f,BallSamples))
    {
        UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] SKIP id=%u why=BALL"),Id);
        if (bIntent3435 && bLogFootContact3434) UE_LOG(LogTemp,Display,TEXT("[HumanFoot3435] GEN_SKIP id=%u why=BALL"),Id);
        return;
    }
    const FVector Vel=Character342241->GetVelocity();
    const auto O=SoccerLocomotionTiming342241::Predict(Weighted,MeshWorld,Character342241->GetActorForwardVector(),Vel,FloorZ,BallSamples,Horizon);
    UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] PLAN id=%u next=%.1f best=%.1f"),Id,O.Next*1000.f,O.BestTime*1000.f);
    UE_LOG(LogTemp,Display,TEXT("[LocoTime342241] NEAR id=%u side=%d d=%.1f lim=%.1f"),Id,O.Side,O.Distance,Ball342241->GetBallRadiusCm()+10.f);
    FTimingForecast342241 F;
    F.Id=Id; F.Clock=MoveTemp(Current); F.BallSamples=MoveTemp(BallSamples); F.MeshWorld=MeshWorld;
    F.ActorPosition=ActorPosition; F.Velocity=Vel; F.Revision=Revision;
    if (bLogLocomotionMovePlanner3431)
    {
        using namespace SoccerLocomotionMovePlanner3431;
        if (bCurrentMotion3431)
        {
            F.Motion3431=CurrentMotion3431;
            F.bMotion3431=true;
            const auto& M=F.Motion3431;
            const bool bReduced=bIntent3435 && !Applied3435.bActive && bUseDirectAutoPassSpeed3437 && FitError<=5.f && Now>=NextReducedTime3437;
            FBlendProfile3438 Profile;
            const bool bDynamic=bReduced && bUseDynamicBlend3438 && BuildBlendProfile3438(F.Clock,M.Velocity.Size2D(),Step,Profile);
            const auto Result=Search(M,MeshWorld,FloorZ,Weighted,F.BallSamples,Horizon,
                bIntent3435?&IntentDirection3435:nullptr,bReduced,bDynamic?&Profile:nullptr);
            if (bReduced && bUseDynamicBlend3438 && bLogFootContact3434)
                UE_LOG(LogTemp,Display,TEXT("[HumanFoot3438] SEARCH id=%u ready=%d anchors=%d n=%d covered=%d"),Id,bDynamic?1:0,Profile.Anchors.Num(),Result.DynamicTested3438,Result.DynamicCovered3438);
            UE_LOG(LogTemp,Display,TEXT("[LocoMove3431] START id=%u p=%.0f acc=%.0f cap=%.0f"),Id,M.Velocity.Size2D(),M.Acceleration.Size2D(),M.MaxSpeed);
            UE_LOG(LogTemp,Display,TEXT("[LocoMove3431] LIMIT id=%u a=%.0f b=%.0f turn=%.0f"),Id,M.MaxAcceleration,M.Brake,M.TurnRate);
            UE_LOG(LogTemp,Display,TEXT("[LocoMove3431] FRICTION id=%u f=%.2f brake=%.2f"),Id,M.Friction,M.BrakeFriction);
            UE_LOG(LogTemp,Display,TEXT("[LocoMove3431] COUNT id=%u n=%d valid=%d near=%d clear=%d"),Id,Result.Evaluated,Result.Valid,Result.Near,Result.ClearNear);
            LogCandidate3431(Id,TEXT("BASE"),Result.Baseline);
            LogCandidate3431(Id,TEXT("OBS"),Result.Observed);
            LogCandidate3431(Id,TEXT("BEST"),Result.Best);
            // Normal pursuit and full-speed steering retain priority.
            // Reduced input candidates are a conditional fallback, never a kick authorization.
            const auto& Candidate=Result.Direct3435.bValid?Result.Direct3435:Result.Reduced3437;
            if (Result.ReducedTested3437>0 && bLogFootContact3434)
                UE_LOG(LogTemp,Display,TEXT("[HumanFoot3437] SEARCH id=%u n=%d valid=%d frac=%.2f"),Id,
                    Result.ReducedTested3437,Result.ReducedValid3437,Result.Reduced3437.bValid?Result.Reduced3437.Command.SpeedFraction:0.f);
            if (bIntent3435 && !Applied3435.bActive)
            {
                const TCHAR* Why=FitError>5.f?TEXT("FIT"):
                    (Result.DirectBase3435.bValid || Result.DirectObserved3435.bValid || Result.DirectPursuit3435.bValid)?TEXT("BASE_CLEAR"):
                    !Candidate.bValid?TEXT("NO_STEER"):nullptr;
                if (Why)
                {
                    if (bLogFootContact3434)
                    {
                        UE_LOG(LogTemp,Display,TEXT("[HumanFoot3435] GEN_SKIP id=%u why=%s"),Id,Why);
                        if (!Candidate.bValid && FitError<=5.f && !Result.DirectBase3435.bValid &&
                            !Result.DirectObserved3435.bValid && !Result.DirectPursuit3435.bValid)
                        {
                            const auto& D=Result.Steer3436;
                            UE_LOG(LogTemp,Display,TEXT("[HumanFoot3436] NO_STEER id=%u n=%d eligible=%d near=%d clear=%d"),
                                Id,D.Bounded,D.Eligible,D.Near,D.Clear);
                            UE_LOG(LogTemp,Display,TEXT("[HumanFoot3436] ALT id=%u outside=%d reduced=%d wide=%d"),
                                Id,D.Outside,D.ReducedClear,D.WideClear);
                        }
                    }
                }
                else
                {
                    auto& S=Steering3434;
                    S.Ball=Ball342241; S.Direction=Candidate.Command.Direction.GetSafeNormal2D();
                    S.Origin=M.Origin; S.Velocity=M.Velocity; S.Yaw=M.Yaw; S.MaxSpeed=M.MaxSpeed;
                    S.BallPosition=BallPosition; S.BallVelocity=Ball342241->GetBallPhysicsVelocity();
                    S.Time=Now; S.ContactTime=Candidate.Time; S.Revision=Revision; S.Id=Id; S.Distance=Candidate.Distance; S.Side=Candidate.Side;
                    S.InputScale3437=Candidate.Command.SpeedFraction;
                    S.Motion3436=M; S.Clock3436=F.Clock; S.MeshWorld3436=MeshWorld;
                    S.BallSamples3436=F.BallSamples;
                    S.Blend3438=Candidate.Blend3438; S.Delay3438=Candidate.Delay3438;
                    if (S.Blend3438.Num()>0 && bLogFootContact3434)
                        UE_LOG(LogTemp,Display,TEXT("[HumanFoot3438] PLAN id=%u frac=%.2f ms=%.0f delay=%.0f"),Id,S.InputScale3437,S.ContactTime*1000.f,S.Delay3438*1000.f);
                    S.bValid=!S.Direction.IsNearlyZero();
                    if (S.bValid && bLogFootContact3434)
                    {
                        UE_LOG(LogTemp,Display,TEXT("[HumanFoot3435] PLAN id=%u ms=%.1f d=%.1f side=%d"),Id,Candidate.Time*1000.f,Candidate.Distance,Candidate.Side);
                        if (S.InputScale3437<.99f)
                            UE_LOG(LogTemp,Display,TEXT("[HumanFoot3437] PLAN id=%u frac=%.2f v0=%.0f hit=%.0f"),Id,S.InputScale3437,M.Velocity.Size2D(),Candidate.Contact.Velocity.Size2D());
                    }
                }
            }
            if (Result.Best.bValid)
            {
                const auto& B=Result.Best;
                UE_LOG(LogTemp,Display,TEXT("[LocoMove3431] CMD id=%u mode=%d frac=%.2f"),Id,static_cast<int32>(B.Command.Mode),B.Command.SpeedFraction);
                UE_LOG(LogTemp,Display,TEXT("[LocoMove3431] DIR id=%u x=%.3f y=%.3f"),Id,B.Command.Direction.X,B.Command.Direction.Y);
                UE_LOG(LogTemp,Display,TEXT("[LocoMove3431] HIT id=%u p=%.0f yaw=%.1f adv=%.0f"),Id,B.Contact.Velocity.Size2D(),YawDelta(M.Yaw,B.Contact.Yaw),B.Advance);
            }
        }
        else
        {
            UE_LOG(LogTemp,Display,TEXT("[LocoMove3431] SKIP id=%u why=MOTION"),Id);
            if (bIntent3435 && bLogFootContact3434) UE_LOG(LogTemp,Display,TEXT("[HumanFoot3435] GEN_SKIP id=%u why=MOTION"),Id);
        }
    }
    TimingForecasts342241.Add(MoveTemp(F));
}
