#include "../../Source/ThirdPersonCpp/SoccerShotUC7614.h"
#include <cassert>
#include <cstdio>
#include <limits>

int main()
{
    using namespace SoccerShotUC7614;
    for(int mode=0;mode<4;++mode)
        for(int flags=0;flags<256;++flags)
        {
            const bool replaced=Replace(mode,flags&1,flags&2,flags&4,flags&8,flags&16,flags&32,flags&64,flags&128);
            assert(replaced==(mode==3 && flags==15));
        }
    for(int v=0;v<=5000;++v)
        for(int flags=0;flags<4;++flags)
        {
            const bool moving=(flags&1)!=0, side=(flags&2)!=0;
            const auto expected=(!side && v>=3000)?EFamily::Strike:
                (moving?EFamily::Running:EFamily::Stand);
            assert(Family(float(v),4000.f,moving,side)==expected);
        }
    assert(Family(1499.f,2000.f,true,false)==EFamily::Running);
    assert(Family(1500.f,2000.f,true,false)==EFamily::Strike);
    assert(Family(std::numeric_limits<float>::quiet_NaN(),4000.f,false,false)==EFamily::Stand);
    std::puts("UC7614 PASS 1024 recharge cases, 20007 visual cases");
}
