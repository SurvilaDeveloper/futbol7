#pragma once

#include "CoreMinimal.h"

namespace SoccerCollectiveShared
{
    // Individual anticipation, positioning and vision affect how well a player
    // understands a teammate's developing movement. No forced separation.
    inline float SupportReading(float Anticipation, float Positioning, float Vision)
    {
        return FMath::Clamp(0.40f * FMath::Clamp(Anticipation, 0.0f, 1.0f) +
            0.35f * FMath::Clamp(Positioning, 0.0f, 1.0f) +
            0.25f * FMath::Clamp(Vision, 0.0f, 1.0f), 0.0f, 1.0f);
    }

    inline float ExtraFutureOverlap(float CurrentDistance, float FutureDistance, float Radius)
    {
        if (Radius <= KINDA_SMALL_NUMBER) return 0.0f;
        const float Current = FMath::Clamp(1.0f - CurrentDistance / Radius, 0.0f, 1.0f);
        const float Future = FMath::Clamp(1.0f - FutureDistance / Radius, 0.0f, 1.0f);
        // Existing scorer already penalizes current crowding. Only add new risk.
        return FMath::Max(0.0f, Future - Current);
    }

    inline float SpacingPenalty(float Overlap, float Reading, float MaximumPenalty)
    {
        return FMath::Max(0.0f, MaximumPenalty) * FMath::Clamp(Overlap, 0.0f, 1.0f) *
            (0.35f + 0.65f * FMath::Clamp(Reading, 0.0f, 1.0f));
    }
    // IC3 uses authored pitch coordinates (length and width normalized separately).
    // These are tactical heuristics, never ball interception or rules checks.
    struct FPointIC3
    {
        float X = 0.0f;
        float Y = 0.0f;
        FPointIC3() = default;
        FPointIC3(float InX, float InY) : X(InX), Y(InY) {}
        FPointIC3 operator-(const FPointIC3& B) const { return FPointIC3(X - B.X, Y - B.Y); }
        FPointIC3 operator+(const FPointIC3& B) const { return FPointIC3(X + B.X, Y + B.Y); }
        FPointIC3 operator*(float S) const { return FPointIC3(X * S, Y * S); }
        float Dot(const FPointIC3& B) const { return X * B.X + Y * B.Y; }
        float Size() const { return FMath::Sqrt(Dot(*this)); }
    };

    inline float UnitIC3(float Value) { return FMath::Clamp(Value, 0.0f, 1.0f); }

    inline float TriangleReadingIC3(float Vision, float Anticipation, float Decision, float Creativity)
    {
        return 0.35f * UnitIC3(Vision) + 0.30f * UnitIC3(Anticipation) +
            0.25f * UnitIC3(Decision) + 0.10f * UnitIC3(Creativity);
    }

    inline FPointIC3 BoundedSupportHintIC3(const FPointIC3& Current, const FPointIC3& Destination,
        float Reading, float MaxAdvance)
    {
        const FPointIC3 Delta = Destination - Current;
        const float Distance = Delta.Size();
        if (Distance <= KINDA_SMALL_NUMBER) return Current;
        // A path destination is an intention, not an imminent future position.
        const float Advance = FMath::Min(Distance * (0.15f + 0.35f * UnitIC3(Reading)),
            FMath::Max(0.0f, MaxAdvance));
        return Current + Delta * (Advance / Distance);
    }

    inline float PassRangeQualityIC3(float Distance, float MinDistance, float MaxDistance)
    {
        if (MinDistance <= KINDA_SMALL_NUMBER || MaxDistance <= MinDistance) return 0.0f;
        return UnitIC3((Distance - 0.65f * MinDistance) / (0.35f * MinDistance)) *
            UnitIC3((1.25f * MaxDistance - Distance) / (0.25f * MaxDistance));
    }

    inline float LaneThreatIC3(const FPointIC3& Start, const FPointIC3& End,
        const FPointIC3& Rival, float Radius)
    {
        const FPointIC3 Segment = End - Start;
        const float Length = Segment.Size();
        if (Length <= KINDA_SMALL_NUMBER || Radius <= KINDA_SMALL_NUMBER) return 0.0f;
        const FPointIC3 Direction = Segment * (1.0f / Length);
        const float Along = (Rival - Start).Dot(Direction);
        if (Along <= 0.0f || Along >= Length) return 0.0f;
        const float Lateral = (Rival - (Start + Direction * Along)).Size();
        // Avoid treating every opponent near the common origin as a shared blocker.
        // Local pressure and endpoint crowding remain in the original space scorer.
        const float EdgeWeight = UnitIC3(Along / 150.0f) * UnitIC3((Length - Along) / 100.0f);
        return UnitIC3(1.0f - Lateral / Radius) * EdgeWeight;
    }

    // A teammate tightly marked at the receiving point is not a useful outlet
    // even if the open segment leading to that point is unobstructed.
    inline float ReceiverPressureIC3(const FPointIC3& Receiver, const FPointIC3& Rival, float Radius)
    {
        if (Radius <= KINDA_SMALL_NUMBER) return 0.0f;
        return UnitIC3(1.0f - (Receiver - Rival).Size() / Radius);
    }

    struct FTriangleQualityIC3
    {
        float Quality = 0.0f;
        float Separation = 0.0f;
        float AngleCos = 1.0f;
        float BothLanes = 0.0f;
        float SharedBlocker = 0.0f;
        float Continuity = 0.0f;
    };

    inline FTriangleQualityIC3 EvaluateTriangleIC3(const FPointIC3& Carrier,
        const FPointIC3& Candidate, const FPointIC3& Mate, float MinDistance, float MaxDistance,
        float CandidateThreat, float MateThreat, float LinkThreat, float SharedThreat)
    {
        FTriangleQualityIC3 Result;
        const FPointIC3 A = Candidate - Carrier;
        const FPointIC3 B = Mate - Carrier;
        const float LengthA = A.Size(), LengthB = B.Size();
        const float LinkLength = (Mate - Candidate).Size();
        if (LengthA <= KINDA_SMALL_NUMBER || LengthB <= KINDA_SMALL_NUMBER ||
            LinkLength <= KINDA_SMALL_NUMBER) return Result;
        Result.AngleCos = FMath::Clamp(A.Dot(B) / (LengthA * LengthB), -1.0f, 1.0f);
        // cos(20 deg) ~= .94; cos(70 deg) ~= .342. Opposite outlets are useful,
        // but an almost straight line has little triangular continuation value.
        Result.Separation = UnitIC3((0.94f - Result.AngleCos) / (0.94f - 0.342f));
        const float RangeA = PassRangeQualityIC3(LengthA, MinDistance, MaxDistance);
        const float RangeB = PassRangeQualityIC3(LengthB, MinDistance, MaxDistance);
        Result.BothLanes = (1.0f - UnitIC3(CandidateThreat)) * (1.0f - UnitIC3(MateThreat));
        Result.SharedBlocker = UnitIC3(SharedThreat);
        const float TriangleArea = FMath::Sqrt(FMath::Max(0.0f, 1.0f - Result.AngleCos * Result.AngleCos));
        Result.Continuity = TriangleArea * PassRangeQualityIC3(LinkLength, MinDistance, MaxDistance) *
            (1.0f - UnitIC3(LinkThreat));
        Result.Quality = UnitIC3(RangeA * RangeB * Result.BothLanes *
            (1.0f - 0.60f * Result.SharedBlocker) * Result.Separation *
            (0.65f + 0.35f * Result.Continuity));
        return Result;
    }

    inline float TriangleBonusIC3(float Quality, float Reading, float MaxBonus)
    {
        return FMath::Max(0.0f, MaxBonus) * UnitIC3(Quality) * (0.25f + 0.75f * UnitIC3(Reading));
    }

    inline bool PreferTriangleCandidateIC3(float BaseScore, float BaseBonus, float NewScore,
        float NewBonus, float MinimumGain)
    {
        return NewScore + NewBonus > BaseScore + BaseBonus + FMath::Max(0.0f, MinimumGain);
    }
    // IC4: short, bounded extrapolation of observed motion. A target alone
    // is not evidence that a defender is following a teammate.
    struct FSpaceReleaseIC4
    {
        FPointIC3 Origin;
        FPointIC3 MateFuture;
        FPointIC3 RivalCurrent;
        FPointIC3 RivalFuture;
        float Confidence = 0.0f;
    };

