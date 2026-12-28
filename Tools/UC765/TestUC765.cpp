#include "../../Source/ThirdPersonCpp/SoccerTimingUC765.h"
#include <cassert>
#include <cstdio>
#include <limits>

int main()
{
    using namespace SoccerTimingUC765;
    const float Bad=std::numeric_limits<float>::quiet_NaN();
    assert(Factor(6,20,17)==1 && Factor(-1,20,17)==1 && Factor(1,Bad,17)==1);
    assert(Factor(4,43,Bad)==1 && Factor(4,43,60)==1 && Factor(2,54,20)==1);
    assert(Defer(1,40,12,4,.040f,.012f));
    assert(!Defer(1,40,12,-1,.040f,.012f) && !Defer(1,40,12,11,.040f,.012f));
    assert(!Defer(1,40,12,2,.115f,.012f) && !Defer(1,40,20,5,.04f,.02f));
    assert(!Defer(1,43,10,1,.043f,.010f) && !Defer(1,40,12,2,.12f,0.f));
    int Count=0;
    for (int I=0;I<6;++I)
    {
        const auto& P=SoccerInverseUC763::Profiles[I];
        for(int C=0;C<=240;++C) for(int D=4;D<=100;++D)
        {
            const float Cursor=C*.5f,Advance=D*.5f;
            const float Scale=Factor(I,Cursor,Advance);
            assert(Scale>=.8f && Scale<=1.2f);
            const float A=Cursor+Advance,B=Cursor+Advance*Scale;
            assert(std::fabs(B-P.ContactMs)<=std::fabs(A-P.ContactMs)+.0001f);
            if(A>=P.BeginMs && A<=P.EndMs) assert(B>=P.BeginMs && B<=P.EndMs);
            ++Count;
        }
    }
    std::printf("%d timing combinations passed\n",Count);
    // Replay the observed montage cursors up to the recorded launch frame.
    // This models timing only, with no claim about contact acceptance by UE.
    const float Cases[][6]={{1,0,23.077f,38.675f,54.592f,-1},{5,0,24.14f,44.92f,63.49f,-1},
        {4,0,18.63f,40.77f,62.35f,-1},{5,0,21.18f,44.46f,66.92f,-1},
        {4,0,24.33f,40.34f,58.25f,-1},{5,0,26.18f,43.83f,66.92f,-1},
        {4,0,22.33f,43.79f,66.56f,-1},{2,0,25.75f,46.53f,-1,-1}};
    for(const auto& R:Cases)
    {
        const int I=int(R[0]);
        float After=0.f,Before=0.f,S=1.f;
        for(int J=2;J<6 && R[J]>=0.f;++J)
        {
            const float Dt=R[J]-R[J-1];
            const float F=S==1.f?Factor(I,After,Dt):1.f;
            After+=F*Dt;
            S*=F;
            Before=R[J];
        }
        const auto& P=SoccerInverseUC763::Profiles[I];
        std::printf("profile %d before %.3f factor %.4f estimate %.3f target %d\n",I+1,Before,S,After,P.ContactMs);
        assert(After>=P.BeginMs && After<=P.EndMs);
        assert(std::fabs(After-P.ContactMs)<std::fabs(Before-P.ContactMs));
    }
}
