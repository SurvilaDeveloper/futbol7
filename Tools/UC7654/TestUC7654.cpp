#include "../../Source/ThirdPersonCpp/SoccerTimingUC765.h"
#include <cassert>
#include <cstdio>
int main(){
    using namespace SoccerTimingUC765;
    // FC2D1E98: two running passes that skipped their window.
    const float A=PassStep7654(3,0,92.756f,.092756f,.092758f);
    const float B=PassStep7654(2,35.12f,18.75f,.01875f,.053864f);
    assert(std::fabs(A*92.756f-51.f)<.001f && B==.8f);
    assert(PassStep7654(3,0,92.756f,.092756f,.121f)==1);
    assert(PassStep7654(4,0,92.756f,.092756f,.093f)==1);
    assert(PassStep7654(3,0,101,.101f,.101f)==1);
    assert(PassStep7654(3,44,25,.025f,.069f)==1);
    int Count=0;
    for(int I=0;I<4;++I) for(int C=0;C<=60;++C) for(int D=2;D<=100;++D){
        const auto& P=SoccerInverseUC763::Profiles[I];
        const float F=PassStep7654(I,float(C),float(D),D*.001f,(C+D)*.001f);
        if(F<1){
            assert(C<P.BeginMs && C+D>P.EndMs && C+D<=120);
            assert(F>=(D<=50?.8f:.5f) && C+D*F>=P.BeginMs && C+D*F<=P.EndMs);
        }
        ++Count;
    }
    std::printf("%d cases, cursor estimates %.3f and %.3f ms\n",Count,A*92.756f,35.12f+B*18.75f);
}
