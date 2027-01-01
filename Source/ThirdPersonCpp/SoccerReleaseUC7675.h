#pragma once
#include <cmath>

namespace SoccerReleaseUC7675
{
    // Seconds and centimetres. Only release the carry, never launch the ball.
    constexpr float Preview=.080f;
    inline bool Candidate(float Age,float Duration,float SpeedXY,float Vz,
        float Facing,float Front,float PredictedFront,bool ReadyNow,bool ReadyAtImpact)
    {
        return ReadyNow && ReadyAtImpact && Age>=.080f && Age<Duration &&
            SpeedXY>=0.f && SpeedXY<=150.f && std::fabs(Vz)<=60.f &&
            Facing>=.258819f && Front>=20.f && PredictedFront>=20.f;
    }

    // Require distinct observations. A missed frame or invalid pose resets the pair.
    inline bool Confirm(float Age,bool Good,float& Previous)
    {
        if (!Good) { Previous=-1.f; return false; }
        const bool Stable=Previous>=0.f && Age>Previous && Age-Previous<=.050f;
        Previous=Age;
        return Stable;
    }
}
