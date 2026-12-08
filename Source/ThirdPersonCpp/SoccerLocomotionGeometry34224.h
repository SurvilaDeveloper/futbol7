#pragma once
#include "CoreMinimal.h"
#include "SoccerInterceptionTypes.h"

class AActor;
class UAnimSequenceBase;
class USkeletalMeshComponent;

// Purely observational source geometry. Times in game seconds, distances in cm.
namespace SoccerLocomotionGeometry34224
{
    struct FPose
    {
        FVector Point[4] = {FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector};
    };
    struct FWindow
    {
        float Start = 0.f, End = 0.f;
        int32 Side = 0;
    };
    struct FClip
    {
        TWeakObjectPtr<UAnimSequenceBase> Source;
        float Length = 0.f;
        TArray<FPose> Poses; // uniform sampling, including both endpoints
        TArray<FWindow> Windows;
        bool bValid = false, bLoopContinuous = true;
    };
    struct FFit
    {
        float Phase = -1.f, Error = -1.f, Alternative = -1.f;
        bool bAmbiguous = false;
    };
    struct FSweep
    {
        float Distance = -1.f, Alpha = 0.f, Bound = 0.f;
    };
    struct FOpportunity
    {
        float Next = -1.f, BestTime = -1.f, Distance = -1.f, Advance = 0.f;
        int32 Side = INDEX_NONE;
    };
    bool Build(FClip& Out, UAnimSequenceBase* Source, USkeletalMeshComponent* InMesh, const AActor* InActor);
    float Wrap(float Time, float Length);
    int32 Mask(const FClip& Clip, float Phase);
    bool Sample(const FClip& Clip, float Phase, FPose& Out);
    FFit Fit(const FClip& Clip, const FPose& LiveMesh, int32 RequiredMask);
    FSweep Sweep(const FVector& Ball0, const FVector& Foot0, const FVector& Toe0,
        const FVector& Ball1, const FVector& Foot1, const FVector& Toe1);
    FOpportunity Predict(const FClip& Clip, float Phase, float Rate, const FTransform& MeshWorld,
        const FVector& Forward, const FVector& PlayerVelocity, float FloorZ,
        const TArray<FSoccerBallTrajectorySample>& BallSamples, float Horizon, float MaxHeight, float MinAdvance);
}
