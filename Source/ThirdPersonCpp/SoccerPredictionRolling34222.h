#pragma once

// Pure policy, shared by sweep and flat-ground fallback in the predictor.
namespace SoccerPredictionRolling34222
{
    inline bool IsBounce(float NormalSpeed, float MinimumBounceSpeed)
    {
        return NormalSpeed > 0.f && NormalSpeed >= (MinimumBounceSpeed > 0.f ? MinimumBounceSpeed : 0.f);
    }

    inline float TangentialRetention(bool bUseFix, bool bBounce, float Configured)
    {
        return bUseFix && !bBounce ? 1.f : (Configured < 0.f ? 0.f : (Configured > 1.f ? 1.f : Configured));
    }
}
