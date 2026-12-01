#pragma once
#include "CoreMinimal.h"

namespace SoccerPassShared
{
    // PasesBots5.3: only associate a physical plan with a nearby tactical sample.
    // A distant or differently timed contact is not evidence for this reception.
    inline bool IsAerialGeometryMatch53(float ContactTime, float SampleTime,
        float DistanceXY, float Radius)
    {
        return FMath::IsFinite(ContactTime) && FMath::IsFinite(SampleTime) &&
            FMath::IsFinite(DistanceXY) && DistanceXY >= 0.0f &&
            FMath::Abs(ContactTime - SampleTime) <= 0.25f &&
            DistanceXY <= FMath::Min(180.0f, FMath::Max(0.0f, Radius));
    }

    inline float AerialGeometryDeficit53(float ApproximateDeficit, bool bMatched)
    {
        // Absence of a plan in the coarse preview is not proof of impossibility.
        // Keep the previous estimate and add only a modest minimum preference.
        return bMatched ? 0.0f : FMath::Max(0.12f, ApproximateDeficit);
    }

    inline float StandingAlternativeContactTime53(float Ideal, float WindowEdge)
    {
        return 0.5f * (Ideal + WindowEdge);
    }

    // PasesBots5.2: preparation time is part of the aerial reception, not a
    // new physical contact window. Deficit in seconds; no random sampling.
    inline float AerialPreparationDeficit52(float BallTime, float IdealTime,
        float WindowStart, float WindowEnd, float MaxLate, float SettleTime,
        float ArrivalTime, float ContactDelay)
    {
        if (!FMath::IsFinite(ArrivalTime) || WindowEnd <= WindowStart ||
            IdealTime < WindowStart || IdealTime > WindowEnd) return 1.0f;
        const float EarliestContact = FMath::Max(WindowStart, IdealTime - FMath::Max(0.0f, MaxLate));
        const float LatestArrival = FMath::Max(0.0f, BallTime - IdealTime - FMath::Max(0.0f, SettleTime));
        // Match the standing planner's existing 40 ms preparation tolerance.
        return FMath::Max(0.0f, FMath::Max(EarliestContact - BallTime,
            ArrivalTime - LatestArrival - FMath::Max(0.0f, ContactDelay) - 0.04f));
    }

    inline bool CanQueueDuringMontageTail52(float Remaining, float StartDelay, float MaxTail)
    {
        return FMath::IsFinite(Remaining) && Remaining >= 0.0f &&
            Remaining <= FMath::Max(0.0f, MaxTail) && StartDelay >= Remaining + 0.03f;
    }

    // PasesBots4.1: match referee geometry, including its existing tolerance.
    // Positive margin means beyond all three reference lines; target is irrelevant.
    inline float OffsideProgressMargin(float ReceiverProgress, float BallProgress,
        float DefenderProgress, float MidfieldProgress, float Tolerance)
    {
        return ReceiverProgress - (FMath::Max(MidfieldProgress, FMath::Max(BallProgress, DefenderProgress)) + Tolerance);
    }

    // High anticipation projects the entire available preparation interval.
    // Current position is always checked exactly, independently of the profile.
    inline float OffsidePredictionTime(float ContactDelay, float MaxPredictionTime, float Anticipation)
    {
        return FMath::Clamp(ContactDelay, 0.0f, FMath::Clamp(MaxPredictionTime, 0.0f, 1.0f)) *
            (0.5f + 0.5f * FMath::Clamp(Anticipation, 0.0f, 1.0f));
    }

    // PasesBots4.2: off-ball perception, not a referee decision or a movement buff.
    struct FOffsideRecoveryPolicy
    {
        float ReactionDelay;
        float RecognitionMargin;
        float PredictionTime;
        float RecoveryBuffer;
        float LateralSearchDistance;
    };

    inline FOffsideRecoveryPolicy BuildOffsideRecoveryPolicy(float Positioning, float Anticipation,
        float Decision, float Vision, float Creativity)
    {
        Positioning = FMath::Clamp(Positioning, 0.0f, 1.0f);
        Anticipation = FMath::Clamp(Anticipation, 0.0f, 1.0f);
        Decision = FMath::Clamp(Decision, 0.0f, 1.0f);
        Vision = FMath::Clamp(Vision, 0.0f, 1.0f);
        Creativity = FMath::Clamp(Creativity, 0.0f, 1.0f);
        const float Reading = 0.50f * Positioning + 0.25f * Anticipation + 0.15f * Decision + 0.10f * Vision;
        FOffsideRecoveryPolicy P;
        P.ReactionDelay = FMath::Lerp(0.65f, 0.12f, Reading);
        P.RecognitionMargin = FMath::Lerp(85.0f, 0.0f, Reading);
        P.PredictionTime = FMath::Lerp(0.08f, 0.38f, 0.70f * Anticipation + 0.30f * Positioning);
        // Better positioning permits a smaller cushion; slow readers retreat farther once aware.
        P.RecoveryBuffer = FMath::Lerp(190.0f, 115.0f, Positioning);
        P.LateralSearchDistance = FMath::Lerp(80.0f, 300.0f, Creativity);
        return P;
    }

