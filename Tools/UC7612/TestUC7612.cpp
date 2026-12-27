#include "../../Source/ThirdPersonCpp/SoccerChargeUC7612.h"
#include <cassert>
#include <cstdio>
#include <limits>
int main()
{
    using namespace SoccerChargeUC7612;
    int Cases=0;
    for (int Mode=0;Mode<=3;++Mode)
        for (int Flags=0;Flags<128;++Flags)
        {
            const bool Held=Hold(Mode,Flags&1,Flags&2,Flags&4);
            assert(Held==(Mode==3 && (Flags&7)==3));
            assert(Control(Held,Flags&8,Flags&16,Flags&32,Flags&64)==(Mode==3 && Flags==67));
            ++Cases;
        }
    for (int I=0;I<300;++I) assert(Hold(3,true,true,false));
    assert(!Hold(3,false,true,false));
    assert(Low(11,.5f,false) && Low(13,3,true) && !Low(13,3,false));
    assert(!Low(16,1,true) && !Low(1,0,false));
    assert(InWindow(0,-1) && InWindow(.15f,.15f));
    assert(!InWindow(.16f,.16f) && !InWindow(.26f,-1));
    assert(!InWindow(.1f,std::numeric_limits<float>::quiet_NaN()));
    std::printf("UC7612 PASS %d states, hold/release, feet and timing\n",Cases);
}
