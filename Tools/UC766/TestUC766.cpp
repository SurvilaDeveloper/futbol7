#include <initializer_list>
#include "../../Source/ThirdPersonCpp/SoccerInterceptUC766.h"
#include <cassert>
#include <cstdio>
using namespace SoccerInterceptUC766;
int main()
{
    int Total=0;
    for(int I=0;I<6;++I) for(int Deg=-180;Deg<180;Deg+=10)
    for(int Speed=-300;Speed<=300;Speed+=50) for(float Rate:{.85f,1.f,1.2f})
    {
        const float Angle=Deg*.01745329252f,X=std::cos(Angle),Y=std::sin(Angle);
        const float ActorYaw=Deg-SoccerInverseUC763::Profiles[I].Angle;
        FSolution G{};
        assert(SoccerInverseUC763::Solve(I,{0,0},{2000*X,2000*Y},{0,0},ActorYaw,G));
        const FInput In={I,{G.Center.X-420*X,G.Center.Y-420*Y},{2000*X,2000*Y},
            {960*X,960*Y},ActorYaw,540,960,2048,Rate,0};
        FInput Valid=In;
        Valid.Clearance=20;
        FPlan P{};
        const auto R=Find(Valid,[&](float T,FPoint& B){B={Speed*T*X,Speed*T*Y};return true;},P);
        assert(R==EResult::Ready);
        const float Exact=(420+Speed*P.Swing)/(960-Speed);
        assert(std::fabs(P.Run-Exact)<.00011f);
        assert(std::fabs(P.Hit.X-X*Speed*(Exact+P.Swing))<.04f);
        assert(std::fabs(P.Hit.Y-Y*Speed*(Exact+P.Swing))<.04f);
        ++Total;
    }
    FInput I={0,{-420,0},{3000,0},{240,0},0,540,960,2048,1,53};
    FPlan P{};
    const auto Roll=[](float T,FPoint& B){B={0,130*T-30*T*T};return true;};
    assert(Find(I,Roll,P)==EResult::Ready);
    assert(std::fabs(P.Arrival-P.Run)<.00011f && P.Hit.Y>P.Launch.Y);
    assert(std::fabs(DistanceAt(P.Run,P.Initial,I.Limit,I.Accel)-P.Pose.Travel)<.11f);
    I.Clearance=90;
    assert(Find(I,Roll,P)==EResult::Blocked);
    I.Clearance=53;
    assert(Find(I,[](float T,FPoint& B){B={0,0};return T<.2f;},P)==EResult::Path);
    assert(Find(I,[](float T,FPoint& B){B={1500*T,0};return true;},P)==EResult::Horizon);
    I.Rate=0;
    assert(Find(I,Roll,P)==EResult::Invalid);
    // Replan as time advances. Ideal ground motion with the same final step
    // cap as UC764, 42 cm capsule and 11 cm ball. No actor teleport.
    int Complete=0,Blocked=0;
    for(int Profile=0;Profile<6;++Profile) for(int Way=0;Way<3;++Way)
    {
        const float A=SoccerInverseUC763::Profiles[Profile].Angle*.01745329252f;
        FInput S={Profile,{-500,0},{3000*std::cos(A),3000*std::sin(A)},
            {960,0},0,540,960,2048,1,53};
        const FPoint V={Way==0?100.f:Way==1?-100.f:0.f,Way==2?70.f:0.f};
        FPoint B={0,0};
        bool Finished=false;
        for(int Frame=0;Frame<80;++Frame)
        {
            const auto Path=[&](float T,FPoint& Out){Out={B.X+T*V.X,B.Y+T*V.Y};return true;};
            const auto Status=Find(S,Path,P);
            if(Status==EResult::Blocked)
            {
                assert(Way==0 && Profile>=1 && Profile<=3);
                ++Blocked; Finished=true; break;
            }
            assert(Status==EResult::Ready);
            const float Dt=.016f;
            const auto Step=SoccerApproachUC764::Step(P.Pose.Travel,P.Pose.Turn,540,Dt,960);
            S.Yaw+=Step.Turn;
            if(Step.Close)
            {
                assert(std::fabs(P.Pose.Turn-Step.Turn)<=2.f);
                FPoint Real{};
                Path(P.Swing,Real);
                assert(std::hypot(Real.X-P.Hit.X,Real.Y-P.Hit.Y)<.01f);
                ++Complete;Finished=true;break;
            }
            const float K=Step.Cap/P.Pose.Travel;
            S.Velocity={(P.Pose.Center.X-S.Actor.X)*K,(P.Pose.Center.Y-S.Actor.Y)*K};
            S.Actor.X+=S.Velocity.X*Dt; S.Actor.Y+=S.Velocity.Y*Dt;
            B.X+=V.X*Dt; B.Y+=V.Y*Dt;
        }
        assert(Finished);
    }
    assert(Complete==15 && Blocked==3);
    std::printf("%d rolling approaches, %d clearance fallbacks\n",Complete,Blocked);
    std::printf("%d analytic arrivals plus acceleration, transverse roll and rejection tests OK\n",Total);
}
