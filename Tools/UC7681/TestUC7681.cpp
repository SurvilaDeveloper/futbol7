#include "../../Source/ThirdPersonCpp/SoccerBackstepUC768.h"
#include <cassert>
#include <cstdio>
#include <limits>
#include <initializer_list>
using namespace SoccerBackstepUC768;
int main()
{
    assert(Reverse(-120,60,false) && !Reverse(120,60,false));
    assert(!Reverse(-30,95,false) && Reverse(-30,95,true));
    assert(!Reverse(-251,0,true) && !Reverse(0,0,true));
    assert(Available(.1f,0,250,1000)>4.99f && Available(.1f,0,250,1000)<5.01f);
    assert(Available(.1f,-100,250,1000)<0);
    FInput i{10,20,0,0,1,.016f,960,2764.8f,100,.70f,1,false};
    auto fixed=[&](float,float& x,float& y){x=i.Front;y=i.Side;return true;};
    FResult q{};
    assert(Solve(i,fixed,q) && q.Step.Forward<0 && q.Step.Cap<=250 && q.Time>.15f);
    i.Seconds=.08f;
    assert(!Solve(i,fixed,q));
    i.Seconds=.7f;i.Remaining=3;
    assert(!Solve(i,fixed,q));
    i.Remaining=100;i.Dot=-.5f;
    assert(!Solve(i,fixed,q));
    i.Dot=1;
    assert(!Solve(i,[](float,float&,float&){return false;},q));
    i.Front=std::numeric_limits<float>::quiet_NaN();assert(!Solve(i,fixed,q));
    i.Front=60;assert(!Solve(i,fixed,q));
    i.Front=46;i.Side=14;i.Active=true;assert(Solve(i,fixed,q) && q.Step.Done);
    i.Active=false;
    int count=0;
    for(int fps:{24,30,45,60,90,120,144}) for(float side:{-22.f,22.f})
    for(float speed:{-60.f,-25.f,0.f,25.f,60.f})
    {
        i={12,side,0,0,1,1.f/fps,960,2764.8f,100,.73f,1,false};
        auto rolling=[&](float t,float& x,float& y){x=i.Front+speed*(t+.06f);y=i.Side;return true;};
        if(speed==-60) {assert(!Solve(i,rolling,q));continue;}
        assert(Solve(i,rolling,q) && !q.Step.Done);
        assert(q.Step.Forward<0 && q.Sign*side>0 && q.Step.Cap<=Speed && q.Time<=.65f);
        ++count;
    }
    printf("UC7681: %d moving/still plans plus boundary checks passed\n",count);
    int arrived=0, fallback=0;
    for(int fps:{24,30,45,60,90,120,144}) for(float side:{-22.f,22.f})
    for(float speed:{-25.f,0.f,25.f})
    {
        i={12,side,0,0,1,1.f/fps,960,2764.8f,100,.73f,1,false};
        auto path=[&](float t,float& x,float& y){x=i.Front+speed*(t+.06f);y=i.Side;return true;};
        bool success=false;
        while(i.Seconds>0)
        {
            if (!Solve(i,path,q)) break;
            if(q.Step.Done){success=true;break;}
            assert(q.Step.Cap<=Speed && q.Step.Cap*i.Dt<=i.Remaining+.001f);
            const float v=std::fmin(q.Step.Cap,Length(i.VelX,i.VelY)+i.Accel*i.Dt);
            i.Active=true;i.Sign=q.Sign;
            i.VelX=v*q.Step.Forward;i.VelY=v*q.Step.Right;
            i.Front+=(speed-i.VelX)*i.Dt;i.Side-=i.VelY*i.Dt;
            i.Seconds-=i.Dt;i.Remaining-=v*i.Dt;
        }
        if(success) ++arrived; else ++fallback;
    }
    assert(arrived==42 && fallback==0);
    printf("Replanned: %d arrived, %d fallback\n",arrived,fallback);
    // A first touch can be feasible slightly farther away, but too late at close range.
    i={140,14,0,0,1,.016f,960,2764.8f,100,.73f,1,false};
    auto fast=[&](float t,float& x,float& y){x=i.Front-600.f*(t+.06f);y=i.Side;return true;};
    assert(Solve(i,fast,q) && q.Step.Forward<0);
    i.Front=48;
    assert(!Solve(i,fast,q));
    // The side is locked until arrival. A new forecast cannot swap legs mid-step.
    i={-25,0,0,0,1,.016f,960,2764.8f,100,.73f,-1,true};
    assert(Solve(i,fixed,q) && q.Sign==-1 && q.Step.Right>0);
    i={-13.08f,-2.56f,0,0,.44f,.016f,960,2764.8f,100,.73f,1,false};
    auto carry=[&](float t,float& x,float& y){x=i.Front+21.64f*(t+.06f);y=i.Side+44.18f*(t+.06f);return true;};
    assert(Solve(i,carry,q) && q.Sign==1 && q.Step.Forward<0);
}
