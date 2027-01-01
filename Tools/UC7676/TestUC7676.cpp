#include "../../Source/ThirdPersonCpp/SoccerStandUC7676.h"
#include "../../Source/ThirdPersonCpp/SoccerRunningContactUC7613.h"
#include <cassert>
#include <limits>
#include <cstdio>
#include <initializer_list>
using namespace SoccerStandUC7676;
int main()
{
    // UC7675, session 154156. Longitudinal offset and measured kick gap.
    const float misses[][2]={{-7.489f,90.389f},{-11.632f,95.781f},{-10.013f,103.241f},
        {-11.812f,99.086f},{-11.503f,126.178f},{-3.597f,86.686f},{-6.572f,117.739f},{-5.253f,85.730f}};
    for(const auto& m:misses)
    {
        assert(!Contact(true,m[0],m[1],11));
        assert(!Contact(true,40,m[1],11));
        assert(!Contact(true,m[0],0,11));
        assert(NeedsRoom(m[0],0));
    }
    assert(Contact(true,43.790f,2.239f,11) && Contact(true,55.302f,5.112f,11));
    assert(!Contact(false,40,0,11) && !Contact(true,40,-999,11));
    assert(!Contact(true,40,std::numeric_limits<float>::quiet_NaN(),11));
    assert(!Contact(true,40,10.01f,11) && Contact(true,40,10,11));
    assert(!Contact(true,0,0,11) && Contact(true,40,-1,11));
    assert(!NeedsRoom(40,12) && NeedsRoom(40,-31));
    assert(SideGoal(-50)==-14 && SideGoal(20)==14 && SideGoal(-5)==-5);
    using namespace SoccerRunningContactUC7613;
    assert(Evaluate(.121f,true,5,false)==EDecision::Miss);
    assert(Evaluate(.120f,true,30,false)==EDecision::Miss);
    assert(Evaluate(.100f,true,5,false)==EDecision::Contact);
    assert(Evaluate(.050f,false,-999,false)==EDecision::Wait);
    puts("UC7676: 8 invalid poses blocked, 2 reference contacts retained. Boundary checks passed.");
}
