#pragma once
#include <cmath>

namespace SoccerContactUC761
{
    // Only for the extra observation window. A negative value rejects it.
    inline float Reserve(float Speed,float Vertical,float Step,float Kick,float Support)
    {
        if (!(Speed>=1.f && Speed<=100.f && std::fabs(Vertical)<=10.f &&
              Step>0.f && Step<=.035f && Speed*Step<=2.5f &&
              Kick>=40.f && std::isfinite(Kick) && std::isfinite(Support) && Support>10.f))
            return -1.f;
        return .5f+.20f*Speed*Step;
    }

    // An observation can improve a distant strike even if the clip never
    // predicts a perfect intersection. This never grants physical contact.
    inline bool Useful(float Initial,float Predicted)
    {
        return std::isfinite(Initial) && Initial>=40.f && std::isfinite(Predicted) &&
            Predicted>=-20.f && Predicted<=45.f && Initial-std::fmax(0.f,Predicted)>=30.f;
    }
    inline float PhaseError(float Initial,float Current,int Steps)
    {
        if (!(Initial>=0.f && Initial<=1.f && Current>=0.f && Current<=1.f)) return -999.f;
        const float Delta=Current-Initial-.5f*Steps;
        return Delta-std::floor(Delta+.5f);
    }
}
