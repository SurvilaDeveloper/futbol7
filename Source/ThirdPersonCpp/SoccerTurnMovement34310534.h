#pragma once

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "SoccerTurnPhysics341.h"

// Identical physical execution for either character. The caller owns the
// action lifetime, success gate and permitted resume speed. No ball writes,
// navigation, montage logic or controller-specific decisions here.
namespace SoccerTurnMovement34310534
{
    inline float Apply(ACharacter& Character, bool bStrong, bool bContactSucceeded,
        float Initial, float Resume, float Elapsed, float Brake, float Total, float HitElapsed,
        const FVector& Incoming, const FVector& Outgoing, float BrakeReference3431053852 = 0.f)
    {
        UCharacterMovementComponent* Move = Character.GetCharacterMovement();
        if (!Move) return 0.f;
        const float Speed = bContactSucceeded
            ? SoccerTurnPhysics341::AccelSpeed(Resume, Elapsed - HitElapsed, Total - HitElapsed, bStrong)
            : SoccerTurnPhysics341::BrakeSpeed(Initial, Elapsed, Brake, bStrong, BrakeReference3431053852);
        const FVector Direction = bContactSucceeded ? Outgoing : Incoming;
        Character.ConsumeMovementInputVector();
        const FVector Velocity = Direction.GetSafeNormal2D() * Speed;
        Move->Velocity = FVector(Velocity.X, Velocity.Y, Move->Velocity.Z);
        return Speed;
    }
}
