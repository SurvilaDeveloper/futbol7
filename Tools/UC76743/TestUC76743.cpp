#include "../../Source/ThirdPersonCpp/SoccerMeetingUC767.h"
#include <cassert>
#include <cstdio>
#include <limits>
#include <initializer_list>
using namespace SoccerMeetingUC767;

int main()
{
    const FMotion743 sample{83.74f,960.f,2764.8f};
    const float eta=sample.Time(131.47f);
    printf("131.47 cm: constant %.4f s, accelerated %.4f s (assumed a=2764.8)\n",131.47f/83.74f,eta);
    assert(eta>.27f && eta<.30f);
    assert(std::fabs(sample.Distance(eta)-131.47f)<.001f);
    const FMotion743 rest{0,960,2000};
    assert(rest.Step(.02f,100)==20.f && rest.EndSpeed(.02f)==40.f);
    assert(std::fabs(rest.Distance(.6f)-345.6f)<.001f);
    assert(std::fabs(rest.Step(.04f,1)-25.f)<.001f);
    assert(std::fabs(rest.NextSpeed(.04f,1)-25.f)<.001f);
    assert(rest.Step(0,1)==0 && rest.Step(.01f,0)==0);
    assert((!FMotion743{0,0,1}.Valid() && !FMotion743{300,200,2000}.Valid()));
    int roots=0,steps=0,blocked=0;
    for(int id=0;id<6;++id) for(float start:{0.f,1.f,83.74f,160.88f,226.12f,424.44f,600.f})
    for(float top:{600.f,960.f}) for(float a:{1200.f,2764.8f}) for(float dt:{.01f,.016f,.033f})
    {
        const auto& p=SoccerInverseUC763::Profiles[id];
        const float angle=p.Angle*.01745329252f;
        const FMotion743 motion{start,top,a};
        for(float run:{.28f,.62f,1.f}) for(float ballSpeed:{-500.f,0.f,120.f})
        {
            const float distance=motion.Distance(run);
            assert(std::fabs(motion.Time(distance)-run)<.00001f);
            const float hit=distance+p.BallX;
            const float contact=run+dt+p.ContactMs*.001f;
            FInput i={{0,0},{hit+2000*std::cos(angle),p.BallY+2000*std::sin(angle)},
                0,start,1,dt,53,1.65f,id,top,a};
            auto path=[&](float t,FPoint& b){b={hit+ballSpeed*(t-contact),p.BallY};return true;};
            FPlan q;
            // For a receding ball, the swing starts closer to the body
            // than the contact point. The path check must reject overlaps.
            const auto result=Find(i,path,q);
            if (ballSpeed>0 && Length(p.BallX-ballSpeed*(contact-run),p.BallY)<53.f)
            {
                assert(result==EResult::Blocked);
                ++blocked;
                continue;
            }
            assert(result==EResult::Ready);
            assert(std::fabs(q.Run-run)<.0001f && std::fabs(q.Pose.Center.X-distance)<.02f);
            ++roots;
        }
        for(float distance:{64.50f,71.88f,73.02f,81.58f,101.25f,106.12f,131.47f,727.44f})
        {
            const float hit=distance+p.BallX;
            FInput i={{0,0},{hit+2000*std::cos(angle),p.BallY+2000*std::sin(angle)},
                0,start,1,dt,53,2.f,id,top,a};
            auto path=[&](float,FPoint& b){b={hit,p.BallY};return true;};
            float elapsed=0;
            for(int n=0;n<180;++n)
            {
                FPlan q;
                assert(Find(i,path,q,true)==EResult::Ready);
                if (q.Run==0) break;
                const float actual=n%2?.01429f:.02735f;
                const FMotion743 tick{i.Speed,top,a};
                const float mean=tick.Step(actual,q.Pose.Travel);
                assert(mean<=top && mean>0);
                i.Body.X+=mean*actual;
                elapsed+=actual;
                assert(i.Body.X<=distance+.001f);
                i.Speed=tick.NextSpeed(actual,q.Pose.Travel);
                i.Frame=actual;
                ++steps;
            }
            assert(std::fabs(i.Body.X-distance)<=3.01f);
            assert(elapsed<=motion.Time(distance)+.028f);
        }
    }
    FInput bad={{0,0},{3000,0},0,200,1,.016f,53,1.5f,1,960,0};
    FPlan q;
    auto path=[](float,FPoint& b){b={200,0};return true;};
    assert(Find(bad,path,q)==EResult::Invalid);
    bad.Accel743=std::numeric_limits<float>::quiet_NaN();
    assert(Find(bad,path,q)==EResult::Invalid);
    bad.Accel743=1800;
    assert(Find(bad,[](float,FPoint&){return false;},q)==EResult::Path);
    assert(Find(bad,[](float t,FPoint& b){b={200+t*1200,0};return true;},q)==EResult::NoRoot);
    printf("UC76743 OK: %d expected meetings, %d variable-duration steps, %d blocked, 6 profiles\n",roots,steps,blocked);
}
