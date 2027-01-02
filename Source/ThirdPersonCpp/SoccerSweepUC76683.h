#pragma once
#include "SoccerInverseUC763.h"

// Inputs are consecutive measured poses in world cm. Age is physical time
// in seconds. Cursor is montage time in ms, potentially at a different rate.
namespace SoccerSweepUC76683
{
    enum class EStatus { Invalid, Outside, Discontinuity, Rebound, Remote, Height, Miss, Late, Candidate };
    // Only the delay in observing a measured contact is adaptive. The
    // calibrated interval and the allowed separation remain unchanged.
    inline float LagLimit813(float Dt)
    {
        return std::fmax(.018f,std::fmin(.036f,.90f*Dt));
    }
    template<class Frame>
    inline bool Continuous813(const Frame& A,const Frame& B)
    {
        return B.Frame813==A.Frame813+1 && A.Revision813==B.Revision813 &&
            A.Touch813==B.Touch813 && A.Known813 && B.Known813;
    }

    struct FHit
    {
        EStatus Status=EStatus::Invalid;
        float Alpha=0.f,Cursor=-1.f,Age=-1.f,Gap=1.e6f,Height=0.f;
    };

    template<class V> inline V At(const V& A,const V& B,float U){return A+(B-A)*U;}
    template<class V> inline bool Valid(const V& P)
    {return std::isfinite(P.X) && std::isfinite(P.Y) && std::isfinite(P.Z);}

    // Solve in coordinates relative to the ball. All samples must be from
    // the same live montage, designated foot, ball and launch serial.
    template<class Frame,class DistanceFn>
    FHit Find(int Profile,const Frame& A,const Frame& B,float Radius,float MinZ,float MaxZ,DistanceFn Distance,bool Elevated=false,bool Adaptive813=false)
    {
        FHit H;
        const float Dt=B.Age-A.Age,Ds=B.Cursor-A.Cursor;
        if (Profile<0 || Profile>=6 || !(A.Age>0.f && B.Age<=.120f && Dt>0.f && Dt<=(Adaptive813?.050f:.040f) &&
            A.Cursor>.001f && Ds>0.f && Ds<=60.f && Ds<=Dt*2000.f+.5f &&
            std::fabs(Radius-11.f)<=.1f && MinZ<=MaxZ)) return H;
        const auto& P=SoccerInverseUC763::Profiles[Profile];
        if (B.Cursor<P.BeginMs || A.Cursor>P.EndMs)
        { H.Status=EStatus::Outside;return H; }
        H.Status=EStatus::Discontinuity;
        if (!Valid(A.Ball) || !Valid(B.Ball) || !Valid(A.Vel) || !Valid(B.Vel) ||
            !Valid(A.Body) || !Valid(B.Body) || !Valid(A.Heel) || !Valid(B.Heel) ||
            !Valid(A.Toe) || !Valid(B.Toe) || !(A.Half>0.f && B.Half>0.f) ||
            std::fabs(B.Half-A.Half)>1.f || (B.Body-A.Body).Size()>8.f ||
            (B.Heel-A.Heel).Size()>65.f || (B.Toe-A.Toe).Size()>65.f ||
            (B.Ball-A.Ball).Size()>25.f) return H;
        const float ZA=A.Ball.Z-A.Body.Z+A.Half,ZB=B.Ball.Z-B.Body.Z+B.Half;
        if ((A.Vel.Z< -5.f && B.Vel.Z>5.f) || B.Vel.Z-A.Vel.Z>25.f ||
            ZA<Radius-3.f || ZB<Radius-3.f)
        { H.Status=EStatus::Rebound;return H; }
        if ((B.Vel-A.Vel).Size()>100.f ||
            ((B.Ball-A.Ball)-(A.Vel+B.Vel)*(.5f*Dt)).Size()>3.f) return H;
        if (!(B.Gap>=-Radius && B.Gap<=22.f && ZB<=(Elevated?40.f:Radius+15.f) && ZB>=MinZ && ZB<=MaxZ))
        { H.Status=EStatus::Remote;return H; }

        const float Lo=std::fmax(0.f,(P.BeginMs-A.Cursor)/Ds);
        const float Hi=std::fmin(1.f,(P.EndMs-A.Cursor)/Ds);
        H.Status=EStatus::Height;
        // Include the two clipped boundaries. Refine the best bracket twice.
        float Left=Lo,Right=Hi;
        for (int Pass=0;Pass<3;++Pass)
        {
            const int N=Pass==0?24:8;
            const float Step=(Right-Left)/N;
            for (int J=0;J<=N;++J)
            {
                const float U=J==N?Right:Left+J*Step;
                const float Height=ZA+U*(ZB-ZA);
                if (!(Height>=Radius-3.f && Height<=(Elevated?40.f:Radius+15.f) && Height>=MinZ && Height<=MaxZ)) continue;
                const auto Heel=At(A.Heel,B.Heel,U),Toe=At(A.Toe,B.Toe,U);
                if ((Toe-Heel).Size()<.1f) continue;
                const float Gap=Distance(At(A.Ball,B.Ball,U),Heel,Toe)-Radius;
                if (!(Gap>=-Radius && Gap<H.Gap)) continue;
                H.Gap=Gap;H.Alpha=U;H.Height=Height;
                H.Cursor=std::fmin(float(P.EndMs),std::fmax(float(P.BeginMs),A.Cursor+Ds*U));
                H.Age=A.Age+Dt*U;
                H.Status=EStatus::Miss;
            }
            if (H.Age<0.f || Step==0.f) break;
            Left=std::fmax(Lo,H.Alpha-Step);
            Right=std::fmin(Hi,H.Alpha+Step);
        }
        // Conservative margin for linear interpolation. Never accept an
        // old contact just because the ball later returned to the actor.
        if (H.Gap<=9.f)
            H.Status=B.Age-H.Age<=(Adaptive813?LagLimit813(Dt):.018f)?EStatus::Candidate:EStatus::Late;
        return H;
    }
}
