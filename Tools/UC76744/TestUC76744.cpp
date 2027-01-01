#include "../../Source/ThirdPersonCpp/SoccerMeetingUC767.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace SoccerMeetingUC767;
int main()
{
    int changed=0,kept=0;
    for(int id=0;id<6;++id)
    {
        int recovered=0;
        const auto& p=SoccerInverseUC763::Profiles[id];
        const float angle=p.Angle*.01745329252f;
        for(float dt:{.012f,.016f,.020f,.024f,.033f})
        for(float speed:{600.f,800.f,960.f})
        for(float ball:{0.f,-450.f,-800.f,-1000.f,-1200.f})
        for(int k=1;k<20;++k)
        {
            const float run=(1.f+.05f*k)*dt,contact=run+dt+p.ContactMs*.001f;
            const float hit=speed*run+p.BallX;
            FInput i={{0,0},{hit+4000*std::cos(angle),p.BallY+4000*std::sin(angle)},
                0,speed,1,dt,53,1.f,id,speed,2764.8f};
            auto sample=[&](float t,FPoint& b){b={hit+ball*(t-contact),p.BallY};return true;};
            FPlan plan{};
            assert(Find(i,sample,plan,true)==EResult::Ready);
            float d=Shorten744(i,plan,sample);
            const float full=speed*dt;
            auto future=[&](float t,FPoint& b){return sample(t+dt,b);};
            FInput j=i;
            j.Body.X=full;
            j.Horizon-=dt;
            j.Yaw=plan.Heading;
            FPlan before{},after{};
            const auto prior=Find(j,future,before,true);
            if (!d) {++kept;continue;}
            assert(ball<0 && prior==EResult::Turn && d>=.5f*full && d<full);
            j.Body.X=d;
            j.Speed=d/dt;
            assert(Find(j,future,after,true)==EResult::Ready);
            assert(after.Run==dt && after.Pose.Center.X>d && after.Pose.Travel<=d+.06f);
            auto last=[&](float t,FPoint& b){return sample(t+2*dt,b);};
            j.Body=after.Pose.Center;
            j.Yaw=after.Heading;
            j.Speed=after.Pose.Travel/dt;
            FPlan end{};
            assert(Find(j,last,end,true)==EResult::Ready && end.Run==0);
            auto missing=[&](float t,FPoint& b){return t>0 && sample(t,b);};
            assert(Shorten744(i,plan,missing)==0);
            auto blocked=[&](float t,FPoint& b){if(t==0){b=i.Body;return true;}return sample(t,b);};
            assert(Shorten744(i,plan,blocked)==0);
            ++changed;++recovered;
        }
        printf("profile %d recovered %d\n",id+1,recovered);
        assert(recovered>0);
    }
    printf("UC76744 changed=%d retained=%d\n",changed,kept);
}
