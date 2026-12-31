#pragma once
#include "SoccerCapsuleUC7669.h"
#include "SoccerFootUC76610.h"

// Centimetres above the capsule base. Only the striking leg can use this budget.
namespace SoccerLiftUC7673
{
    constexpr float Ceiling=40.f, Extra=16.f;
    inline bool Forecast(float H,float Vz,float Dt)
    {
        return H>=8.f && H<=82.f && Vz>=-600.f && Vz<=300.f && Dt>.001f && Dt<=.04f;
    }

    // Project the measured heel-to-toe curve at the requested montage time.
    // Estimate only the vertical improvement, never add horizontal reach.
    inline float EstimatedGap(int Profile,float Ms,float X,float Y,float Z,float Rate,float Dt)
    {
        if (Profile<0 || Profile>=6 || !(Rate>=.5f && Rate<=2.f && Dt>.001f && Dt<=.04f &&
            Z>26.f && Z<=Ceiling && std::isfinite(X) && std::isfinite(Y))) return 1.e6f;
        const auto& P=SoccerInverseUC763::Profiles[Profile];
        if (!(Ms>=P.BeginMs && Ms<=P.EndMs)) return 1.e6f;
        const auto E=SoccerCapsuleUC7669::Residual(Profile,Ms-P.ContactMs,{X,Y,Z});
        const float Available=std::fmin(Extra,std::fmin(360.f,6.f/Dt)*Ms*.001f/Rate);
        const float Dz=E.Z-std::fmin(Available,std::fmax(0.f,E.Z));
        return std::sqrt(E.X*E.X+E.Y*E.Y+Dz*Dz)-11.f;
    }

    template<class V> V Goal(V Error,V Up,float Radius)
    {
        const float Z=V::DotProduct(Error,Up);
        const V Flat=Error-Up*Z;
        if (!(Radius>=10.9f && Radius<=11.1f && Z>0.f && Error.Size()>Radius+10.f &&
            Flat.Size()<=Radius+10.f && std::isfinite(Z))) return Up*0.f;
        // Use the smallest fraction of the residual that closes the gap.
        const auto At=[&](float U)
        {
            return Flat*std::fmin(U,5.f/std::fmax(.001f,Flat.Size()))+Up*std::fmin(Extra,Z*U);
        };
        if ((Error-At(1.f)).Size()>Radius+10.f) return Up*0.f;
        float Lo=0.f,Hi=1.f;
        for (int I=0;I<10;++I)
        {
            const float Mid=.5f*(Lo+Hi);
            if ((Error-At(Mid)).Size()>Radius+9.f) Lo=Mid; else Hi=Mid;
        }
        return At(Hi);
    }

    template<class V> V Step(V Prev,V GoalDelta,V Up,float Dt,float Highest,bool Release)
    {
        if (!(Dt>.001f && Dt<=.04f && std::isfinite(Highest)) ||
            Prev.ContainsNaN() || GoalDelta.ContainsNaN()) return Up*0.f;
        const V Diff=GoalDelta-Prev;
        const float Dz=V::DotProduct(Diff,Up);
        const V Flat=Diff-Up*Dz;
        const float Speed=Release?150.f:240.f;
        const float StepZ=std::fmin(6.f,(Release?270.f:360.f)*Dt);
        const V Next=Prev+Flat*std::fmin(1.f,std::fmin(4.f,Speed*Dt)/std::fmax(.001f,Flat.Size()))+
            Up*std::fmax(-StepZ,std::fmin(StepZ,Dz));
        const float Z=V::DotProduct(Next,Up);
        const V Lateral=Next-Up*Z;
        // Never lower an authored pose already above the ceiling.
        return Lateral*(5.f/std::fmax(5.f,Lateral.Size()))+
            Up*std::fmax(0.f,std::fmin(Z,std::fmin(Extra,Ceiling-Highest)));
    }
}
