#include "SoccerLocomotionContact34223Component.h"
#include "SoccerBall.h"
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
        if (!ReadFoot34223(LocoMesh34223, Side, Foot, Toe)) { Prev.bValid = false; continue; }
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
        Prev.MidWorld = Mid;
        Prev.MidLocal = LocalMid;
        Prev.Time = Now;
        Prev.bValid = true;
    }
}
