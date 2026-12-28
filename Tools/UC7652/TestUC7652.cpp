#include "../../Source/ThirdPersonCpp/SoccerTimingUC765.h"
#include "../../Source/ThirdPersonCpp/SoccerRunningContactUC7613.h"
#include <cassert>
#include <cstdio>
int main()
{
    using namespace SoccerTimingUC765;
    using namespace SoccerRunningContactUC7613;
    // 2A0AD31A, charge 35. Same-frame timer may visit the zero cursor twice.
    assert(Evaluate(0,true,3.538f,false)==EDecision::Contact);
    for(int I=0;I<4;++I)
    {
        assert(StaleStart(I,0,0));
        assert(Evaluate(0,!StaleStart(I,0,0),3.538f,false)==EDecision::Wait);
        assert(Evaluate(.12f,!StaleStart(I,0,.12f),3.538f,false)==EDecision::Miss);
        assert(Evaluate(0,!StaleStart(I,0,0),3.538f,true)==EDecision::Miss);
        assert(!StaleStart(I,22.01f,.02201f));
        assert(Evaluate(.02201f,true,13.f,false)==EDecision::Wait);
        assert(Evaluate(.038f,true,2.f,false)==EDecision::Contact);
    }
    assert(!StaleStart(-1,0,0) && !StaleStart(4,0,0) && !StaleStart(5,0,0));
    // 2A0AD31A, charge 36. A long frame during the straight run.
    assert(CruiseHitch(.069409f,316.46f,960));
    assert(!CruiseHitch(.069409f,90,960) && !CruiseHitch(.069409f,260,960));
    assert(!CruiseHitch(.0801f,400,960) && !CruiseHitch(.05f,400,960));
    std::puts("UC7652 contact and long-frame checks passed");
}
