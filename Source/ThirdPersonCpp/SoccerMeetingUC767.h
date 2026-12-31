#pragma once
#include "SoccerApproachUC764.h"

// UC7.6.7. Ground plane, cm and seconds. +Y is the player's right.
// The final turn is about the capsule, at rest, in the launch update.
namespace SoccerMeetingUC767
{
    using SoccerInverseUC763::FPoint;
    struct FInput
    {
        FPoint Body,Target;
        float Yaw,Speed,Rate,Frame,Clearance,Horizon;
        int Profile;
    };
    struct FPlan
    {
        SoccerInverseUC763::FSolution Pose{};
        FPoint Ball{},StartBall{};
        float Run=0.f,Contact=0.f,Error=0.f,Heading=0.f;
    };
    enum class EResult { Ready, Invalid, NoRoot, Path, Blocked, Turn, Residual };
    inline float Length(float X,float Y){return std::sqrt(X*X+Y*Y);}

    // At a landing, N alternating steps must finish on the non-kicking leg.
    // BasePeriod is measured before shortening. The capsule speed is unchanged.
    inline int Shorten(int Land,int Kick,float BasePeriod,float Run,float& Cut)
    {
        Cut=0.f;
        if (Land<0 || Land>1 || Kick<0 || Kick>1 ||
            !(BasePeriod>.1f && BasePeriod<=.85f && Run>0.f)) return 0;
        for(int N=1;N<=4;++N)
        {
            if ((Land^(N&1))==Kick) continue;
            const float Amount=1.f-Run/(BasePeriod*N);
            if (Amount>=0.f && Amount<=.30f) { Cut=Amount; return N; }
        }
        return 0;
    }

    // Sample uses one native forecast per update. Distance is taken to the
    // capsule underneath the desired support ankle, never to the ball itself.
    template<class FSample>
    EResult Find(const FInput& I,FSample Sample,FPlan& Out)
    {
        Out=FPlan{};
        if (I.Profile<0 || I.Profile>=6 || !(I.Speed>0.f && std::isfinite(I.Speed) &&
            I.Rate>=.5f && I.Rate<=2.f && I.Frame>0.f && I.Frame<=.05f &&
            I.Clearance>0.f && I.Horizon>0.f && I.Horizon<=2.f)) return EResult::Invalid;
        const auto& P=SoccerInverseUC763::Profiles[I.Profile];
        const float Delay=I.Frame+.001f*P.ContactMs/I.Rate;
        const float End=I.Horizon-Delay;
        if (End<=0.f) return EResult::Invalid;
        const auto At=[&](float T,FPlan& Q)
        {
            Q.Run=T;
            Q.Contact=T+Delay;
            if (!Sample(Q.Contact,Q.Ball) ||
                !SoccerInverseUC763::Solve(I.Profile,Q.Ball,I.Target,I.Body,I.Yaw,Q.Pose)) return false;
            const float A=Q.Pose.Yaw*.01745329252f,C=std::cos(A),S=std::sin(A);
            const float X=P.BallX-P.SupportX,Y=P.BallY-P.SupportY;
            Q.Pose.Support={Q.Ball.X-C*X+S*Y,Q.Ball.Y-S*X-C*Y};
            Q.Pose.Center={Q.Pose.Support.X-C*P.SupportX+S*P.SupportY,
                Q.Pose.Support.Y-S*P.SupportX-C*P.SupportY};
            const float DX=Q.Pose.Center.X-I.Body.X,DY=Q.Pose.Center.Y-I.Body.Y;
            Q.Pose.Travel=Length(DX,DY);
            Q.Heading=Q.Pose.Travel>3.f?std::atan2(DY,DX)*57.29577951f:I.Yaw;
            Q.Error=Q.Pose.Travel-I.Speed*T;
            return std::isfinite(Q.Error);
        };
        if (!At(0.f,Out)) return EResult::Path;
        if (Out.Pose.Travel>3.f)
        {
            float Lo=0.f;
            // First positive-to-negative crossing. Sample densely enough for
            // close approaches and reject discontinuities instead of extrapolating.
            for(int K=1;K<=201;++K)
            {
                const float T=std::fmin(End,.01f*K);
                if (!At(T,Out)) return EResult::Path;
                if (Out.Error<=0.f) break;
                if (T>=End) return EResult::NoRoot;
                Lo=T;
            }
            for(int K=0;K<12;++K)
            {
                FPlan Mid{};
                const float T=.5f*(Lo+Out.Run);
                if (!At(T,Mid)) return EResult::Path;
                if (Mid.Error<=0.f) Out=Mid;
                else Lo=T;
            }
            if (std::fabs(Out.Error)>.05f) return EResult::Residual;
            // A montage cannot start between updates. Aim the last stride at
            // the next actual opportunity and brake only on that last update.
            if (Out.Run<I.Frame)
            {
                if (!At(I.Frame,Out)) return EResult::Path;
                if (Out.Error>.05f) return EResult::Residual;
            }
        }
        if (std::fabs(SoccerInverseUC763::Wrap(Out.Pose.Yaw-Out.Heading))>70.f)
            return EResult::Turn;
        if (!Sample(Out.Run,Out.StartBall)) return EResult::Path;
        // Test the relative segment, including the stop and the whole swing.
        FPoint Prev{};
        const int N=int(std::ceil(Out.Run/.02f)),M=int(std::ceil(Delay/.01f));
        for(int K=0;K<=N+M;++K)
        {
            const float T=K<N?Out.Run*float(K)/N:Out.Run+Delay*float(K-N)/M;
            FPoint B{};
            if (!Sample(T,B)) return EResult::Path;
            const float U=N?std::fmin(1.f,float(K)/N):0.f;
            const FPoint R={I.Body.X+U*(Out.Pose.Center.X-I.Body.X)-B.X,
                I.Body.Y+U*(Out.Pose.Center.Y-I.Body.Y)-B.Y};
            if (!std::isfinite(R.X) || !std::isfinite(R.Y)) return EResult::Path;
            if (!SoccerApproachUC764::Clear(K?Prev:R,R,{0.f,0.f},I.Clearance))
                return EResult::Blocked;
            Prev=R;
        }
        return EResult::Ready;
    }
}
