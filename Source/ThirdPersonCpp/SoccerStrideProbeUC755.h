#pragma once
#include "SoccerStrideTableUC754.h"
#include "SoccerStepPredictionUC73.h"
#include "SoccerRollingPrediction343105382.h"
#include <cmath>

// Read-only hypothesis. Distances are projected onto the approach velocity,
// not onto the outgoing shot direction. No animation or physics writes.
namespace SoccerStrideProbeUC755
{
    namespace Table = SoccerStrideTableUC754;
    namespace Base = SoccerStepPredictionUC73;
    using Point = Base::P73;
    enum EStatus { Ready, UnknownFoot, SpeedRange, Airborne, NoModel, TooClose, TooFar, Invalid };
    struct FEstimate
    {
        EStatus Status=Invalid;
        Point Axis, Ball, Body;
        float Need=0.f, Side=0.f, Seconds=0.f;
        const Table::FPlan* Options[Table::MaxSteps]={};
        unsigned Available=0, Compatible=0;
        int Pick=0;
    };

    inline float Along(Point A,Point B,Point Axis)
    {
        return (A.X-B.X)*Axis.X+(A.Y-B.Y)*Axis.Y;
    }
    inline float Across(Point A,Point B,Point Axis)
    {
        return (A.Y-B.Y)*Axis.X-(A.X-B.X)*Axis.Y;
    }

    inline FEstimate Predict(const Base::FInput& I,int Leg,float Damping,float Stop,float Offset)
    {
        FEstimate E;
        const float V=Base::XY(I.Velocity,Point{});
        const float W=Base::XY(I.BallVelocity,Point{});
        const float Height=I.Ball.Z-I.Pose.Floor;
        if (!I.BallId || !std::isfinite(V+W+Height+Offset+I.BallVelocity.Z) ||
            !std::isfinite(Base::XY(I.Pose.Body,I.Ball))) return E;
        if (Leg<0 || Leg>1) { E.Status=UnknownFoot; return E; }
        if (V<930.f || V>985.f) { E.Status=SpeedRange; return E; }
        if (Height<0.f || Height>25.f || std::fabs(I.BallVelocity.Z)>=50.f)
        { E.Status=Airborne; return E; }
        if (W>1.f && (!(Damping>0.f) || !(Stop>=0.f) || !std::isfinite(Damping+Stop)))
        { E.Status=NoModel; return E; }
        E.Axis={I.Velocity.X/V,I.Velocity.Y/V,0.f};
        const float Start=Along(I.Ball,I.Pose.Body,E.Axis)-Offset;
        if (Start<=0.f) { E.Status=TooClose; return E; }
        const float MaxTime=float(Table::MaxSteps*Table::StepCm)/Table::SpeedCmPerSecond;
        float End=MaxTime;
        if (W<=1.f || W<=Stop) End=0.f;
        else if (Stop>0.f)
        {
            const float Until=std::log(W/Stop)/Damping;
            if (Until<End) End=Until;
        }
        auto BallAt=[&](float T)
        {
            if (End<=0.f) return I.Ball;
            const float Scale=float(SoccerRollingPrediction343105382::Integral(1.,Damping,0.,T<End?T:End));
            Point B=Base::Project(I.Ball,I.BallVelocity,Scale);
            B.Z=I.Ball.Z;
            return B;
        };
        // Positive initial lead and damped straight rolling give at most one
        // positive crossing. Guard the table end before bisecting.
        const float Limit=Along(BallAt(MaxTime),I.Pose.Body,E.Axis)-Offset;
        if (Limit>Table::StepCm*Table::MaxSteps) { E.Status=TooFar; return E; }
        float Lo=0.f,Hi=MaxTime;
        if (End>0.f)
            for (int J=0;J<17;++J)
            {
                const float Mid=.5f*(Lo+Hi);
                if (Along(BallAt(Mid),I.Pose.Body,E.Axis)-Offset>Mid*Table::SpeedCmPerSecond) Lo=Mid;
                else Hi=Mid;
            }
        E.Ball=BallAt(.5f*(Lo+Hi));
        E.Need=Along(E.Ball,I.Pose.Body,E.Axis)-Offset;
        E.Side=Across(E.Ball,I.Pose.Body,E.Axis);
        E.Seconds=E.Need/Table::SpeedCmPerSecond;
        E.Body=Base::Project(I.Pose.Body,E.Axis,E.Need);
        if (E.Need<0.f || !Table::Candidates(E.Need,E.Options))
        { E.Status=E.Need<Table::StepCm?TooClose:TooFar; return E; }
        E.Status=Ready;
        return E;
    }

    // Keep all options, including incompatible parity. Pick the first compatible
    // count (shorter sequence and smaller mean cut). Unknown kicker is provisional.
    inline void Choose(FEstimate& E,int Leg,int Kick)
    {
        E.Available=E.Compatible=0;
        E.Pick=0;
        for (int J=0;J<Table::MaxSteps;++J)
        {
            const auto* P=E.Options[J];
            if (!P) continue;
            E.Available|=1u<<J;
            if (Kick>=0 && Kick!=P->ExpectedKicker(Leg)) continue;
            if (Kick>=0) E.Compatible|=1u<<J;
            if (!E.Pick) E.Pick=J+1;
        }
    }
}
