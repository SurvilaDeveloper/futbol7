#pragma once
#include "SoccerInverseUC763.h"

namespace SoccerTimingUC765
{
    // A short hitch far from contact does not invalidate a locked approach.
    // Keep the ordinary frame limit for starting, turning close and landing.
    inline bool CruiseHitch(float Dt,float Travel,float MaxSpeed)
    {
        return Dt>.05f && Dt<=.08f && MaxSpeed>0.f && Travel>200.f+MaxSpeed*Dt;
    }

    // At position zero the cached bones may still be the last running pose.
    // Never convert that pose into a contact or keep waiting beyond the budget.
    inline bool StaleStart(int Index,float CursorMs,float Age)
    {
        return Index>=0 && Index<4 && CursorMs>=0.f && CursorMs<=.001f &&
            Age>=0.f && Age<=.120f;
    }

    // All inputs in milliseconds of montage travel, independent of frame rate.
    // Shape at most one step. Do not skip markers or rewind the montage.
    inline float Factor(int Index,float Cursor,float Advance)
    {
        if (Index<0 || Index>=6 || !(Cursor>=0.f && Advance>=2.f && Advance<=50.f))
            return 1.f;
        const auto& P=SoccerInverseUC763::Profiles[Index];
        const float Remaining=P.ContactMs-Cursor;
        if (!(Remaining>=.5f*Advance && Remaining<=1.75f*Advance)) return 1.f;
        const float Ratio=Remaining/Advance;
        const float Scale=std::fmax(.80f,std::fmin(1.20f,Ratio));
        const float Next=Cursor+Scale*Advance;
        if (Next<P.BeginMs) return 1.f;
        // Keep a frame already inside the calibrated window there.
        if (Cursor+Advance>=P.BeginMs && Cursor+Advance<=P.EndMs &&
            (Next<P.BeginMs || Next>P.EndMs)) return 1.f;
        return std::fabs(Next-(Cursor+Advance))<.25f?1.f:Scale;
    }

    // A running montage can cross the entire calibrated interval in
    // one update. Only adjust when a bounded rate can land inside the window.
    inline float PassStep7654(int Index,float Cursor,float Advance,float Dt,float Age,bool Six=false)
    {
        if (Index<0 || Index>=(Six?6:4) || !(Dt>0.f && Dt<=.100f && Age>=0.f && Age<=.120f &&
            Cursor>=0.f && Advance>=2.f && Advance<=100.f)) return 1.f;
        const auto& P=SoccerInverseUC763::Profiles[Index];
        if (Cursor>=P.BeginMs || Cursor+Advance<=P.EndMs) return 1.f;
        const float Floor=(Dt>.05f && Advance>50.f)?.50f:.80f;
        const float Scale=std::fmax(Floor,(P.ContactMs-Cursor)/Advance);
        const float Next=Cursor+Advance*Scale;
        return Next>=P.BeginMs && Next<=P.EndMs && Scale<1.f ? Scale : 1.f;
    }

    // Only postpone an early, still separated foot when the next sample
    // should be inside the profile. The normal contact test is repeated then.
    inline bool Defer(int Index,float Cursor,float Advance,float LiveGap,float Age,float Dt)
    {
        if (Index<0 || Index>=6 || !(Cursor>0.f && Advance>=2.f && Advance<=50.f &&
            LiveGap>0.f && LiveGap<=10.f && Age>=0.f && Dt>0.f && Dt<=.05f && Age+Dt<=.120f))
            return false;
        const auto& P=SoccerInverseUC763::Profiles[Index];
        const float Next=Cursor+Advance;
        return Cursor<P.BeginMs && Next>=P.BeginMs && Next<=P.EndMs &&
            std::fabs(Next-P.ContactMs)+1.f<P.ContactMs-Cursor;
    }
}