    inline FSpaceReleaseIC4 BuildSpaceReleaseIC4(const FPointIC3& Mate,
        const FPointIC3& MateTarget, const FPointIC3& MateVelocity,
        const FPointIC3& Rival, const FPointIC3& RivalVelocity,
        float TrackingRadius, float Horizon, float MaxAdvance, bool bAdaptiveIC43 = false)
    {
        FSpaceReleaseIC4 Result;
        const FPointIC3 TargetDelta = MateTarget - Mate;
        const float TargetDistance = TargetDelta.Size();
        const float MateSpeed = MateVelocity.Size();
        const float RivalSpeed = RivalVelocity.Size();
        const float Separation = (Rival - Mate).Size();
        if (TrackingRadius <= KINDA_SMALL_NUMBER || Horizon <= 0.0f || MaxAdvance <= 0.0f ||
            TargetDistance < 250.0f || MateSpeed < 120.0f || RivalSpeed < 100.0f ||
            Separation >= TrackingRadius) return Result;
        const FPointIC3 MateDirection = MateVelocity * (1.0f / MateSpeed);
        const FPointIC3 RivalDirection = RivalVelocity * (1.0f / RivalSpeed);
        const float TargetAlignment = MateDirection.Dot(TargetDelta * (1.0f / TargetDistance));
        const float FollowAlignment = MateDirection.Dot(RivalDirection);
        if (TargetAlignment <= 0.65f || FollowAlignment <= 0.65f) return Result;
        const float MateAdvance = FMath::Min(TargetDistance, FMath::Min(MateSpeed * Horizon, MaxAdvance));
        const float RivalAdvance = FMath::Min(RivalSpeed * Horizon, MaxAdvance);
        Result.Origin = Mate;
        Result.MateFuture = Mate + MateDirection * MateAdvance;
        Result.RivalCurrent = Rival;
        Result.RivalFuture = Rival + RivalDirection * RivalAdvance;
        // Diverging trajectories are not credible evidence of a following marker.
        if ((Result.RivalFuture - Result.MateFuture).Size() > TrackingRadius * 1.25f) return Result;
        Result.Confidence = UnitIC3((1.0f - Separation / TrackingRadius) *
            UnitIC3((TargetAlignment - 0.65f) / 0.35f) *
            UnitIC3((FollowAlignment - 0.65f) / 0.35f) *
            UnitIC3(MateAdvance / 250.0f) * UnitIC3(RivalAdvance / 200.0f));
        // Same evidence gates; avoid compounding five soft uncertainties.
        if (bAdaptiveIC43) Result.Confidence = FMath::Sqrt(Result.Confidence);
        return Result;
    }

    inline float SpaceReleaseQualityIC4(const FSpaceReleaseIC4& Release,
        const FPointIC3& Candidate, float Radius, float OtherThreat,
        float LaneThreat, float PassRange)
    {
        if (Radius <= KINDA_SMALL_NUMBER || Release.Confidence <= 0.0f) return 0.0f;
        const float NearOrigin = UnitIC3(1.0f - (Candidate - Release.Origin).Size() / Radius);
        const float MateFutureDistance = (Candidate - Release.MateFuture).Size();
        if (MateFutureDistance <= (Candidate - Release.Origin).Size()) return 0.0f;
        const float MateClearance = UnitIC3((MateFutureDistance - 120.0f) / 200.0f);
        const float OldPressure = ReceiverPressureIC3(Candidate, Release.RivalCurrent, Radius);
        const float FuturePressure = ReceiverPressureIC3(Candidate, Release.RivalFuture, Radius);
        const float Relief = FMath::Max(0.0f, OldPressure - FuturePressure);
        return UnitIC3(Release.Confidence * NearOrigin * MateClearance * Relief *
            (1.0f - UnitIC3(OtherThreat)) * (1.0f - 0.65f * UnitIC3(LaneThreat)) * UnitIC3(PassRange));
    }

    inline float SpaceReadingIC4(float Anticipation, float Vision, float Positioning, float Decision)
    {
        return 0.40f * UnitIC3(Anticipation) + 0.25f * UnitIC3(Vision) +
            0.20f * UnitIC3(Positioning) + 0.15f * UnitIC3(Decision);
    }

    inline float SpaceReleaseBonusIC4(float Quality, float Reading, float MaxBonus)
    {
        return FMath::Max(0.0f, MaxBonus) * UnitIC3(Quality) * (0.25f + 0.75f * UnitIC3(Reading));
    }
    // IC4.2: credit only the existing linear crowding penalty that is
    // expected to disappear. Both the raw scored location and the effective
    // location must benefit; a clamp must never manufacture a credit.
    inline float ReleasedOccupancyCreditIC42(float RawCurrent, float RawFuture,
        float EffectiveCurrent, float EffectiveFuture, float Radius, float Weight,
        float Confidence, float Reading, float Fraction)
    {
        if (Radius <= 0.0f || Weight <= 0.0f) return 0.0f;
        const auto Relief = [Radius](float Current, float Future)
        {
            return FMath::Max(0.0f, FMath::Clamp(Future, 0.0f, Radius) -
                FMath::Clamp(Current, 0.0f, Radius));
        };
        return FMath::Min(Relief(RawCurrent, RawFuture), Relief(EffectiveCurrent, EffectiveFuture)) *
            Weight * UnitIC3(Confidence) * (0.25f + 0.75f * UnitIC3(Reading)) * UnitIC3(Fraction);
    }

    inline bool InsideReleaseEnvelopeIC42(const FPointIC3& Offset, float MinDepth,
        float MaxDepth, float MinLateral, float MaxLateral)
    {
        return Offset.X >= MinDepth - 0.01f && Offset.X <= MaxDepth + 0.01f &&
            Offset.Y >= MinLateral - 0.01f && Offset.Y <= MaxLateral + 0.01f;
    }

    // IC4.3: bounded, directional extension of the original tactical envelope.
    // Order-specific restrictions are explicit, in authored pitch coordinates.
    enum class EReleaseOrderIC43 { Short, Forward, Run, Wide };
    inline bool InsideAdaptiveReleaseIC43(const FPointIC3& Offset, EReleaseOrderIC43 Order,
        float MinDepth, float MaxDepth, float MinLateral, float MaxLateral,
        float Extension, float LaneSign, float BaseLateral)
    {
        const float Extra = FMath::Clamp(Extension, 0.0f, 900.0f);
        if (Offset.Size() > 1200.0f || Extra <= 0.0f) return false;
        float LowX = MinDepth - Extra, HighX = MaxDepth + Extra;
        float LowY = MinLateral - Extra, HighY = MaxLateral + Extra;
        if (Order == EReleaseOrderIC43::Short) HighX = FMath::Min(HighX, 180.0f);
        if (Order == EReleaseOrderIC43::Run) LowX = FMath::Max(LowX, -200.0f);
        if (Order == EReleaseOrderIC43::Wide)
        {
            // Preserve the chosen flank; allow modest inward support, not a switch.
            if (LaneSign > 0.0f) LowY = FMath::Max(LowY, -180.0f);
            else HighY = FMath::Min(HighY, 180.0f);
            if (FMath::Abs(BaseLateral) > 80.0f && (BaseLateral + Offset.Y) * BaseLateral < 0.0f) return false;
        }
        return InsideReleaseEnvelopeIC42(Offset, LowX, HighX, LowY, HighY);
    }

