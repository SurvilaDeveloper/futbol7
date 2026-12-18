#pragma once

namespace SoccerClearanceUC67
{
    // A continuation must still be near the original strike and leaving goal.
    // Distances in cm, projected speeds in cm/s. Never extend the first window.
    inline bool NearStrike(float Age,float Travel)
    {
        return Age>=0.f && Travel>=0.f && ((Age<=.12f && Travel<=12.f) ||
            (Age<=.05f && Travel<=45.f));
    }
    inline bool IsContinuation(float Age,float Travel,float OutfieldSpeed,float RelativeRadialSpeed)
    {
        return NearStrike(Age,Travel) && OutfieldSpeed>=(Travel<=12.f?100.f:900.f) && RelativeRadialSpeed>=0.f;
    }
}
