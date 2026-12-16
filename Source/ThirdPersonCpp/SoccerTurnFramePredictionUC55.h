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
}
