#include "../../Source/ThirdPersonCpp/SoccerMeetingUC767.h"
#include <cassert>
#include <cstdio>
using namespace SoccerMeetingUC767;
int main()
{
    const float nearCases[][2]={{3.93f,465.69f},{27.39f,116.06f},{43.96f,54.50f}};
    for(const auto& x:nearCases)
    {
        assert(Near7672(true,true,x[0],x[1]));
        assert(!Near7672(false,true,x[0],x[1]));
        assert(!Near7672(true,false,x[0],x[1]));
        assert(!Resume7671(true,true,false,x[0],x[1],-1));
        assert(NearStep7672(.29f,x[0])==ENear7672::Track);
        assert(NearStep7672(.30f,x[0])==ENear7672::Expire);
    }
    assert(!Near7672(true,true,55,60) && !Near7672(true,true,30,50));
    assert(NearStep7672(.2f,55)==ENear7672::Exit);
    assert(NearStep7672(.32f,60)==ENear7672::Expire);
    assert(NearStep7672(-1,50)==ENear7672::Expire);
    assert(ChaseExpired7671(3,1,-1));
    // Third session. Deltas between PRE samples bracketing consecutive attempts.
    assert(HoldStand7672(1,1,68.75f,Length(3.46f,.18f),0));
    assert(HoldStand7672(0,0,66.326f,Length(1.2f,.07f),0));
    assert(!HoldStand7672(0,1,68,0,0));
    assert(!HoldStand7672(1,1,10,0,0));
    assert(!HoldStand7672(0,0,68,10,0));
    assert(!HoldStand7672(0,0,68,0,-10));
    assert(!SpeedOK7672(1300,.016f,false));
    assert(!SpeedOK7672(1300,.02f,true));
    assert(!SpeedOK7672(1401,.01f,true));
    assert(SpeedOK7672(1400,.016f,true));
    assert(SpeedOK7672(1200,.05f,false));
    // Straight incoming trajectories with a prescribed intercept time and yaw.
    for(int id=0;id<6;++id) for(int fast=0;fast<2;++fast)
    {
        const auto& p=SoccerInverseUC763::Profiles[id];
        const float run=fast?.30f:.020f, dt=.016f, v=fast?1300.f:70.f;
        const float eta=run+dt+p.ContactMs*.001f;
        const FPoint hit={run*500.f+p.BallX,p.BallY};
        const float a=p.Angle*.01745329252f;
        const FInput input={{0,0},{hit.X+2000*std::cos(a),hit.Y+2000*std::sin(a)},0,500,1,dt,53,1.6f,id};
        const auto sample=[&](float t,FPoint& b){b={hit.X+v*(eta-t),hit.Y};return true;};
        const float distance=Length(hit.X+v*eta,hit.Y);
        assert(fast ? distance<911 : distance>=65 && distance<90);
        assert(SpeedOK7672(v,dt,true));
        FPlan out{};
        assert(Find(input,sample,out)==EResult::Ready);
        assert(std::fabs(out.Run-run)<.0001f);
        auto blocked=input;
        blocked.Clearance=80;
        assert(Find(blocked,sample,out)==EResult::Blocked);
    }
    puts("UC7672 near, retry and 12 intercepts + 12 blocked paths OK");
}
