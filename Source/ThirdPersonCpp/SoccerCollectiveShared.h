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
        float TrackingRadius, float Horizon, float MaxAdvance)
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
}
