#pragma once

#include "CoreMinimal.h"

// Physical setup extracted from Start/UpdateHumanDribbleReposition.
// No navigation, animation, possession or kick side effects.
namespace SoccerAutoPassRecovery34310536
{
    inline float ChooseSide(const FVector& Player, const FVector& Ball,
        const FVector& Direction, const FVector& ActorRight)
    {
        const FVector Right = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal();
        const float Lateral = FVector::DotProduct(Player-Ball, Right);
        if (FMath::Abs(Lateral)>2.f) return Lateral>0.f?1.f:-1.f;
        return FVector::DotProduct(ActorRight.GetSafeNormal2D(),Right)>=0.f?1.f:-1.f;
    }
    // Human default physical possession envelope, used for setup waypoints only.
    constexpr float DefaultSetupRadius=145.f;
    struct FSetup
    {
        FVector Direction = FVector::ZeroVector;
        FVector Target = FVector::ZeroVector;
        FVector MoveDirection = FVector::ZeroVector;
        float Acceptance = 18.f;
        float Forward = 0.f;
        float Lateral = 0.f;
        bool bValid = false;
        bool bReady = false;
        bool bSide = false;
    };
    inline FSetup Plan(const FVector& Player, const FVector& Ball, const FVector& Requested,
        float SideSign, float MaximumControlDistance, float Behind=65.f, float Clearance=58.f, float Acceptance=18.f)
    {
        FSetup R;
        R.Direction=Requested.GetSafeNormal2D();
        if (R.Direction.IsNearlyZero() || R.Direction.ContainsNaN() || Player.ContainsNaN() || Ball.ContainsNaN()) return R;
        R.bValid=true;
        const FVector Right=FVector::CrossProduct(FVector::UpVector,R.Direction).GetSafeNormal();
        R.Acceptance=FMath::Max(1.f,Acceptance);
        const float Radius=FMath::Max(1.f,MaximumControlDistance-R.Acceptance);
        const float BehindDistance=FMath::Clamp(Behind,1.f,Radius);
        const float SideClearance=FMath::Clamp(Clearance,1.f,FMath::Sqrt(FMath::Max(1.f,FMath::Square(Radius)-FMath::Square(BehindDistance))));
        R.Forward=FVector::DotProduct(Ball-Player,R.Direction);
        R.Lateral=FVector::DotProduct(Player-Ball,Right);
        const bool bDeep=R.Forward>=BehindDistance-R.Acceptance;
        R.bReady=bDeep && FMath::Abs(R.Lateral)<=R.Acceptance;
        if (R.bReady) return R;
        const float Sign=SideSign>=0.f?1.f:-1.f;
        R.bSide=!bDeep && FMath::Abs(R.Lateral)<SideClearance;
        if (R.bSide)
        {
            R.MoveDirection=Right*Sign;
            R.Target=Player+R.MoveDirection*SideClearance;
        }
        else
        {
            R.Target=Ball-R.Direction*BehindDistance;
            R.Target.Z=Player.Z;
            if (!bDeep) R.Target+=Right*Sign*SideClearance;
            R.MoveDirection=(R.Target-Player).GetSafeNormal2D();
        }
        return R;
    }
    inline bool TryBeginRetry(float Now,float& Until,int32& Count)
    {
        if (Until<0.f) { Until=Now+1.6f; Count=0; }
        if (Count>=2 || Now>=Until) return false;
        ++Count;
        return true;
    }
    inline bool SlowContactWait(float Now,float PlayerSpeed,float BallSpeed,float& Wait)
    {
        if (PlayerSpeed<220.f && BallSpeed<220.f)
        {
            if (Wait<0.f) Wait=Now;
            if (Now-Wait>=.30f) { Wait=-1.f; return true; }
        }
        else Wait=-1.f;
        return false;
    }
}
