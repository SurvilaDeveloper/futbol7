#include "../../Source/ThirdPersonCpp/SoccerContactUC76131.h"
#include <cassert>
#include <cstdio>
int main()
{
    using namespace SoccerContactUC76131;
    for(int mask=0;mask<8;++mask)
        assert(CanRetry(mask&1,mask&2,mask&4)==(mask==2));
    assert(NeedsSetup(12,-10,45) && !NeedsSetup(12,65,10) && !NeedsSetup(300,0,60));
    assert(ExtendedReach(10,90,90,0,76,92,55,12));
    assert(!ExtendedReach(10.1f,80,80,0,76,92,55,12));
    assert(!ExtendedReach(5,91,91,0,76,92,55,12));
    assert(!ExtendedReach(5,85,85,0,76,82,55,12));
    assert(!ExtendedReach(5,85,50,68,76,92,55,12));
    assert(!ExtendedReach(5,85,-85,0,76,92,55,12));
    float gap,distance,front,side;
    while(std::scanf("%f%f%f%f",&gap,&distance,&front,&side)==4)
        std::puts(ExtendedReach(gap,distance,front,side,76,92,55,12)?"PASS":"BLOCK");
}
