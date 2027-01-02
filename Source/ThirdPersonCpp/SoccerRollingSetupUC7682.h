#pragma once
#include "SoccerSetupUC76811.h"

// Local, grounded adjustment only. The caller owns the trajectory and launch.
namespace SoccerRollingSetupUC7682
{
    using SoccerInverseUC763::FPoint;
    using SoccerInverseUC763::FSolution;

    inline bool Rolling(float Speed,float Vertical,float Height,float Radius)
    {
        return Speed>1.f && Speed<=100.f && std::fabs(Vertical)<=5.f &&
            SoccerInverseUC763::Stationary(0.f,Height,Radius);
    }
    struct FInput
    {
        FPoint Body,Aim,Velocity;
        float Yaw,Cap,Accel,Seconds,Distance;
    };
    struct FPlan
    {
        FSolution Pose{};
        FPoint Ball{};
        float Setup=0.f,Contact=0.f;
    };

    // Scan forward in physical time. Only a zero-setup solution authorizes
    // starting the montage this tick. Recompute from measured state next tick.
    template<class FSample>
    bool Solve(int Profile,float Rate,const FInput& In,FSample Sample,FPlan& Out)
    {
        if (Profile<0 || Profile>=6 || !(Rate>0.f && std::isfinite(Rate) &&
            In.Cap>0.f && In.Accel>0.f && In.Seconds>=0.f && In.Distance>=0.f)) return false;
        const float Delay=.001f*SoccerInverseUC763::Profiles[Profile].ContactMs/Rate;
        if (!(Delay>0.f && Delay<=.120f)) return false;
        const float Cap=std::fmin(In.Cap,250.f);
        for (int K=0;K<=50;++K)
        {
            const float T=.020f*K;
            if (T>In.Seconds+.0001f) break;
            FPoint Hit{};
            FSolution Goal{};
            if (!Sample(T+Delay,Hit) ||
                !SoccerInverseUC763::Solve(Profile,Hit,In.Aim,In.Body,In.Yaw,Goal)) return false;
            if (K==0)
            {
                if (!SoccerSetupUC76811::Ready(Goal.Travel,Goal.Turn)) continue;
            }
            else
            {
                if (Goal.Travel>In.Distance+3.f || std::fabs(Goal.Turn)>180.f*T+3.f) continue;
                const float Along=((Goal.Center.X-In.Body.X)*In.Velocity.X+
                    (Goal.Center.Y-In.Body.Y)*In.Velocity.Y)/std::fmax(.01f,Goal.Travel);
                const float Initial=std::fmin(Cap,std::fmax(-Cap,Along));
                if (Goal.Travel>SoccerBackstepUC768::Available(T,Initial,Cap,In.Accel)+3.f) continue;
            }
            Out={Goal,Hit,T,T+Delay};
            return true;
        }
        return false;
    }

    inline float TrackingCap(float Error,float Dt,float Limit)
    {
        return Dt>0.f?std::fmin(std::fmin(250.f,Limit),Error/Dt):0.f;
    }
}
