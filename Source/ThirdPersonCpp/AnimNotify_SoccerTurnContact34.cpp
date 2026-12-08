#include "AnimNotify_SoccerTurnContact34.h"
#include "SoccerAICharacter.h"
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
}
