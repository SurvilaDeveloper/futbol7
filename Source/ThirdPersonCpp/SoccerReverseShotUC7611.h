#pragma once
#include <cmath>
namespace SoccerReverseShotUC7611
{
    // X and Y are ball minus player along the shot and to its right.
    // A positive turn reaches the legal side at Aim - 86 degrees.
    inline float AtSide(float X,float Y,float Sign)
    {
        return .06975647f*X-.99756405f*Sign*Y;
    }

    inline float Direction(float Error,float X,float Y)
    {
        const float Short=Error<0.f?-1.f:1.f;
        if (std::fabs(Error)>=145.f && AtSide(X,Y,Short)<-12.f &&
            AtSide(X,Y,-Short)>12.f) return -Short;
        return Short;
    }

    inline bool Behind(float LocalX,float Rear)
    {
        // Allow chassis overlap and the configured rear tolerance at full aim.
        return LocalX < -std::fmax(12.f,Rear)-.1f;
    }

    inline float Step(float Error,float Sign,float Budget,bool RearAim)
    {
        if (!RearAim) return std::fmax(-Budget,std::fmin(Budget,Error));
        float Arc=Error*Sign;
        if (Arc<0.f) Arc+=360.f;
        return Sign*std::fmin(Budget,std::fmax(0.f,Arc-86.f));
    }
}
