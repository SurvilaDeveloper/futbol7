#pragma once
#include "SoccerInverseUC763.h"
#include "SoccerShotGateUC7616.h"

namespace SoccerRecoveryUC76681
{
    // Height of ball center relative to capsule bottom. The old ground
    // branch remains independent. This only adds the low bounce band.
    inline bool Low(float Height,float Radius,float MinZ,float MaxZ,bool Elevated=false)
    {
        return std::fabs(Radius-11.f)<=.1f && Height>Radius+3.f &&
            Height<=(Elevated?40.f:Radius+15.f) && Height>=MinZ && Height<=MaxZ;
    }
    inline bool Contact(int Profile,float Cursor,float Age,float Gap,float Forward,
                        float Height,float Radius,float MinZ,float MaxZ,bool Elevated=false)
    {
        if (Profile<0 || Profile>=6 || !(Age>0.f && Age<=.120f && Gap>=-Radius &&
            Gap<=10.f && Forward>0.f && Low(Height,Radius,MinZ,MaxZ,Elevated))) return false;
        const auto& P=SoccerInverseUC763::Profiles[Profile];
        return Cursor>=P.BeginMs && Cursor<=P.EndMs;
    }

    enum class EAction { Continue, Resume, Cancel };
    // Keep the original retry epoch, including when adjustment starts late.
    // One release of the short adjustment timer per pending order.
    inline EAction Check(float Now,float Adjust,float Retry,float First,bool Used,bool Eligible,bool Outside)
    {
        if (SoccerShotGateUC7616::Expired(Now,-1.f,Retry) ||
            (First>=0.f && (Now<First || Now-First>=1.25f))) return EAction::Cancel;
        if (Adjust<0.f) return EAction::Continue;
        if (Now<Adjust) return EAction::Cancel;
        const bool Expired=SoccerShotGateUC7616::Expired(Now,Adjust,-1.f);
        if (First>=0.f && !Used && Eligible && (Outside || Expired)) return EAction::Resume;
        return Expired?EAction::Cancel:EAction::Continue;
    }
}
