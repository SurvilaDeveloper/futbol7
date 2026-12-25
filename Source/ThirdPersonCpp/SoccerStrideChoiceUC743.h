#pragma once
#include <cmath>

// Editor-only shadow decision. Input is an unchanged UC742 comparison.
// The public character header does not need the large cycle tables.
namespace SoccerStrideChoiceUC743
{
    struct FChoice
    {
        int Leg=-1, Raw=0, Best=0, Ceiling=0;
        unsigned Safe=0, Lost=0, Flags=0;
        float Gain[7]={};
    };

    inline int Nearest(float L,float R,float Margin,float Limit)
    {
        if (!std::isfinite(L) || !std::isfinite(R) || std::fabs(L-R)<Margin) return -1;
        return L<R?(L<=Limit?0:-1):(R<=Limit?1:-1);
    }

    template<class T>
    FChoice Evaluate(const T& Set,int Leg)
    {
        FChoice D;
        D.Leg=Leg;
        D.Flags=Set.Flags;
        if (Leg!=0 && Leg!=1) { D.Flags|=256u; return D; }
        if (Set.Flags&128u) return D;
        const int Support=1-Leg;
        const auto& Natural=Set.Options[0];
        const unsigned Bit=1u<<Support;
        for (int N=1;N<=6;++N)
        {
            const auto& O=Set.Options[N];
            D.Gain[N]=Natural.Cost[Leg]-O.Cost[Leg];
            if ((Natural.Low&Bit) && !(O.Low&Bit))
            {
                D.Lost|=1u<<N;
                continue;
            }
            // When neither is planted, reject a higher opposite foot too.
            const int A=2*Support;
            if (!(O.Low&Bit) && (O.Pose.Feet[A+1].Z>Natural.Pose.Feet[A+1].Z+2.f ||
                O.Pose.Feet[A].Z>Natural.Pose.Feet[A].Z+2.f)) continue;
            if (O.GapCm[Support]<0.f && O.GapCm[Support]<Natural.GapCm[Support]) continue;
            if (std::fabs(O.GapCm[Leg])>std::fabs(Natural.GapCm[Leg])) continue;
            D.Safe|=1u<<N;
            if (D.Gain[N]>D.Gain[D.Ceiling]) D.Ceiling=N;
            if (N<=4 && D.Gain[N]>D.Gain[D.Best]) D.Best=N;
        }
        // Smallest option reaching 75% of the best protected gain up to 10%.
        for (int N=1;N<=4;++N)
            if ((D.Safe&(1u<<N)) && D.Gain[N]>=3.f && D.Gain[N]>=.75f*D.Gain[D.Best])
            { D.Raw=N; break; }
        return D;
    }

    struct FKey
    {
        unsigned Order=0,Ball=0,Sample=0;
        int Rev=-1,Intent=0;
        float X=0,Y=0,Time=0,Start=0;
    };
    struct FTracker
    {
        FKey Prev;
        int Leg=-1,Pending=0,Stable=0;
        int Push(const FKey& K,const FChoice& D)
        {
            const float Dt=K.Time-Prev.Time;
            const bool Same=Prev.Sample && K.Sample==Prev.Sample+1 && Dt>0.f && Dt<=.085f &&
                Prev.Order==K.Order && Prev.Ball==K.Ball && Prev.Rev==K.Rev && Prev.Intent==K.Intent &&
                std::fabs(K.X-Prev.X)<=1.f && std::fabs(K.Y-Prev.Y)<=1.f &&
                std::fabs(K.Start-Prev.Start)<=.06f && Leg==D.Leg;
            Prev=K; Leg=D.Leg;
            if (!Same) Stable=Pending=0;
            if (D.Flags || !D.Raw) return Stable=Pending=0;
            // Hold only while still safe and useful. A smaller sufficient
            // option must be confirmed twice before reducing the adjustment.
            if (Stable && (!(D.Safe&(1u<<Stable)) || D.Gain[Stable]<3.f)) Stable=0;
            if (Pending==D.Raw) Stable=D.Raw;
            Pending=D.Raw;
            return Stable;
        }
    };
}
