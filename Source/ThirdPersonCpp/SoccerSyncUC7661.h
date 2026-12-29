#pragma once
#include "SoccerTimingUC765.h"

namespace SoccerSyncUC7661
{
    // The ball integrates during the launch tick while the montage stays at zero.
    inline float Lead(float Frame)
    {
        return Frame>0.f && Frame<=.05f ? Frame : 0.f;
    }

    // PreActorTick already has the new world clock, but not this tick's physics.
    inline float PathAge(float Age,float StartFrame,float BeforePhysics)
    {
        return std::fmax(0.f,Age+StartFrame-BeforePhysics);
    }

    inline float Step(int Index,float Cursor,float Advance,float Dt,float Age,bool RunningPass,bool Six=false)
    {
        if (Index<0 || Index>=6 || !(Cursor>=0.f && Advance>=2.f && Advance<=100.f &&
            Dt>0.f && Dt<=.1f && Age>=0.f && Age<=.12f)) return 1.f;
        const auto& P=SoccerInverseUC763::Profiles[Index];
        if (Cursor>=P.BeginMs) return 1.f;
        // Only borrow the rate for a step that can actually land in the window.
        if (Dt<=.05f && Advance<=50.f)
        {
            const float Scale=SoccerTimingUC765::Factor(Index,Cursor,Advance);
            const float Next=Cursor+Advance*Scale;
            if (Next>=P.BeginMs && Next<=P.EndMs) return Scale;
        }
        return RunningPass?SoccerTimingUC765::PassStep7654(Index,Cursor,Advance,Dt,Age,Six):1.f;
    }
}
