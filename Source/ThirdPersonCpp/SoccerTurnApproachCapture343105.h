#pragma once

#include "SoccerTurnApproachPlanner343101.h"

class ACharacter;
class ASoccerBall;
class UAnimMontage;

// Shared observation adapter for human and AI characters. The caller sets the
// family/target/contact policy on FInput; only the live movement, transform,
// authored timing/geometry and reference direction are populated here.
// No movement, ownership, timers, montage playback or ball impulses.
namespace SoccerTurnApproachCapture343105
{
    bool Capture(const ACharacter* Character, const ASoccerBall* Ball,
        UAnimMontage* Montage, float Marker, float AuthoredHit, const FVector& Direction,
        SoccerTurnApproachPlanner343101::FInput& In, const TCHAR** OutFailure = nullptr);

    // Fresh diagnostic samples, not the live cached trajectory. The caller
    // chooses the horizon and owns the output array; the search validates the
    // clean ground prefix and any stopped-ball continuation.
    bool CaptureTrajectory(const ASoccerBall* Ball, float Horizon,
        TArray<FSoccerBallTrajectorySample>& Samples);
}
