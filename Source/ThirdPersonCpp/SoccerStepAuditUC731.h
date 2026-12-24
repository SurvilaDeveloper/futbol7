#pragma once
#include "SoccerStepPredictionUC73.h"
#include "SoccerRollingPrediction343105382.h"

// Read-only, independent of the strict UC73 tracker. One target cycle per leg.
// Both alternatives use the same phase clock, issue time and observed landing.
namespace SoccerStepAuditUC731
{
    namespace Base=SoccerStepPredictionUC73;
    using Point=Base::P73;
    using Input=Base::FInput;
    inline float Limit(float X,float Bound)
    {
        return X>Bound?Bound:(X< -Bound?-Bound:X);
    }
    struct FShot
    {
        Base::FPlan Linear, Dynamic;
        int Bin=0;
        unsigned Flags=0;
        bool Ground=false, Changed=false;
    };
    struct FTarget
    {
        FShot Shots[5];
        int Count=0, Next=0;
        float Cycle=0;
    };
    inline FShot Forecast(const Input& I,const Input& Prev,float Period,float Eta,
        int Leg,int Bin,float Damping,float Stop)
    {
        FShot S;
        S.Bin=Bin;
        S.Flags=I.Mask;
        auto& L=S.Linear;
        L.Leg=Leg; L.Source=I.Id; L.Start=I.Pose.Time; L.Speed=I.Pose.Speed;
        L.Yaw=I.Pose.Yaw; L.Eta=Eta; L.Period=Period; L.Phase=I.Phase;
        L.BallId=I.BallId; L.Revision=I.Revision;
        L.Root=Base::Project(I.Pose.Body,I.Velocity,Eta);
        if (I.BallId) L.Ball=Base::Project(I.Ball,I.BallVelocity,Eta);
        auto& D=S.Dynamic;
        D=L;
        // Extrapolate a short, bounded trend, then coast. Velocity direction
        // and facing are distinct, especially when cutting across the ball.
        const float Dt=I.Pose.Time-Prev.Pose.Time;
        const float T=Eta<.08f?Eta:.08f;
        const float Gain=T*(Eta-.5f*T);
        Point Acc={(I.Velocity.X-Prev.Velocity.X)/Dt,(I.Velocity.Y-Prev.Velocity.Y)/Dt,0.f};
        const float Norm=Base::XY(Acc,Point{});
        if (Norm>1600.f) Acc=Base::Mix(Point{},Acc,1600.f/Norm);
        Point V=Base::Project(I.Velocity,Acc,T);
        float Speed=Base::XY(V,Point{});
        if (Speed>960.f)
        {
            V=Base::Mix(Point{},V,960.f/Speed);
            Speed=960.f;
        }
        D.Speed=Speed;
        D.Root=Base::Project(L.Root,{V.X-I.Velocity.X,V.Y-I.Velocity.Y,0.f},Gain/T);
        D.Yaw+=Limit(SoccerStrideAuditUC71::FTracker::Angle(I.Pose.Yaw,Prev.Pose.Yaw)/Dt,300.f)*T;
        for (int K=0;K<2;++K)
        {
            auto& Q=K?D:L;
            const auto A=Base::AtSpeed(Q.Speed,Leg);
            const float Rad=Q.Yaw*.01745329252f,C=std::cos(Rad),Sin=std::sin(Rad);
            Q.Toe=Base::LocalToWorld(Q.Root,I.Pose.Floor,C,Sin,A.Toe);
            Q.Ankle=Base::LocalToWorld(Q.Root,I.Pose.Floor,C,Sin,A.Ankle);
            Q.Hip=Base::LocalToWorld(Q.Root,I.Pose.Floor,C,Sin,A.Hip);
        }
        if (I.BallId && Damping>0.f && std::fabs(I.BallVelocity.Z)<50.f)
        {
            S.Ground=true;
            const float SpeedXY=Base::XY(I.BallVelocity,Point{});
            float Duration=SpeedXY>Stop?Eta:0.f;
            if (Duration>0.f && Stop>0.f)
            {
                const float UntilStop=std::log(SpeedXY/Stop)/Damping;
                if (UntilStop<Duration) Duration=UntilStop;
            }
            const float Scale=float(SoccerRollingPrediction343105382::Integral(1.,Damping,0.,Duration));
            D.Ball=Base::Project(I.Ball,I.BallVelocity,Scale);
            D.Ball.Z=I.Ball.Z;
        }
        return S;
    }
    struct FTracker
    {
        Input Prev;
        FTarget Targets[2];
        bool Armed[2]={};
        float Cycle=0.f, Last[2]={-2.f,-2.f};
        template<class Callback>
        void Push(Input I,float Damping,float Stop,Callback Emit)
        {
            const float Dt=I.Pose.Time-Prev.Pose.Time;
            float Delta=I.Phase-Prev.Phase;
            if (Delta<-.5f) Delta+=1.f;
            const float Period=Delta>.0001f?Dt/Delta:-1.f;
            if (!Prev.Id || Prev.Id+1!=I.Id || Dt<.001f || Dt>.085f) I.Mask|=4096u;
            if (!(Period>=.34f && Period<=1.45f && I.Rate>0.f && Prev.Rate>0.f &&
                Prev.Phase>=0 && Prev.Phase<=1 && I.Phase>=0 && I.Phase<=1)) I.Mask|=8192u;
            if (Base::XY(I.Pose.Body,Prev.Pose.Body)>1100.f*Dt+8.f ||
                std::fabs(I.Pose.Floor-Prev.Pose.Floor)>3.f) I.Mask|=65536u;
            const bool Reset=(I.Mask&(1u|2u|4u|8u|16u|512u|4096u|8192u|65536u))!=0;
            Cycle=Reset?I.Phase:Cycle+Delta;
            bool Low[2]={};
            for (int J=0;J<2;++J)
            {
                const float Toe=I.Pose.Bones[2*J+1].Z-I.Pose.Floor;
                if (Reset) Armed[J]=false;
                else if (Toe>4.f) Armed[J]=true;
                Low[J]=Armed[J] && Toe<=.5f && I.Pose.Bones[2*J].Z-I.Pose.Floor<=12.f;
            }
            for (int J=0;J<2;++J)
            {
                auto& F=Targets[J];
                const float Anchor=Base::AtSpeed(I.Pose.Speed,J).Phase;
                const float Offset=Cycle-F.Cycle-Anchor;
                const bool Ambiguous=Low[0] && Low[1];
                const int Status=Reset?3:Ambiguous?6:Offset>.2f?4:Low[J]?(Offset<-.2f?2:1):0;
                I.Land=J;
                for (int N=0;N<F.Count;++N)
                {
                    auto& S=F.Shots[N];
                    S.Flags|=I.Mask;
                    S.Changed|=I.BallId!=S.Linear.BallId || I.Revision!=S.Linear.Revision;
                    if (Status) Emit(S,Status,Prev,I);
                }
                if (Reset) Last[J]=-2.f;
                else if (Low[J]) Last[J]=std::floor(Cycle-Anchor+.5f);
                else if (Status && F.Count) Last[J]=F.Cycle;
                if (Low[J]) Armed[J]=false;
                if (Status) F.Count=F.Next=0;
                if (Reset || Ambiguous || I.Pose.Speed<190.f || I.Pose.Speed>985.f) continue;
                if (!F.Count)
                {
                    F.Cycle=std::ceil(Cycle-Anchor);
                    if (F.Cycle<=Last[J] || Cycle-F.Cycle-Anchor>-.015f)
                        F.Cycle=std::floor(Cycle-Anchor+.5f)+1.f;
                }
                const float Eta=(F.Cycle+Anchor-Cycle)*Period;
                static const int Bins[5]={300,200,150,100,50};
                if (Eta<=.005f || F.Next>=5 || Eta*1000.f>Bins[F.Next]) continue;
                // Only one snapshot per sample. Skip missed thresholds.
                while (F.Next<4 && Eta*1000.f<=Bins[F.Next+1]) ++F.Next;
                auto& S=F.Shots[F.Count++];
                S=Forecast(I,Prev,Period,Eta,J,Bins[F.Next++],Damping,Stop);
                Emit(S,0,Prev,I);
            }
            Prev=I;
        }
    };
}
