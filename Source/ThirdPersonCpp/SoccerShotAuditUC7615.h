#pragma once
#include <cmath>

namespace SoccerShotAuditUC7615
{
    // Geometric opportunities only. Never used to decide a launch.
    struct Window
    {
        int Samples=0, Eligible=0, Hit=-1, Start=0, Quality=0;
        float Gap=-999.f, Support=-999.f;
        bool Contact() const { return Hit>=0 && Gap<=10.f; }
        void Add(int HitMs,int StartMs,float Foot,float Other,int Source,bool Allowed)
        {
            if (!std::isfinite(Foot) || !std::isfinite(Other) || HitMs<0 ||
                HitMs>180 || HitMs-StartMs<15 || HitMs-StartMs>120 || Source<1) return;
            ++Samples;
            if (!Allowed) return;
            ++Eligible;
            // Prefer a reachable window, then calibrated evidence, then
            // the least change in start time and the earliest contact.
            const bool Close=Foot<=10.f;
            bool Better=Hit<0;
            if (Hit>=0)
            {
                if (Close!=Contact()) Better=Close;
                else if (!Close && Gap!=Foot) Better=Foot<Gap;
                else if (Source!=Quality) Better=Source>Quality;
                else if (std::abs(StartMs)!=std::abs(Start)) Better=std::abs(StartMs)<std::abs(Start);
                else if (HitMs!=Hit) Better=HitMs<Hit;
                else Better=Foot<Gap;
            }
            if (Better)
            {
                Hit=HitMs; Start=StartMs; Gap=Foot; Support=Other; Quality=Source;
            }
        }
    };
}
