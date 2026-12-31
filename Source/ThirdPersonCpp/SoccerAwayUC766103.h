#pragma once
#include "SoccerCapsuleUC7669.h"

namespace SoccerAwayUC766103
{
    using SoccerCapsuleUC7669::FPoint;
    struct FInput
    {
        int Pick;
        float Frame,Speed,Radial,RunX,RunY,Cap,MinRun,Clearance;
        float Radius,Reach,Width,Rear,TargetX,TargetY;
        float Rates[2]; // original, opposite
        int Budget;
    };
    struct FChoice
    {
        int Index=-1,Steps=0;
        float X=0.f,Y=0.f,Time=0.f,Gap=1.e6f,Forward=0.f,Side=0.f,Score=1.e6f;
        bool Aligned=false;
    };
    inline float Length(float X,float Y){return std::sqrt(X*X+Y*Y);}
    inline bool Low(FPoint B)
    {
        return std::isfinite(B.X) && std::isfinite(B.Y) && B.X>0.f && B.Z>=8.f && B.Z<=26.f;
    }
    inline bool Axis(const FInput& I,FPoint B,float X,float Y,float& F,float& S)
    {
        const float A=I.TargetX-B.X,C=I.TargetY-B.Y,L=Length(A,C);
        if (!(L>1.f && std::isfinite(L) && B.X>X)) return false;
        F=((B.X-X)*A+(B.Y-Y)*C)/L;
        S=((B.Y-Y)*A-(B.X-X)*C)/L;
        return std::isfinite(F) && std::isfinite(S);
    }
    inline FChoice Evaluate(const FInput& I,int Index,FPoint B,float Time,float X,float Y)
    {
        FChoice C;
        if (!Low(B) || !Axis(I,B,X,Y,C.Forward,C.Side)) return C;
        const auto& P=SoccerInverseUC763::Profiles[Index];
        const float Dx=B.X-X,Dy=B.Y-Y,D=Length(Dx,Dy);
        const float L=std::fabs(C.Side);
        const bool Side=Index==2 || Index==3;
        const bool Plain=D<=I.Reach && L<=I.Width && C.Forward>=-I.Rear;
        const bool Wide=Side && D<=I.Reach && L<=I.Width+10.f && C.Forward>=0.f;
        const auto E=SoccerCapsuleUC7669::Residual(Index,0.f,{Dx,Dy,B.Z});
        C.Gap=std::sqrt(E.X*E.X+E.Y*E.Y+E.Z*E.Z)-I.Radius;
        C.Index=Index; C.Time=Time; C.X=X; C.Y=Y; C.Aligned=Plain || Wide;
        const float Aim=std::atan2(I.TargetY-B.Y,I.TargetX-B.X);
        const float AngleCost=1.f-std::cos(Aim-P.Angle*.01745329252f);
        C.Score=std::fmax(0.f,C.Gap)+.13f*Length(Dx-P.BallX,Dy-P.BallY)+
            5.f*AngleCost+.15f*Length(X,Y)+(Index==I.Pick?0.f:2.f);
        return C;
    }

