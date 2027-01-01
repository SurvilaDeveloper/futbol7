#pragma once
#include "SoccerInterceptUC766.h"

// UC7.6.7. Ground plane, cm and seconds. +Y is the player's right.
// The final turn is about the capsule, at rest, in the launch update.
namespace SoccerMeetingUC767
{
    using SoccerInverseUC763::FPoint;
    // cm, seconds. Disabled by default so old plans retain constant speed.
    struct FMotion743
    {
        float Start=0.f,Limit=0.f,Accel=0.f;
        bool Valid() const
        {
            return std::isfinite(Start) && std::isfinite(Limit) && std::isfinite(Accel) &&
                Start>=0.f && Limit>=Start && Limit>0.f && Accel>0.f;
        }
        float Distance(float T) const
        {
            return SoccerInterceptUC766::DistanceAt(T,Start,Limit,Accel);
        }
        float Time(float D) const
        {
            return SoccerInterceptUC766::RunTime(D,Start,Limit,Accel);
        }
        float EndSpeed(float Dt) const {return std::fmin(Limit,Start+Accel*Dt);}
        float NextSpeed(float Dt,float Remaining) const
        {
            // If a short final displacement gets replanned, resume from
            // the issued speed instead of restoring an unexecuted sprint.
            return Distance(Dt)>Remaining?Step(Dt,Remaining):EndSpeed(Dt);
        }
        // CharacterMovement uses a uniform horizontal speed during one tick.
        // Carry the end speed separately to avoid losing half the acceleration.
        float Step(float Dt,float Remaining) const
        {
            if (!Valid() || !(Dt>0.f && Remaining>0.f)) return 0.f;
            return std::fmin(Limit,std::fmin(Distance(Dt),Remaining)/Dt);
        }
    };

    struct FInput
    {
        FPoint Body,Target;
        float Yaw,Speed,Rate,Frame,Clearance,Horizon;
        int Profile;
        float Limit743=0.f,Accel743=0.f;
    };
    struct FPlan
    {
        SoccerInverseUC763::FSolution Pose{};
        FPoint Ball{},StartBall{};
        float Run=0.f,Contact=0.f,Error=0.f,Heading=0.f;
    };
    enum class EResult { Ready, Invalid, NoRoot, Path, Blocked, Turn, Residual };
    inline float Length(float X,float Y){return std::sqrt(X*X+Y*Y);}

    // UC7.6.7.3.1. A physical forecast can rescue a failed linear check only
    // when both the observed motion and the preceding plan show a ground bounce.
    enum class EBounce731 { Missing, Blocked, NotPredicted, NotObserved, Position, Direction, Velocity, Keep };
    struct FCheck731
    {
        EBounce731 Result=EBounce731::Missing;
        float XY=-1.f,Z=-1.f,DeltaXY=-1.f,DeltaZ=-1.f;
    };

    // Path has a sample at t=0. Interpolate position, but compare velocity
    // to the post-impact side of the discontinuity, never to a blended velocity.
    template<class Sample,class Vec>
    FCheck731 CheckBounce731(const Sample* Path,int Count,float Elapsed,
                             const Vec& Start,const Vec& Before,const Vec& Now,
                             const Vec& After,float Ground)
    {
        FCheck731 Out;
        if (!Path || Count<2 || !(Elapsed>.001f && Elapsed<=.04f) ||
            !(std::fabs(Path[0].TimeFromNow)<.0001f && Path[0].BounceCount==0) ||
            Path[0].bAfterBounce || Path[0].bBallStopped || Path[0].bHitObstacle ||
            Path[0].bTrajectoryTerminated || !((Path[0].Location-Start).Size()<=1.f)) return Out;
        bool Bounce=false;
        for (int I=1;I<Count;++I)
        {
            const auto& A=Path[I-1];
            const auto& B=Path[I];
            const float Span=B.TimeFromNow-A.TimeFromNow;
            if (!(Span>0.f && Span<=.021f)) return Out;
            if (B.bHitObstacle || B.bTrajectoryTerminated || B.bBallStopped)
            { Out.Result=EBounce731::Blocked; return Out; }
            if (B.bAfterBounce)
            {
                if (Bounce || B.BounceCount!=1 || !(B.LastImpactNormal.Z>=.95f))
                { Out.Result=EBounce731::Blocked; return Out; }
                Bounce=true;
            }
            if (B.BounceCount!=(Bounce?1:0)) return Out;
            if (Elapsed>B.TimeFromNow+.0001f) continue;
            const float U=std::fmin(1.f,(Elapsed-A.TimeFromNow)/Span);
            const Vec Expected=A.Location+(B.Location-A.Location)*U;
            const Vec Gap=Expected-Now;
            Out.XY=Length(Gap.X,Gap.Y);
            Out.Z=std::fabs(Gap.Z);
            Out.DeltaXY=Length(B.Velocity.X-After.X,B.Velocity.Y-After.Y);
            Out.DeltaZ=std::fabs(B.Velocity.Z-After.Z);
            const float V0=Length(Before.X,Before.Y),V1=Length(After.X,After.Y);
            if (!Bounce || !(B.Velocity.Z>0.f)) Out.Result=EBounce731::NotPredicted;
            else if (!(Before.Z<=-85.f && After.Z>5.f && After.Z<=300.f &&
                       Start.Z-Ground>=8.f && Start.Z-Ground<=30.f &&
                       Now.Z-Ground>=8.f && Now.Z-Ground<=26.f))
                Out.Result=EBounce731::NotObserved;
            else if (!(Out.XY<=10.f && Out.Z<=7.f)) Out.Result=EBounce731::Position;
            else if (!(V0>50.f && V1>50.f &&
                       Before.X*After.X+Before.Y*After.Y>=.985f*V0*V1))
                Out.Result=EBounce731::Direction;
            else if (!(V1<=V0*1.02f && V1>=V0*.55f && Out.DeltaXY<=180.f && Out.DeltaZ<=100.f))
                Out.Result=EBounce731::Velocity;
            else Out.Result=EBounce731::Keep;
            return Out;
        }
        return Out;
    }

