#pragma once
#include <cmath>

namespace SoccerContactUC7617
{
    // Side passes only. Keep the normal radius and both forward tests.
    inline bool Lateral(float Gap,float Distance,float BodyFront,float AimFront,float Side,
                        float Radius,float Width)
    {
        return std::isfinite(Gap) && Gap<=8.f && Distance>0.f && Distance<=Radius &&
            BodyFront>0.f && AimFront>=0.f && std::fabs(Side)>Width &&
            std::fabs(Side)<=Width+10.f;
    }

    inline bool Repeat(bool SameClip,float Movement,float Turn,float SpeedChange)
    {
        return SameClip && Movement<4.f && std::fabs(Turn)<6.f && SpeedChange<50.f;
    }

    inline bool Adjust(bool Slow,bool Repeated,bool Covered,int Quality,float Forecast,float Live)
    {
        if (std::isfinite(Live) && Live<=10.f) return false;
        if (Repeated) return true;
        return Slow && Covered && Quality>=2 && std::isfinite(Forecast) && Forecast>10.f;
    }

    // Both samples belong to one montage and ball launch. Keep only short,
    // continuous intervals. No interpolation through a teleport or stale pose.
    template<class Vector,class DistanceFn>
    inline float Sweep(float Start,float End,float PreviousGap,float Live,float Radius,
                       const Vector& A,const Vector& B,const Vector& C,const Vector& D,
                       const Vector& Ball0,const Vector& Ball1,DistanceFn Distance)
    {
        if (!(Start>=0.f && End>Start && End<=.120f && End-Start<=.040f &&
              PreviousGap>10.f && Live>10.f && Live<=22.f && Radius>0.f &&
              (A-C).Size()<=65.f && (B-D).Size()<=65.f &&
              (Ball1-Ball0).Size()<=25.f)) return Live;
        float Best=Live;
        for (int I=1;I<12;++I)
        {
            const float T=float(I)/12.f;
            const float Gap=Distance(Ball0+(Ball1-Ball0)*T,A+(C-A)*T,B+(D-B)*T)-Radius;
            if (std::isfinite(Gap) && Gap<Best) Best=Gap;
        }
        return Best<=9.f?Best:Live;
    }
}
