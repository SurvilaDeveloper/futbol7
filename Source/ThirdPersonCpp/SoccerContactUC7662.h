#pragma once
#include "SoccerInverseUC763.h"
#include "SoccerRunningContactUC7613.h"

namespace SoccerContactUC7662
{
    constexpr int Count=int(sizeof(SoccerInverseUC763::Profiles)/sizeof(SoccerInverseUC763::FProfile));
    static_assert(Count==6,"Expected three left/right pairs");
    template<class T>
    inline int Index(T* Clip,T* const (&Clips)[Count])
    {
        if (!Clip) return -1;
        int Found=-1;
        for (int I=0;I<Count;++I)
            if (Clip==Clips[I])
            {
                if (Found>=0) return -1;
                Found=I;
            }
        return Found;
    }

    inline int Leg(int Profile,bool Six)
    {
        return Profile>=0 && Profile<(Six?Count:4)?Profile%2:-1;
    }

    // Compare calibrated ball offsets, not the nearest foot from the last stride.
    // Distances here are capsule setup errors, never collision tolerances.
    inline int Choose(int Pick,float Own,float Other,bool Locked)
    {
        if (Locked || Pick<0 || Pick>=Count || !std::isfinite(Own) || !std::isfinite(Other) ||
            Own<0.f || Other<0.f || Own<=10.f || Other+5.f>Own) return Pick;
        return Pick^1;
    }

    // A locomotion pose cannot seed a sweep. A calibrated window is a lower
    // bound, never a substitute for the live foot, ball and ownership gates.
    inline bool Early(int Profile,float CursorMs,float Age,bool Calibrated)
    {
        if (Profile<0 || Profile>=Count) return false;
        return !(Age>0.f && CursorMs>.001f && std::isfinite(CursorMs)) ||
            (Calibrated && CursorMs<SoccerInverseUC763::Profiles[Profile].BeginMs);
    }
}
