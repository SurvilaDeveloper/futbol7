#pragma once
#include <cmath>

namespace SoccerContactUC76131
{
    inline bool CanRetry(bool AlreadyRetried, bool PendingFree, bool Charging)
    {
        return !AlreadyRetried && PendingFree && !Charging;
    }

    // The ordinary physical envelope and both rear checks still apply.
    inline bool ExtendedReach(float Gap, float Distance, float Forward, float Side,
        float NormalRadius, float PhysicalLimit, float Width, float RearTolerance)
    {
        return std::isfinite(Gap) && Gap<=10.f && Distance>NormalRadius &&
            Distance<=90.f && Distance<=NormalRadius+14.f && Distance<=PhysicalLimit &&
            Forward>=-RearTolerance && std::fabs(Side)<=Width && std::fabs(Side)<=NormalRadius;
    }

    inline bool NeedsSetup(float Speed, float Front, float Side)
    {
        return Speed<=50.f && (Front<15.f || std::fabs(Side)>35.f);
    }
}
