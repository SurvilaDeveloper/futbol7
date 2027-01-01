#include "../../Source/ThirdPersonCpp/SoccerBackstepUC76761.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace SoccerBackstepUC76761;
int main()
{
    // Session 154156. Release positions projected on the measured exit direction.
    const float poses[][2]={{-28.28f,-31.72f},{-27.88f,-35.63f},{-29.39f,-37.7f},
        {-28.43f,-37.26f},{-45.43f,39.69f},{-30.66f,-35.86f},{-28.07f,37.68f},{-28.9f,-36.44f}};
    int tests=0,failed=0;
    float worst=0,minDistance=100;
    for(auto& P:poses) for(float mirror:{-1.f,1.f}) for(int fps:{25,30,45,60,90,120,144,0})
    for(int seed=0;seed<(fps?1:100);++seed)
    {
        float front=P[0],side=mirror*P[1],travel=0,speed=0;
        const float sign=side<0?-1:1;
        float elapsed=0;
        unsigned int rng=seed+1;
        assert(CanStart(front,side,1,0,0));
        bool done=false;
        while(elapsed<.85f)
        {
            rng=rng*1664525u+1013904223u;
            const float dt=fps?1.f/fps:.009f+.024f*float(rng%1001)/1000.f;
            elapsed+=dt;
            const auto step=Plan(front,side,sign,dt,960);
            if (step.Done){done=true;break;}
            assert(step.Cap<=Speed && step.Cap>0 && step.Forward<=.001f);
            speed=std::fmin(speed+2764.8f*dt,step.Cap);
            float d=std::fmin(Reach-travel,speed*dt);
            travel+=d;
            front-=step.Forward*d;
            side-=step.Right*d;
            assert(side*sign>0);
            minDistance=std::fmin(minDistance,Length(front,side));
        }
        worst=std::fmax(worst,travel);
        if (!done) ++failed;
        ++tests;
    }
    std::printf("cases=%d failed=%d longest=%.3f closest=%.3f\n",tests,failed,worst,minDistance);
    assert(!failed);
    assert(!CanStart(-55,35,1,0,0) && !CanStart(-32,35,.3f,0,0));
    assert(!CanStart(-32,35,1,36,0) && !CanStart(-32,35,1,0,2));
    assert(!CanStart(-32,0,1,0,0) && !CanStart(25,45,1,0,0));
    assert(Plan(46,14,1,.016f,250).Done && Plan(0,30,1,0,250).Cap==0);
    assert(Rate(125,250)==.5f && Rate(250,250)==1.f);
}
