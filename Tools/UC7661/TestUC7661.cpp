#include "../../Source/ThirdPersonCpp/SoccerSyncUC7661.h"
#include "../../Source/ThirdPersonCpp/SoccerInterceptUC766.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

int main()
{
    using namespace SoccerSyncUC7661;
    using namespace SoccerInterceptUC766;
    // Export 072011, charge 19: zero cursor on launch, then 42.152 ms.
    const float Lead19=Lead(.041452f),Dt19=.042152f;
    assert(Lead(0)==0 && Lead(.0501f)==0);
    assert(std::fabs(PathAge(Dt19,Lead19,Dt19)-Lead19)<1e-6f);
    assert(std::fabs(PathAge(Dt19,Lead19,0)-.083604f)<1e-6f);
    const float Cursor19=42.152f*Step(3,0,42.152f,Dt19,Dt19,true);
    assert(std::fabs(Cursor19-50.5824f)<.001f);
    assert(Step(3,Cursor19,41.72f,.04172f,.08387f,true)==1.f);
    assert(Step(3,0,92.756f,.092756f,.092756f,true)<1.f);
    assert(Step(3,0,92.756f,.092756f,.092756f,false)==1.f);
    assert(Step(3,0,42.152f,Dt19,.121f,true)==1.f);
    int Changes=0,Plans=0;
    for(int I=0;I<6;++I)
    {
        const auto& P=SoccerInverseUC763::Profiles[I];
        for(int C=0;C<100;++C) for(int D=2;D<=100;++D)
        {
            const float K=Step(I,C,D,D*.001f,(D+C)*.001f,I<4);
            if(K==1.f)continue;
            assert(C<P.BeginMs && C+K*D>=P.BeginMs && C+K*D<=P.EndMs);
            assert(K>=(D>50?.5f:.8f) && K<=1.2f);
            ++Changes;
        }
        for(int V=-300;V<=300;V+=50)for(float Dt:{.012f,.025f,.041452f,.05f})
        {
            FSolution G{};
            assert(SoccerInverseUC763::Solve(I,{0,0},{3000,0},{0,0},-P.Angle,G));
            FInput In={I,{G.Center.X-420,G.Center.Y},{3000,0},{960,0},-P.Angle,540,960,2048,1,20};
            const auto Ball=[&](float T,FPoint& B){B={V*T,0};return true;};
            FPlan Out{};
            assert(Find(In,Ball,Out,Dt)==EResult::Ready);
            const float Exact=(420+V*(Out.Swing+Dt))/(960-V);
            assert(std::fabs(Exact-Out.Run)<.00011f);
            assert(std::fabs(Out.Hit.X-V*(Exact+Out.Swing+Dt))<.04f);
            assert(std::fabs(Out.Launch.X-V*Out.Run)<.001f);
            assert(Find(In,Ball,Out,.051f)==EResult::Invalid);
            ++Plans;
        }
    }
    // A receding ball can be too close at launch even if the final pose is clear.
    const float Angle=13.49f*.01745329252f;
    FInput In={0,{-500,0},{3000*std::cos(Angle),3000*std::sin(Angle)},{960,0},0,540,960,2048,1,53};
    FPlan Out{};
    const auto Away=[](float T,FPoint& B){B={100*T,0};return true;};
    assert(Find(In,Away,Out)==EResult::Ready);
    assert(Find(In,Away,Out,.016f)==EResult::Blocked);
    std::printf("charge 19 %.3f ms, %d bounded changes, %d arrivals, clearance OK\n",Cursor19,Changes,Plans);
}
