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
}
