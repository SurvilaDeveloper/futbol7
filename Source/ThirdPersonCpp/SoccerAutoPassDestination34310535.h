#pragma once

#include "CoreMinimal.h"

class ASoccerBall;
struct FSoccerBallTrajectorySample;

// Pure prediction and destination bookkeeping. No possession, rule, input,
// animation or navigation side effects. Both adapters use the same decisions.
namespace SoccerAutoPassDestination34310535
{
    struct FPreview
    {
        float Best = TNumericLimits<float>::Max();
        float End = TNumericLimits<float>::Max();
        bool bArrival = false;
        bool bComplete = false;
        float EntrySpeed = TNumericLimits<float>::Max();
        bool bCleanGroundPath = true;
    };
    struct FInput
    {
        FVector Target = FVector::ZeroVector;
        FVector Player = FVector::ZeroVector;
        float Cap = 1.f;
        float Reach = 92.f;
        float Arrival = 120.f;
        float GroundZ = 0.f;
        float MinHeight = -15.f;
        float MaxHeight = 82.f;
        float StopSpeed = 120.f;
        float RawTargetInput = 2200.f;
        float MinTravelTime = .7f;
        float MaxTravelTime = 2.5f;
        bool bCanPredict = true;
        // Opt-in for the AI experiment; human defaults to the old policy.
        bool bPreferSettledRolling343105381 = false;
        bool bUseTwoPhase343105383 = false;
    };
    struct FUpdate
    {
        float Distance = 0.f;
        float Speed = 0.f;
        bool bEntered = false;
        bool bExited = false;
        bool bForecast = false;
        bool bValid = false;
        bool bStall = false;
        bool bUsedTwoPhase343105383 = false;
        FPreview Preview;
    };
    struct FChoice
    {
        FPreview TargetPreview, RollingPreview;
        bool bRolling = false;
        float Input = 0.f;
        bool bProgress = false;
        bool bPreferredRolling343105381 = false;
        bool bUsedTwoPhase343105383 = false;
    };
    struct FState
    {
        float NextForecast = -1.f;
        int32 Revision = -1;
        bool bNeedsCorrection = false;
        float BestDistance = -1.f;
        float ProgressTime = -1.f;
        float ContactWait = -1.f;
        float NextCorrection = -1.f;
        int32 CorrectionCount = 0;
        void Reset() { *this = FState(); }
        FUpdate Update(const ASoccerBall& Ball, const FInput& In, float Now, bool& bFinished);
        void MarkCorrection() { NextForecast = -1.f; bNeedsCorrection = false; ++CorrectionCount; }
    };
    FPreview Evaluate(const TArray<FSoccerBallTrajectorySample>& Samples,
        const FVector& Target, const FVector& Player, float Cap, float Reach, float Arrival,
        float GroundZ, float MinHeight, float MaxHeight, float StopSpeed);
    bool NeedsCorrection(bool bValid, const FPreview& Preview, bool bSlowGround, bool bToward, float Distance);
    float RollingInputForDistance(float Distance, float Damping, float Scale, float StopSpeed, float Cap);
    FChoice Choose(const ASoccerBall& Ball, const FInput& In);
}
