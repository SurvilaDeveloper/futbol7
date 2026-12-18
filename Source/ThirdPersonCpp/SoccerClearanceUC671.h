#pragma once
#include "SoccerSelfContactAuditUC65.h"

namespace SoccerClearanceUC671
{
    using SoccerSelfContactAuditUC65::V;
    using SoccerSelfContactAuditUC65::FInput;

    struct FChoice
    {
        V Velocity;
        float Angle=0.f,Fixed=0.f,Moving=0.f,Hit=-1.f,Gap=0.f;
        int Blocked=0;
        bool bRisk=false;
    };

    inline V UnitXY(const V& D)
    {
        const float Len=std::sqrt(D.X*D.X+D.Y*D.Y);
        return Len>.001f?V(D.X/Len,D.Y/Len,0.f):V();
    }

    // Never steer into a nearby player's standing or projected capsule.
    inline bool Obstructs(const FInput& Other,const V& Velocity)
    {
        FInput Test=Other;
        Test.Velocity=Velocity;
        if (!Test.Valid()) return true;
        return Predict(Test,false).MinClearance<2.f||Predict(Test,true).MinClearance<2.f;
    }

    template<class LaneOpen>
    inline FChoice Choose(const FInput& I,const V& Attack,const V& FromGoal,const LaneOpen& Open)
    {
        using namespace SoccerSelfContactAuditUC65;
        FChoice R;
        R.Velocity=I.Velocity;
        if (!I.Valid()||!Attack.Finite()||!FromGoal.Finite()) return R;
        const auto S=Predict(I,false),M=Predict(I,true);
        R.Fixed=S.MinClearance; R.Moving=M.MinClearance; R.Hit=M.HitTime;
        R.bRisk=S.bValid&&M.bValid&&!S.bInitialOverlap&&S.bEligible&&M.bEligible&&
            S.HitTime<=.045f&&M.HitTime<=.045f&&R.Fixed<=-3.f&&R.Moving<=-3.f;
        if (!R.bRisk) return R;
        const V Forward=UnitXY(Attack),Away=UnitXY(FromGoal);
        const float Original=UnitXY(I.Velocity).Dot(Forward);
        if (Forward.Size2()<.5f||Away.Size2()<.5f||Original<=0.f) return R;
        // Test both sides at the same angle and keep the greater body clearance.
        for (int Degrees=3;Degrees<=30;Degrees+=3)
        {
            for (float Sign : {-1.f,1.f})
            {
                const float Angle=Sign*static_cast<float>(Degrees);
                const float Rad=Angle*.01745329252f;
                const float C=std::cos(Rad),D=std::sin(Rad);
                FInput T=I;
                T.Velocity=V(I.Velocity.X*C-I.Velocity.Y*D,I.Velocity.X*D+I.Velocity.Y*C,I.Velocity.Z);
                const V Dir=UnitXY(T.Velocity);
                if (Dir.Dot(Forward)<Max(.2f,.75f*Original)||Dir.Dot(Away)<=0.f) continue;
                const float Gap=Min(Predict(T,false).MinClearance,Predict(T,true).MinClearance);
                if (Gap<2.f||Gap<=R.Gap) continue;
                if (!Open(T.Velocity)) { ++R.Blocked; continue; }
                R.Angle=Angle; R.Gap=Gap; R.Velocity=T.Velocity;
            }
            if (R.Angle!=0.f) break;
        }
        return R;
    }
}
