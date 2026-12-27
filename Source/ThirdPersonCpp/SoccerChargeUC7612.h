#pragma once
#include <cmath>
namespace SoccerChargeUC7612
{
    inline bool Hold(int Mode,bool Charging,bool ReleaseOrder,bool Restart)
    {
        return Mode==3 && Charging && ReleaseOrder && !Restart;
    }
    inline bool Control(bool Held,bool Header,bool Aerial,bool Steal,bool Playable)
    {
        return Held && !Header && !Aerial && !Steal && Playable;
    }
    // Bit 0 left, bit 1 right. Hysteresis matches the UC753 landing probe.
    inline bool Low(float Ankle,float Toe,bool WasLow)
    {
        return Ankle>=2.f && Toe>=-6.f && Ankle<=(WasLow?15.f:12.f) && Toe<=(WasLow?4.f:.5f);
    }
    inline bool InWindow(float Age,float SinceHit)
    {
        return Age>=0.f && Age<=.25f && std::isfinite(SinceHit) && SinceHit<=.15f;
    }
}