    inline bool NeedsOffsideRecovery(float CurrentMargin, float FutureMargin,
        const FOffsideRecoveryPolicy& Policy, bool bAlreadyRecovering)
    {
        if (bAlreadyRecovering)
        {
            // Hysteresis prevents rapid alternation at the line. The referee is unchanged.
            return CurrentMargin > -65.0f || FutureMargin > 0.0f;
        }
        return CurrentMargin > Policy.RecognitionMargin || FutureMargin > Policy.RecognitionMargin;
    }

    inline float OffsideRecoveryTargetProgress(float CurrentProgress, float CurrentLine,
        float FutureLine, const FOffsideRecoveryPolicy& Policy)
    {
        return FMath::Min(CurrentProgress - 35.0f,
            FMath::Min(CurrentLine, FutureLine) - Policy.RecoveryBuffer);
    }

    // PasesBots5: only a small preference among already reachable live samples.
    struct FBotReceptionPolicy5
    {
        float Readiness;
        float ReactionTime;
        float ExtraTravelTime;
        float ContinuityWeight;
    };

    inline FBotReceptionPolicy5 BuildBotReceptionPolicy5(float Anticipation, float Positioning, float Decision)
    {
        const float Reading = 0.45f * FMath::Clamp(Anticipation, 0.0f, 1.0f) +
            0.35f * FMath::Clamp(Positioning, 0.0f, 1.0f) + 0.20f * FMath::Clamp(Decision, 0.0f, 1.0f);
        FBotReceptionPolicy5 P;
        P.Readiness = Reading;
        P.ReactionTime = FMath::Lerp(0.25f, 0.08f, Reading);
        P.ExtraTravelTime = FMath::Lerp(0.05f, 0.16f, Reading);
        P.ContinuityWeight = FMath::Lerp(0.35f, 0.70f, Reading);
        return P;
    }

    inline bool CanCompareReceptionSample5(float EarliestTime, float CandidateTime, float MaxExtraTime,
        float EarliestMargin, float CandidateMargin)
    {
        return EarliestTime >= 0.20f && CandidateTime >= EarliestTime &&
            CandidateTime - EarliestTime <= FMath::Clamp(MaxExtraTime, 0.0f, 0.16f) + KINDA_SMALL_NUMBER &&
            CandidateMargin >= FMath::Max(0.0f, EarliestMargin - 0.05f);
    }

    // Original 6AN rolling-pass calibration. No new trajectory model.
    inline float GroundPassRequiredInput6AN(float DistanceCm, float Damping, float HorizontalLaunchScale)
    {
        return (DistanceCm * (Damping + 0.30f) + 250.f) /
            FMath::Max(0.1f, HorizontalLaunchScale);
    }

    inline float GroundPassInput6AN(float DistanceCm, float Damping, float HorizontalLaunchScale)
    {
        return FMath::Clamp(GroundPassRequiredInput6AN(DistanceCm, Damping, HorizontalLaunchScale), 1100.f, 4400.f);
    }

    // Original match aerial-header lane geometry, independent of teams/mode.
    inline bool IsPlayerInPassLane(const FVector& Start, const FVector& Target,
        const FVector& PlayerLocation, float LaneHalfWidth)
    {
        FVector Segment = Target - Start;
        Segment.Z = 0.f;
        const float LengthSquared = Segment.SizeSquared();
        if (LengthSquared <= KINDA_SMALL_NUMBER) return false;
        FVector ToPlayer = PlayerLocation - Start;
        ToPlayer.Z = 0.f;
        const float Alpha = FVector::DotProduct(ToPlayer, Segment) / LengthSquared;
        return Alpha > 0.08f && Alpha < 0.92f &&
            FVector::Dist2D(PlayerLocation, Start + Segment * Alpha) <= FMath::Max(0.f, LaneHalfWidth);
    }

