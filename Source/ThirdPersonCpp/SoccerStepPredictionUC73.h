#pragma once
#include "SoccerStrideAuditUC71.h"

// Editor observer only. All positions are world cm unless noted.
// Forecasts are frozen on issue. Later samples only score or invalidate them.
namespace SoccerStepPredictionUC73
{
    using P73=SoccerStrideAuditUC71::FPoint;
    using S73=SoccerStrideAuditUC71::FSample;
    struct FInput
    {
        S73 Pose;
        unsigned Id=0, Mask=0, BallId=0;
        int Land=-1, Revision=-1;
        float Phase=-1.f, Rate=-1.f;
        P73 Velocity, Ball, BallVelocity;
    };
    struct FPlan
    {
        unsigned Source=0, BallId=0;
        int Leg=-1, Horizon=0, Revision=-1;
        float Start=0, Speed=0, Yaw=0, Eta=0, Phase=0, Period=0;
        P73 Root, Hip, Ankle, Toe, Ball;
    };
    struct FScore
    {
        FPlan Plan;
        int Status=0; // 1 matched, 2 other leg, 3 interrupted, 4 late, 5 no bracket
        float ErrorMs=0, Fraction=0, Root=-1, Hip=-1, Ankle=-1, Toe=-1;
        float Along=0, Across=0, Ball=-1, Gap=-1, GapZ=0;
    };
    struct FBatch
    {
        FScore Scores[3];
        FPlan Issued[2];
        int Count=0, NewCount=0;
        unsigned Mask=0;
    };
    inline P73 Mix(const P73& A,const P73& B,float T)
    {
        return {A.X+(B.X-A.X)*T,A.Y+(B.Y-A.Y)*T,A.Z+(B.Z-A.Z)*T};
    }
    inline P73 Project(const P73& A,const P73& V,float Dt)
    {
        return {A.X+V.X*Dt,A.Y+V.Y*Dt,A.Z+V.Z*Dt};
    }
    inline float XY(const P73& A,const P73& B)
    {
        const float X=A.X-B.X,Y=A.Y-B.Y;
        return std::sqrt(X*X+Y*Y);
    }
    inline P73 LocalToWorld(const P73& Base,float Floor,float C,float D,const P73& Local)
    {
        return {Base.X+C*Local.X-D*Local.Y,Base.Y+D*Local.X+C*Local.Y,Floor+Local.Z};
    }
    struct FAnchor {float Phase; P73 Hip,Ankle,Toe;};
    inline FAnchor AtSpeed(float Speed,int Leg)
    {
        // UC7.2, first 60 game seconds of sessions 1/2. Local forward/right
        // and height over capsule base, interpolated at UC71 low entry.
        static const float Speeds[4]={216.f,420.f,720.f,960.f};
        static const FAnchor Table[4][2]={
            {{.2852f,{4.24f,-2.85f,95.90f},{31.44f,-5.03f,7.73f},{43.38f,-2.82f,.5f}},
             {.7714f,{1.48f,-1.09f,95.97f},{29.43f,3.89f,7.77f},{41.20f,2.27f,.5f}}},
            {{.2663f,{-.60f,-2.28f,96.45f},{16.f,-4.67f,7.57f},{27.97f,-2.18f,.5f}},
             {.7691f,{-2.90f,-.47f,95.82f},{12.32f,5.12f,8.17f},{23.82f,3.20f,.5f}}},
            {{.3260f,{-1.21f,.63f,93.09f},{17.98f,-3.03f,8.44f},{29.65f,-2.93f,.5f}},
             {.8164f,{-.09f,-1.49f,93.80f},{21.44f,.86f,8.60f},{32.38f,-2.19f,.5f}}},
            {{.3420f,{-.88f,1.53f,94.95f},{13.42f,1.39f,8.63f},{24.93f,.92f,.5f}},
             {.8222f,{.32f,-1.72f,95.32f},{17.91f,-3.50f,8.81f},{28.63f,-6.76f,.5f}}}
        };
        int K=0;
        while (K<2 && Speed>Speeds[K+1]) ++K;
        const float Raw=(Speed-Speeds[K])/(Speeds[K+1]-Speeds[K]);
        const float U=Raw<0.f?0.f:(Raw>1.f?1.f:Raw);
        const FAnchor& A=Table[K][Leg];
        const FAnchor& B=Table[K+1][Leg];
        return {A.Phase+(B.Phase-A.Phase)*U,Mix(A.Hip,B.Hip,U),
            Mix(A.Ankle,B.Ankle,U),Mix(A.Toe,B.Toe,U)};
    }
    inline FPlan Predict(const FInput& I,float Period,int Horizon)
    {
        FPlan Q;
        const auto& S=I.Pose;
        Q.Leg=Horizon==1?1-I.Land:I.Land;
        Q.Source=I.Id; Q.Horizon=Horizon; Q.Start=S.Time; Q.Speed=S.Speed;
        Q.Phase=I.Phase; Q.Period=Period; Q.Yaw=S.Yaw;
        const auto A=AtSpeed(S.Speed,Q.Leg);
        float Ahead=A.Phase-I.Phase;
        // Choose the cycle closest to half/one full period, even if the
        // current observed landing was a few ms before its nominal phase.
        Ahead+=std::round(.5f*float(Horizon)-Ahead);
        Q.Eta=Ahead*Period;
        Q.Root=Project(S.Body,I.Velocity,Q.Eta);
        const float Rad=S.Yaw*.01745329252f,C=std::cos(Rad),D=std::sin(Rad);
        Q.Hip=LocalToWorld(Q.Root,S.Floor,C,D,A.Hip);
        Q.Ankle=LocalToWorld(Q.Root,S.Floor,C,D,A.Ankle);
        Q.Toe=LocalToWorld(Q.Root,S.Floor,C,D,A.Toe);
        Q.BallId=I.BallId; Q.Revision=I.Revision;
        if (I.BallId) Q.Ball=Project(I.Ball,I.BallVelocity,Q.Eta);
        return Q;
    }
    inline void Compare(FScore& R,const FInput& A,const FInput& B)
    {
        const FPlan& Q=R.Plan;
        if (B.Land!=Q.Leg) {R.Status=2;return;}
        const int J=2*Q.Leg;
        const S73& U=A.Pose; const S73& V=B.Pose;
        float Alpha=0.f;
        for (int N=0;N<2;++N)
        {
            const float Limit=N?.5f:12.f;
            const float Prev=U.Bones[J+N].Z-U.Floor-Limit;
            const float Now=V.Bones[J+N].Z-V.Floor-Limit;
            if (Now>0.f) {R.Status=5;return;}
            if (Prev>0.f)
            {
                const float Cross=Prev/(Prev-Now);
                if (Cross>Alpha) Alpha=Cross;
            }
        }
        if (Alpha<=0.f) {R.Status=5;return;}
        R.Status=1; R.Fraction=Alpha;
        R.ErrorMs=1000.f*((U.Time-Q.Start)+(V.Time-U.Time)*Alpha-Q.Eta);
        R.Root=XY(Mix(U.Body,V.Body,Alpha),Q.Root);
        R.Hip=XY(Mix(U.Pelvis,V.Pelvis,Alpha),Q.Hip);
        R.Ankle=XY(Mix(U.Bones[J],V.Bones[J],Alpha),Q.Ankle);
        const P73 Actual=Mix(U.Bones[J+1],V.Bones[J+1],Alpha);
        R.Toe=XY(Actual,Q.Toe);
        const float Rad=Q.Yaw*.01745329252f,C=std::cos(Rad),D=std::sin(Rad);
        R.Along=(Actual.X-Q.Toe.X)*C+(Actual.Y-Q.Toe.Y)*D;
        R.Across=(Actual.Y-Q.Toe.Y)*C-(Actual.X-Q.Toe.X)*D;
        if (Q.BallId && Q.BallId==A.BallId && Q.BallId==B.BallId &&
            Q.Revision==A.Revision && Q.Revision==B.Revision)
        {
            const auto Center=Mix(A.Ball,B.Ball,Alpha);
            R.Ball=XY(Center,Q.Ball);
            R.Gap=XY(Center,Actual);
            R.GapZ=Center.Z-Actual.Z;
        }
    }
    struct FTracker
    {
        FInput Prev;
        FPlan Pending[3];
        int Remaining[3]={};
        FBatch Push(const FInput& I)
        {
            FBatch Out;
            const float Dt=I.Pose.Time-Prev.Pose.Time;
            Out.Mask=I.Mask;
            if (!Prev.Id || Prev.Id+1!=I.Id || Dt<.001f || Dt>.085f) Out.Mask|=4096u;
            float Advance=I.Phase-Prev.Phase;
            if (Advance<-.5f) Advance+=1.f;
            const float Period=Advance>.0001f?Dt/Advance:-1.f;
            if (!(I.Phase>=0.f && I.Phase<=1.f && Prev.Phase>=0.f && Prev.Phase<=1.f &&
                Period>=.34f && Period<=1.45f && I.Rate>0.f)) Out.Mask|=8192u;
            if (I.Pose.Speed<190.f || I.Pose.Speed>985.f) Out.Mask|=16384u;
            for (int J=0;J<3;++J)
            {
                if (!Remaining[J]) continue;
                const FPlan& Q=Pending[J];
                const bool Changed=std::fabs(I.Pose.Speed-Q.Speed)>18.f ||
                    std::fabs(SoccerStrideAuditUC71::FTracker::Angle(I.Pose.Yaw,Q.Yaw))>5.f;
                const bool Late=I.Pose.Time-Q.Start>Q.Eta+.125f;
                if (!Out.Mask && !Changed && !Late && (I.Land<0 || --Remaining[J]>0)) continue;
                FScore& R=Out.Scores[Out.Count++];
                R.Plan=Q;
                if (Out.Mask || Changed) R.Status=3;
                else if (Late) R.Status=4;
                else Compare(R,Prev,I);
                Remaining[J]=0;
            }
            if (!Out.Mask && I.Land>=0 && I.Land<=1 && !Prev.Mask)
            {
                // At most one previous second-step prediction can remain here.
                for (int J=0;J<3 && Out.NewCount<2;++J)
                {
                    if (Remaining[J]) continue;
                    const int Ahead=Out.NewCount+1;
                    Pending[J]=Predict(I,Period,Ahead);
                    Remaining[J]=Ahead;
                    Out.Issued[Out.NewCount++]=Pending[J];
                }
            }
            Prev=I;
            return Out;
        }
    };
}
