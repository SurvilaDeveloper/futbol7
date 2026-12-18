#pragma once
#include "SoccerSelfContactAuditUC65.h"

namespace SoccerPassExitUC66
{
    // A shallow static intersection can hide deep intrusion during motion.
    inline bool DynamicEdgeUC662(float StaticGap,float MovingGap,float HitS)
    {
        return StaticGap>-3.f && StaticGap<0.f && MovingGap<=-12.f &&
            HitS>=0.f && HitS<=.030f;
    }

    struct FExit
    {
        bool bValid=false,bRisk=false,bClear=false,bMovingOnly=false,bDynamicEdgeUC662=false;
        float FixedGap=0.f,MovingGap=0.f,HitTime=-1.f,Shift=0.f;
    };
    inline FExit Evaluate(const SoccerSelfContactAuditUC65::FInput& I,bool bSearch=true)
    {
        using namespace SoccerSelfContactAuditUC65;
        FExit E;
        if (!I.Valid()) return E;
        const auto Fixed=Predict(I,false), Moving=Predict(I,true);
        E.bValid=Fixed.bValid&&Moving.bValid;
        E.FixedGap=Fixed.MinClearance; E.MovingGap=Moving.MinClearance;
        E.HitTime=Moving.HitTime;
        E.bClear=E.bValid&&!Fixed.bGeometry&&!Moving.bGeometry&&
            Fixed.InitialClearance>0.f&&Fixed.MinClearance>=1.f&&Moving.MinClearance>=1.f;
        E.bRisk=E.bValid&&!Fixed.bInitialOverlap&&Fixed.bEligible&&Moving.bEligible&&
            Fixed.HitTime<=.045f&&Moving.HitTime<=.045f&&
            Fixed.MinClearance<=-3.f&&Moving.MinClearance<=-3.f;
        E.bMovingOnly=E.bValid&&!Fixed.bInitialOverlap&&!Fixed.bEligible&&Moving.bEligible&&
            Moving.HitTime<=.030f&&Fixed.MinClearance>=0.f&&Fixed.MinClearance<=.75f&&
            Moving.MinClearance<=-6.f;
        E.bRisk=E.bRisk||E.bMovingOnly;
        // Separate candidate flag preserves existing lateral fallback and poke rules.
        E.bDynamicEdgeUC662=E.bValid&&!Fixed.bInitialOverlap&&Moving.bEligible&&
            DynamicEdgeUC662(E.FixedGap,E.MovingGap,E.HitTime);
        if (!E.bRisk||!bSearch) return E;
        const float Speed=std::sqrt(I.Velocity.X*I.Velocity.X+I.Velocity.Y*I.Velocity.Y);
        if (Speed<1.f) return E;
        const V Side(-I.Velocity.Y/Speed,I.Velocity.X/Speed,0.f);
        // Choose the smallest lateral adjustment clearing both models.
        for (float Cm : {10.f,20.f,30.f,40.f,50.f})
        {
            float Best=1.f;
            for (float Sign : {-1.f,1.f})
            {
                FInput A=I;
                A.AxisA=I.AxisA+Side*(Sign*Cm); A.AxisB=I.AxisB+Side*(Sign*Cm);
                const float Gap=Min(Predict(A,false).MinClearance,Predict(A,true).MinClearance);
                if (Gap>Best) { Best=Gap; E.Shift=Sign*Cm; }
            }
            if (E.Shift!=0.f) break;
        }
        return E;
    }

    struct FPlan
    {
        SoccerSelfContactAuditUC65::V Direction,Player,Ball,Velocity;
        float Time=0.f,Gap=0.f;
    };

    // Simulate short movement inputs, never commit a kick from a forecast.
    // The caller supplies the same nominal velocity calculation as KickToTarget.
    template<class LaunchAt>
    inline FPlan Plan(const SoccerSelfContactAuditUC65::FInput& Live,
        const SoccerSelfContactAuditUC65::V& Player,const SoccerSelfContactAuditUC65::V& Target,
        float Accel,float Cap,float Friction,float Reach,float Remaining,float Preferred,
        const LaunchAt& Launch)
    {
        using namespace SoccerSelfContactAuditUC65;
        FPlan Best;
        if (!Live.Valid()||!Player.Finite()||!Target.Finite()||!(Cap>0.f&&Accel>0.f&&Reach>0.f)) return Best;
        const auto Unit=[](const V& D)
        {
            const float L=std::sqrt(D.X*D.X+D.Y*D.Y);
            return L>.001f?V(D.X/L,D.Y/L,0.f):V();
        };
        const V Forward=Unit(Target-Live.Ball);
        const V Side(-Forward.Y,Forward.X,0.f);
        float BestScore=-1.e9f;
        for (float T : {.04f,.08f,.12f,.15f})
        {
            if (T>Remaining+.00001f) break;
            const V B=BallAt(Live,T);
            V Kick;
            if (!Launch(B,Kick)||!Kick.Finite()) continue;
            const V Drift=Unit(B-Player);
            for (float Sign : {-1.f,1.f})
            for (float Bias : {0.f,.8f})
            {
                const V D=Unit(Side*Sign+Drift*Bias);
                if (D.Size2()<.5f) continue;
                V P=Player,W=Live.PlayerVelocity;
                W.Z=0.f;
                for (int N=0;N<4;++N)
                {
                    const float Dt=T*.25f;
                    W=W+(D*W.Size()-W)*Clamp(Friction*Dt,0.f,1.f)+D*(Accel*Dt);
                    const float Speed=W.Size();
                    if (Speed>Cap) W=W*(Cap/Speed);
                    P=P+W*Dt;
                }
                const V Delta=P-Player;
                const V ToBall=B-P;
                const float Range=std::sqrt(ToBall.X*ToBall.X+ToBall.Y*ToBall.Y);
                if (Range>Reach||Delta.Size()>55.f||Delta.Size()<1.f) continue;
                FInput Future=Live;
                Future.Ball=B;Future.Velocity=Kick;Future.PlayerVelocity=W;
                Future.AxisA=Live.AxisA+Delta;Future.AxisB=Live.AxisB+Delta;
                const auto E=Evaluate(Future,false);
                if (!E.bClear) continue;
                const float Gap=Min(E.FixedGap,E.MovingGap);
                const float Score=Min(Gap,10.f)-T*90.f-.04f*Delta.Size()+(Sign*Preferred>0.f?1.f:0.f);
                if (Score>BestScore)
                {
                    BestScore=Score;Best.Time=T;Best.Player=P;Best.Ball=B;Best.Velocity=W;
                    Best.Direction=D;Best.Gap=Gap;
                }
            }
            if (Best.Time>0.f) break;
        }
        return Best;
    }
}
