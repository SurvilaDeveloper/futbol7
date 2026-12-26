// Standalone C++14 test. Keep outside Unreal's Source directory.
#include "../../Source/ThirdPersonCpp/SoccerStrideTableUC754.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
using namespace SoccerStrideTableUC754;

int main()
{
    int rows = 0, queries = 0;
    double worst = 0;
    for (int n = 1; n <= 4; ++n)
    {
        const int lo = n * 108500, hi = n * 217000;
        const FPlan* first = Find(lo / 1000.f, n);
        const FPlan* last = Find(hi / 1000.f, n);
        assert(first == Data()+rows && last && last >= first);
        int target = lo;
        for (auto p = first; p <= last; ++p)
        {
            assert(p->Count == n && p->TargetMilliCm == target);
            assert(Find(target/1000.f,n) == p && Find(p->DistanceCm(), n) == p);
            assert(std::abs(p->ErrorCm()) <= .1085f);
            int sum = 0;
            float ms = 0;
            for (int j = 0; j < 4; ++j)
            {
                if (j >= n) assert(p->StepMs(j)==0 && p->CutTenths[j]==0);
                else
                {
                    assert(p->CutTenths[j]<=500 && (!j || p->CutTenths[j]>=p->CutTenths[j-1]));
                    sum += 217*(1000-p->CutTenths[j]);
                    ms += p->StepMs(j);
                }
            }
            assert(sum == p->ActualMilliCm && std::fabs(ms-p->DurationMs())<.001f);
            if (p != first)
            {
                assert(p->ActualMilliCm > p[-1].ActualMilliCm);
                double half = (p->ActualMilliCm-p[-1].ActualMilliCm)/2000.;
                if (half > worst) worst = half;
            }
            for (int leg=0; leg<2; ++leg)
            {
                const FPlan* out[4];
                int kicker = n%2 ? leg : 1-leg;
                Candidates(target/1000.f,out,leg,kicker);
                assert(out[n-1]==p);
                Candidates(target/1000.f,out,leg,1-kicker);
                assert(!out[n-1]);
            }
            target = (target/1000+1)*1000;
            ++rows;
        }
        assert(target == hi+1000);
        auto nearest=first;
        for (int i=lo-10; i<=hi+10; i+=10)
        {
            const float goal=i/1000.f;
            const FPlan* p=Find(goal,n);
            const double x=double(goal)*1000;
            while(nearest<last && std::abs(x-nearest->ActualMilliCm)>std::abs(x-nearest[1].ActualMilliCm)) ++nearest;
            assert(p==((i>=lo && i<=hi)?nearest:nullptr));
            ++queries;
        }
    }
    const FPlan* out[4];
    assert(Candidates(434,out)==3 && !out[0] && out[1] && out[2] && out[3]);
    assert(Candidates(400,out,0,1)==1 && out[1] && !out[2]);
    assert(Candidates(400,out,0,0)==1 && !out[1] && out[2]);
    assert(!Find(217,0) && !Find(217,5) && !Find(std::numeric_limits<float>::quiet_NaN(),2));
    assert(!Find(std::numeric_limits<float>::infinity(),3) && !Candidates(400,out,2,1));
    assert(rows==1090 && worst<=.543);
    std::printf("%d rows, %d queries, worst half interval %.4f cm, %zu bytes\n",rows,queries,worst,sizeof(FPlan)*rows);
}
