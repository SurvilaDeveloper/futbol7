#include "../../Source/ThirdPersonCpp/SoccerRunningContactUC7613.h"
#include <cassert>
#include <limits>
#include <cstdio>

int main()
{
    using namespace SoccerRunningContactUC7613;
    const float Invalid=std::numeric_limits<float>::quiet_NaN();
    assert(Evaluate(0.f,true,10.f,false)==EDecision::Contact);
    assert(Evaluate(.120f,true,10.1f,false)==EDecision::Miss);
    assert(Evaluate(.121f,true,1.f,false)==EDecision::Miss);
    assert(Evaluate(.015f,false,-999.f,false)==EDecision::Wait);
    assert(Evaluate(.015f,false,-999.f,true)==EDecision::Miss);
    assert(Evaluate(.015f,true,Invalid,false)==EDecision::Wait);
    assert(Evaluate(Invalid,true,1.f,false)==EDecision::Miss);
    for (int Ms=0; Ms<=150; ++Ms)
        for (int Cm=-11; Cm<=100; ++Cm)
        {
            const auto D=Evaluate(float(Ms)/1000.f,true,float(Cm),false);
            assert((D==EDecision::Contact)==(Ms<=120 && Cm<=10));
            assert((D==EDecision::Wait)==(Ms<120 && Cm>10));
        }
    std::puts("UC7613 PASS");
    float AgeMs, Gap;
    while (std::scanf("%f%f",&AgeMs,&Gap)==2)
    {
        const auto D=Evaluate(AgeMs/1000.f,true,Gap,false);
        std::puts(D==EDecision::Contact?"CONTACT":D==EDecision::Wait?"WAIT":"MISS");
    }
}
