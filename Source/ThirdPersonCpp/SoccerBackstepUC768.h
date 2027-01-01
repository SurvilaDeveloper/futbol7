#pragma once
#include "SoccerBackstepUC76761.h"

// Shared locomotion decisions. Local X points along the desired facing,
// local Y to the right. No human input, team or possession state here.
namespace SoccerBackstepUC768
{
    using SoccerBackstepUC76761::Length;
    using SoccerBackstepUC76761::FStep;
    using SoccerBackstepUC76761::Plan;
    using SoccerBackstepUC76761::CanStart;
    using SoccerBackstepUC76761::Rate;
    using SoccerBackstepUC76761::Reach;
    using SoccerBackstepUC76761::Tolerance;
    using SoccerBackstepUC76761::Speed;

    inline bool Reverse(float X,float Y,bool Active)
    {
        const float V=Length(X,Y);
        return V>(Active?3.f:8.f) && V<=Speed+.1f && X<=-(Active?.20f:.40f)*V;
    }
    inline float Available(float Time,float Initial,float Limit,float Accel)
    {
        const float T=std::fmin(Time,(Limit-Initial)/Accel);
        return T*(Initial+.5f*Accel*T)+(Time-T)*Limit;
    }
    struct FInput
    {
        float Front,Side,VelX,VelY,Dot,Dt,Limit,Accel,Remaining,Seconds,Sign;
        bool Active;
    };
    struct FResult
    {
        FStep Step{};
        float Time=0.f,Sign=0.f;
    };
    // Sample returns a future target in the current local frame. Offset the
    // target by the desired foot position, then test the available run time.
    template<class FSample>
    bool Solve(const FInput& I,FSample Sample,FResult& Out)
    {
        Out=FResult{};
        if (!(I.Dt>0.f && I.Dt<=.05f && I.Limit>0.f && I.Accel>0.f &&
              std::isfinite(I.Accel) && std::isfinite(I.Limit) && I.Remaining>0.f &&
              I.Seconds>0.f && I.Dot>=.30f && I.Dot<=1.001f &&
              Length(I.Front,I.Side)<=150.f && Length(I.VelX,I.VelY)<=Speed+1.f)) return false;
        const float Cap=std::fmin(I.Limit,Speed);
        const float Preferred=I.Active?I.Sign:(I.Side<0.f?-1.f:1.f);
        if (std::fabs(Preferred)!=1.f) return false;
        const float Max=std::fmin(Reach,I.Remaining);
        for(int N=0;N<=32;++N)
        {
            const float T=I.Dt+N*.02f;
            if (T>I.Seconds || T>.65f) break;
            float X=0.f,Y=0.f;
            if (!Sample(T,X,Y) || !std::isfinite(X) || !std::isfinite(Y)) return false;
            const float Sign=!I.Active && std::fabs(I.Side)<10.f && std::fabs(Y)>1.f?
                (Y<0.f?-1.f:1.f):Preferred;
            const float DX=X-46.f,DY=Y-14.f*Sign;
            const float Direct=Length(DX,DY);
            if (I.Active && Direct<=Tolerance)
            {
                Out={{0.f,0.f,0.f,true},T,Sign};
                return true;
            }
            if (!(DX<-(I.Active?1.f:7.f) && Direct<=Max && -DX>=.25f*Direct)) continue;
            // Do not chase a future point behind the ball by cutting across it.
            if (I.Front>=0.f && X<0.f) continue;
            if (I.Dot<.82f && I.Dot<std::cos(.59f+T*3.14159265f)) continue;
            const bool Around=I.Front<0.f;
            const float FirstX=Around?I.Front-6.f:DX;
            const float Width=std::fmin(41.f,27.f+.35f*std::fabs(I.Side));
            const float FirstY=Around?I.Side-Sign*Width:DY;
            const float First=Length(FirstX,FirstY);
            if (!(First>.01f)) continue;
            const float Distance=First+(Around?Length(DX-FirstX,DY-FirstY):0.f);
            const float Initial=std::fmin(Cap,(FirstX*I.VelX+FirstY*I.VelY)/First);
            if (Distance>Max+Tolerance || Distance>Available(T,Initial,Cap,I.Accel)+Tolerance) continue;
            const float V=std::fmin(Cap,std::fmin(Max/I.Dt,std::fmin(First/I.Dt,15.f*Direct)));
            Out={{FirstX/First,FirstY/First,V,false},T,Sign};
            return true;
        }
        return false;
    }
}
