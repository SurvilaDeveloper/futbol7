#pragma once

#include "CoreMinimal.h"
#include "SoccerLocomotionGeometry34224.h"

class UAnimInstance;
class UAnimationAsset;

// Read-only diagnostic: engine sample clocks, fixed-weight geometry approximation.
namespace SoccerLocomotionTiming342241
{
    struct FClockSample
    {
        TWeakObjectPtr<UAnimSequenceBase> Source;
        int32 Index = INDEX_NONE;
        float Phase = 0.f, Length = 0.f, Weight = 0.f, Rate = -1.f;
    };
    struct FClock
    {
        TWeakObjectPtr<UAnimInstance> Instance;
        TWeakObjectPtr<UAnimationAsset> Player;
        UPTRINT PlayerKey = 0; // identity only; never dereferenced after capture
        uint64 Frame = 0;
        float Time = 0.f, NodeWeight = 0.f, OtherWeight = 0.f, ConfiguredRate = 0.f;
        bool bLoop = false, bPerBone = false, bBlend = false;
        TArray<FClockSample> Samples;
    };
    struct FWeightedClip
    {
        const SoccerLocomotionGeometry34224::FClip* Clip = nullptr; // local, never stored across ticks
        float Phase = 0.f, Rate = -1.f, Weight = 0.f;
        bool bLoop = false;
    };
    bool ReadClock(UAnimInstance* Instance, uint64 Frame, float Now, FClock& Out);
    const FClockSample* FindSample(const FClock& Clock,const FClockSample& Sample);
    bool SamePlayer(const FClock& A,const FClock& B);
    // 0: stable; 1: source/weight change; 2: missing rate or phase discontinuity.
    int32 Continuity(const FClock& From,const FClock& To,float Dt);
    // Phase in sequence seconds, dt in game seconds. A negative result is unavailable.
    float MeasuredRate(float Previous, float Current, float Length, float Dt, bool bLoop);
    float PhaseError(float A, float B, float Length, bool bLoop);
    bool BlendPose(const TArray<FWeightedClip>& Clips, float Ahead,
        SoccerLocomotionGeometry34224::FPose& Out, float& LeftWeight, float& RightWeight);
    SoccerLocomotionGeometry34224::FOpportunity Predict(const TArray<FWeightedClip>& Clips,
        const FTransform& MeshWorld, const FVector& Forward, const FVector& Velocity, float FloorZ,
        const TArray<FSoccerBallTrajectorySample>& BallSamples, float Horizon);
}
