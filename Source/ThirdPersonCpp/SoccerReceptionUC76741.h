#pragma once
#include "SoccerCushionUC7674.h"

namespace SoccerReceptionUC76741
{
    inline bool Approach(float Speed,float Distance,float Closing)
    {
        return Speed>=480.f && Speed<=2200.f && Distance>12.f && Distance<=460.f &&
            Closing>=.2f && Closing<=1.001f;
    }

    // A steering target is never evidence of contact. Prefer the first reachable
    // low sample, compensating for the player's existing motion while braking.
    inline bool Reachable(float Time,float Height,float Remaining,float MaxSpeed,
                          float Residual,float Acceleration)
    {
        return Time>=.012f && Time<=.36f && Height>=8.f && Height<=40.f &&
            MaxSpeed>0.f && Acceleration>0.f && Remaining>=0.f &&
            Remaining<=MaxSpeed*Time+12.f && Residual>=0.f &&
            Residual<=.5f*Acceleration*Time*Time+16.f;
    }

    inline int ContactLeg(int Preferred,bool OtherAvailable,float Left,float Right,float Radius)
    {
        if (Preferred!=0 && Preferred!=1) return -1;
        if (SoccerCushionUC7674::Contact(Preferred?Right:Left,Radius)) return Preferred;
        if (OtherAvailable && SoccerCushionUC7674::Contact(Preferred?Left:Right,Radius)) return 1-Preferred;
        return -1;
    }
}
