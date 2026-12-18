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
        bool bRisk=false,bDynamic=false,bAdaptive=false,bEmergency=false;
        float Initial=0.f,Gap40=0.f,ForwardDot=0.f,AwayDot=0.f;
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

    // Below 2 cm the initial sample itself limits MinClearance. Require
    // separation from both capsules until 40 ms and a full margin thereafter.
    inline float OpeningGapUC672(const FInput& T)
    {
        using namespace SoccerSelfContactAuditUC65;
        const float Dt=Horizon()/15.f;
        V Ball=T.Ball,Vel=T.Velocity,Relative=Ball;
        float Gap40=0.f;
        for (int N=1;N<=15;++N)
        {
            const V Prev=Ball,OldRelative=Relative;
            Advance(T,Ball,Vel,Dt);
            Relative=Ball-T.PlayerVelocity*(N*Dt);
            if (N<=4)
            {
                // Squared distance to a segment is convex on a chord.
                if (CapsuleNormalVector(T,Prev).Dot(Ball-Prev)<=0.f||
                    CapsuleNormalVector(T,OldRelative).Dot(Relative-OldRelative)<=0.f) return 0.f;
                if (N==4) Gap40=Min(Clearance(T,Ball),Clearance(T,Relative));
            }
            else
            {
                // A supporting plane at the previous closest point bounds
                // clearance over the whole chord, including between samples.
                const V A=CapsuleNormalVector(T,Prev),B=CapsuleNormalVector(T,OldRelative);
                if (A.Size()<T.Radius+2.f||B.Size()<T.Radius+2.f||
                    A.Dot(Ball-Prev)<(T.Radius+2.f-A.Size())*A.Size()||
                    B.Dot(Relative-OldRelative)<(T.Radius+2.f-B.Size())*B.Size()) return 0.f;
            }
        }
        return Gap40;
    }

    template<class LaneOpen>
    inline FChoice Choose(const FInput& I,const V& Attack,const V& FromGoal,const LaneOpen& Open,
        bool bExtended=true)
    {
        using namespace SoccerSelfContactAuditUC65;
        FChoice R;
        R.Velocity=I.Velocity;
        if (!I.Valid()||!Attack.Finite()||!FromGoal.Finite()) return R;
        const auto S=Predict(I,false),M=Predict(I,true);
        R.Fixed=S.MinClearance; R.Moving=M.MinClearance; R.Hit=M.HitTime;
        R.Initial=S.InitialClearance;
        const bool Eligible=S.bValid&&M.bValid&&!S.bInitialOverlap&&M.bEligible;
        const bool Both=Eligible&&S.bEligible&&S.HitTime<=.045f&&M.HitTime<=.045f&&
            R.Fixed<=-3.f&&R.Moving<=-3.f;
        R.bDynamic=bExtended&&!Both&&Eligible&&M.HitTime<=.030f&&
            R.Moving<=-8.f&&R.Fixed-R.Moving>=5.f;
        R.bRisk=Both||R.bDynamic;
        if (!R.bRisk) return R;
        const V Forward=UnitXY(Attack),Away=UnitXY(FromGoal);
        const float Original=UnitXY(I.Velocity).Dot(Forward);
        if (Forward.Size2()<.5f||Away.Size2()<.5f||Original<=0.f) return R;
        R.bAdaptive=bExtended&&R.Initial<2.f;
        const float NormalMin=Max(.2f,.75f*Original);
        for (int Stage=0;Stage<(bExtended?2:1);++Stage)
        {
            const bool Emergency=Stage==1;
            // Only near-tangent releases may use almost pure lateral motion.
            const float Floor=Emergency?(R.bAdaptive?.01f:Max(.2f,.35f*Original)):NormalMin;
            for (int Degrees=3;Degrees<=(Emergency?60:30);Degrees+=3)
            {
                float Best=0.f;
                for (float Sign : {-1.f,1.f})
                {
                    const float Angle=Sign*static_cast<float>(Degrees);
                    const float Rad=Angle*.01745329252f;
                    const float C=std::cos(Rad),D=std::sin(Rad);
                    FInput T=I;
                    T.Velocity=V(I.Velocity.X*C-I.Velocity.Y*D,I.Velocity.X*D+I.Velocity.Y*C,I.Velocity.Z);
                    const V Dir=UnitXY(T.Velocity);
                    const float Progress=Dir.Dot(Forward),Out=Dir.Dot(Away);
                    if (Progress<Floor||Out<=0.f||(Emergency&&Out<.15f)) continue;
                    if (Emergency&&Degrees<=30&&Progress>=NormalMin) continue;
                    const float Score=R.bAdaptive?OpeningGapUC672(T):
                        Min(Predict(T,false).MinClearance,Predict(T,true).MinClearance);
                    if (!(Score>=2.f&&Score>Best)) continue;
                    if (!Open(T.Velocity)) { ++R.Blocked; continue; }
                    Best=Score;
                    R.Angle=Angle; R.Velocity=T.Velocity;
                    R.Gap=R.bAdaptive?R.Initial:Score;
                    R.Gap40=R.bAdaptive?Score:0.f;
                    R.bEmergency=Emergency;
                    R.ForwardDot=Progress; R.AwayDot=Out;
                }
                if (R.Angle!=0.f) return R;
            }
        }
        return R;
    }
}
