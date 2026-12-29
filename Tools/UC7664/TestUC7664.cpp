#include "../../Source/ThirdPersonCpp/SoccerInterceptUC766.h"
#include "../../Source/ThirdPersonCpp/SoccerContactUC7662.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

using namespace SoccerInterceptUC766;
int main()
{
    assert(!Incoming7664(480,1,.016f));
    assert(Incoming7664(800,1,.03333f));
    assert(!Incoming7664(801,1,.03333f));
    assert(Incoming7664(1200,.25f,.025f));
    assert(!Incoming7664(1201,1,.016f));
    assert(!Incoming7664(700,-1,.016f));
    assert(!Incoming7664(700,0,.016f));
    assert(!Incoming7664(700,1,0));
    assert(Low7664(11,11,0) && Low7664(27.94f,11,-80.67f));
    assert(!Low7664(29,11,-100) && !Low7664(20,11,60));
    assert(!Low7664(20,11,-301) && !Low7664(20,11,0));
    int Cases=0;
    for (int I=0;I<6;++I)
    for (float Speed:{481.f,610.f,800.f,1000.f,1200.f})
    for (float Dt:{.01f,.016f,.020f,.025f})
    for (int Wait:{0,1,2})
    {
        const auto& P=SoccerInverseUC763::Profiles[I];
        const float Angle=P.Angle*.01745329252f;
        const float Start=P.BallX+Speed*(P.ContactMs*.001f+Dt*(1+Wait));
        FInput A={I,{0,0},{P.BallX+3000*std::cos(Angle),P.BallY+3000*std::sin(Angle)},
            {0,0},0,540,960,2048,1,53};
        auto Path=[&](float T,FPoint& B){ B={Start-Speed*T,P.BallY};return true; };
        FPlan Plan{};
        assert(Find(A,Path,Plan,Dt,Dt)==EResult::Ready);
        assert(std::fabs(Plan.Run-Dt*Wait)<.00001f);
        assert(Plan.Pose.Travel<.001f);
        assert(std::fabs(Plan.Hit.X-P.BallX)<.001f);
        assert(Find(A,Path,Plan,0,Dt)==EResult::Invalid);
        auto Obstacle=[](float,FPoint&){return false;};
        assert(Find(A,Obstacle,Plan,Dt,Dt)==EResult::Path);
        A.Clearance=70;
        assert(Find(A,Path,Plan,Dt,Dt)==EResult::Blocked);
        assert(SoccerContactUC7662::Early(I,P.BeginMs-1,.04f,true));
        using namespace SoccerRunningContactUC7613;
        assert(Evaluate(.080f,true,10.1f,false)==EDecision::Wait);
        assert(Evaluate(.121f,true,0,false)==EDecision::Miss);
        ++Cases;
    }
    std::printf("%d incoming trajectories and rejection checks passed\n",Cases);
}
