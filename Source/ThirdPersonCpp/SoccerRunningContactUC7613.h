#pragma once
#include <cmath>

namespace SoccerRunningContactUC7613
{
    enum class EDecision { Wait, Contact, Miss };

    inline EDecision Evaluate(float AgeSeconds, bool HasPose, float KickGapCm, bool Finishing)
    {
        if (!std::isfinite(AgeSeconds) || AgeSeconds < 0.f || AgeSeconds > .120f)
            return EDecision::Miss;
        if (HasPose && std::isfinite(KickGapCm) && KickGapCm <= 10.f)
            return EDecision::Contact;
        return Finishing || AgeSeconds >= .120f ? EDecision::Miss : EDecision::Wait;
    }
}
