#pragma once
#include "SoccerApproachUC764.h"

namespace SoccerInterceptUC766
{
    using SoccerInverseUC763::FPoint;
    using SoccerInverseUC763::FSolution;
    struct FInput
    {
        int Profile;
        FPoint Actor,Aim,Velocity;
        float Yaw,YawRate,Limit,Accel,Rate,Clearance;
    };
    struct FPlan
    {
        FSolution Pose;
        FPoint Hit,Launch;
        float Run,Swing,Arrival,Initial;
        int Trials;
    };
    enum class EResult { Ready, Invalid, Path, Horizon, Residual, Blocked };

    inline float RunTime(float D,float V,float MaxV,float A)
    {
        const float Ramp=(MaxV-V)/A,Length=(MaxV+V)*.5f*Ramp;
        if (D>Length) return Ramp+(D-Length)/MaxV;
        return D>0.f?2.f*D/(V+std::sqrt(V*V+2.f*A*D)):0.f;
    }
    inline float DistanceAt(float T,float V,float MaxV,float A)
    {
        const float Ramp=std::fmin(T,(MaxV-V)/A);
        return Ramp*(V+.5f*A*Ramp)+(T-Ramp)*MaxV;
    }
    // Sample reads a single prediction built this frame. Solve for the earliest
    // feasible montage start rather than repeatedly extrapolating a moving target.
    template<class FSample>
    EResult Find(const FInput& I,FSample Sample,FPlan& Out,float Lead=0.f)
    {
        Out=FPlan{};
        if (I.Profile<0 || I.Profile>=6 || !(I.Rate>.0f && I.Limit>0.f && I.Accel>0.f &&
            I.YawRate>0.f && I.Clearance>0.f) || !std::isfinite(I.Velocity.X) ||
            !std::isfinite(I.Velocity.Y)) return EResult::Invalid;
        const float Swing=.001f*SoccerInverseUC763::Profiles[I.Profile].ContactMs/I.Rate;
        if (!(Swing>0.f && Swing<=.120f && Lead>=0.f && Lead<=.05f)) return EResult::Invalid;
        int Trials=0;
        const auto Evaluate=[&](float T,FPlan& P)->bool
        {
            ++Trials;
            if (!Sample(T+Lead+Swing,P.Hit) ||
                !SoccerInverseUC763::Solve(I.Profile,P.Hit,I.Aim,I.Actor,I.Yaw,P.Pose)) return false;
            const auto& G=P.Pose;
            const float Along=G.Travel>.001f?((G.Center.X-I.Actor.X)*I.Velocity.X+
                (G.Center.Y-I.Actor.Y)*I.Velocity.Y)/G.Travel:0.f;
            P.Initial=std::fmin(I.Limit,std::fmax(0.f,Along));
            const float Run=(T==0.f && G.Travel<=3.f)?0.f:RunTime(G.Travel,P.Initial,I.Limit,I.Accel);
            const float Turn=std::fmax(0.f,std::fabs(G.Turn)-2.f)/I.YawRate;
            P.Arrival=std::fmax(Run,Turn);
            P.Run=T;
            P.Swing=Swing;
            return std::isfinite(P.Arrival);
        };
        float Lo=0.f;
        FPlan Probe{};
        bool Found=false;
        for (int J=0;J<=44;++J)
        {
            const float T=.025f*J;
            if (!Evaluate(T,Probe)) return EResult::Path;
            if (Probe.Arrival<=T) { Out=Probe; Found=true; break; }
            Lo=T;
        }
        if (!Found) return EResult::Horizon;
        for (int J=0;J<9 && Out.Run-Lo>.0001f;++J)
        {
            const float T=.5f*(Lo+Out.Run);
            if (!Evaluate(T,Probe)) return EResult::Path;
            if (Probe.Arrival<=T) Out=Probe;
            else Lo=T;
        }
        Out.Trials=Trials;
        // At the 3 cm arrival threshold use the current swing prediction.
        if (Out.Run-Out.Arrival>.012f && Out.Pose.Travel>3.f) return EResult::Residual;
        if (!Sample(Out.Run,Out.Launch)) return EResult::Path;
        FPoint Previous{};
        const float End=Out.Run+Lead+Swing;
        // The capsule stops at Run. Include that corner explicitly, otherwise
        // a uniform chord across the turn can miss the closest approach.
        const int Before=Lead>0.f?int(std::ceil(Out.Run/.02f)):0;
        const int After=int(std::ceil((Lead>0.f?Lead+Swing:End)/.02f));
        const int N=Before+After;
        for(int J=0;J<=N;++J)
        {
            float T=J==N?End:End*J/N;
            if (Before>0 && J<N)
                T=J<Before?Out.Run*J/Before:Out.Run+(Lead+Swing)*(J-Before)/After;
            FPoint Ball{};
            if (!Sample(T,Ball)) return EResult::Path;
            const float Travel=Out.Pose.Travel;
            const float D=DistanceAt(T,Out.Initial,I.Limit,I.Accel);
            const float K=(T>=Out.Run || Travel<=.001f)?1.f:
                std::fmin(T/Out.Run,D/Travel);
            const FPoint R={I.Actor.X+(Out.Pose.Center.X-I.Actor.X)*K-Ball.X,
                I.Actor.Y+(Out.Pose.Center.Y-I.Actor.Y)*K-Ball.Y};
            if (!std::isfinite(R.X) || !std::isfinite(R.Y)) return EResult::Path;
            if (!SoccerApproachUC764::Clear(J?Previous:R,R,{0.f,0.f},I.Clearance))
                return EResult::Blocked;
            Previous=R;
        }
        return EResult::Ready;
    }
}