    // Distances in cm in the current actor frame. Never move a valid setup
    // just to improve the score. Only request one frame, then measure again.
    template<class Sample>
    FChoice Search(const FInput& I,Sample Read,FChoice& Original)
    {
        Original=FChoice{};
        FChoice Best;
        if (I.Pick<0 || I.Pick>=6 || I.Budget<0 || I.Budget>3 ||
            !std::isfinite(I.Cap) || !std::isfinite(I.Reach) || !std::isfinite(I.Width) ||
            !std::isfinite(I.Rear) || !std::isfinite(I.Clearance) ||
            !(I.Frame>=.002f && I.Frame<=.03334f &&
            I.Speed>50.f && I.Speed<=900.f && I.Radial>=.25f && I.Radial<=1.001f &&
            I.Reach>0.f && I.Width>0.f && I.Rear>=0.f && std::fabs(I.Radius-11.f)<=.1f)) return Best;
        FPoint Now{},Next{};
        if (!Read(0.f,Now) ||
            !(Now.X>0.f && Now.Z>=8.f && Now.Z<=40.f)) return Best;
        const float Speed=Length(I.RunX,I.RunY);
        const float Travel=std::fmin(16.f,I.Frame*std::fmin(Speed,I.Cap));
        const bool CanStep=I.Budget>0 && I.MinRun>=0.f && Travel>=2.f && Speed>=I.MinRun &&
            I.RunX>=.7f*Speed && std::isfinite(Speed) && I.Clearance>0.f;
        FPoint Starts[4]={};
        int Steps=0;
        while (CanStep && Steps<I.Budget && (Steps+1)*I.Frame<=.075f)
        {
            if (!Read((Steps+1)*I.Frame,Starts[Steps+1]) || !Low(Starts[Steps+1])) break;
            ++Steps;
        }
        for (int J=0;J<2;++J)
        {
            const int Id=I.Pick^J;
            if (!(I.Rates[J]>=.5f && I.Rates[J]<=2.f)) continue;
            const float Age=.001f*SoccerInverseUC763::Profiles[Id].ContactMs/I.Rates[J];
            if (Age>.12f) continue;
            for (int Wait=0;Wait<=Steps;++Wait)
            {
                Next=Starts[Wait];
                const float T=Age+(1+Wait)*I.Frame;
                FPoint B{};
                if (!Read(T,B) || !Low(B)) continue;
                if (!Wait)
                {
                    const FChoice C=Evaluate(I,Id,B,T,0.f,0.f);
                    if (!J) Original=C;
                    else if (C.Aligned && C.Gap<=8.f && C.Score<Best.Score && C.Score+2.f<Original.Score)
                        Best=C;
                    continue;
                }
                for (int K=-3;K<=3;++K)
                {
                    const float Angle=K*.20f;
                    const float U=std::cos(Angle),V=std::sin(Angle);
                    if (U*I.RunX+V*I.RunY<.75f*Speed) continue;
                    for (int N=1;N<=8;++N)
                    {
                        const float L=Travel*N/8.f;
                        if (L<2.f || L<I.MinRun*I.Frame) continue;
                        const float X=Wait*L*U,Y=Wait*L*V;
                        if (Wait*L>30.f) continue;
                        float F=0.f,S=0.f;
                        if (!Axis(I,Next,X,Y,F,S) || F< -I.Rear || std::fabs(S)>I.Width ||
                            Length(Next.X-X,Next.Y-Y)>I.Reach ||
                            Length(Next.X-X,Next.Y-Y)<std::fmin(I.Clearance,Length(Now.X,Now.Y))) continue;
                        bool Clear=true;
                        for (int K2=1;K2<Wait;++K2)
                        {
                            const auto& Mid=Starts[K2];
                            if (Length(Mid.X-L*K2*U,Mid.Y-L*K2*V)<std::fmin(I.Clearance,Length(Now.X,Now.Y)))
                                Clear=false;
                        }
                        if (!Clear) continue;
                        FChoice C=Evaluate(I,Id,B,T,X,Y);
                        if (!C.Aligned || C.Gap>10.f) continue;
                        // Leave slack against prediction jitter on the outer strip.
                        if (std::fabs(C.Side)>I.Width &&
                            (C.Forward<1.f || std::fabs(C.Side)>I.Width+9.f)) continue;
                        C.Steps=Wait;
                        C.Score+=3.f*Wait;
                        if (C.Score<Best.Score) Best=C;
                    }
                }
            }
        }
        if (Original.Index<0 || Best.Index<0) return FChoice{};
        // Preserve the existing direct and extended reach branches. After
        // a step, still allow the other foot if it is clearly better now.
        const bool Extended=Original.Gap<=18.f && std::fabs(Original.Side)<=I.Width &&
            Original.Forward>=-I.Rear && Length(Original.Forward,Original.Side)<=std::fmin(90.f,I.Reach+14.f);
        if (Original.Aligned || Extended)
        {
            if (I.Budget<3 && Best.Index==(I.Pick^1) && !Best.Steps && Best.Score+4.f<Original.Score)
                return Best;
            return FChoice{};
        }
        return Best;
    }
}
