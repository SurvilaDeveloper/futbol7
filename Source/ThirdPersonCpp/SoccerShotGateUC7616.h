#pragma once
#include <cmath>

namespace SoccerShotGateUC7616
{
    enum class EChoice { Keep, Switch, Adjust };
    struct FFoot
    {
        float Live=0.f, Gap=0.f;
        int Quality=0;
        bool Covered=false;
    };
    inline EChoice Choose(const FFoot& Pick,const FFoot& Other,bool CanSwap,bool Leaving)
    {
        // 10 cm is the existing live gate. The extra margin here is forecast
        // uncertainty only. It never authorizes a physical impulse.
        if (!std::isfinite(Pick.Live) || Pick.Live<=10.f || !Pick.Covered)
            return EChoice::Keep;
        if (Pick.Quality>0 && (!std::isfinite(Pick.Gap) || Pick.Gap<=10.f))
            return EChoice::Keep;
        if (CanSwap && Other.Covered && Other.Quality==3 && std::isfinite(Other.Gap) &&
            Other.Gap<=8.f && (Pick.Quality==0 || Pick.Gap-Other.Gap>=5.f))
            return EChoice::Switch;
        if (Pick.Quality==0) return Leaving ? EChoice::Adjust : EChoice::Keep;
        return Pick.Gap>18.f ? EChoice::Adjust : EChoice::Keep;
    }

    inline bool Expired(float Now,float FirstAdjust,float Retry)
    {
        return (FirstAdjust>=0.f && (Now<FirstAdjust || Now-FirstAdjust>=.30f)) ||
               (Retry>=0.f && (Now<Retry || Now-Retry>=1.25f));
    }
}