    // Straight-line estimate, not pathfinding or a promise of arrival. Use the
    // existing movement limits, discounted acceleration/speed, and turning cost.
    inline float ReleaseArrivalSecondsIC43(float Distance, float AlongSpeed,
        float MaxSpeed, float Acceleration)
    {
        if (Distance <= 1.0f) return 0.0f;
        const float Speed = MaxSpeed * 0.85f;
        const float Accel = Acceleration * 0.65f;
        if (Speed <= 1.0f || Accel <= 1.0f) return 1.e6f;
        const float Initial = FMath::Clamp(AlongSpeed, 0.0f, Speed);
        const float Turn = AlongSpeed < -50.0f ? 0.25f : 0.10f;
        const float RampDistance = (Speed * Speed - Initial * Initial) / (2.0f * Accel);
        if (Distance <= RampDistance)
            return Turn + (FMath::Sqrt(Initial * Initial + 2.0f * Accel * Distance) - Initial) / Accel;
        return Turn + (Speed - Initial) / Accel + (Distance - RampDistance) / Speed;
    }
    inline float ReleaseArrivalQualityIC43(float Seconds, float Horizon, float MaxSeconds)
    {
        const float Window = FMath::Max(Horizon + 0.1f, MaxSeconds);
        return UnitIC3((Window - Seconds) / (Window - Horizon));
    }
    inline float SpaceReleaseQualityIC43(const FSpaceReleaseIC4& Release,
        const FPointIC3& Candidate, float Radius, float OtherThreat, float LaneThreat,
        float PassRange, float ArrivalQuality)
    {
        if (Radius <= KINDA_SMALL_NUMBER || Release.Confidence <= 0.0f ||
            PassRange <= 0.0f || ArrivalQuality <= 0.0f || OtherThreat >= 1.0f) return 0.0f;
        const float CurrentDistance = (Candidate - Release.Origin).Size();
        const float FutureDistance = (Candidate - Release.MateFuture).Size();
        if (CurrentDistance >= Radius || FutureDistance <= CurrentDistance || FutureDistance <= 120.0f) return 0.0f;
        const float Relief = ReceiverPressureIC3(Candidate, Release.RivalCurrent, Radius) -
            ReceiverPressureIC3(Candidate, Release.RivalFuture, Radius);
        if (Relief <= 0.0f) return 0.0f;
        // Keep all hard gates. Average the three positive local factors instead
        // of multiplying them; a tiny relief still limits the resulting score.
        const float Near = UnitIC3(1.0f - CurrentDistance / Radius);
        const float Clearance = UnitIC3((FutureDistance - 120.0f) / 200.0f);
        const float ReliefQuality = UnitIC3(Relief / 0.5f);
        const float Local = (0.35f * Near + 0.30f * Clearance + 0.35f * ReliefQuality) *
            FMath::Sqrt(FMath::Min(Clearance, ReliefQuality));
        return UnitIC3(Release.Confidence * Local * (1.0f - UnitIC3(OtherThreat)) *
            (1.0f - 0.65f * UnitIC3(LaneThreat)) * UnitIC3(PassRange) * UnitIC3(ArrivalQuality));
    }

