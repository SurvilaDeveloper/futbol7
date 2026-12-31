#include "../../Source/ThirdPersonCpp/SoccerMeetingUC767.h"
#include <cassert>
#include <cstdio>
using namespace SoccerMeetingUC767;
int main(){
    // Rounded XY distance and speed at TIME. Only test the numeric gate.
    const float cases[][2]={{83,158},{93,107},{266,663},{345,843},{306,723},{104,212},
        {329,827},{356,733},{229,703},{441,1407},{75,386},{80,351}};
    for(const auto& x:cases){
        assert(Resume7671(true,true,false,x[0],x[1],-1));
        assert(!Resume7671(false,true,false,x[0],x[1],-1));
        assert(!Resume7671(true,false,false,x[0],x[1],-1));
        assert(!Resume7671(true,true,true,x[0],x[1],-1));
        assert(!Resume7671(true,true,false,x[0],x[1],0));
    }
    assert(!Resume7671(true,true,false,54,300,-1));
    assert(!Resume7671(true,true,false,912,300,-1));
    assert(!Resume7671(true,true,false,150,50,-1));
    assert(!ChaseExpired7671(2.99f,1,-1));
    assert(ChaseExpired7671(3,1,-1));
    assert(ChaseExpired7671(1,2,-1));
    assert(!ChaseExpired7671(2.29f,1,2));
    assert(ChaseExpired7671(2.31f,1,2));
    // Approximate height relative to capsule base, vertical velocity at FLIGHT.
    const float bounce[][2]={{12.16f,99.55f},{12.32f,101.26f},{12.05f,117.91f},
        {12.06f,101.35f},{13.17f,95.83f},{11.66f,100.23f},{13.38f,96.47f},
        {11.48f,119.11f},{11.44f,112.14f},{13.01f,120.64f},{11.96f,112.55f},
        {10.51f,102.11f},{11.74f,104.33f},{12.21f,104.06f},{10.27f,104.81f}};
    for(const auto& x:bounce) assert(LowRise7671(x[0],11,x[1]));
    assert(!LowRise7671(27,11,100) && !LowRise7671(12,11,136));
    assert(CanRefit7671(12,120,500,0,380,0));
    assert(!CanRefit7671(12,120,60,0,-60,0));
    assert(!CanRefit7671(15,120,500,0,380,0));
    assert(LastStep7671(10,15,45) && !LastStep7671(10,30,45));
    assert(!LastStep7671(10,0,80));
    puts("UC7671 numeric gates OK");
}
