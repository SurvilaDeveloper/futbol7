#pragma once
#include "SoccerLastStepUC74.h"

// Game time seconds, world cm. This model never changes UC74 or the active kick.
namespace SoccerPreKickUC741
{
    namespace Base=SoccerStepPredictionUC73;
    namespace Audit=SoccerStepAuditUC731;
    namespace Last=SoccerLastStepUC74;
    using Point=Base::P73;
    struct FWindow
    {
        int Count=0,Leg=-1;
        float Landing=-1.f, Next=-1.f, Spare=-1.f;
    };
    inline float Period(const Base::FInput& I,const Base::FInput& A)
    {
        const float Dt=I.Pose.Time-A.Pose.Time;
        float Delta=I.Phase-A.Phase;
        if (Delta<-.5f) Delta+=1.f;
        if (!A.Id || A.Id+1!=I.Id || Dt<.001f || Dt>.085f || !(Delta>.0001f) ||
            !(I.Phase>=0.f && I.Phase<=1.f && A.Phase>=0.f && A.Phase<=1.f &&
            I.Rate>0.f && A.Rate>0.f) || Base::XY(I.Pose.Body,A.Pose.Body)>1100.f*Dt+8.f) return -1.f;
        const float P=Dt/Delta;
        return P>=.34f && P<=1.45f?P:-1.f;
    }
    inline FWindow Before(float Phase,float Speed,float P,float Start)
    {
        FWindow W;
        if (!(P>0.f && Start>=0.f && Start<=.5f)) return W;
        for (int Leg=0;Leg<2;++Leg)
        {
            float D=Base::AtSpeed(Speed,Leg).Phase-Phase;
            if (D<=0.f) D+=1.f;
            for (int Cycle=0;Cycle<2;++Cycle)
            {
                const float T=(D+Cycle)*P;
                if (T+.005f>Start)
                {
                    if (W.Next<0.f || T<W.Next) W.Next=T;
                    break;
                }
                ++W.Count;
                if (T>W.Landing) {W.Landing=T;W.Leg=Leg;W.Spare=Start-T;}
            }
        }
        return W;
    }
    struct FFit
    {
        float Along=0,Side=0,Cut=0,Residual=0,Rate=1;
        Point Want;
        unsigned Flags=0;
    };
    // Freeze the support toe until contact. The profile is a relative toe
    // separation, never an absolute pose transplanted onto the runner.
    inline FFit Fit(const Base::FPlan& Foot,Point Ball,Point Offset,float Radius,float AimX,float AimY)
    {
        FFit R;
        const float Rad=Foot.Yaw*.01745329252f,C=std::cos(Rad),S=std::sin(Rad);
        R.Want=Base::LocalToWorld(Ball,Foot.Toe.Z,C,S,Offset);
        R.Want.X-=Radius*AimX;
        R.Want.Y-=Radius*AimY;
        const auto E=Last::Diff(Foot.Toe,R.Want);
        R.Along=Last::Forward(E,C,S);
        R.Side=Last::Right(E,C,S);
        const float Remaining=Foot.Speed*Foot.Eta;
        if (Foot.Eta<.06f || Foot.Speed<190.f) R.Flags|=1u;
        if (R.Along<=2.f) R.Flags|=2u;
        if (!R.Flags && Remaining>0.f)
        {
            R.Cut=R.Along<.15f*Remaining?R.Along:.15f*Remaining;
            R.Rate=Remaining/(Remaining-R.Cut);
        }
        R.Residual=R.Along-R.Cut;
        if (std::fabs(R.Residual)>6.f) R.Flags|=4u;
        if (std::fabs(R.Side)>12.f) R.Flags|=8u;
        return R;
    }
}