    // IC4.5: observed short motion, in authored pitch coordinates. Intent
    // limits a compatible movement; it cannot manufacture movement at rest.
    struct FOccupancyMotionIC45
    {
        FPointIC3 Travel;
        float ReliefConfidence = 0.0f;
        float RiskConfidence = 0.0f;
    };
    inline FOccupancyMotionIC45 OccupancyMotionIC45(const FPointIC3& Velocity,
        const FPointIC3& ToTarget, bool bHasTarget, float Horizon)
    {
        FOccupancyMotionIC45 Motion;
        const float Speed = Velocity.Size();
        if (Speed <= KINDA_SMALL_NUMBER) return Motion;
        const FPointIC3 Direction = Velocity * (1.0f / Speed);
        float Distance = FMath::Min(450.0f, Speed * FMath::Clamp(Horizon, 0.1f, 0.8f));
        // Unknown intentions (including human and rivals) get less trust.
        Motion.ReliefConfidence = 0.65f * UnitIC3((Speed - 60.0f) / 120.0f);
        Motion.RiskConfidence = 0.65f;
        if (bHasTarget)
        {
            const float Remaining = ToTarget.Size();
            const float Along = ToTarget.Dot(Direction);
            const float Alignment = Along / FMath::Max(KINDA_SMALL_NUMBER, Remaining);
            if (Remaining > 1.0f && Alignment >= 0.65f)
            {
                Distance = FMath::Min(Distance, Along);
                Motion.ReliefConfidence = UnitIC3((Speed - 60.0f) / 120.0f) * UnitIC3(Alignment);
                Motion.RiskConfidence = 1.0f;
            }
            else
            {
                // Conflicting intent: no promised clearance; still consider
                // the observed approach as a possible risk.
                Motion.ReliefConfidence = 0.0f;
            }
        }
        Motion.Travel = Direction * Distance;
        return Motion;
    }
    struct FOccupancyDeltaIC45
    {
        float Relief = 0.0f;
        float Risk = 0.0f;
        float Net() const { return Relief - Risk; }
    };
    // World XY, same distances/radii/weights as ScoreAttackSpaceCandidate.
    // Relief must be supported at BOTH raw and offside-corrected destinations.
    // Risk uses closest approach over the short segment, including crossings.
    inline FOccupancyDeltaIC45 OccupancyDeltaIC45(const FPointIC3& Raw,
        const FPointIC3& Effective, const FPointIC3& Current, const FPointIC3& Travel,
        float Radius, float Weight, float ReliefConfidence, float RiskConfidence,
        float Reading, float Arrival, float Fraction)
    {
        FOccupancyDeltaIC45 Result;
        const float LengthSq = Travel.Dot(Travel);
        if (Radius <= 0.0f || Weight <= 0.0f || LengthSq <= KINDA_SMALL_NUMBER) return Result;
        const auto At = [&](const FPointIC3& Candidate)
        {
            FOccupancyDeltaIC45 D;
            const FPointIC3 Offset = Candidate - Current;
            const float Along = Offset.Dot(Travel);
            const float CurrentDistance = FMath::Min(Radius, Offset.Size());
            const float EndDistance = FMath::Min(Radius, (Offset - Travel).Size());
            const float Closest = FMath::Min(Radius, (Offset - Travel * UnitIC3(Along / LengthSq)).Size());
            // No clearance credit if the actor initially heads toward the point.
            if (Along <= 0.0f) D.Relief = FMath::Max(0.0f, EndDistance - CurrentDistance);
            D.Risk = FMath::Max(0.0f, CurrentDistance - Closest);
            return D;
        };
        const FOccupancyDeltaIC45 A = At(Raw), B = At(Effective);
        const float Factor = Weight * UnitIC3(Fraction) * (0.25f + 0.75f * UnitIC3(Reading)) * UnitIC3(Arrival);
        Result.Relief = FMath::Min(A.Relief, B.Relief) * Factor * UnitIC3(ReliefConfidence);
        Result.Risk = FMath::Max(A.Risk, B.Risk) * Factor * UnitIC3(RiskConfidence);
        return Result;
    }
    inline float UncoveredOccupancyRiskIC45(float Risk, float AlreadyPenalized)
    {
        return FMath::Max(0.0f, Risk - FMath::Max(0.0f, AlreadyPenalized));
    }
    inline FOccupancyDeltaIC45 BoundOccupancyIC45(FOccupancyDeltaIC45 Value, float Cap)
    {
        Value.Relief = FMath::Clamp(Value.Relief, 0.0f, FMath::Max(0.0f, Cap));
        Value.Risk = FMath::Clamp(Value.Risk, 0.0f, FMath::Max(0.0f, Cap));
        return Value;
    }
    // IC5: jointly reserve goal-lane and central cover while pressure is fixed.
    // Preserve the legacy sequential baseline, including its tie ordering.
    struct FCoverCandidateIC5
    {
        float LaneScore = 0.0f, CenterScore = 0.0f;
        float LaneReading = 0.5f, CenterReading = 0.5f;
        bool bGoalSide = false, bUsable = true, bProtected = false;
    };
    struct FCoverPairIC5
    {
        int32 BaseLane = -1, BaseCenter = -1, Lane = -1, Center = -1;
        int32 Pairs = 0, Protected = 0, LaneLoss = 0, WrongSide = 0, LegacyLoss = 0;
        float LaneDelta = 0.0f, CenterDelta = 0.0f, ReadingDelta = 0.0f, Gain = 0.0f;
        bool bBelowGain = false;
    };
    inline FCoverPairIC5 SelectCoverPairIC5(const FCoverCandidateIC5* Candidates, int32 Count,
        float MaxLaneLoss, float MinGain, float ReadingBonus)
    {
        FCoverPairIC5 R;
        if (!Candidates || Count < 2) return R;
        for (int32 I = 0; I < Count; ++I)
            if (FMath::IsFinite(Candidates[I].LaneScore) && Candidates[I].LaneScore > -TNumericLimits<float>::Max() &&
                (R.BaseLane < 0 || Candidates[I].LaneScore > Candidates[R.BaseLane].LaneScore)) R.BaseLane = I;
        if (R.BaseLane < 0) return R;
        for (int32 I = 0; I < Count; ++I)
            if (I != R.BaseLane && FMath::IsFinite(Candidates[I].CenterScore) && Candidates[I].CenterScore > -TNumericLimits<float>::Max() &&
                (R.BaseCenter < 0 || Candidates[I].CenterScore > Candidates[R.BaseCenter].CenterScore)) R.BaseCenter = I;
        if (R.BaseCenter < 0) return R;
        R.Lane = R.BaseLane; R.Center = R.BaseCenter;
        const FCoverCandidateIC5& BL = Candidates[R.BaseLane];
        const FCoverCandidateIC5& BC = Candidates[R.BaseCenter];
        if (!BL.bUsable || !BC.bUsable) return R;
        const float Bonus = FMath::Max(0.0f, ReadingBonus);
        float BestGain = 0.0f;
        int32 BestLane = R.BaseLane, BestCenter = R.BaseCenter;
        for (int32 L = 0; L < Count; ++L)
        for (int32 C = 0; C < Count; ++C)
        {
            if (L == C || (L == R.BaseLane && C == R.BaseCenter)) continue;
            ++R.Pairs;
            const auto& A = Candidates[L]; const auto& B = Candidates[C];
            if (!A.bUsable || !B.bUsable || !FMath::IsFinite(A.LaneScore) || !FMath::IsFinite(B.CenterScore) ||
                A.LaneScore <= -TNumericLimits<float>::Max() || B.CenterScore <= -TNumericLimits<float>::Max() ||
                (BL.bProtected && L != R.BaseLane) || (BC.bProtected && C != R.BaseCenter) ||
                (A.bProtected && L != R.BaseLane) || (B.bProtected && C != R.BaseCenter))
            { ++R.Protected; continue; }
            if ((BL.bGoalSide && !A.bGoalSide) || (BC.bGoalSide && !B.bGoalSide))
            { ++R.WrongSide; continue; }
            const float LD = A.LaneScore - BL.LaneScore, CD = B.CenterScore - BC.CenterScore;
            if (LD < -FMath::Max(0.0f, MaxLaneLoss)) { ++R.LaneLoss; continue; }
            // Individual reading may resolve close choices, never buy a loss in
            // the original combined tactical score.
            if (LD + CD < 0.0f) { ++R.LegacyLoss; continue; }
            const float RD = Bonus * (UnitIC3(A.LaneReading) + UnitIC3(B.CenterReading) -
                UnitIC3(BL.LaneReading) - UnitIC3(BC.CenterReading));
            const float Gain = LD + CD + RD;
            if (Gain > BestGain)
            { BestGain = Gain; BestLane = L; BestCenter = C; }
        }
        if (BestGain <= FMath::Max(0.0f, MinGain))
        { R.bBelowGain = BestGain > 0.0f; return R; }
        R.Lane = BestLane; R.Center = BestCenter; R.Gain = BestGain;
        R.LaneDelta = Candidates[BestLane].LaneScore - BL.LaneScore;
        R.CenterDelta = Candidates[BestCenter].CenterScore - BC.CenterScore;
        R.ReadingDelta = Bonus * (UnitIC3(Candidates[BestLane].LaneReading) + UnitIC3(Candidates[BestCenter].CenterReading) -
            UnitIC3(BL.LaneReading) - UnitIC3(BC.CenterReading));
        return R;
    }
    // IC5.1: normalized pitch geometry, but arrival estimates use world cm/s.
    // Only the central cover destination can move; the goal-lane anchor is fixed.
    struct FCoverSpaceIC51
    {
        FPointIC3 Base, Lane, LaneCurrent, Pressure, PressureFuture;
        float Separation = 700.0f, Reach = 280.0f, Vacancy = 0.0f, Reading = 0.5f;
        float BaseArrival = 0.0f;
    };
    struct FCoverSpaceValueIC51
    {
        float Gain = 0.0f, LaneGap = 0.0f, PressureGap = 0.0f, VacancyGain = 0.0f;
        bool bSafe = false, bLate = false;
    };
    inline FPointIC3 PredictCoverPressureIC51(const FPointIC3& Current, const FPointIC3& Velocity,
        const FPointIC3& Threat, float& OutVacancy)
    {
        OutVacancy = 0.0f;
        const FPointIC3 ToThreat = Threat - Current;
        const float Distance = ToThreat.Size(), Speed = Velocity.Size();
        if (Distance <= 1.0f || Speed < 120.0f) return Current;
        const float Alignment = Velocity.Dot(ToThreat) / (Speed * Distance);
        if (Alignment < 0.65f) return Current;
        const float Advance = FMath::Min(350.0f, FMath::Min(Speed * 0.5f, Distance * 0.65f));
        OutVacancy = UnitIC3((Advance - 100.0f) / 250.0f) * UnitIC3(Alignment);
        return Current + Velocity * (Advance / Speed);
    }
    inline float CoverGapQualityIC51(float Distance, float Separation)
    {
        return UnitIC3(Distance / FMath::Max(1.0f, Separation));
    }
    inline FCoverSpaceValueIC51 EvaluateCoverSpaceIC51(const FCoverSpaceIC51& S,
        const FPointIC3& Candidate, float Arrival)
    {
        FCoverSpaceValueIC51 R;
        const float Shift = (Candidate - S.Base).Size();
        const float BaseLaneGap = (S.Base - S.Lane).Size();
        const float BasePressureGap = (S.Base - S.PressureFuture).Size();
        R.LaneGap = (Candidate - S.Lane).Size();
        R.PressureGap = (Candidate - S.PressureFuture).Size();
        // Don't sacrifice a covered lane or follow a moving presser into the same zone.
        // Current positions are additional short-distance collision/crowding guards.
        if (Shift > S.Reach + 1.0f || FMath::Abs(Candidate.X - S.Base.X) > 25.0f ||
            R.LaneGap + 1.0f < FMath::Min(BaseLaneGap, S.Separation) ||
            R.PressureGap + 1.0f < FMath::Min(BasePressureGap, S.Separation) ||
            (Candidate - S.LaneCurrent).Size() + 1.0f < FMath::Min(300.0f, (S.Base - S.LaneCurrent).Size()) ||
            (Candidate - S.Pressure).Size() + 1.0f < FMath::Min(300.0f, (S.Base - S.Pressure).Size())) return R;
        R.bSafe = true;
        // Arrival includes the observed velocity projected onto the route, so a
        // reversal must justify its extra travel time; no fixed role cooldown.
        if (!FMath::IsFinite(Arrival) || !FMath::IsFinite(S.BaseArrival) ||
            Arrival > 3.0f || Arrival > S.BaseArrival + 0.35f) { R.bLate = true; return R; }
        const float LaneGain = CoverGapQualityIC51(R.LaneGap, S.Separation) - CoverGapQualityIC51(BaseLaneGap, S.Separation);
        const float PressureGain = CoverGapQualityIC51(R.PressureGap, S.Separation) - CoverGapQualityIC51(BasePressureGap, S.Separation);
        R.VacancyGain = UnitIC3(S.Vacancy) *
            (UnitIC3((S.Base - S.Pressure).Size() / 1000.0f) - UnitIC3((Candidate - S.Pressure).Size() / 1000.0f));
        const float Benefit = 0.60f * LaneGain + 0.40f * PressureGain + 0.35f * R.VacancyGain;
        // A shorter trip alone is not a reason to abandon the tactical anchor.
        if (Benefit <= 0.0f) return R;
        R.Gain = Benefit * (0.35f + 0.65f * UnitIC3(S.Reading)) -
            0.035f * Shift / FMath::Max(1.0f, S.Reach) -
            0.25f * FMath::Max(0.0f, Arrival - S.BaseArrival);
        return R;
    }

