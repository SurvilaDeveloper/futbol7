#pragma once
#include "SoccerWindowUC7668.h"
#include "SoccerRecoveryUC76681.h"

namespace SoccerStartUC76682
{
    using SoccerWindowUC7668::FPoint;
    struct FChoice
    {
        int Profile=-1,Frames=0;
        float Speed=0.f,Travel=0.f,Time=0.f,Cursor=0.f,Gap=1.e6f,Score=1.e6f;
        FPoint Error{};
    };
    struct FReport
    {
        int Samples=0,Path=0,Height=0,Behind=0,Far=0,Pose=0,Valid=0;
        FChoice Nearest{};
    };

    inline bool Late(float Speed,float Closing,float Forward,float Gap)
    {
        // Only a fast approach already crossing the body at window open.
        return Speed>480.f && Speed<=1200.f && Closing>=.8f &&
            Forward<=12.f && Gap>18.f && std::isfinite(Gap) && std::isfinite(Forward);
    }

    // Forecast each possible animation tick. Only the first walking step
    // may be applied. Rebuild the trajectory and validate again next tick.
    template<class FSample,class FPose>
    FReport Search(int Index,float Frame,float Rate,float RunSpeed,float AxisX,float AxisY,
                   int Budget,float Radius,float MinZ,float MaxZ,FSample Sample,FPose Pose,FChoice& Best)
    {
        FReport Report;
        if (Index<0 || Index>=6 || !(Frame>=.002f && Frame<=.03334f &&
            Rate>0.f && Rate<=3.f && RunSpeed>=0.f && std::isfinite(RunSpeed))) return Report;
        const bool Moving=RunSpeed>=80.f && AxisX>=.8f && std::fabs(AxisX*AxisX+AxisY*AxisY-1.f)<.01f;
        for(int Wait=0;Wait<=3 && Wait<=Budget;++Wait)
        {
            if (Wait && (!Moving || Frame*Wait>.075f)) break;
            // Four possible stride lengths, never increase the existing velocity.
            for(int Scale=4;Scale>=(Wait?1:4);--Scale)
            {
                const float Speed=RunSpeed*Scale*.25f;
                const float Travel=Wait*Frame*Speed;
                const auto Read=[&](float T,FPoint& B)
                {
                    if (!Sample(Wait*Frame+T,B)) { ++Report.Path; return false; }
                    B.X-=Travel*AxisX;
                    B.Y-=Travel*AxisY;
                    return true;
                };
                const auto Visit=[&](float T,float Cursor,FPoint B,FPoint Error,float Gap)
                {
                    FChoice C;
                    C.Profile=Index; C.Frames=Wait; C.Speed=Speed; C.Travel=Travel;
                    C.Time=Wait*Frame+T; C.Cursor=Cursor; C.Gap=Gap; C.Error=Error;
                    ++Report.Samples;
                    if (Gap<Report.Nearest.Gap) Report.Nearest=C;
                    if (!(SoccerInverseUC763::Stationary(0.f,B.Z,Radius) ||
                        SoccerRecoveryUC76681::Low(B.Z,Radius,MinZ,MaxZ))) { ++Report.Height; return; }
                    if (!(B.X>0.f)) { ++Report.Behind; return; }
                    if (Gap>7.f) { ++Report.Far; return; }
                    if (!Pose(C.Time,Travel)) { ++Report.Pose; return; }
                    ++Report.Valid;
                    // Prefer a credible start now. For future frames prefer
                    // little braking and a sample near the contact marker.
                    C.Score=(Wait?30.f:0.f)+Wait*2.f+(4-Scale)*1.5f+
                        std::fmax(0.f,Gap)+.12f*std::fabs(Cursor-SoccerInverseUC763::Profiles[Index].ContactMs);
                    if (C.Score<Best.Score) Best=C;
                };
                SoccerWindowUC7668::VisitWindow(Index,Frame,Rate,true,Read,Visit);
            }
        }
        return Report;
    }
}
