#pragma once
#include "SoccerSupportCurvesUC7666.h"
#include <cmath>

namespace SoccerSupportUC7666
{
    inline bool Sample(int I,float T,FToe& Out)
    {
        if (I<0 || I>=6 || !(T>=0.f && T<=Samples[Start[I+1]-1].Ms+.02f)) return false;
        int L=Start[I],H=Start[I+1]-1;
        while (H>L+1)
        {
            const int M=(L+H)/2;
            if (Samples[M].Ms<T) L=M; else H=M;
        }
        const auto& A=Samples[L];
        const auto& B=Samples[H];
        const float U=std::fmin(1.f,(T-A.Ms)/(B.Ms-A.Ms));
        Out={T,A.X+(B.X-A.X)*U,A.Y+(B.Y-A.Y)*U,A.Z+(B.Z-A.Z)*U};
        return true;
    }

    struct FPoint { float X,Y,Z; };
    inline FPoint Add(FPoint A,FPoint B){return {A.X+B.X,A.Y+B.Y,A.Z+B.Z};}
    inline FPoint Sub(FPoint A,FPoint B){return {A.X-B.X,A.Y-B.Y,A.Z-B.Z};}
    inline FPoint Scale(FPoint A,float K){return {A.X*K,A.Y*K,A.Z*K};}
    inline float Dot(FPoint A,FPoint B){return A.X*B.X+A.Y*B.Y+A.Z*B.Z;}
    inline float Norm(FPoint A){return std::sqrt(Dot(A,A));}
    inline FPoint Limit(FPoint V,float Cap)
    {
        const float N=Norm(V);
        return N>Cap?Scale(V,Cap/N):V;
    }
    struct FAnchor
    {
        FPoint Origin{};
        float Time=-1.f;
        int Count=0;
        // Never infer a plant from the cached running pose or across a gap.
        bool Track(float T,FPoint Toe,float Height)
        {
            if (!(T>0.f && Height>=-4.f && Height<=4.f))
            { Count=0; Time=-1.f; return false; }
            if (!Count || T<Time || T-Time>45.f)
            { Origin=Toe; Count=1; }
            else if (T>Time) ++Count;
            Time=T;
            return Count>=2;
        }
    };
    struct FTrial
    {
        FPoint Body,Foot,Support;
        float Gap,Slip;
    };
    // Geometry only. The 10 cm live tolerance stays unchanged. Translation of
    // the kicking segment is a proxy for IK, not an articulated pose or a sweep.
    inline FTrial Evaluate(FPoint Ankle,FPoint Toe,FPoint Ball,float Radius,
        FPoint Drift,FPoint Body,float FootMax,float SupportMax)
    {
        const FPoint Axis=Sub(Toe,Ankle),Rel=Sub(Sub(Ball,Ankle),Body);
        const float U=std::fmin(1.f,std::fmax(0.f,Dot(Rel,Axis)/std::fmax(.0001f,Dot(Axis,Axis))));
        const FPoint Delta=Sub(Rel,Scale(Axis,U));
        const float N=Norm(Delta);
        const FPoint Foot=N>Radius+10.f?Scale(Delta,std::fmin(FootMax,N-Radius-10.f)/N):FPoint{};
        Drift.Z=0.f;
        const FPoint Total=Add(Drift,Body);
        const FPoint Support=Limit(Scale(Total,-1.f),SupportMax);
        return {Body,Foot,Support,Norm(Sub(Delta,Foot))-Radius,Norm(Add(Total,Support))};
    }
    inline bool Fits(const FTrial& A){return A.Gap<=10.0001f && A.Slip<=3.0001f;}
    // Nested budgets in cm. Keep the same directions and radii for common
    // candidates. Prefer the smallest motion among feasible alternatives.
    template<class FAllowed>
    FTrial Search(FPoint Ankle,FPoint Toe,FPoint Ball,float Radius,FPoint Drift,
        float BodyMax,float FootMax,float SupportMax,FAllowed Allowed,bool& Found)
    {
        FTrial Best{};
        float Score=0.f;
        Found=false;
        for (int Ring=0;Ring<=5;++Ring)
        {
            const float R=2.f*Ring;
            if (R>BodyMax) break;
            for (int J=0;J<(Ring?16:1);++J)
            {
                const float Angle=.3926990817f*J;
                const FPoint B={R*std::cos(Angle),R*std::sin(Angle),0.f};
                const FTrial V=Evaluate(Ankle,Toe,Ball,Radius,Drift,B,FootMax,SupportMax);
                const float G=std::fmax(0.f,V.Gap-10.f),S=std::fmax(0.f,V.Slip-3.f);
                const float Cost=1000.f*(G*G+S*S)+Dot(B,B)+Dot(V.Foot,V.Foot)+.25f*Dot(V.Support,V.Support);
                if (Found && (Fits(Best)!=Fits(V)?Fits(Best):Cost>=Score)) continue;
                if (!Allowed(B)) continue;
                Best=V; Score=Cost; Found=true;
            }
        }
        return Best;
    }
}
