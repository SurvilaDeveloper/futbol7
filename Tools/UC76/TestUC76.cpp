#include "../../Source/ThirdPersonCpp/SoccerStrideSequenceUC76.h"
#include <cassert>
#include <cstdio>
int main()
{
    using namespace SoccerStrideSequenceUC76;
    int Runs=0;
    const int Rates[]={15,24,30,60,90,120,144,240};
    for (int J=0;J<1090;++J)
    {
        const FPlan* P=SoccerStrideTableUC754::Data()+J;
        const int Foot=P->ExpectedKicker(0);
        FSequence S;
        assert(!S.Begin(P,1,1,0,-1,0));
        assert(!S.Begin(P,1,1,0,1-Foot,0));
        assert(!S.Begin(P,1,1,0,Foot,31));
        if (P->Count<2 || P->ActualMilliCm==P->Count*217000)
        {
            assert(!S.Begin(P,1,1,0,Foot,0));
            continue;
        }
        for (int Hz:Rates)
        {
            const unsigned Id=unsigned(Hz);
            assert(S.Begin(P,Id,1,1,1-Foot,0));
            assert(!S.Begin(P,Id+1,1,1,1-Foot,0));
            const float Dt=1.f/Hz;
            double Gain=0;
            int Frames=0;
            while (S.Running())
            {
                const float M=S.Advance(Dt);
                assert(M>=1.f && M<=2.f);
                Gain+=(M-1.)*Dt;
                ++Frames;
                assert(Frames<250);
            }
            assert(std::fabs(S.Elapsed-P->DurationMs()*.001)<.00001);
            assert(std::fabs((Gain+S.Elapsed)*960.-217.*P->Count)<.01);
            assert(S.Advance(Dt)==1.f);
            assert(!S.Begin(P,Id,2,1,1-Foot,0));
            ++Runs;
        }
        assert(S.Begin(P,999,1,0,Foot,0));
        assert(S.Advance(.09f)==1.f && !S.Running());
    }
    std::printf("UC76 PASS %d sequences\n",Runs);
}
