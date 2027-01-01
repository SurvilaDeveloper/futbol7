#include "../../Source/ThirdPersonCpp/SoccerReceptionUC76741.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace SoccerReceptionUC76741;
int main()
{
    // Previous DIRECT frames. Original visual leg, measured segment gaps,
    // expected physical leg (-1 defers). Both stand clips available.
    struct Frame {int FrameId,Selected; float L,R; int Expected;};
    const Frame data[]={
        {5698,0,37.518f,38.415f,-1},{6104,1,18.066f,23.227f,-1},
        {10932,1,50.311f,77.331f,-1},{12736,1,22.066f,45.120f,-1},
        {13433,0,64.491f,38.604f,-1},{15969,0,42.436f,33.004f,-1},
        {28874,1,8.488f,101.335f,0},{30469,1,33.269f,23.442f,-1},
        {30586,0,49.260f,21.469f,-1}};
    for (auto f:data) assert(ContactLeg(f.Selected,true,f.L,f.R,11)==f.Expected);
    assert(ContactLeg(1,false,8,101,11)==-1);
    assert(ContactLeg(0,true,10,2,11)==0);
    assert(ContactLeg(0,true,10.01f,-1,11)==1);
    assert(ContactLeg(-1,true,3,4,11)==-1);
    assert(ContactLeg(0,true,0,1,22)==-1);
    assert(ContactLeg(0,true,std::numeric_limits<float>::quiet_NaN(),-999,11)==-1);
    assert(Approach(1100,210,.9f) && !Approach(1100,210,-.9f));
    assert(!Approach(470,190,1) && !Approach(2201,120,1));
    assert(Reachable(.1f,11,72,960,10,2048));
    assert(!Reachable(.1f,41,72,960,10,2048));
    assert(!Reachable(.1f,11,200,960,10,2048));
    assert(!Reachable(.1f,11,72,960,50,2048));
    assert(!Reachable(.4f,11,72,960,10,2048));
    for(int l=-11;l<=120;++l) for(int r=-11;r<=120;++r) for(int p=0;p<2;++p)
    {
        int leg=ContactLeg(p,true,float(l),float(r),11);
        assert((leg<0)==(l>10 && r>10));
        if(leg>=0) assert((leg?r:l)<=10);
    }
    puts("UC76741 OK: 9 DIRECT frames, 34848 pairs, reception bounds");
}
