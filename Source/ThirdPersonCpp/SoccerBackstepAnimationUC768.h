#pragma once
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "SoccerBackstepUC768.h"

// One handle per character. Never stop an unrelated montage.
namespace SoccerBackstepUC768
{
    inline UAnimMontage* Start(USkeletalMeshComponent* Mesh,UAnimSequence* Sequence)
    {
        auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
        if (!Anim || Anim->IsAnyMontagePlaying() || !IsValid(Sequence) ||
            Sequence->HasRootMotion() || !Mesh->SkeletalMesh || !Sequence->GetSkeleton() ||
            Sequence->GetSkeleton()!=Mesh->SkeletalMesh->Skeleton || !(Sequence->RateScale>0.f))
            return nullptr;
        return Anim->PlaySlotAnimationAsDynamicMontage(Sequence,FName(TEXT("DefaultSlot")),
            .10f,.10f,.1f,1000,-1.f,0.f);
    }
    inline void Stop(USkeletalMeshComponent* Mesh,TWeakObjectPtr<UAnimMontage>& Handle)
    {
        auto* Clip=Handle.Get();
        Handle.Reset();
        auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
        if (Clip && Anim && Anim->Montage_IsPlaying(Clip)) Anim->Montage_Stop(.10f,Clip);
    }
    inline float Sync(UAnimInstance* Anim,UAnimMontage* Clip,float Measured,float Reference)
    {
        const float Scale=Rate(Measured,Reference);
        if (Anim && Clip) Anim->Montage_SetPlayRate(Clip,Scale);
        return Scale;
    }

    // The caller owns the rotation lease and restores it at its next tick.
    // Forward is the intended facing, independent of the requested velocity.
    template<class TLease>
    inline void Drive(ACharacter& Player,UCharacterMovementComponent& Move,TLease& Lease,
        const FVector& Forward,const FVector& Right,const FStep& Step,float Remaining,float Dt)
    {
        if (!(Dt>0.f && Remaining>0.f && Step.Cap>0.f)) return;
        if (!Lease.bBorrowed)
        {
            Lease.bOrient=Move.bOrientRotationToMovement;
            Lease.bDesired=Move.bUseControllerDesiredRotation;
            Lease.PreviousMax=Move.MaxWalkSpeed;
            Lease.bBorrowed=true;
        }
        Move.bOrientRotationToMovement=false;
        Move.bUseControllerDesiredRotation=false;
        Lease.Cap=FMath::Min(Step.Cap,Remaining/Dt);
        Move.MaxWalkSpeed=Lease.Cap;
        Player.ConsumeMovementInputVector();
        Player.AddMovementInput(Forward*Step.Forward+Right*Step.Right,1.f);
        const float Yaw=FMath::FixedTurn(Player.GetActorRotation().Yaw,Forward.Rotation().Yaw,Dt*180.f);
        Player.SetActorRotation(FRotator(0.f,Yaw,0.f));
    }
}
