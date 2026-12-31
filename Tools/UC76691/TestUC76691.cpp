#include "../../Source/ThirdPersonCpp/SoccerAlignmentUC76691.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using SoccerAlignmentUC76691::NearPlane;
int main()
{
    // Four ALIGNMENT cancellations reconstructed from UC7669, montage IDs
    // 313, 619, 489 and 648. Check the geometry, not the actual launch.
    assert(NearPlane(2,46.144f,.046143f,-1.398f,58.354f,58.099f,-2.020f,-58.319f,76,55,12));
    assert(NearPlane(2,47.498f,.047501f,.198f,57.237f,56.806f,-1.940f,-57.203f,76,55,12));
    assert(!NearPlane(4,94.408f,.094414f,9.331f,89.106f,88.930f,59.706f,-66.144f,76,55,12));
    assert(!NearPlane(3,44.945f,.044937f,6.163f,37.097f,32.336f,-16.067f,33.437f,76,55,12));
    int count=0;
    for(int p=-1;p<=6;++p)for(int ms=0;ms<=125;++ms)
    for(float gap:{-999.f,-1.f,2.f,2.01f,NAN})for(float f:{-3.01f,-3.f,-1.f,0.f,1.f})
    for(float side:{-65.1f,-65.f,-55.f,55.f,60.f,65.1f})
    {
        const bool window=(p==2 && ms>=40 && ms<=52)||(p==3 && ms>=43 && ms<=57);
        const bool expected=window && gap>=-11 && gap<=2 && f>=-3 && f<0 &&
            std::fabs(side)>55 && std::fabs(side)<=65;
        assert(NearPlane(p,float(ms),ms*.001f,gap,std::hypot(f,side),40,f,side,76,55,12)==expected);
        ++count;
    }
    assert(!NearPlane(3,51,.051f,1,60,-1,-1,60,76,55,12));
    assert(!NearPlane(3,51,.051f,1,60,50,-2,60,76,55,1));
    assert(!NearPlane(3,51,.051f,1,60,50,-1,60,59,55,12));
    assert(!NearPlane(3,51,.121f,1,60,50,-1,60,76,55,12));
    printf("UC76691: 4 recorded cases, %d combinations and safety guards OK\n",count);
}
