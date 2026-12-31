#pragma once
#include "SoccerPlantUC7667.h"
#include "SoccerInverseUC763.h"

namespace SoccerFootUC76610
{
    // Setup uses a forecast, Live uses the unmodified leg in the incoming pose.
    // Release never reads a new target (in particular, never chase a launched ball).
    enum { Release=0, Setup=1, Live=2 };
    inline int Phase(int Index,float Ms)
    {
        if (Index<0 || Index>=6) return Release;
        const auto& P=SoccerInverseUC763::Profiles[Index];
        if (!(Ms>0.f && Ms<=P.EndMs)) return Release;
        if (Ms>=P.BeginMs) return Live;
        return Ms>=P.BeginMs-32.f ? Setup : Release;
    }

    template<class V>
    V Residual(V Ball,V Foot,V Toe)
    {
        const V Axis=Toe-Foot;
        const float T=V::DotProduct(Ball-Foot,Axis)/std::fmax(.001f,V::DotProduct(Axis,Axis));
        return Ball-Foot-Axis*std::fmax(0.f,std::fmin(1.f,T));
    }

    // Minimum useful translation toward a 9 cm surface gap. Saturate each
    // component independently, then solve for the smallest usable fraction.
    template<class V>
    V Goal(V Error,V Up,float Radius)
    {
        const V Zero=Up*0.f;
        const float D=Error.Size();
        if (!(Radius>=10.9f && Radius<=11.1f && D>Radius+10.f && D<=Radius+19.f)) return Zero;
        const float Z=V::DotProduct(Error,Up);
        const V XY=Error-Up*Z;
        const V Limit=XY*(5.f/std::fmax(5.f,XY.Size()))+Up*std::fmin(8.f,std::fmax(0.f,Z));
        if ((Error-Limit).Size()>Radius+10.f) return Zero;
        float Lo=0.f,Hi=1.f;
        for(int I=0;I<10;++I)
        {
            const float Mid=(Lo+Hi)*.5f;
            const V Trial=XY*std::fmin(Mid,5.f/std::fmax(5.f,XY.Size()))+
                Up*std::fmin(8.f,std::fmax(0.f,Z*Mid));
            if ((Error-Trial).Size()>Radius+9.f) Lo=Mid; else Hi=Mid;
        }
        return XY*std::fmin(Hi,5.f/std::fmax(5.f,XY.Size()))+
            Up*std::fmin(8.f,std::fmax(0.f,Z*Hi));
    }

    template<class V>
    V Advance(V Previous,V Desired,float Dt,bool Fading)
    {
        if (!(Dt>0.f && Dt<=.04f) || Previous.ContainsNaN() || Desired.ContainsNaN()) return V{0.f,0.f,0.f};
        const V Diff=Desired-Previous;
        const float MaxStep=Fading ? 150.f*Dt : std::fmin(4.f,240.f*Dt);
        const V Step=Previous+Diff*std::fmin(1.f,MaxStep/std::fmax(.001f,Diff.Size()));
        return Step*(9.f/std::fmax(9.f,Step.Size()));
    }
}
