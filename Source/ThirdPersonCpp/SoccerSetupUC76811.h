#pragma once
#include "SoccerInverseUC763.h"
#include "SoccerBackstepUC768.h"

namespace SoccerSetupUC76811
{
    using SoccerInverseUC763::FPoint;
    using SoccerInverseUC763::FSolution;
    inline bool Ready(float Error,float Turn)
    {
        return Error>=0.f && Error<=SoccerBackstepUC768::Tolerance && std::fabs(Turn)<=3.f;
    }
    // Keep the selected power family. Prefer less travel and less final rotation.
    inline float Cost(const FSolution& Goal,bool FailedLeg)
    {
        return Goal.Travel+.24f*std::fabs(Goal.Turn)+(FailedLeg?100.f:0.f);
    }
    // Local coordinates relative to the shot, not the current mesh yaw.
    // Steer clear of a ball behind the capsule before closing the lateral gap.
    inline SoccerBackstepUC768::FStep Step(float Front,float Side,float Flank,
        float X,float Y,float Dt,float Limit)
    {
        using SoccerBackstepUC768::Length;
        const float Error=Length(X,Y);
        if (Error<=SoccerBackstepUC768::Tolerance) return {0,0,0,true};
        if (!(Dt>0 && Dt<=.05f && Limit>0 && std::isfinite(Error))) return {0,0,0,false};
        if (Front<0.f)
        {
            X=Front-6.f;
            Y=Side-Flank*std::fmin(41.f,27.f+.35f*std::fabs(Side));
        }
        const float D=Length(X,Y);
        const float Cap=std::fmin(std::fmin(250.f,Limit),std::fmin(D/Dt,15.f*Error));
        return {X/D,Y/D,Cap,false};
    }
}

namespace SoccerSetupUC76812
{
    constexpr float BaseCm=130.f, MaximumCm=180.f, MarginCm=20.f;

    // Measure the detour once when the ball first crosses into the front
    // half-plane. Never renew the allowance on subsequent steering ticks.
    inline float Limit(float Travel,float Remaining)
    {
        if (!(Travel>=0.f && Travel<BaseCm && Remaining>=0.f && std::isfinite(Remaining)))
            return BaseCm;
        return std::fmin(MaximumCm,std::fmax(BaseCm,Travel+Remaining+MarginCm));
    }
    inline bool Crossed(bool& Pending,float Front)
    {
        if (!Pending || !(Front>=0.f)) return false;
        Pending=false;
        return true;
    }
}
