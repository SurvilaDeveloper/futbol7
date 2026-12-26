#include "../../Source/ThirdPersonCpp/SoccerContactUC761.h"
#include <cassert>
#include <limits>
#include <cstdio>

int main()
{
    using namespace SoccerContactUC761;
    const float Invalid=std::numeric_limits<float>::quiet_NaN();
    assert(Reserve(72.575f,0,.01716f,110.311f,27.056f)>0.f);
    assert(Reserve(8.683f,0,.015638f,78.18f,13.497f)>0.f);
    assert(Reserve(31.374f,0,.015564f,106.636f,47.859f)>0.f);
    assert(Reserve(31.374f,0,.015564f,22,47)<0);
    assert(Reserve(72,0,.017f,110,9)<0);
    assert(Reserve(100,0,.030f,80,13)<0);
    assert(Reserve(101,0,.01f,80,13)<0);
    assert(Reserve(20,11,.01f,80,13)<0);
    assert(Reserve(20,0,.04f,80,13)<0);
    assert(Reserve(20,0,.01f,Invalid,13)<0);
    assert(Useful(110.311f,14.687f));
    assert(Useful(106.636f,42.805f));
    assert(!Useful(106.636f,46));
    assert(!Useful(50,21));
    assert(!Useful(100,-999));
    assert(!Useful(100,Invalid));
    assert(PhaseError(-1,0,2)==-999);
    assert(std::fabs(PhaseError(.82f,.32f,3))<.00001f);
    assert(std::fabs(PhaseError(.99f,.01f,4)-.02f)<.00001f);
    for(int I=1;I<=100;++I)
        for(int J=1;J<=35;++J)
        {
            const float Step=J*.001f;
            const float M=Reserve(float(I),0,Step,70,35);
            if (I*Step>2.5f) assert(M<0);
            else assert(M>=.5f && M<=1.00001f);
        }
    std::puts("UC761 PASS");
}
