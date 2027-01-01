#include "../../Source/ThirdPersonCpp/SoccerCushionUC7674.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace SoccerCushionUC7674;
int main()
{
    assert(Incoming(480,45,30,11,1,0));
    assert(Incoming(2200,92,20,40,.2f,-450));
    assert(!Incoming(479,45,30,11,1,0));
    assert(!Incoming(2201,45,30,11,1,0));
    assert(!Incoming(480,70,30,11,1,0));
    assert(!Incoming(900,45,-1,11,1,0));
    assert(!Incoming(900,45,30,11,-1,0));
    assert(!Incoming(900,45,30,41,1,0));
    assert(!Incoming(900,45,30,11,1,-451));
    assert(Contact(-11,11) && Contact(10,11));
    assert(!Contact(10.01f,11) && !Contact(-999,11) && !Contact(1,9));
    assert(!Contact(std::numeric_limits<float>::quiet_NaN(),11));
    FChoice pick;
    pick.Consider(0,72,1,.19f,120);
    pick.Consider(1,101,1,1,120);
    pick.Consider(2,54,1,1,120);
    pick.Consider(3,70,.24f,1,120);
    pick.Consider(4,70,1,1,161);
    assert(pick.Index==-1);
    for(int i=6;i>=0;--i) pick.Consider(i,72,1,.3f,110);
    assert(pick.Index==0);
    pick.Consider(2,74,.9f,.6f,99);
    assert(pick.Index==2 && pick.Speed==99);
    for(int r=10;r<=92;++r)
        for(int x=0;x<=100;++x)
        {
            const float v=SpeedFor(float(r),x*.01f);
            assert(v>=65 && v<=160);
            if(x>0) assert(v<=SpeedFor(float(r),(x-1)*.01f)+.001f);
        }
    puts("UC7674 OK");
}
