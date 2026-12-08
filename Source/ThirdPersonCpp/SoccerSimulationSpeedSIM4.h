#pragma once

#include "CoreMinimal.h"

// Pure SIM4 speed policy. Never changes a game/physics DeltaTime or a clock.
namespace SoccerSimulationSpeedSIM4
{
    inline float RequestedRate(float Value)
    {
        return FMath::IsFinite(Value) ? FMath::Clamp(Value, 1.f, 4.f) : 1.f;
    }

    inline float FrameBudget(float Milliseconds)
    {
        return (FMath::IsFinite(Milliseconds) ? FMath::Clamp(Milliseconds, 40.f, 100.f) : 60.f) * 0.001f;
    }

    inline float SafeRate(float Requested, float BudgetSeconds, float UndilatedSeconds)
    {
        Requested = RequestedRate(Requested);
        if (!FMath::IsFinite(BudgetSeconds) || BudgetSeconds <= 0.f ||
            !FMath::IsFinite(UndilatedSeconds) || UndilatedSeconds <= 0.f)
            return 1.f;
        const float Limit = FMath::Clamp(BudgetSeconds / UndilatedSeconds, 1.f, Requested);
        // Round down to a 0.05 step. The request itself remains an upper bound.
        return FMath::Min(Requested, FMath::Max(1.f, FMath::FloorToInt(Limit * 20.f + 0.0001f) * 0.05f));
    }

    inline float NextRate(float Current, float Safe, bool bMayRaise)
    {
        Current = RequestedRate(Current);
        Safe = RequestedRate(Safe);
        if (Safe < Current) return Safe;
        return bMayRaise ? FMath::Min(Safe, Current + 0.25f) : Current;
    }
}

// Runtime only; no serialization and no shared state across PIE worlds.
struct FSimulationSpeedRuntimeSIM4
{
    bool bActive = false;
    bool bCanControl = false;
    bool bOwnRate = false;
    bool bGuard = true;
    bool bPreviousPaused = true;
    float Requested = 1.f;
    float BudgetSeconds = 0.060f;
    float OriginalRate = 1.f;
    float AppliedRate = 1.f;
    float MinRate = 1.f;
    float MaxRate = 1.f;
    float PeakRawSeconds = 0.f;
    float MaxFrameSeconds = 0.f;
    double StartReal = 0.0;
    double StartWorld = 0.0;
    double LastReal = 0.0;
    double LastReportReal = 0.0;
    double WindowReal = 0.0;
    double NextRaiseReal = 0.0;
    double ActiveRealSeconds = 0.0;
    double SampleWorldSeconds = 0.0;
    int32 Frames = 0;
    int32 OverBudgetFrames = 0;
    int32 Reductions = 0;
};
