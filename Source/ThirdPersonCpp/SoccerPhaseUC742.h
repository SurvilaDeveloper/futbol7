#pragma once
#include "SoccerCycleUC742.h"
#include "SoccerPreKickUC741.h"

// Passive comparisons in the predicted body frame at the start of the kick.
// Time in seconds, phase in cycles, local Z above capsule base.
namespace SoccerPhaseUC742
{
    namespace Cycle=SoccerCycleUC742;
    namespace Base=SoccerStepPredictionUC73;
    using Point=Base::P73;
    struct FPose { Point Feet[4]; };
    inline float Wrap(float X) {return X-std::floor(X);}
    inline FPose Sample(float V,float Phase)
    {
        int K=0;
        while (K<2 && V>Cycle::Speeds[K+1]) ++K;
        const float U=(V-Cycle::Speeds[K])/(Cycle::Speeds[K+1]-Cycle::Speeds[K]);
        const float Blend=U<0.f?0.f:(U>1.f?1.f:U);
        const float Frame=Wrap(Phase)*64.f;
        const int J=int(Frame)&63;
        const float Mix=Frame-std::floor(Frame);
        FPose P;
        for (int N=0;N<4;++N)
        {
            Point Pair[2];
            for (int H=0;H<2;++H)
            {
                const float* A=Cycle::Bones[K+H][J]+3*N;
                const float* B=Cycle::Bones[K+H][(J+1)&63]+3*N;
                Pair[H]=Base::Mix({A[0],A[1],A[2]},{B[0],B[1],B[2]},Mix);
            }
            P.Feet[N]=Base::Mix(Pair[0],Pair[1],Blend);
        }
        return P;
    }
    inline float Distance(Point A,Point B)
    {
        const auto D=SoccerLastStepUC74::Diff(A,B);
        return std::sqrt(D.X*D.X+D.Y*D.Y+D.Z*D.Z);
    }
    inline float Gap(Point A,Point B,Point Ball,float Radius)
    {
        const auto V=SoccerLastStepUC74::Diff(B,A);
        const auto D=SoccerLastStepUC74::Diff(Ball,A);
        const float Len=V.X*V.X+V.Y*V.Y+V.Z*V.Z;
        const float T=Len>.0001f?(D.X*V.X+D.Y*V.Y+D.Z*V.Z)/Len:0.f;
        return Distance(Base::Mix(A,B,T<0.f?0.f:(T>1.f?1.f:T)),Ball)-Radius;
    }
    struct FOption
    {
        FPose Pose;
        float Scale=1,Rate=1,Phase=0,GapCm[2]={},Cost[2]={};
        int Low=0;
    };
    struct FComparison
    {
        FOption Options[7];
        int Best[2]={};
        float Gain[2]={};
        unsigned Flags=0;
    };
    inline FComparison Compare(float Phase,float Period,float Speed,float Time,Point Ball,float Radius,unsigned Mask,bool Ground)
    {
        FComparison Set;
        if (!(Period>=.34f && Period<=1.45f && Phase>=0.f && Phase<=1.f &&
              Time>=0.f && Time<=.451f && Speed>=0.f && Speed<=985.f && Radius>0.f))
        {Set.Flags=128u;return Set;}
        if (Time<.06f) Set.Flags|=1u;
        if (Speed<216.f || Speed>960.1f) Set.Flags|=2u;
        if (Mask&(32u|512u|2048u|4096u|8192u)) Set.Flags|=4u;
        if (Mask&(64u|128u|256u|32768u)) Set.Flags|=8u;
        if (!Ground) Set.Flags|=16u;
        // Linear ramp in extra play rate for 60 ms. Scale about body X=0.
        // Translate each shoe rigidly, preserving its ankle-to-toe vector.
        const float Ramp=Time<.06f?Time:.06f;
        const float Active=Time<.06f?Time*Time/.12f:Time-.5f*Ramp;
        for (int N=0;N<7;++N)
        {
            auto& O=Set.Options[N];
            O.Scale=1.f-.025f*N;
            O.Rate=1.f/O.Scale;
            O.Phase=Wrap(Phase+(Time+(O.Rate-1.f)*Active)/Period);
            O.Pose=Sample(Speed,O.Phase);
            const float ActualScale=1.f/(1.f+(O.Rate-1.f)*Ramp/.06f);
            for (int J=0;J<2;++J)
            {
                Point& A=O.Pose.Feet[2*J];
                Point& B=O.Pose.Feet[2*J+1];
                const float Shift=A.X*(ActualScale-1.f);
                A.X+=Shift; B.X+=Shift;
                if (B.Z<=.5f && A.Z<=12.f) O.Low|=1<<J;
                O.GapCm[J]=Gap(A,B,Ball,Radius);
            }
            for (int J=0;J<2;++J)
            {
                // J is the hypothetical kicking leg. Minimize distance to the
                // ball surface, lift of the opposite foot and support overlap.
                const int Other=1-J;
                const float Toe=O.Pose.Feet[2*Other+1].Z-.5f;
                const float Ankle=O.Pose.Feet[2*Other].Z-12.f;
                const float Overlap=-O.GapCm[Other];
                O.Cost[J]=std::fabs(O.GapCm[J])+(Toe>0.f?Toe:0.f)+(Ankle>0.f?Ankle:0.f)+(Overlap>0.f?Overlap:0.f);
                if (O.Cost[J]<Set.Options[Set.Best[J]].Cost[J]-.001f) Set.Best[J]=N;
            }
        }
        for (int J=0;J<2;++J) Set.Gain[J]=Set.Options[0].Cost[J]-Set.Options[Set.Best[J]].Cost[J];
        return Set;
    }
}
