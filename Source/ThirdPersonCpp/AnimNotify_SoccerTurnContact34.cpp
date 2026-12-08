#include "AnimNotify_SoccerTurnContact34.h"
#include "SoccerAICharacter.h"
#include "ThirdPersonCppCharacter.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

UAnimNotify_SoccerTurnContact34::UAnimNotify_SoccerTurnContact34(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    bIsNativeBranchingPoint = true;
}

FString UAnimNotify_SoccerTurnContact34::GetNotifyName_Implementation() const
{
    return TEXT("Soccer Turn Contact 34");
}

void UAnimNotify_SoccerTurnContact34::BranchingPointNotify(FBranchingPointNotifyPayload& BranchingPointPayload)
{
    if (!IsInGameThread()) return;
    USkeletalMeshComponent* NotifyMesh = BranchingPointPayload.SkelMeshComponent;
    UAnimMontage* NotifyMontage = Cast<UAnimMontage>(BranchingPointPayload.SequenceAsset);
    if (!IsValid(NotifyMesh) || !IsValid(NotifyMontage) ||
        !NotifyMesh->GetWorld() || !NotifyMesh->GetWorld()->IsGameWorld()) return;
    if (ASoccerAICharacter* Bot34 = Cast<ASoccerAICharacter>(NotifyMesh->GetOwner()))
        Bot34->HandleTurnContactNotify34(NotifyMesh, NotifyMontage, BranchingPointPayload.MontageInstanceID);
    else if (AThirdPersonCppCharacter* Human34 = Cast<AThirdPersonCppCharacter>(NotifyMesh->GetOwner()))
        Human34->HandleHumanTurnContactNotify34(NotifyMesh, NotifyMontage, BranchingPointPayload.MontageInstanceID);
}

float UAnimNotify_SoccerTurnContact34::ResolveImpactDelay(UAnimMontage* Montage,
    bool bEnabled, float Legacy, bool& bOutNotify, float& OutMarkerTime)
{
    bOutNotify = false;
    OutMarkerTime = -1.f;
    if (!bEnabled || !IsValid(Montage) ||
        !FMath::IsFinite(Montage->RateScale) || Montage->RateScale <= KINDA_SMALL_NUMBER)
        return Legacy;
    int32 MarkerCount = 0;
    float MarkerTime = -1.f;
    for (const FAnimNotifyEvent& Event : Montage->Notifies)
    {
        if (Cast<UAnimNotify_SoccerTurnContact34>(Event.Notify))
        {
            ++MarkerCount;
            MarkerTime = Event.GetTriggerTime();
        }
    }
    // A marker at zero can run before the montage instance is captured.
    // Reject ambiguous, non-finite and end-of-montage markers as well.
    if (MarkerCount != 1 || !FMath::IsFinite(MarkerTime) ||
        MarkerTime < 0.020f || MarkerTime >= Montage->GetPlayLength() - 0.005f)
        return Legacy;
    OutMarkerTime = MarkerTime;
    bOutNotify = true;
    return MarkerTime / Montage->RateScale;
}