    // PasesBots1: shared, side-effect-free math from the requested-pass planner.
    // The caller supplies the receiver's intent (manual input or AI order/velocity).
    // All positions are world-space centimeters, speeds cm/s, times seconds.
    inline float PredictAcceleratingRunDistance(float InitialSpeed, float DesiredSpeed,
        float Acceleration, float Time)
    {
        Time = FMath::Max(0.0f, Time);
        DesiredSpeed = FMath::Max(0.0f, DesiredSpeed);
        InitialSpeed = FMath::Clamp(InitialSpeed, 0.0f, DesiredSpeed);
        Acceleration = FMath::Max(1.0f, Acceleration);
        const float AccelerationTime = FMath::Min(Time, (DesiredSpeed - InitialSpeed) / Acceleration);
        return InitialSpeed * AccelerationTime + 0.5f * Acceleration * FMath::Square(AccelerationTime) +
            DesiredSpeed * (Time - AccelerationTime);
    }

    // RunDirection is a normalized horizontal vector (or zero for a stationary receiver).
    inline float ScoreRunningContinuity(const FVector& ReceiverLocation, const FVector& RunDirection,
        float IntentSpeed, float ExpectedRunDistance, const FVector& ReceptionLocation)
    {
        if (RunDirection.IsNearlyZero()) return 1.0f;
        FVector Offset = ReceptionLocation - ReceiverLocation;
        Offset.Z = 0.0f;
        const float Along = FVector::DotProduct(Offset, RunDirection);
        const float LongitudinalError = Along - ExpectedRunDistance;
        const float LateralError = (Offset - RunDirection * Along).Size2D();
        const float Error = FMath::Abs(LongitudinalError) * (LongitudinalError < 0.0f ? 1.35f : 1.0f) + 1.20f * LateralError;
        return 1.0f - FMath::Clamp(Error / FMath::Max(250.0f, IntentSpeed * 0.85f), 0.0f, 1.0f);
    }

    inline float OpponentArrivalMargin(float OpponentArrival, float BallOrReceptionTime)
    {
        return FMath::Clamp(OpponentArrival - BallOrReceptionTime, -10.0f, 2.0f);
    }

    struct FReceptionTiming
    {
        float ReceptionTime = 0.0f;
        float ReceptionMargin = 0.0f;
        float EffectiveMargin = 0.0f;
    };

    // PathMargin includes the playable trajectory up to this sample. A moving ball
    // cannot wait for the receiver; a stopped ball can, subject to the arrival race.
    inline bool EvaluateReceptionTiming(float BallTime, float ReceiverArrival, float OpponentArrival,
        bool bBallStopped, float Horizon, float ReceiverTolerance, float OpponentTolerance,
        float PathMargin, FReceptionTiming& OutTiming)
    {
        OutTiming = FReceptionTiming();
        if (!FMath::IsFinite(ReceiverArrival) || ReceiverArrival > Horizon) return false;
        OutTiming.ReceptionTime = bBallStopped ? FMath::Max(BallTime, ReceiverArrival) : BallTime;
        if (!bBallStopped && ReceiverArrival > BallTime + ReceiverTolerance) return false;
        OutTiming.ReceptionMargin = OpponentArrivalMargin(OpponentArrival,
            FMath::Max(OutTiming.ReceptionTime, ReceiverArrival));
        if (OutTiming.ReceptionMargin < -OpponentTolerance) return false;
        OutTiming.EffectiveMargin = FMath::Min(PathMargin, OutTiming.ReceptionMargin);
        return true;
    }

    // The tactical policy (eligibility, tiers, urgency and global budget) stays with
    // the caller. This is the original requested-pass sample score, not a new policy.
    inline float ScorePassReception(float Safety, float ContinuityWeight, float Continuity,
        float EffectiveMargin, float AimProximity, float TacticalAlignment, float ReceptionTime)
    {
        return Safety + ContinuityWeight * Continuity + 0.15f * FMath::Clamp(EffectiveMargin, -0.5f, 1.0f) +
            0.08f * AimProximity + 0.08f * TacticalAlignment - 0.03f * ReceptionTime;
    }

    // PasesBots3: the carrier's tactical attributes limit the search, never the
    // physical feasibility checks. Values are normalized, independent of a pawn.
    struct FAutonomousPassSearchPolicy
    {
        float EffectiveVision = 0.5f;
        float EffectiveCreativity = 0.5f;
        float EffectiveAnticipation = 0.5f;
        float EffectiveDecision = 0.5f;
        float Focus = 1.0f;
        int32 Budget = 12;
        int32 DistanceCount = 4;
        float HalfAngleScale = 1.0f;
        bool bUseSideAngles = true;
        bool bUseIntermediateAngles = false;
        float PhysicalLeadScale = 1.0f;
        float ContinuityWeight = 1.0f;
        float MarginWeight = 1.0f;
        float PerceptionPenalty = 0.0f;
    };

