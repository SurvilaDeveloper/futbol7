#include "SoccerLocomotionContact34223Component.h"
#include "SoccerBall.h"
#include "SoccerTurnPlanner3422.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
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
    for (int32 Side = 0; Side < 2; ++Side)
    {
        FVector Foot, Toe;
        auto& Prev = PreviousFeet34223[Side];
        if (!ReadFoot34223(LocoMesh34223, Side, Foot, Toe)) { Prev.bValid = false; SweepHistory34224[Side].bValid = false; continue; }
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
}

void USoccerLocomotionContact34223Component::ResetPrediction34224()
{
    SweepHistory34224[0].bValid = SweepHistory34224[1].bValid = false;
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
