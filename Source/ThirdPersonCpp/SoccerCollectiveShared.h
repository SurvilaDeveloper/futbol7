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
}
