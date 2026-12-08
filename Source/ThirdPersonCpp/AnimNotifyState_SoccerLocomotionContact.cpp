#include "AnimNotifyState_SoccerLocomotionContact.h"
#include "SoccerLocomotionContact34223Component.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"

namespace
{
    USoccerLocomotionContact34223Component* FindContactObserver34223(USkeletalMeshComponent* InMesh)
    {
        if (!IsValid(InMesh) || !InMesh->GetWorld() || !InMesh->GetWorld()->IsGameWorld()) return nullptr;
        AActor* Character34223 = InMesh->GetOwner();
        return IsValid(Character34223)
            ? Character34223->FindComponentByClass<USoccerLocomotionContact34223Component>() : nullptr;
    }
}

FString UAnimNotifyState_SoccerLocomotionContact::GetNotifyName_Implementation() const
{
    return Foot == ESoccerLocomotionContactFoot::Left
        ? TEXT("Soccer Contact L") : TEXT("Soccer Contact R");
}

void UAnimNotifyState_SoccerLocomotionContact::NotifyBegin(USkeletalMeshComponent* MeshComp,
    UAnimSequenceBase* Animation, float TotalDuration)
{
    if (auto* Observer34223 = FindContactObserver34223(MeshComp))
        Observer34223->ObserveWindow34223(MeshComp, Animation, this, Foot, true);
}

void UAnimNotifyState_SoccerLocomotionContact::NotifyTick(USkeletalMeshComponent* MeshComp,
    UAnimSequenceBase* Animation, float FrameDeltaTime)
{
    if (auto* Observer34223 = FindContactObserver34223(MeshComp))
        Observer34223->ObserveWindow34223(MeshComp, Animation, this, Foot, false);
}

void UAnimNotifyState_SoccerLocomotionContact::NotifyEnd(USkeletalMeshComponent* MeshComp,
    UAnimSequenceBase* Animation)
{
    if (auto* Observer34223 = FindContactObserver34223(MeshComp))
        Observer34223->CloseWindow34223(MeshComp, Animation, this);
}