    // IC5.2: reassignment of two existing automatic marks, not new marks.
    // Work in normalized pitch coordinates; legacy distance weights use world cm.
    inline FPointIC3 PredictMarkPositionIC52(const FPointIC3& Position, const FPointIC3& Velocity)
    {
        const float Speed = Velocity.Size();
        if (!FMath::IsFinite(Speed) || Speed < 120.0f) return Position;
        return Position + Velocity * (FMath::Min(350.0f, Speed * 0.5f) / Speed);
    }
    struct FMarkPairValueIC52
    {
        float Legacy = -TNumericLimits<float>::Max(), Forecast = 0.0f;
        float Distance = 0.0f, FutureDistance = 0.0f;
        bool bUsable = false, bGoalSide = false, bFutureGoalSide = false;
    };
    inline FMarkPairValueIC52 BuildMarkPairValueIC52(float Legacy, bool bUsable,
        const FPointIC3& Marker, const FPointIC3& Target,
        const FPointIC3& MarkerFuture, const FPointIC3& TargetFuture,
        float LengthScale, float WidthScale, float Depth, float DistanceWeight, float Reading)
    {
        FMarkPairValueIC52 V;
        V.Legacy = Legacy;
        if (!bUsable || !FMath::IsFinite(Legacy) || Legacy <= -TNumericLimits<float>::Max() ||
            !FMath::IsFinite(Depth) || Depth <= 1.0f || LengthScale <= 0.0f || WidthScale <= 0.0f) return V;
        const FPointIC3 D = Marker - Target, F = MarkerFuture - TargetFuture;
        V.Distance = FPointIC3(D.X * LengthScale, D.Y * WidthScale).Size();
        V.FutureDistance = FPointIC3(F.X * LengthScale, F.Y * WidthScale).Size();
        if (!FMath::IsFinite(V.Distance) || !FMath::IsFinite(V.FutureDistance)) return V;
        // Same goal-side tolerance as ScoreDefensiveMarkerCandidate. The
        // prediction is a limited correction to distance, not a new order.
        V.bGoalSide = UnitIC3(Marker.X / Depth) <= UnitIC3(Target.X / Depth) + 0.04f;
        V.bFutureGoalSide = UnitIC3(MarkerFuture.X / Depth) <= UnitIC3(TargetFuture.X / Depth) + 0.04f;
        V.Forecast = FMath::Clamp((V.Distance - V.FutureDistance) * FMath::Max(0.0f, DistanceWeight), -180.0f, 180.0f) *
            0.65f * (0.35f + 0.65f * UnitIC3(Reading));
        V.bUsable = FMath::IsFinite(V.Forecast);
        return V;
    }
    struct FMarkExchangeIC52
    {
        int32 A = INDEX_NONE, B = INDEX_NONE;
        int32 Pairs = 0, Protected = 0, WrongSide = 0, LegacyLoss = 0, IndividualLoss = 0;
        float LegacyDelta = 0.0f, ForecastDelta = 0.0f, Gain = 0.0f;
        float DistanceDelta = 0.0f, FutureDistanceDelta = 0.0f;
        bool bBelowGain = false;
    };
    // The diagonal contains the exact previous (greedy) selector result.
    // Only one best two-way exchange per update: marker/target sets and
    // all explicit assignments remain unchanged. Stable strict tie-breaking.
    inline FMarkExchangeIC52 SelectMarkExchangeIC52(const FMarkPairValueIC52* Values, int32 Count,
        float MinGain, float MaxIndividualLoss)
    {
        FMarkExchangeIC52 R;
        if (!Values || Count < 2) return R;
        float BestGain = 0.0f;
        for (int32 I = 0; I < Count; ++I)
        for (int32 J = I + 1; J < Count; ++J)
        {
            ++R.Pairs;
            const auto& OldA = Values[I*Count+I]; const auto& OldB = Values[J*Count+J];
            const auto& NewA = Values[I*Count+J]; const auto& NewB = Values[J*Count+I];
            if (!OldA.bUsable || !OldB.bUsable || !NewA.bUsable || !NewB.bUsable)
            { ++R.Protected; continue; }
            // Never exchange a sound goal-side assignment for a worse one,
            // either now or at the short predicted endpoint.
            if ((OldA.bGoalSide && !NewA.bGoalSide) || (OldB.bGoalSide && !NewB.bGoalSide) ||
                (OldA.bFutureGoalSide && !NewA.bFutureGoalSide) || (OldB.bFutureGoalSide && !NewB.bFutureGoalSide))
            { ++R.WrongSide; continue; }
            const float DA = NewA.Legacy - OldA.Legacy, DB = NewB.Legacy - OldB.Legacy;
            if (DA + DB < 0.0f) { ++R.LegacyLoss; continue; }
            if (DA < -FMath::Max(0.0f, MaxIndividualLoss) || DB < -FMath::Max(0.0f, MaxIndividualLoss))
            { ++R.IndividualLoss; continue; }
            const float FD = NewA.Forecast + NewB.Forecast - OldA.Forecast - OldB.Forecast;
            const float Gain = DA + DB + FD;
            if (!FMath::IsFinite(Gain) || Gain <= BestGain) continue;
            BestGain = Gain; R.A = I; R.B = J;
            R.LegacyDelta = DA + DB; R.ForecastDelta = FD; R.Gain = Gain;
            R.DistanceDelta = NewA.Distance + NewB.Distance - OldA.Distance - OldB.Distance;
            R.FutureDistanceDelta = NewA.FutureDistance + NewB.FutureDistance - OldA.FutureDistance - OldB.FutureDistance;
        }
        if (BestGain <= FMath::Max(0.0f, MinGain))
        {
            R.bBelowGain = BestGain > 0.0f;
            R.A = R.B = INDEX_NONE;
            R.LegacyDelta = R.ForecastDelta = R.Gain = R.DistanceDelta = R.FutureDistanceDelta = 0.0f;
        }
        return R;
    }

    // IC5.3: tactical lane screening, not a pass/ball interception predictor.
    // Both snapshots use observed motion only. Other defenders' coverage is
    // combined by max, so covering an already screened lane adds little.
    struct FPassLaneIC53
    {
        FPointIC3 Start, End, FutureStart, FutureEnd;
        float Weight = 0.0f, Other = 0.0f, FutureOther = 0.0f;
    };
    inline float PassLaneWeightIC53(const FPointIC3& Source, const FPointIC3& Receiver,
        float Depth, float LengthScale, float WidthScale, float MinPass, float MaxPass)
    {
        const FPointIC3 D = Receiver - Source;
        if (Depth <= 1.0f || D.X >= -150.0f || Receiver.X < 0.0f || Receiver.X > Depth) return 0.0f;
        const float Range = PassRangeQualityIC3(FPointIC3(D.X*LengthScale, D.Y*WidthScale).Size(), MinPass, MaxPass);
        return Range * (0.5f + 0.5f*UnitIC3(1.0f - Receiver.X/Depth)) * UnitIC3(-D.X/600.0f);
    }
    inline float OtherLaneCoverIC53(const FPointIC3& Start, const FPointIC3& End,
        const FPointIC3& Defender, float Radius, float ReceiverRadius)
    {
        return FMath::Max(LaneThreatIC3(Start, End, Defender, Radius),
            0.60f * ReceiverPressureIC3(End, Defender, ReceiverRadius));
    }
    struct FPassLaneValueIC53
    {
        float Delta = 0.0f, CurrentDelta = 0.0f, FutureDelta = 0.0f, MaxLoss = 0.0f;
        int32 BestLane = INDEX_NONE;
        bool bSafe = false;
    };
    inline FPassLaneValueIC53 EvaluatePassLanesIC53(const FPassLaneIC53* Lanes, int32 Count,
        const FPointIC3& Base, const FPointIC3& Candidate, float Radius, float Reading)
    {
        FPassLaneValueIC53 R;
        float Weight = 0.0f, Best = 0.0f;
        const float ForecastWeight = 0.15f + 0.25f*UnitIC3(Reading);
        for (int32 I = 0; I < Count; ++I)
        {
            const auto& L = Lanes[I];
            if (L.Weight <= 0.0f) continue;
            const float Current = FMath::Max(L.Other, LaneThreatIC3(L.Start, L.End, Candidate, Radius)) -
                FMath::Max(L.Other, LaneThreatIC3(L.Start, L.End, Base, Radius));
            const float Future = FMath::Max(L.FutureOther, LaneThreatIC3(L.FutureStart, L.FutureEnd, Candidate, Radius)) -
                FMath::Max(L.FutureOther, LaneThreatIC3(L.FutureStart, L.FutureEnd, Base, Radius));
            R.MaxLoss = FMath::Max(R.MaxLoss, FMath::Max(-Current, -Future));
            const float Gain = L.Weight*((1.0f-ForecastWeight)*Current + ForecastWeight*Future);
            if (Gain > Best) { Best = Gain; R.BestLane = I; }
            R.CurrentDelta += L.Weight*Current; R.FutureDelta += L.Weight*Future;
            R.Delta += Gain; Weight += L.Weight;
        }
        // No appreciable loss of a previously screened line in either snapshot.
        if (Weight <= KINDA_SMALL_NUMBER) return R;
        R.Delta /= Weight; R.CurrentDelta /= Weight; R.FutureDelta /= Weight;
        R.bSafe = R.MaxLoss <= 0.10f && R.CurrentDelta >= -0.001f && R.Delta > 0.0f;
        return R;
    }
    inline bool PreserveCoverGapIC53(const FPointIC3& Base, const FPointIC3& Candidate,
        const FPointIC3& Mate, float Separation)
    {
        return (Candidate-Mate).Size()+1.0f >= FMath::Min(Separation, (Base-Mate).Size());
    }
    inline float PassLaneGainIC53(const FPassLaneValueIC53& Value, float Reading,
        float Shift, float Reach, float Arrival, float BaseArrival)
    {
        if (!Value.bSafe || !FMath::IsFinite(Arrival) || !FMath::IsFinite(BaseArrival) ||
            Arrival > 3.0f || Arrival > BaseArrival+0.35f || Reach <= 0.0f) return 0.0f;
        return Value.Delta*(0.35f+0.65f*UnitIC3(Reading)) -
            0.025f*Shift/Reach - 0.20f*FMath::Max(0.0f, Arrival-BaseArrival);
    }

