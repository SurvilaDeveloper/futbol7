#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include "SoccerTurnPhysics341.h"

// Read-only ranking of a grounded launch. Units cm, cm/s and seconds.
// The UE adapter supplies the actual ball forecast and the intended mark.
namespace SoccerAutoPassLaunch34310538
{
    inline float ReachDistance(float T, float Resume, float Cap, float Ramp, bool bStrong)
    {
        const float Time=std::max(0.f,T);
        const float D=std::max(.01f,Ramp);
        const float During=std::min(Time,D);
        // Integral of the same acceleration curve used during the montage.
        return std::max(0.f,Resume*During-SoccerTurnPhysics341::BrakeDistance(Resume,During,D,bStrong))
            + std::max(0.f,Time-D)*std::max(0.f,Cap);
    }
    inline float CandidateInput(float Seed,float Original,int I,float Pressure=0.f)
    {
        // Five bounded nominal candidates; no stronger than the old input,
        // and do not turn a tactical escape into an extremely weak touch.
        const float Factor[5]={1.f,.94f,1.06f,.88f,1.12f};
        if (!std::isfinite(Seed)||!std::isfinite(Original)||Seed<=0.f||Original<=0.f||I<0||I>=5) return 0.f;
        const float Floor=.60f+.30f*SoccerTurnPhysics341::Clamp01(std::isfinite(Pressure)?Pressure:1.f);
        return std::max(Floor*Original,std::min(Original,Seed*Factor[I]));
    }
    struct FQuality
    {
        bool bValid=true, bMeet=false;
        float End=std::numeric_limits<float>::max(), EndSpeed=End;
        float MeetTime=End, MeetSpeed=End, MeetDistance=End;
        float EntrySpeed=-1.f;
        void Sample(float T,float MarkDistance,float PlayerDistance,float Speed,float Reach,float Arrival,
            float StopSpeed,float Resume,float Cap,float Ramp,bool bStrong,bool bSafe)
        {
            if (!bSafe||!std::isfinite(T)||!std::isfinite(MarkDistance)||!std::isfinite(PlayerDistance)||!std::isfinite(Speed)
                ||T<0.f||MarkDistance<0.f||PlayerDistance<0.f||Speed<0.f) { bValid=false; return; }
            End=MarkDistance; EndSpeed=Speed;
            if (EntrySpeed<0.f && MarkDistance<=Arrival) EntrySpeed=Speed;
            // A distance envelope, not a claim of exact interception. Allow
            // the normal reception radius but prefer a slow ball near the mark.
            if (!bMeet && T>=.12f && MarkDistance<=Arrival && Speed<=std::max(120.f,2.f*StopSpeed)
                && PlayerDistance<=Reach+ReachDistance(T,Resume,Cap,Ramp,bStrong))
            { bMeet=true; MeetTime=T; MeetSpeed=Speed; MeetDistance=MarkDistance; }
        }
        bool Accept(float Arrival,float StopSpeed) const
        { return bValid && bMeet && End<=Arrival && EndSpeed<=std::max(40.f,StopSpeed); }
        float Score() const
        { return End + .25f*MeetDistance + .15f*MeetSpeed + 45.f*MeetTime + .025f*std::max(0.f,EntrySpeed); }
    };
    // Both adapters use the same ranking and duplicate suppression. The caller
    // supplies its candidate bounds and read-only path validation.
    template<typename FCandidate, typename FInspect>
    inline bool SelectNominal343105384(FCandidate Candidate, FInspect Inspect,
        float Arrival, float Stop, float& BestInput, FQuality& Best)
    {
        BestInput=0.f; Best=FQuality();
        float BestScore=std::numeric_limits<float>::max();
        float Tested[5]={0.f,0.f,0.f,0.f,0.f};
        for (int I=0; I<5; ++I)
        {
            const float Input=Candidate(I);
            bool bDuplicate=false;
            for (int J=0; J<I; ++J) if (std::abs(Input-Tested[J])<1.f) bDuplicate=true;
            Tested[I]=Input;
            if (bDuplicate || !std::isfinite(Input) || Input<=0.f) continue;
            FQuality Q;
            if (!Inspect(Input,Q) || !Q.Accept(Arrival,Stop)) continue;
            const float Score=Q.Score();
            if (Score<BestScore) { BestScore=Score; BestInput=Input; Best=Q; }
        }
        return BestInput>0.f;
    }
    inline float TwoPhaseCandidate343105384(float Seed,float Floor,float Limit,int I)
    {
        const float Factors[]={1.f,.94f,1.06f,.88f,1.12f};
        if (I<0 || I>=5 || !std::isfinite(Seed) || !std::isfinite(Floor) ||
            !std::isfinite(Limit) || Limit<=0.f || Floor>Limit) return 0.f;
        return std::max(Floor,std::min(Limit,Seed*Factors[I]));
    }

}