    // UC7.6.7.1. A chase after a local setup timeout is distinct from
    // replaying a failed animation. Never extend a retry or an existing chase.
    inline bool Resume7671(bool FirstAttempt,bool Free,bool Ready,float Distance,
                           float Speed,float ChaseStart)
    {
        return FirstAttempt && Free && !Ready && ChaseStart<0.f &&
            Distance>=55.f && Distance<=911.f && Speed>50.f && std::isfinite(Speed);
    }
    inline bool ChaseExpired7671(float Now,float Start,float Adjust)
    {
        return Now<Start || Now-Start>=2.f ||
            (Adjust>=0.f && (Now<Adjust || Now-Adjust>=.30f));
    }
    inline bool LowRise7671(float Height,float Radius,float Vz)
    {
        return std::fabs(Radius-11.f)<=.1f && Height>=Radius-3.f &&
            Height<=Radius+15.f && Vz>5.f && Vz<=135.f;
    }
    inline bool CanRefit7671(float Error,float VelocityChange,float OldX,float OldY,
                             float X,float Y)
    {
        const float A=Length(OldX,OldY),B=Length(X,Y);
        return Error<=14.f && VelocityChange<=180.f && A>50.f && B>50.f &&
            OldX*X+OldY*Y>=.96f*A*B;
    }
    // Do not swing the torso toward a tiny lateral residual before the final
    // turn. Movement still goes to the computed point, with sweep and speed cap.
    inline bool LastStep7671(float Travel,float Delta,float Turn)
    {
        return Travel>0.f && Travel<=20.f && std::fabs(Delta)<=40.f &&
            Travel*std::fabs(std::sin(Delta*.01745329252f))<=3.f && std::fabs(Turn)<=70.f;
    }