    inline FAutonomousPassSearchPolicy BuildAutonomousPassSearchPolicy(bool bEnabled,
        int32 GlobalBudget, float Vision, float Creativity, float Anticipation,
        float Decision, float Composure, float Pressure, float MinBudgetFraction,
        float PressureSearchPenalty, float MaxPerceptionPenalty)
    {
        FAutonomousPassSearchPolicy P;
        P.Budget = FMath::Clamp(GlobalBudget, 1, 20);
        if (!bEnabled) return P; // exact PasesBots2.1 search policy
        const float V = FMath::Clamp(Vision, 0.0f, 1.0f);
        const float C = FMath::Clamp(Creativity, 0.0f, 1.0f);
        const float A = FMath::Clamp(Anticipation, 0.0f, 1.0f);
        const float D = FMath::Clamp(Decision, 0.0f, 1.0f);
        const float Calm = FMath::Clamp(Composure, 0.0f, 1.0f);
        P.Focus = 1.0f - FMath::Clamp(PressureSearchPenalty, 0.0f, 0.5f) *
            FMath::Clamp(Pressure, 0.0f, 1.0f) * (1.0f - Calm);
        P.EffectiveVision = V * P.Focus;
        P.EffectiveCreativity = C * P.Focus;
        P.EffectiveAnticipation = A * P.Focus;
        P.EffectiveDecision = D * P.Focus;
        P.Budget = FMath::Clamp(FMath::RoundToInt(P.Budget * FMath::Lerp(
            FMath::Clamp(MinBudgetFraction, 0.1f, 1.0f), 1.0f, P.EffectiveVision)), 1, P.Budget);
        P.DistanceCount = P.EffectiveCreativity < 0.25f ? 2 : P.EffectiveCreativity < 0.45f ? 3 : 4;
        P.HalfAngleScale = FMath::Lerp(0.4f, 1.0f, P.EffectiveCreativity);
        P.bUseSideAngles = P.EffectiveCreativity >= 0.20f;
        P.bUseIntermediateAngles = P.EffectiveCreativity >= 0.80f;
        P.PhysicalLeadScale = FMath::Lerp(0.65f, 1.35f, P.EffectiveAnticipation);
        P.ContinuityWeight = FMath::Lerp(0.5f, 1.5f, P.EffectiveDecision);
        P.MarginWeight = FMath::Lerp(0.5f, 1.5f, P.EffectiveDecision);
        P.PerceptionPenalty = FMath::Max(0.0f, MaxPerceptionPenalty) * (1.0f - P.EffectiveVision);
        return P;
    }

    // PasesBots4: aerial previews replace, rather than add to, ground previews.
    // Keep at least one ground slot when both modes exist and budget >= 2.
    inline int32 GetAutonomousAerialPreviewBudget(int32 Budget, float Fraction, int32 GroundCount, int32 AirCount)
    {
        if (Budget <= 0 || AirCount <= 0 || Fraction <= 0.0f) return 0;
        if (GroundCount <= 0) return FMath::Min(Budget, AirCount);
        if (Budget == 1) return 0;
        const int32 Reserved = FMath::Clamp(FMath::RoundToInt(Budget * FMath::Clamp(Fraction, 0.0f, 0.5f)), 1, Budget - 1);
        return FMath::Min(AirCount, FMath::Max(Reserved, Budget - GroundCount));
    }

    inline float ScoreAerialReceiverAbility(float AerialAbility, float BallControl, float Anticipation)
    {
        return 0.50f * FMath::Clamp(AerialAbility, 0.0f, 1.0f) +
            0.35f * FMath::Clamp(BallControl, 0.0f, 1.0f) +
            0.15f * FMath::Clamp(Anticipation, 0.0f, 1.0f);
    }

    // Original open-play pass-intent expiry criterion. Role, team, restart
    // and possession checks remain the responsibility of each game mode.
    inline bool IsPassTravelActive(float Elapsed, float Speed, float ReceiverDistance,
        float MaxLifetime, float SlowGrace, float MinimumSpeed, float AbandonedDistance)
    {
        if (Elapsed > FMath::Max(0.1f, MaxLifetime)) return false;
        return !(Elapsed >= FMath::Max(0.f, SlowGrace) &&
            Speed <= FMath::Max(0.f, MinimumSpeed) &&
            ReceiverDistance > FMath::Max(0.f, AbandonedDistance));
    }
}
