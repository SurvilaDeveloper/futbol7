#pragma once
#include <cmath>

namespace SoccerShotUC7614
{
    // A released shot can be superseded only during a normal ground chase.
    inline bool Replace(int Mode,bool Charging,bool Chase,bool Shot,bool Playable,
        bool Aerial,bool Steal,bool Restart,bool Follow)
    {
        return Mode==3 && Charging && Chase && Shot && Playable &&
            !Aerial && !Steal && !Restart && !Follow;
    }

    enum class EFamily { Stand, Running, Strike };
    inline EFamily Family(float EffectiveSpeed,float Maximum,bool Moving,bool Side)
    {
        if (!Side && std::isfinite(EffectiveSpeed) && std::isfinite(Maximum) &&
            Maximum>0.f && EffectiveSpeed>=.75f*Maximum)
            return EFamily::Strike;
        return Moving ? EFamily::Running : EFamily::Stand;
    }
}
