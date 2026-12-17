#pragma once

#include "SoccerTurnPhysics341.h"

// UC5.5: pure position prediction only. The actual progressive movement,
// montage clock and pose/foot contact gates retain their existing laws.
namespace SoccerTurnFramePredictionUC55
{
    inline bool SupportedFrame(float Seconds)
    {
        return std::isfinite(Seconds) && Seconds>=.008f && Seconds<=.08f;
    }

    struct FFrameHistory
    {
        float Values[9]={};
        int Count=0, Next=0;

        void Add(float Seconds)
        {
            // Do not blend a discontinuity (pause/hitch) into normal motion.
            if (!SupportedFrame(Seconds)) { Count=Next=0; return; }
            Values[Next]=Seconds;
            Next=(Next+1)%9;
            Count=std::min(9,Count+1);
        }

        float Estimate(float Fallback) const
        {
            if (Count<5) return Fallback;
            float Sorted[9];
            for (int I=0; I<Count; ++I) Sorted[I]=Values[I];
            std::sort(Sorted,Sorted+Count);
            return .5f*(Sorted[(Count-1)/2]+Sorted[Count/2]);
        }
    };

    struct FModel
    {
        float FutureFrame=0.f, Friction=0.f, Deceleration=0.f, SubStep=0.f;
        // Zero is UC5.5 (including insufficient history). Snapshot at planning/arm.
        float FirstFollowFrameUC551=0.f;

        bool IsValid() const
        {
            return SupportedFrame(FutureFrame) &&
                std::isfinite(Friction) && Friction>=0.f && Friction<=64.f &&
                std::isfinite(Deceleration) && Deceleration>=0.f && Deceleration<=20000.f &&
                std::isfinite(SubStep) && SubStep>=1.f/75.f && SubStep<=1.f/20.f;
        }
    };

    // The command at the preceding world tick is the initial velocity of
    // the next movement interval. Ground braking reduces it before travel.
    // This is a scalar approximation of CMC braking (no obstacle/root motion).
    inline float BrakedSpeed(float Initial, float Seconds, const FModel& Model)
    {
        float Speed=std::max(0.f,Initial);
        float Remaining=Seconds;
        for (int I=0; I<16 && Remaining>1.e-6f && Speed>0.f; ++I)
        {
            const float Dt=Remaining>Model.SubStep && Model.Friction>0.f?
                std::min(Model.SubStep,.5f*Remaining):Remaining;
            Remaining-=Dt;
            Speed=std::max(0.f,Speed-(Model.Friction*Speed+Model.Deceleration)*Dt);
        }
        return Speed<=.001f || (Model.Deceleration>0.f && Speed<=10.f)?0.f:Speed;
    }

    inline float FirstFrame(float Initial, float PhysicalElapsed, float LaunchFrame, bool bPrepared)
    {
        const float Base=Initial*std::min(PhysicalElapsed,LaunchFrame);
        return bPrepared?std::max(0.f,Base-SoccerTurnPhysics341::PreparedFirstFrameLossUC52(
            Initial,PhysicalElapsed,LaunchFrame)):Base;
    }

    inline float IntervalSpeed(float Initial,float CommandElapsed,float Duration,bool bStrong,
        float Seconds,const FModel& Model)
    {
        return BrakedSpeed(SoccerTurnPhysics341::BrakeSpeed(Initial,CommandElapsed,Duration,bStrong),Seconds,Model);
    }

    inline float Distance(float Initial,float PhysicalElapsed,float Duration,bool bStrong,
        float LaunchFrame,const FModel& Model,bool bPrepared)
    {
        if (!Model.IsValid() || !SupportedFrame(LaunchFrame))
            return SoccerTurnPhysics341::FrameBrakeDistanceUC52(Initial,PhysicalElapsed,Duration,bStrong,LaunchFrame,bPrepared);
        if (!std::isfinite(Initial) || !std::isfinite(PhysicalElapsed) || !std::isfinite(Duration) ||
            Initial<=0.f || PhysicalElapsed<=0.f || Duration<=0.f) return 0.f;

        // UC5.2 launch interval unchanged. Later intervals use the forecast,
        // independent of the current/launch interval (which can be a hitch).
        float Result=FirstFrame(Initial,PhysicalElapsed,LaunchFrame,bPrepared);
        const float Brake=std::max(.01f,std::min(Duration,.60f));
        const float Step=Model.FutureFrame;
        const float Remaining=PhysicalElapsed-LaunchFrame;
        for (int I=0; I<80; ++I)
        {
            const float Start=I*Step;
            if (Start>=Remaining || Start>=Brake) break;
            Result+=IntervalSpeed(Initial,Start,Brake,bStrong,Step,Model)*std::min(Step,Remaining-Start);
        }
        return Result;
    }

    // The first interval AFTER the montage launch is slightly longer in the
    // historical traces than later intervals. A bounded bias, not the duration
    // of a future hitch (which cannot be known in advance).
    inline float EstimateFirstFollowUC551(float FutureFrame)
    {
        if (!SupportedFrame(FutureFrame)) return 0.f;
        return std::min(.08f,FutureFrame+std::min(.003f,.10f*FutureFrame));
    }

