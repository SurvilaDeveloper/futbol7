#pragma once
#include "SoccerStepAuditUC731.h"

// Editor shadow model. No pointers to actors, no change to movement or animation.
namespace SoccerLastStepUC74
{
    using Point=SoccerStepAuditUC731::Point;
    using Snapshot=SoccerStepAuditUC731::FShot;
    namespace Step=SoccerStepPredictionUC73;
    struct FContext
    {
        int Intent=0, Selected=-1; // 0 none, 1 release, 2 follow. Selected is pre-override.
        Point Target;
        float Radius=0.f, Damping=0.f, Stop=0.f;
    };
    struct FProposal
    {
        int Steps=1, Confidence=0;
        unsigned Flags=0;
        Point Desired, Adjusted;
        float Angle=0, Need=0, Side=0, Closing=0, Length=0;
        float Cut=0, Scale=1, Rate=1, Advance=0, Residual=0, SideAfter=0;
    };
    inline float Forward(Point V,float C,float S) { return V.X*C+V.Y*S; }
    inline float Right(Point V,float C,float S) { return V.Y*C-V.X*S; }
    inline Point Diff(Point A,Point B) {return {A.X-B.X,A.Y-B.Y,A.Z-B.Z};}
    inline bool Near(const Snapshot& F)
    {
        return F.Dynamic.BallId && Step::XY(F.Dynamic.Toe,F.Dynamic.Ball)<=150.f;
    }
    inline FProposal Plan(const Snapshot& F,const Step::FInput& I,const FContext& K)
    {
        FProposal R;
        const auto& Q=F.Dynamic;
        const float Rad=Q.Yaw*.01745329252f,C=std::cos(Rad),S=std::sin(Rad);
        const int Kick=1-Q.Leg;
        const Point Aim=Diff(K.Target,Q.Ball);
        const bool HasAim=K.Intent && Step::XY(Aim,Point{})>1.f;
        if (HasAim) R.Angle=std::atan2(Right(Aim,C,S),Forward(Aim,C,S))*57.29577951f;
        // Same-side kicking is only a candidate up to 45 degrees. UC6 keeps
        // the final decision, including wait, outside and montage overrides.
        if (!HasAim || K.Selected<0) R.Flags|=1u;
        if (HasAim && std::fabs(R.Angle)>90.f) R.Flags|=2u;
        if (K.Selected>=0 && K.Selected!=Kick) R.Flags|=4u;
        if (HasAim && std::fabs(R.Angle)>45.f && (R.Angle<0.f?0:1)==Kick) R.Flags|=8u;
        if (!F.Ground || !(K.Radius>0.f) || std::fabs(Q.Ball.Z-I.Pose.Floor-K.Radius)>8.f) R.Flags|=16u;
        if (F.Flags&(32u|2048u)) R.Flags|=32u;
        // Experimental toe target in facing axes at support time. This is a
        // geometric proxy, independent of later montage/contact timing.
        const float Radius=K.Radius>0.f?K.Radius:11.f;
        R.Desired=Step::LocalToWorld(Q.Ball,Q.Toe.Z,C,S,{-Radius,(Q.Leg?2.f:-2.f)*Radius,0.f});
        const Point Error=Diff(Q.Toe,R.Desired);
        R.Need=Forward(Error,C,S); // positive means overshoot
        R.Side=Right(Error,C,S);
        const float Half=.5f*Q.Period;
        R.Length=Half*Q.Speed;
        // Count an intermediate opposite landing only if its target phase
        // actually lies ahead of the current sample and before this support.
        float Other=Step::AtSpeed(I.Pose.Speed,Kick).Phase-I.Phase;
        if (Other<=0.f) Other+=1.f;
        if (Other*Q.Period<Q.Eta) R.Steps=2;
        float Roll=F.Ground?std::exp(-K.Damping*Q.Eta):1.f;
        if (F.Ground && Step::XY(I.BallVelocity,Point{})*Roll<=K.Stop) Roll=0.f;
        const Point BallV=Step::Mix(Point{},I.BallVelocity,Roll);
        R.Closing=Q.Speed-Forward(BallV,C,S);
        if (R.Need<=2.f) R.Flags|=64u;
        if (R.Closing<80.f || Q.Speed<190.f || Q.Speed>960.f ||
            Forward(I.Velocity,C,S)<.85f*I.Pose.Speed) R.Flags|=128u;
        if (Q.Eta<.06f || Q.Eta>.30f) R.Flags|=256u;
        // Only the remaining interval can be shortened. Bound both the
        // spatial cut per step and the additional rate on top of UC72.
        if (!(R.Flags&(64u|128u)) && Q.Eta>0.f && Half>0.f)
        {
            const float Requested=R.Need/R.Closing;
            const float MaxTime=.15f*(Q.Eta<Half*R.Steps?Q.Eta:Half*R.Steps);
            R.Advance=Requested<MaxTime?Requested:MaxTime;
            if (Requested>MaxTime) R.Flags|=512u;
            R.Cut=Q.Speed*R.Advance;
            R.Scale=1.f-R.Advance/Q.Eta;
            R.Rate=1.f/R.Scale;
        }
        R.Adjusted=Step::Project(Q.Toe,{C,S,0.f},-R.Cut);
        R.Residual=R.Need-R.Closing*R.Advance;
        R.SideAfter=R.Side+Right(BallV,C,S)*R.Advance;
        if (std::fabs(R.SideAfter)>12.f) R.Flags|=1024u;
        if (std::fabs(R.Residual)>6.f) R.Flags|=2048u;
        if (!(R.Flags&~512u))
            R.Confidence=Q.Eta<=.15f && !(F.Flags&(64u|128u|256u))?2:1;
        return R;
    }
}