    // UC7.6.7.2: keep the old limits unless the extension is explicitly on.
    inline bool SpeedOK7672(float Speed,float Dt,bool Extended)
    {
        return Speed<=1200.f || (Extended && Speed<=1400.f && Dt>0.f && Speed*Dt<=24.f);
    }
    inline bool Near7672(bool First,bool Free,float Distance,float Speed)
    {
        return First && Free && Distance>=0.f && Distance<55.f &&
            Speed>50.f && std::isfinite(Speed);
    }
    enum class ENear7672 { Track, Exit, Expire };
    inline ENear7672 NearStep7672(float Age,float Range)
    {
        if (!(Age>=0.f && Age<.30f && Range>=0.f && Range<=911.f)) return ENear7672::Expire;
        return Range>=55.f ? ENear7672::Exit : ENear7672::Track;
    }
    inline bool HoldStand7672(int MissLeg,int StandLeg,float Gap,float Shift,float Turn)
    {
        return (MissLeg==0 || MissLeg==1) && MissLeg==StandLeg && Gap>10.f &&
            Shift<10.f && std::fabs(Turn)<10.f;
    }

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
    EResult Find(const FInput& I,FSample Sample,FPlan& Out,bool LastStep=false)
    {
        Out=FPlan{};
        const FMotion743 Motion743{I.Speed,I.Limit743,I.Accel743};
        const bool Ramp743=I.Accel743!=0.f || I.Limit743!=0.f;
        if (Ramp743 && !Motion743.Valid()) return EResult::Invalid;
        if (I.Profile<0 || I.Profile>=6 || !((I.Speed>0.f || Ramp743) && std::isfinite(I.Speed) &&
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
            Q.Error=Q.Pose.Travel-(Ramp743?Motion743.Distance(T):I.Speed*T);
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
        if (LastStep && Out.Run>0.f && LastStep7671(Out.Pose.Travel,
            SoccerInverseUC763::Wrap(Out.Heading-I.Yaw),Out.Pose.Turn)) Out.Heading=I.Yaw;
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
            // The support point is reached at Run, even for a shortened
            // last tick. The capsule remains there for the entire swing.
            const float U=!N?0.f:(K>=N?1.f:(Ramp743?
                std::fmin(1.f,Motion743.Distance(T)/Out.Pose.Travel):float(K)/N));
            const FPoint R={I.Body.X+U*(Out.Pose.Center.X-I.Body.X)-B.X,
                I.Body.Y+U*(Out.Pose.Center.Y-I.Body.Y)-B.Y};
            if (!std::isfinite(R.X) || !std::isfinite(R.Y)) return EResult::Path;
            if (!SoccerApproachUC764::Clear(K?Prev:R,R,{0.f,0.f},I.Clearance))
                return EResult::Blocked;
            Prev=R;
        }
        return EResult::Ready;
    }

    // Only change the distance issued this tick. Preview the next update
    // at constant frame duration, then let the live solver decide again.
    template<class FSample>
    float Shorten744(const FInput& I,const FPlan& Plan,FSample Sample)
    {
        const float Dt=I.Frame;
        const FMotion743 Motion{I.Speed,I.Limit743,I.Accel743};
        if (!Motion.Valid() || !(Dt>0.f && Dt<=.05f && Plan.Run>Dt &&
            Plan.Run<2.f*Dt && Plan.Pose.Travel>3.f)) return 0.f;
        const float Full=Motion.Distance(Dt);
        const float X=(Plan.Pose.Center.X-I.Body.X)/Plan.Pose.Travel;
        const float Y=(Plan.Pose.Center.Y-I.Body.Y)/Plan.Pose.Travel;
        const auto Future=[&](float T,FPoint& B){return Sample(T+Dt,B);};
        FInput Next=I;
        Next.Horizon-=Dt;
        Next.Yaw=Plan.Heading;
        const auto Preview=[&](float D,FPlan& Q)
        {
            Next.Body={I.Body.X+D*X,I.Body.Y+D*Y};
            Next.Speed=Motion.NextSpeed(Dt,D);
            return Find(Next,Future,Q,true);
        };
        FPlan Miss{};
        if (Preview(Full,Miss)!=EResult::Turn || Miss.Run!=Dt ||
            !(Miss.Pose.Travel>3.f && Miss.Pose.Travel<=20.f) ||
            std::fabs(Miss.Pose.Turn)>70.f) return 0.f;
        // The predicted plant has crossed behind us. Leave a few cm in
        // front, without slowing a long approach or taking a backward step.
        const float Along=(Miss.Pose.Center.X-I.Body.X)*X+(Miss.Pose.Center.Y-I.Body.Y)*Y;
        if (!(Along<Full)) return 0.f;
        const float D=std::fmax(.5f*Full,Along-4.f);
        FPlan Fixed{};
        if (Preview(D,Fixed)!=EResult::Ready || Fixed.Run!=Dt ||
            std::fabs(SoccerInverseUC763::Wrap(Fixed.Heading-Next.Yaw))>22.f ||
            Length(Fixed.Ball.X-Plan.Ball.X,Fixed.Ball.Y-Plan.Ball.Y)>45.f) return 0.f;
        const float Forward=(Fixed.Pose.Center.X-Next.Body.X)*X+(Fixed.Pose.Center.Y-Next.Body.Y)*Y;
        if (!(Forward>0.f && Forward>=.75f*Fixed.Pose.Travel)) return 0.f;
        // Find swept the second tick and swing. Sweep the modified first tick.
        FPoint Prev{};
        const int N=int(std::ceil(Dt/.01f));
        for (int K=0;K<=N;++K)
        {
            const float U=float(K)/N;
            FPoint B{};
            if (!Sample(Dt*U,B)) return 0.f;
            const FPoint R{I.Body.X+X*D*U-B.X,I.Body.Y+Y*D*U-B.Y};
            if (!SoccerApproachUC764::Clear(K?Prev:R,R,{0.f,0.f},I.Clearance)) return 0.f;
            Prev=R;
        }
        return D;
    }
}