    // IC5.4: coverage of a nominal defensive slot vacated by the presser.
    // Coverage is a geometric quality, not a probability of a ball recovery.
    inline float ZoneCoverIC54(const FPointIC3& Zone, const FPointIC3& P, float Radius)
    {
        return Radius > KINDA_SMALL_NUMBER ? UnitIC3(1.0f-(P-Zone).Size()/Radius) : 0.0f;
    }
    inline float VacatedDepartureIC54(const FPointIC3& Zone, const FPointIC3& Now,
        const FPointIC3& Next, const FPointIC3& Threat, float Radius)
    {
        const float Gap = (Now-Zone).Size(), FutureGap = (Next-Zone).Size();
        if (Radius <= 1.0f || Zone.X+250.0f > Threat.X || Gap < 0.65f*Radius ||
            FutureGap+25.0f < Gap || (Now-Threat).Size() >= (Zone-Threat).Size() ||
            (Next-Threat).Size() > (Now-Threat).Size()+25.0f) return 0.0f;
        return UnitIC3((FMath::Min(Gap,FutureGap)-0.65f*Radius)/(0.65f*Radius));
    }
    struct FVacatedSpaceValueIC54
    {
        float Delta = 0.0f, HomeLoss = 0.0f, Gain = 0.0f;
        bool bSafe = false;
    };
    inline FVacatedSpaceValueIC54 EvaluateVacatedSpaceIC54(const FPointIC3& Base, const FPointIC3& Candidate,
        const FPointIC3& Zone, float Radius, float Reach, float Departure, float Threat, float HomeThreat,
        float Other, float OtherHome, float Reading, float Arrival, float BaseArrival)
    {
        FVacatedSpaceValueIC54 R;
        const float Shift = (Candidate-Base).Size();
        if (Radius <= 1.0f || Reach <= 0.0f || Shift < 60.0f || Shift > Reach+1.0f ||
            !FMath::IsFinite(Arrival) || !FMath::IsFinite(BaseArrival) || Arrival > 3.0f || Arrival > BaseArrival+0.35f) return R;
        R.Delta = FMath::Max(UnitIC3(Other), ZoneCoverIC54(Zone,Candidate,Radius)) -
                  FMath::Max(UnitIC3(Other), ZoneCoverIC54(Zone,Base,Radius));
        R.HomeLoss = UnitIC3(HomeThreat)*(1.0f-FMath::Max(UnitIC3(OtherHome), ZoneCoverIC54(Base,Candidate,Radius)));
        if (R.Delta <= 0.0f || R.HomeLoss > 0.15f) return R;
        R.Gain = R.Delta*UnitIC3(Departure)*UnitIC3(Threat)*(0.35f+0.65f*UnitIC3(Reading)) -
            R.HomeLoss - 0.035f*Shift/Reach - 0.20f*FMath::Max(0.0f,Arrival-BaseArrival);
        R.bSafe = true;
        return R;
    }

    // IC5.4.2: compare motion in the carrier's moving frame. Keep all
    // current-position, depth, return and departure-strength requirements.
    inline float VacatedDepartureIC542(const FPointIC3& Zone, const FPointIC3& Now,
        const FPointIC3& Next, const FPointIC3& Threat, const FPointIC3& FutureThreat, float Radius)
    {
        const float Gap = (Now-Zone).Size(), FutureGap = (Next-Zone).Size();
        if (Radius <= 1.0f || Zone.X+250.0f > Threat.X || Gap < 0.65f*Radius ||
            FutureGap+25.0f < Gap || (Now-Threat).Size() >= (Zone-Threat).Size() ||
            (Next-FutureThreat).Size() > (Now-Threat).Size()+25.0f) return 0.0f;
        return UnitIC3((FMath::Min(Gap,FutureGap)-0.65f*Radius)/(0.65f*Radius));
    }

    // Euclidean closest displacement to To within the intersection of the
    // reach disk and the depth slab. The old radial-then-X-clamp discarded
    // usable lateral reach. This is only geometric, not a path guarantee.
    inline FPointIC3 ReachVacancyOffsetIC542(const FPointIC3& To, float Reach)
    {
        if (Reach <= 0.0f || !FMath::IsFinite(To.X) || !FMath::IsFinite(To.Y)) return FPointIC3();
        const float D = To.Size();
        if (D <= KINDA_SMALL_NUMBER) return FPointIC3();
        const FPointIC3 Radial = To*FMath::Min(1.0f, Reach/D);
        if (FMath::Abs(Radial.X) <= 250.0f) return Radial;
        const float X = FMath::Clamp(Radial.X,-250.0f,250.0f);
        const float YMax = FMath::Sqrt(FMath::Max(0.0f,Reach*Reach-X*X));
        return FPointIC3(X,FMath::Clamp(To.Y,-YMax,YMax));
    }

    // Only actual coverage of a nearby opponent, not distance to empty space.
    // Weight is the opponent's proximity to the nominal vacancy, discounted
    // for a forecast. Other represents the best teammate already covering it.
    inline float VacancyThreatDeltaIC542(const FPointIC3& Base, const FPointIC3& Candidate,
        const FPointIC3& Receiver, float Radius, float Weight, float Other)
    {
        return UnitIC3(Weight)*FMath::Max(0.0f,
            FMath::Max(UnitIC3(Other),ZoneCoverIC54(Receiver,Candidate,Radius))-
            FMath::Max(UnitIC3(Other),ZoneCoverIC54(Receiver,Base,Radius)));
    }

    inline FVacatedSpaceValueIC54 EvaluateVacatedSpaceIC542(const FPointIC3& Base, const FPointIC3& Candidate,
        const FPointIC3& Zone, float Radius, float Reach, float Departure, float Threat, float HomeThreat,
        float Other, float OtherHome, float Reading, float Arrival, float BaseArrival, float ReceiverDelta)
    {
        FVacatedSpaceValueIC54 R = EvaluateVacatedSpaceIC54(Base,Candidate,Zone,Radius,Reach,Departure,Threat,HomeThreat,
            Other,OtherHome,Reading,Arrival,BaseArrival);
        const float Shift = (Candidate-Base).Size();
        if (Radius <= 1.0f || Reach <= 0.0f || Shift < 60.0f || Shift > Reach+1.0f ||
            !FMath::IsFinite(Arrival) || !FMath::IsFinite(BaseArrival) || Arrival > 3.0f || Arrival > BaseArrival+0.35f ||
            R.Delta < 0.0f || R.HomeLoss > 0.15f) return R;
        // No stacking, no enlarged zone radius. A peripheral receiver screen
        // is worth at most 35% of a full core-coverage improvement.
        R.Delta = FMath::Max(R.Delta,0.35f*UnitIC3(ReceiverDelta));
        if (R.Delta <= 0.0f) return R;
        R.Gain = R.Delta*UnitIC3(Departure)*UnitIC3(Threat)*(0.35f+0.65f*UnitIC3(Reading)) -
            R.HomeLoss - 0.035f*Shift/Reach - 0.20f*FMath::Max(0.0f,Arrival-BaseArrival);
        R.bSafe = true;
        return R;
    }

