#pragma once
#include <cmath>

namespace SoccerStandUC7676
{
    // Local horizontal coordinates in cm. Keep the existing side of the ball.
    inline bool NeedsRoom(float Front,float Side)
    {
        return Front<20.f || std::fabs(Side)>30.f;
    }
    inline float SideGoal(float Side)
    {
        return std::fmax(-14.f,std::fmin(14.f,Side));
    }
    // Same tolerance as UC7613. No nearest-foot or timeout fallback.
    inline bool Contact(bool Measured,float Front,float Gap,float Radius)
    {
        return Measured && std::isfinite(Front) && Front>0.f &&
            std::isfinite(Radius) && Radius>0.f && std::isfinite(Gap) &&
            Gap>=-Radius && Gap<=10.f;
    }
}
