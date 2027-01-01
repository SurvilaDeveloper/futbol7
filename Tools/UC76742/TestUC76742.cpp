#include "../../Source/ThirdPersonCpp/SoccerSharedReceptionUC76742.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace SoccerSharedReceptionUC76742;
int main()
{
    // Session 1, charge 12. The old route started a swing after these frames.
    assert(Decide(false,false,false,false,1114.80f,.99f,172.41f,70)==EAction::Pursue);
    assert(Decide(true,false,false,true,711.30f,.99f,148.86f,70)==EAction::Pursue);
    assert(Decide(true,false,false,true,706.08f,.99f,127.71f,70)==EAction::Pursue);
    assert(Decide(true,false,true,true,680,.9f,70,70)==EAction::Receive);
    assert(Decide(true,false,false,true,680,.9f,69,70)==EAction::Pursue);
    assert(Decide(true,false,true,true,680,.9f,71,70)==EAction::Pursue);
    assert(Decide(false,false,true,true,680,.9f,65,70)==EAction::Shot);
    assert(Decide(false,false,true,false,680,.9f,65,70)==EAction::Receive);
    assert(Decide(true,true,true,false,680,.9f,65,70)==EAction::Lost);
    assert(Decide(true,false,false,false,680,-.1f,90,70)==EAction::Lost);
    assert(Decide(false,false,false,false,680,-.1f,90,70)==EAction::Shot);
    assert(Decide(false,false,true,false,0,0,40,70)==EAction::Shot);
    assert(Decide(true,false,false,false,std::numeric_limits<float>::quiet_NaN(),1,90,70)==EAction::Lost);
    for(int dist=0;dist<=500;++dist) for(int within=0;within<=1;++within)
    {
        assert(UseLiveBall(within,float(dist),70,92)==(!within && dist<=92));
        for(int speed=0;speed<=3000;speed+=10)
        {
            auto a=Decide(false,false,within,false,float(speed),.7f,float(dist),70);
            assert((a==EAction::Receive)==(speed>=480 && within && dist<=70));
        }
    }
    puts("UC76742 OK: first-time priority, lock, loss and 301602 reception cases");
}