    // Keep Distance() as the exact UC5.5 reference. The optional first
    // subsequent interval shifts ONLY the subsequent command sampling times.
    // The launch interval, authored contact pose, and real brake law are unchanged.
    inline float DistanceUC551(float Initial, float PhysicalElapsed, float Duration, bool bStrong,
        float LaunchFrame, const FModel& Model, bool bPrepared)
    {
        const float FirstFollow=Model.FirstFollowFrameUC551;
        if (!Model.IsValid() || !SupportedFrame(LaunchFrame) || !SupportedFrame(FirstFollow) ||
            FirstFollow<Model.FutureFrame || FirstFollow-Model.FutureFrame>.00301f ||
            FirstFollow==Model.FutureFrame)
            return Distance(Initial,PhysicalElapsed,Duration,bStrong,LaunchFrame,Model,bPrepared);
        if (!std::isfinite(Initial) || !std::isfinite(PhysicalElapsed) || !std::isfinite(Duration) ||
            Initial<=0.f || PhysicalElapsed<=0.f || Duration<=0.f) return 0.f;
        float Result=FirstFrame(Initial,PhysicalElapsed,LaunchFrame,bPrepared);
        const float Brake=std::max(.01f,std::min(Duration,.60f));
        const float Remaining=PhysicalElapsed-LaunchFrame;
        for (int I=0; I<80; ++I)
        {
            const float Start=I==0?0.f:FirstFollow+(I-1)*Model.FutureFrame;
            const float Step=I==0?FirstFollow:Model.FutureFrame;
            if (Start>=Remaining || Start>=Brake) break;
            Result+=IntervalSpeed(Initial,Start,Brake,bStrong,Step,Model)*std::min(Step,Remaining-Start);
        }
        return Result;
    }

    // UC6 (human shadow predictor): no launch interval. In the human trace
    // the montage starts at the end of the arm frame; subsequent movement
    // uses the previous command. Retain the synchronized brake reference
    // used by the human's actual movement, not the AI brake profile.
    inline float HumanIntervalSpeedUC6(float Initial,float CommandElapsed,float Duration,
        bool bStrong,float Reference,float Seconds,const FModel& Model)
    {
        return BrakedSpeed(SoccerTurnPhysics341::BrakeSpeed(Initial,CommandElapsed,Duration,bStrong,Reference),
            Seconds,Model);
    }

    inline float HumanFirstStepUC6(const FModel& Model,bool bVariable)
    {
        const float First=Model.FirstFollowFrameUC551;
        return bVariable && SupportedFrame(First) && First>=Model.FutureFrame &&
            First-Model.FutureFrame<=.00301f?First:Model.FutureFrame;
    }

    // Return the predicted first tick at/after the marker. The exact
    // nominal marker horizon is also evaluated independently at arm.
    inline float HumanMarkerFrameUC6(float Hit,const FModel& Model,bool bVariable)
    {
        if (!Model.IsValid() || !std::isfinite(Hit) || Hit<=0.f || Hit>2.f) return 0.f;
        const float First=HumanFirstStepUC6(Model,bVariable);
        if (Hit<=First) return First;
        return First+std::ceil(std::max(0.f,(Hit-First)/Model.FutureFrame-1.e-5f))*Model.FutureFrame;
    }

    inline float HumanDistanceUC6(float Initial,float Elapsed,float Duration,bool bStrong,
        float Reference,const FModel& Model,bool bVariable)
    {
        if (!Model.IsValid() || !std::isfinite(Initial) || !std::isfinite(Elapsed) ||
            !std::isfinite(Duration) || !std::isfinite(Reference) ||
            Initial<=0.f || Elapsed<=0.f || Duration<=0.f || Duration>2.f || Reference<0.f)
            return 0.f;
        const float First=HumanFirstStepUC6(Model,bVariable);
        float Result=0.f;
        for (int I=0; I<256; ++I)
        {
            const float Start=I==0?0.f:First+(I-1)*Model.FutureFrame;
            const float Step=I==0?First:Model.FutureFrame;
            if (Start>=Elapsed || Start>=Duration) break;
            Result+=HumanIntervalSpeedUC6(Initial,Start,Duration,bStrong,Reference,Step,Model)*
                std::min(Step,Elapsed-Start);
        }
        return Result;
    }

    // UC5.5.1 observation only: compare actual signed travel along the launch
    // direction with the replay using ACTUAL deltas. A short first sample can
    // include launch + first following frame. Low travel is evidence of a
    // movement limitation, not proof of a collision.
    struct FProgressStepUC551
    {
        float Expected=0.f, Actual=0.f, CumulativeDeficit=0.f;
        bool bLimited=false;
    };
    struct FProgressUC551
    {
        float LastExpected=0.f, LastActual=0.f, MaxCumulativeDeficit=0.f;
        int Samples=0, Limited=0, Consecutive=0, MaxConsecutive=0;

        FProgressStepUC551 Observe(float ExpectedTotal,float ActualTotal)
        {
            FProgressStepUC551 Step;
            if (!std::isfinite(ExpectedTotal) || !std::isfinite(ActualTotal) || ExpectedTotal<LastExpected)
                return Step;
            Step.Expected=ExpectedTotal-LastExpected;
            Step.Actual=ActualTotal-LastActual;
            Step.CumulativeDeficit=ExpectedTotal-ActualTotal;
            Step.bLimited=Step.Expected>=2.5f && Step.Actual<=.30f*Step.Expected &&
                Step.Expected-Step.Actual>=2.f;
            LastExpected=ExpectedTotal;
            LastActual=ActualTotal;
            MaxCumulativeDeficit=std::max(MaxCumulativeDeficit,Step.CumulativeDeficit);
            ++Samples;
            if (Step.bLimited)
            {
                ++Limited;
                ++Consecutive;
                MaxConsecutive=std::max(MaxConsecutive,Consecutive);
            }
            else Consecutive=0;
            return Step;
        }

        bool IsSuspect() const { return MaxConsecutive>=2 && MaxCumulativeDeficit>=5.f; }
    };
}
