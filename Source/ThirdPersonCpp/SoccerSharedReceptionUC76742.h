#pragma once
#include <cmath>

namespace SoccerSharedReceptionUC76742
{
    enum class EAction { Shot, Pursue, Receive, Lost };
    // Lock only the final approach. Earlier pursuit remains open to a new
    // calibrated swing. A later change of possession is handled by UC7616.
    inline EAction Decide(bool Locked,bool Expired,bool CanTouch,bool LiveShot,
        float Speed,float Closing,float Distance,float Radius)
    {
        if (!(std::isfinite(Speed) && std::isfinite(Closing) && std::isfinite(Distance) &&
            Speed>=0.f && Radius>0.f && Distance>=0.f))
            return Locked?EAction::Lost:EAction::Shot;
        if (Locked && Expired) return EAction::Lost;
        if (!Locked && (LiveShot || Speed<480.f || Closing<=0.f)) return EAction::Shot;
        if (CanTouch && Distance<=Radius) return EAction::Receive;
        if (Locked && (Closing<=0.f || Speed<100.f || Distance>240.f)) return EAction::Lost;
        return EAction::Pursue;
    }
    inline bool UseLiveBall(bool Within,float Distance,float Radius,float FootReach)
    {
        return !Within && (Distance<=Radius || Distance<=FootReach);
    }
}
