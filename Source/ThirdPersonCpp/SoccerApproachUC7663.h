#pragma once
#include <cmath>

namespace SoccerApproachUC7663
{
    // Leave locomotion in charge during the initial turn. A provisional yaw
    // would also select a lateral kick for a straight run starting sideways.
    inline bool Aligned(float ForwardDotVelocity)
    {
        return ForwardDotVelocity>=.985f;
    }

    // Follow the path until the final turn needs the remaining time.
    // Use a one-way transition so small ETA changes cannot alternate the goals.
    inline float Turn(float Travel,float PathError,float ShotError,float Rate,
        float Dt,float MaxSpeed,bool& Final)
    {
        if (!(Rate>0.f && Dt>0.f && MaxSpeed>0.f)) return 0.f;
        const float Limit=Rate*Dt;
        const float ToPath=std::copysign(std::fmin(std::fabs(PathError),Limit),PathError);
        const float Reserve=std::fabs(ShotError-ToPath)/Rate+.070f+Dt;
        if (Travel<=75.f || Travel/MaxSpeed<=Reserve) Final=true;
        return Final?std::copysign(std::fmin(std::fabs(ShotError),Limit),ShotError):ToPath;
    }
}
