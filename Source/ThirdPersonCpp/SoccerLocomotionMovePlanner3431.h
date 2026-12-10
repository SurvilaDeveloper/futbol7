#pragma once

#include "CoreMinimal.h"
#include "SoccerLocomotionTiming342241.h"

// Shared planar shadow planner. No UObject ownership, inputs, moves or ball impulses.
// Seconds, cm, cm/s, degrees. Motion is conditional on frozen animation weights/rates.
namespace SoccerLocomotionMovePlanner3431
{
    enum class EMode : uint8 { Constant, Observed, Steer, Brake };
    struct FInput
    {
        FVector Origin=FVector::ZeroVector, Velocity=FVector::ZeroVector, Acceleration=FVector::ZeroVector;
        float Yaw=0.f, MaxSpeed=0.f, MaxAcceleration=0.f, Brake=0.f;
        float MinAnalogSpeed3437=0.f;
        float Friction=0.f, BrakeFriction=0.f, TurnRate=0.f;
        float CapsuleRadius=0.f, HalfHeight=0.f, BallRadius=0.f;
        bool bOrientToMovement=true;
    };
    struct FCommand
    {
        EMode Mode=EMode::Constant;
        FVector Direction=FVector::ZeroVector;
        float SpeedFraction=1.f;
        bool bAnalog3437=false; // gameplay input magnitude, not a persistent MaxWalkSpeed change
    };
    struct FState
    {
        FVector Position=FVector::ZeroVector, Velocity=FVector::ZeroVector;
        float Yaw=0.f;
    };
    struct FCandidate
    {
        FCommand Command;
        FState Contact;
        float Time=-1.f, Distance=-1.f, Advance=0.f, Score=0.f;
        int32 Side=INDEX_NONE;
        bool bValid=false, bNear=false, bBodyRisk=false;
    };
    struct FSteerDiagnostics3436
    {
        int32 Bounded=0, Eligible=0, Near=0, Clear=0, Outside=0;
        int32 ReducedClear=0, WideClear=0;
    };
    struct FResult
    {
        FCandidate Baseline, Observed, Best;
        FCandidate Direct3435, DirectBase3435, DirectObserved3435, DirectPursuit3435;
        FCandidate Reduced3437;
        int32 ReducedTested3437=0, ReducedValid3437=0;
        int32 Evaluated=0, Valid=0, Near=0, ClearNear=0;
        FSteerDiagnostics3436 Steer3436;
    };
    bool ValidInput(const FInput& In);
    float YawDelta(float A,float B);
    FVector RotateYaw(const FVector& V,float Degrees);
    FState Start(const FInput& In);
    void Step(const FInput& In,const FCommand& C,float Dt,FState& State);
    FState Simulate(const FInput& In,const FCommand& C,float T);
    FVector MovePoint(const FInput& In,const FState& State,const FVector& WorldAtOrigin);
    FResult Search(const FInput& In,const FTransform& MeshWorld,float FloorZ,
        const TArray<SoccerLocomotionTiming342241::FWeightedClip>& Clips,
        const TArray<FSoccerBallTrajectorySample>& BallSamples,float Horizon,
        const FVector* DirectReference3435=nullptr, bool bTryReduced3437=false);
}
