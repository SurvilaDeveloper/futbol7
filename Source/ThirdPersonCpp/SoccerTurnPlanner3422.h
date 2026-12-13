#pragma once

#include "CoreMinimal.h"
#include "SoccerInterceptionTypes.h"

class AActor;
class ASoccerBall;
class UAnimMontage;
class USkeletalMeshComponent;

// Shared, observational planner. No controller, movement or kick side effects.
// All distances are cm, times are game seconds, rates are montage multipliers.
namespace SoccerTurnPlanner3422
{
    struct FInput
    {
        FTransform Actor = FTransform::Identity;
        FVector Velocity = FVector::ZeroVector;
        FVector Direction = FVector::ZeroVector;
        FVector Feet[4] = {FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector};
        float AuthoredHit = 0.f; // marker / montage RateScale
        float AuthoredDuration = 0.f; // length / montage RateScale
        float Brake = 0.f;
        float QuickTime = 0.f;
        float QuickDegrees = 0.f;
        float Agility = 1.f;
        float Frame = 0.f;
        float Rate = 1.f;
        float MaxRate = 1.f;
        float ContactDistance = 0.f; // ball radius + provisional foot thickness/tolerance
        bool bStrong = false;
        bool bSyncBrakeToContact3431053852 = false; // human opt-in
    };

    struct FCandidate
    {
        bool bValid = false;
        bool bNear = false;
        int32 Side = INDEX_NONE;
        float Rate = 1.f;
        float Wait = 0.f;
        float BrakeScale = 1.f;
        float Hit = 0.f;
        float BrakeTime = 0.f;
        float BrakeReference3431053852 = 0.f;
        float Worst[2] = {-1.f,-1.f};
        float AtHit[2] = {-1.f,-1.f};
        float Score = 0.f;
    };

    struct FSnapshot
    {
        bool bValid = false;
        uint32 Id = 0;
        TWeakObjectPtr<ASoccerBall> Ball;
        FInput Input;
        TArray<FSoccerBallTrajectorySample> Samples;
        FCandidate Baseline;
        FCandidate Best;
        int32 Evaluated = 0;
        int32 Near = 0;
    };

    bool SampleBall(const TArray<FSoccerBallTrajectorySample>& Samples, float T, FVector& Out);
    float PredictYaw(const FInput& In, const FCandidate& Candidate, float T);
    FVector PredictPlayer(const FInput& In, const FCandidate& Candidate, float T);
    float SegmentDistance(const FVector& Ball, const FVector& Foot, const FVector& Toe);
    FCandidate Evaluate(const FInput& In, const TArray<FSoccerBallTrajectorySample>& Samples,
        float Rate, float Wait, float BrakeScale);
    bool Search(FSnapshot& State);
    bool Capture(FSnapshot& State, const AActor* Owner, USkeletalMeshComponent* TurnMesh,
        UAnimMontage* Montage, float Marker, ASoccerBall* Ball, uint32 Id, const FInput& In);
    void ReportImpact(const FSnapshot& State, const AActor* Owner, const ASoccerBall* Ball,
        uint32 Id, float Elapsed, bool bNotify);
}
