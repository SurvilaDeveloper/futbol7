#pragma once
#include "SoccerSyncUC7661.h"

// All coordinates are relative to the stopped actor, in cm above the pitch.
// Forecast only. The live ankle-to-toe segment remains the contact authority.
namespace SoccerWindowUC7668
{
    struct FPoint { float X,Y,Z; };
    struct FWindow
    {
        float Gap=1.e6f, Time=0.f, Cursor=0.f;
        int Count=0;
        bool Complete=false;
    };

    // Short tangent around the calibrated contact. Never extrapolate beyond
    // the measured window. Include one physics integration before pose one.
    template<class FSample,class FVisit>
    FWindow VisitWindow(int Profile,float Frame,float Rate,bool Synced,FSample Sample,FVisit Visit)
    {
        FWindow W;
        if (Profile<0 || Profile>=6 || !(Frame>=.002f && Frame<=.05f && Rate>0.f && Rate<=3.f)) return W;
        const auto& P=SoccerInverseUC763::Profiles[Profile];
        const float Advance=Frame*1000.f*Rate;
        float Cursor=0.f;
        // For an unplanned veto give the whole continuous window the
        // benefit of the doubt, even when two frames straddle its edges.
        const int Markers[3]={P.BeginMs,P.ContactMs,P.EndMs};
        for (int Step=1;Step<=(Synced?60:3);++Step)
        {
            const float Age=Synced?Step*Frame:Markers[Step-1]*.001f/Rate;
            if (Age>.12001f) break;
            if (Synced) Cursor+=Advance*SoccerSyncUC7661::Step(Profile,Cursor,Advance,Frame,Age,true,true);
            else Cursor=float(Markers[Step-1]);
            if (Cursor<P.BeginMs) continue;
            if (Cursor>P.EndMs) break;
            FPoint B{};
            if (!Sample(Frame+Age,B)) return W;
            const float Travel=(Cursor-P.ContactMs)*.001f*P.Speed;
            const float Rad=P.Angle*.01745329252f;
            const float X=B.X-P.FootX-Travel*std::cos(Rad);
            const float Y=B.Y-P.FootY-Travel*std::sin(Rad);
            const float Z=B.Z-P.FootZ;
            const float Gap=std::sqrt(X*X+Y*Y+Z*Z)-11.f;
            if (!std::isfinite(Gap)) return W;
            Visit(Frame+Age,Cursor,B,FPoint{X,Y,Z},Gap);
            ++W.Count;
            if (Gap<W.Gap) { W.Gap=Gap; W.Time=Frame+Age; W.Cursor=Cursor; }
        }
        W.Complete=Synced?W.Count>0:W.Count==3;
        return W;
    }

    template<class FSample>
    FWindow Evaluate(int Profile,float Frame,float Rate,bool Synced,FSample Sample)
    {
        return VisitWindow(Profile,Frame,Rate,Synced,Sample,[](float,float,FPoint,FPoint,float){});
    }

    inline bool Anticipate(const FWindow& W,float Approach,float Speed)
    {
        return W.Complete && W.Gap<=7.f && Approach>=.25f && Speed>480.f && Speed<=1200.f;
    }

    // Deliberately conservative. A late valid pose can still make contact
    // after the nominal window. Do not veto a ball still approaching the foot.
    inline bool Reposition(const FWindow& W,float Speed,float Radial,float Forward,bool Retry)
    {
        return W.Complete && Speed>50.f && Speed<=1200.f && W.Gap>(Retry?22.f:26.f) &&
            (Radial>50.f || (Forward<12.f && Speed>480.f));
    }
}