    // IC5.4.3: use the existing arrival estimator for every probe. Arrival
    // along a ray need not be monotone (current position, turning cost).
    // Keep the original half/full candidates; only add time-feasible offsets
    // when at least one of those candidates misses the existing time window.
    inline bool VacancyArrivalAllowedIC543(float Arrival, float BaseArrival)
    {
        return FMath::IsFinite(Arrival) && FMath::IsFinite(BaseArrival) &&
            Arrival >= 0.0f && BaseArrival >= 0.0f && Arrival <= 3.0f && Arrival <= BaseArrival+0.35f;
    }
    struct FVacancyTemporalOffsetsIC543
    {
        FPointIC3 Offsets[3];
        int Count = 0, Tests = 0;
        bool bTriggered = false;
    };
    template<typename TArrival>
    inline FVacancyTemporalOffsetsIC543 BuildVacancyTemporalOffsetsIC543(
        const FPointIC3& Direction, float BaseArrival, const TArrival& Arrival)
    {
        FVacancyTemporalOffsetsIC543 R;
        const float Length = Direction.Size();
        // Leave a small margin over the original 60 cm minimum for conversion
        // between normalized and world coordinates. Never enlarge the ray.
        if (!FMath::IsFinite(Length) || Length < 62.0f ||
            !FMath::IsFinite(BaseArrival) || BaseArrival < 0.0f) return R;
        const auto Allowed = [&](float Fraction)
        {
            ++R.Tests;
            return VacancyArrivalAllowedIC543(Arrival(Direction*Fraction), BaseArrival);
        };
        const bool bHalf = 0.5f*Length >= 60.0f ? Allowed(0.5f) : true;
        const bool bFull = Allowed(1.0f);
        if (bHalf && bFull) return R;
        R.bTriggered = true;
        // Sample the whole interval, including possible feasible islands away
        // from the base. Refine only a bracket with a known feasible endpoint.
        const float First = 62.0f/Length;
        float Fractions[9]; bool Feasible[9];
        int Low = -1, High = -1;
        for (int I = 0; I < 9; ++I)
        {
            Fractions[I] = First+(1.0f-First)*(static_cast<float>(I)/8.0f);
            Feasible[I] = I == 8 ? bFull : Allowed(Fractions[I]);
            if (Feasible[I]) { if (Low < 0) Low = I; High = I; }
        }
        if (High < 0) return R;
        float Upper = Fractions[High];
        if (High < 8)
        {
            float Fail = Fractions[High+1];
            for (int I = 0; I < 5; ++I)
            {
                const float Mid = 0.5f*(Upper+Fail);
                if (Allowed(Mid)) Upper = Mid; else Fail = Mid;
            }
        }
        const auto Add = [&](float Fraction)
        {
            const FPointIC3 D = Direction*Fraction;
            if ((D-Direction*0.5f).Size() < 1.0f || (D-Direction).Size() < 1.0f) return;
            for (int I = 0; I < R.Count; ++I) if ((D-R.Offsets[I]).Size() < 1.0f) return;
            if (R.Count < 3) R.Offsets[R.Count++] = D;
        };
        // Keep a far, a small and an intermediate feasible choice. The full
        // tactical scorer, not the arrival estimate, chooses the winner.
        Add(Upper);
        Add(Fractions[Low]);
        const float Middle = 0.5f*(Fractions[Low]+Upper);
        int Closest = Low;
        for (int I = Low; I <= High; ++I)
            if (Feasible[I] && FMath::Abs(Fractions[I]-Middle) < FMath::Abs(Fractions[Closest]-Middle)) Closest = I;
        Add(Fractions[Closest]);
        return R;
    }

    // IC6.1: conservative local viability of a requested counterpress.
    // Arrival is a straight-line estimate to the contest radius, not a steal prediction.
    enum class ECounterPressDecisionIC61 { Keep, Committed, Late, NoCover };
    inline float CounterPressBudgetIC61(float Remaining, float MaxBudget, float Reading)
    {
        return FMath::Max(0.0f, FMath::Min(Remaining,
            FMath::Clamp(MaxBudget, 0.5f, 3.0f)*(0.65f+0.35f*UnitIC3(Reading))));
    }
    inline bool IsCounterPressCoverIC61(const FPointIC3& Mate, const FPointIC3& MateFuture,
        const FPointIC3& Pressure, const FPointIC3& PressureFuture,
        const FPointIC3& Source, const FPointIC3& SourceFuture, float Radius)
    {
        // An observed teammate must already be and remain goal-side of both.
        // Human input is not a promised future covering action (caller excludes human).
        if (!FMath::IsFinite(Radius) || Radius <= 0.0f) return false;
        return Mate.X <= FMath::Min(Pressure.X,Source.X)-100.0f &&
            MateFuture.X <= FMath::Min(PressureFuture.X,SourceFuture.X)-100.0f &&
            (Mate-Source).Size() <= Radius && (MateFuture-SourceFuture).Size() <= Radius;
    }
    inline ECounterPressDecisionIC61 DecideCounterPressIC61(float Distance, float CommitDistance,
        float Arrival, float Budget, bool bCover)
    {
        if (FMath::IsFinite(Distance) && Distance >= 0.0f && Distance <= FMath::Max(0.0f,CommitDistance))
            return ECounterPressDecisionIC61::Committed;
        if (!FMath::IsFinite(Arrival) || !FMath::IsFinite(Budget) || Arrival < 0.0f || Budget <= 0.0f || Arrival > Budget)
            return ECounterPressDecisionIC61::Late;
        return bCover ? ECounterPressDecisionIC61::Keep : ECounterPressDecisionIC61::NoCover;
    }

    // IC6.3.2: exit tolerance only for a covered, freshly confirmed pair.
    // No new press, no extension of the transition or configured absolute cap.
    enum class ECounterPressHoldIC632 { NotLate, NoCover, NoHistory, OverBudget, Hold };
    inline float CounterPressStableBudgetIC632(float Remaining,float Budget,float Cap,float Relief)
    {
        if (!FMath::IsFinite(Remaining) || !FMath::IsFinite(Budget) || !FMath::IsFinite(Cap) || !FMath::IsFinite(Relief) || Budget<=0.0f) return 0.0f;
        return FMath::Max(0.0f,FMath::Min(Remaining,FMath::Min(FMath::Clamp(Cap,0.5f,3.0f),Budget+FMath::Clamp(Relief,0.0f,0.25f))));
    }
    inline ECounterPressHoldIC632 DecideCounterPressHoldIC632(ECounterPressDecisionIC61 Raw,bool bCover,bool bSame,
        float Arrival,float Budget,float StableBudget)
    {
        using E=ECounterPressHoldIC632;
        if (Raw!=ECounterPressDecisionIC61::Late) return E::NotLate;
        if (!bCover) return E::NoCover;
        if (!bSame) return E::NoHistory;
        if (!FMath::IsFinite(Arrival) || !FMath::IsFinite(Budget) || !FMath::IsFinite(StableBudget) ||
            Budget<=0.0f || Arrival<=Budget || StableBudget<=Budget || Arrival>StableBudget) return E::OverBudget;
        return E::Hold;
    }

