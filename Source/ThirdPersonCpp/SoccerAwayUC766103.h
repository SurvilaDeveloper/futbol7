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

    // Optional UC7.6.6.10.4 diagnostics per foot. Passing nullptr keeps 10.3.
    struct FFoot104
    {
        FChoice Immediate;
        float Window=1.e6f;
        int Rate=0,Path=0,Motion=0,Start=0,Clearance=0,Alignment=0,Gap=0,Viable=0;
    };
    struct FAudit104
    {
        FFoot104 Foot[2];
        int Steps=0,StrideBlock=0;
        bool Partial=false;
        float Remaining=30.f;
    };
    // Distances in cm in the current actor frame. Never move a valid setup
    // just to improve the score. Only request one frame, then measure again.
    template<class Sample>
    FChoice Search(const FInput& I,Sample Read,FChoice& Original,FAudit104* Audit=nullptr)
    {
        Original=FChoice{};
        FChoice Best,Partial;
        if (Audit)
        {
            const float Left=Audit->Remaining;
            *Audit=FAudit104{};
            Audit->Remaining=Left;
        }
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
        if (Audit)
        {
            Audit->Steps=Steps;
            Audit->StrideBlock=Steps?0:(!I.Budget?1:(Travel<2.f?2:(Speed<I.MinRun?3:
                (I.RunX<.7f*Speed?4:(!CanStep?5:6)))));
        }
        for (int J=0;J<2;++J)
        {
            FFoot104* Stats=Audit?&Audit->Foot[J]:nullptr;
            const int Id=I.Pick^J;
            if (!(I.Rates[J]>=.5f && I.Rates[J]<=2.f)) { if (Stats) ++Stats->Rate; continue; }
            const float Age=.001f*SoccerInverseUC763::Profiles[Id].ContactMs/I.Rates[J];
            if (Age>.12f) { if (Stats) ++Stats->Rate; continue; }
            for (int Wait=0;Wait<=Steps;++Wait)
            {
                Next=Starts[Wait];
                const float T=Age+(1+Wait)*I.Frame;
                FPoint B{};
                if (!Read(T,B) || !Low(B)) { if (Stats) ++Stats->Path; continue; }
                if (!Wait)
                {
                    const FChoice C=Evaluate(I,Id,B,T,0.f,0.f);
                    if (Stats)
                    {
                        Stats->Immediate=C;
                        Stats->Window=C.Gap;
                        const auto& Profile=SoccerInverseUC763::Profiles[Id];
                        for (int Ms=Profile.BeginMs;Ms<=Profile.EndMs;++Ms)
                        {
                            FPoint At{};
                            if (!Read(I.Frame+.001f*Ms/I.Rates[J],At) || !Low(At)) continue;
                            const auto Pose=Evaluate(I,Id,At,T,0.f,0.f);
                            if (!Pose.Aligned || std::fabs(Pose.Side)>I.Width) continue;
                            const auto E=SoccerCapsuleUC7669::Residual(Id,float(Ms-Profile.ContactMs),At);
                            Stats->Window=std::fmin(Stats->Window,
                                std::sqrt(E.X*E.X+E.Y*E.Y+E.Z*E.Z)-I.Radius);
                        }
                    }
                    if (!J) Original=C;
                    else if (C.Aligned && C.Gap<=8.f && C.Score<Best.Score && C.Score+2.f<Original.Score)
                        Best=C;
                    continue;
                }
                for (int K=-3;K<=3;++K)
                {
                    const float Angle=K*.20f;
                    const float U=std::cos(Angle),V=std::sin(Angle);
                    if (U*I.RunX+V*I.RunY<.75f*Speed) { if (Stats) ++Stats->Motion; continue; }
                    for (int N=1;N<=8;++N)
                    {
                        const float L=Travel*N/8.f;
                        if (L<2.f || L<I.MinRun*I.Frame || Wait*L>30.f ||
                            (Audit && Wait*L>Audit->Remaining+.001f))
                        { if (Stats) ++Stats->Motion; continue; }
                        const float X=Wait*L*U,Y=Wait*L*V;

                        float F=0.f,S=0.f;
                        if (!Axis(I,Next,X,Y,F,S) || F< -I.Rear || std::fabs(S)>I.Width ||
                            Length(Next.X-X,Next.Y-Y)>I.Reach)
                        { if (Stats) ++Stats->Start; continue; }
                        if (Length(Next.X-X,Next.Y-Y)<std::fmin(I.Clearance,Length(Now.X,Now.Y)))
                        { if (Stats) ++Stats->Clearance; continue; }
                        bool Clear=true;
                        for (int K2=1;K2<Wait;++K2)
                        {
                            const auto& Mid=Starts[K2];
                            if (Length(Mid.X-L*K2*U,Mid.Y-L*K2*V)<std::fmin(I.Clearance,Length(Now.X,Now.Y)))
                                Clear=false;
                        }
                        if (!Clear) { if (Stats) ++Stats->Clearance; continue; }
                        FChoice C=Evaluate(I,Id,B,T,X,Y);
                        if (!C.Aligned) { if (Stats) ++Stats->Alignment; continue; }
                        // Leave slack against prediction jitter on the outer strip.
                        if (std::fabs(C.Side)>I.Width &&
                            (C.Forward<1.f || std::fabs(C.Side)>I.Width+9.f))
                        { if (Stats) ++Stats->Alignment; continue; }
                        C.Steps=Wait;
                        C.Score+=3.f*Wait;
                        if (C.Gap>10.f)
                        {
                            if (Stats) ++Stats->Gap;
                            // One conservative approach update only. Never accept
                            // contact here or rely on a second step being available.
                            if (Audit && I.Budget==3 && Wait==1 && Original.Index>=0 &&
                                Original.Gap>18.f && C.Gap<=18.f && C.Gap+4.f<=Original.Gap &&
                                std::fabs(C.Side)<=I.Width && C.Score<Original.Score &&
                                C.Score<Partial.Score) Partial=C;
                            continue;
                        }
                        if (Stats) ++Stats->Viable;
                        if (C.Score<Best.Score) Best=C;
                    }
                }
            }
        }
        if (Audit && Original.Index>=0 && Original.Gap>18.f)
        {
            // Preserve a reachable original swing. Window samples are for
            // ranking only; the actual pose must still pass the live gate.
            if (Original.Aligned && Audit->Foot[0].Window<=10.f) return FChoice{};
            const auto& Other=Audit->Foot[1];
            const bool BetterCenter=Other.Immediate.Gap<=18.f && Other.Immediate.Gap+6.f<=Original.Gap &&
                Other.Window<=14.f && Other.Window+4.f<=Audit->Foot[0].Window;
            const bool BetterSwing=Other.Immediate.Gap<=20.f && Other.Immediate.Gap+4.f<=Original.Gap &&
                Other.Window<=12.f && Other.Window+8.f<=Audit->Foot[0].Window;
            if (Best.Index<0 && Other.Immediate.Aligned && std::fabs(Other.Immediate.Side)<=I.Width &&
                (BetterCenter || BetterSwing) && Other.Immediate.Score<Original.Score)
                return Other.Immediate;
        }
        if (Audit && Original.Index>=0 && Original.Gap>18.f && Best.Index<0 && Partial.Index>=0)
        {
            Audit->Partial=true;
            return Partial;
        }
        if (Original.Index<0 || Best.Index<0) return FChoice{};
        // Preserve the existing direct and extended reach branches. After
        // a step, still allow the other foot if it is clearly better now.
        const bool Extended=Original.Gap<=18.f && std::fabs(Original.Side)<=I.Width &&
            Original.Forward>=-I.Rear && Length(Original.Forward,Original.Side)<=std::fmin(90.f,I.Reach+14.f);
        if ((Original.Aligned && (!Audit || Original.Gap<=18.f)) || Extended)
        {
            if (I.Budget<3 && Best.Index==(I.Pick^1) && !Best.Steps && Best.Score+4.f<Original.Score)
                return Best;
            return FChoice{};
        }
        return Best;
    }
}