    // IC6.2 pure policy helpers. Numerical balance modulates a race margin,
    // never substitutes for geometry or arrival safety.
    enum class ECounterAttackDecisionIC62 { Retain, Carry, Outlet, Both };
    inline float CounterAttackMarginIC62(int32 Balance,float BaseMargin)
    {
        return FMath::Clamp(BaseMargin,0.05f,0.6f)+0.10f*FMath::Clamp(static_cast<float>(-Balance),0.0f,3.0f);
    }
    inline float CounterAttackPassWindowIC62(float Distance,float Speed,float MinTravel)
    {
        if (!FMath::IsFinite(Distance) || !FMath::IsFinite(Speed) || !FMath::IsFinite(MinTravel) ||
            Distance<0.0f || Speed<=1.0f || MinTravel<0.0f) return 1.e6f;
        // Nominal speed and a small preparation allowance, not ball physics.
        return 0.15f+FMath::Max(FMath::Max(0.15f,MinTravel),Distance/Speed);
    }
    inline bool IsCounterAttackRaceIC62(float ETA,float Required,float RivalETA,float Budget,float Margin)
    {
        return FMath::IsFinite(ETA) && FMath::IsFinite(Required) && FMath::IsFinite(RivalETA) &&
            FMath::IsFinite(Budget) && FMath::IsFinite(Margin) && ETA>=0.0f && Required>=ETA &&
            Budget>0.0f && Required<=Budget && RivalETA>=Required+FMath::Max(0.0f,Margin);
    }
    inline ECounterAttackDecisionIC62 DecideCounterAttackIC62(bool bCarry,bool bOutlet)
    {
        return bCarry ? (bOutlet ? ECounterAttackDecisionIC62::Both : ECounterAttackDecisionIC62::Carry) :
            (bOutlet ? ECounterAttackDecisionIC62::Outlet : ECounterAttackDecisionIC62::Retain);
    }

    // IC6.2.1: time-aligned path checks. These are nominal tactical estimates,
    // not the authoritative ball-flight or character collision simulation.
    inline int32 CounterAttackPathStepsIC621(float AuthoredDistance)
    {
        if (!FMath::IsFinite(AuthoredDistance) || AuthoredDistance <= 0.0f) return 0;
        return FMath::Clamp(FMath::CeilToInt(FMath::Min(AuthoredDistance,4800.0f)/100.0f),3,48);
    }
    inline float CounterAttackPassPointTimeIC621(float PassTime,float Fraction)
    {
        if (!FMath::IsFinite(PassTime) || PassTime < 0.15f || !FMath::IsFinite(Fraction)) return 1.e6f;
        return 0.15f + (PassTime-0.15f)*UnitIC3(Fraction);
    }
    inline float CounterAttackMarginIC621(int32 Balance,float BaseMargin)
    {
        return FMath::Clamp(BaseMargin,0.05f,0.6f)+0.05f*FMath::Clamp(static_cast<float>(-Balance),0.0f,3.0f);
    }
    inline bool IsCounterAttackPathPointSafeIC621(float TravelerETA,float RivalETA,float Margin)
    {
        return FMath::IsFinite(TravelerETA) && FMath::IsFinite(RivalETA) && FMath::IsFinite(Margin) &&
            TravelerETA>=0.0f && TravelerETA<1.e6f && RivalETA>=0.0f &&
            RivalETA>TravelerETA+FMath::Max(0.0f,Margin);
    }

    // IC6.2.2: classify an already rejected terminal race; never used to decide it.
    enum class ECounterAttackRaceRejectIC622
    {
        None, Invalid, PlayerBudget, BallBudget, BothBudget, RivalEarlier, Margin
    };
    inline ECounterAttackRaceRejectIC622 ClassifyCounterAttackRaceIC622(
        float ETA,float Required,float PassTime,float RivalETA,float Budget,float Margin,bool bCarry)
    {
        using E = ECounterAttackRaceRejectIC622;
        if (IsCounterAttackRaceIC62(ETA,Required,RivalETA,Budget,Margin)) return E::None;
        if (!FMath::IsFinite(ETA) || !FMath::IsFinite(Required) || !FMath::IsFinite(RivalETA) ||
            !FMath::IsFinite(Budget) || !FMath::IsFinite(Margin) || ETA<0.0f || ETA>=1.e6f ||
            Required<ETA || Budget<=0.0f || RivalETA<0.0f ||
            (!bCarry && (!FMath::IsFinite(PassTime) || PassTime<0.0f || PassTime>=1.e6f))) return E::Invalid;
        // Exclusive first cause: budget precedes competition at the endpoint.
        if (Required>Budget)
        {
            const bool bPlayerLate=ETA>Budget;
            const bool bBallLate=!bCarry && PassTime>Budget;
            if (bPlayerLate && bBallLate) return E::BothBudget;
            if (bPlayerLate) return E::PlayerBudget;
            if (bBallLate) return E::BallBudget;
            return E::Invalid;
        }
        if (RivalETA<Required) return E::RivalEarlier;
        if (RivalETA<Required+FMath::Max(0.0f,Margin)) return E::Margin;
        return E::Invalid; // defensive accounting for unexpected inputs
    }
    // IC6.3.1: a fixed grace deadline, not a sliding extension. The cap is
    // unchanged; exit relief cannot erase the positive terminal advantage.
    inline float CounterAttackStableBudgetIC631(float Remaining,float Cap,float Grace)
    {
        if (!FMath::IsFinite(Remaining) || !FMath::IsFinite(Cap) || !FMath::IsFinite(Grace)) return 0.0f;
        return FMath::Max(0.0f,FMath::Min(Cap,Remaining+FMath::Clamp(Grace,0.0f,1.0f)));
    }
    inline float CounterAttackStableMarginIC631(float Margin,float Relief)
    {
        return FMath::Max(0.05f,Margin-FMath::Min(FMath::Clamp(Relief,0.0f,0.10f),0.5f*Margin));
    }
    inline bool ShouldRevalidateCounterAttackIC631(bool bSame,bool bOriginBlocked,bool bRawRaceSafe,
        float ETA,float Required,float RivalETA,float Budget,float Margin)
    {
        return bSame && !bOriginBlocked && !bRawRaceSafe && IsCounterAttackRaceIC62(ETA,Required,RivalETA,Budget,Margin);
    }
    inline bool PreferCounterAttackStableCandidateIC631(bool bHasCandidate,bool bSame,bool bBestSame,float Slack,float BestSlack)
    {
        return !bHasCandidate || (bSame && !bBestSame) || (bSame==bBestSame && Slack>BestSlack);
    }
    inline bool IsCounterAttackFreshIC631(float Now,float Sample,float MaxAge)
    {
        return FMath::IsFinite(Now) && FMath::IsFinite(Sample) && FMath::IsFinite(MaxAge) && Now>=Sample && Now-Sample<=MaxAge;
    }

    // IC6.3.3: a finite residual of the previous positional contribution.
    // These helpers do not extend the actual tactical transition.
    inline float ReorganizationWeightIC633(float Now,float Start,float Duration)
    {
        if (!FMath::IsFinite(Now) || !FMath::IsFinite(Start) || !FMath::IsFinite(Duration) ||
            Duration<=0.0f || Now<Start) return 0.0f;
        const float Alpha=FMath::Clamp((Now-Start)/Duration,0.0f,1.0f);
        return 1.0f-Alpha*Alpha*(3.0f-2.0f*Alpha);
    }
    inline bool CanStartReorganizationIC633(float Now,float NominalEnd,float LastActive,float MaxAge,float Duration)
    {
        if (!FMath::IsFinite(Now) || !FMath::IsFinite(NominalEnd) || !FMath::IsFinite(LastActive) ||
            !FMath::IsFinite(MaxAge) || !FMath::IsFinite(Duration) || Now<NominalEnd ||
            LastActive<0.0f || MaxAge<0.0f || Duration<=0.0f || Now<LastActive || Now-LastActive>MaxAge) return false;
        return ReorganizationWeightIC633(Now,FMath::Max(NominalEnd,LastActive),Duration)>0.0f;
    }
    inline bool IsDefenseReorganizationDepthSafeIC633(float Delta,float BaseDepth,float TargetDepth,float ThreatDepth,
        bool bForward,float MaxShift,float ProjectionTolerance)
    {
        if (!FMath::IsFinite(Delta) || !FMath::IsFinite(BaseDepth) || !FMath::IsFinite(TargetDepth) ||
            !FMath::IsFinite(ThreatDepth) || !FMath::IsFinite(MaxShift) || !FMath::IsFinite(ProjectionTolerance) ||
            MaxShift<0.0f || ProjectionTolerance<0.0f || Delta==0.0f) return false;
        const float Shift=TargetDepth-BaseDepth;
        if (FMath::Abs(Shift)>MaxShift+ProjectionTolerance) return false;
        if (Delta<0.0f) return Shift<0.0f;
        // Do not preserve the advanced block for defenders/midfielders. A
        // free forward may ease back only if he remains goal-side of threat.
        return bForward && Shift>0.0f && TargetDepth<=ThreatDepth;
    }

}
