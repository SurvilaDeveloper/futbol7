#include "../../Source/ThirdPersonCpp/SoccerStartUC76682.h"
#include <cassert>
#include <cstdio>
using namespace SoccerStartUC76682;
int main()
{
    const auto Free=[](float,float){return true;};
    const auto Block=[](float,float){return false;};
    int Timed=0,Short=0;
    for(int I=0;I<6;++I)
    {
        const auto& P=SoccerInverseUC763::Profiles[I];
        const float Frame=P.ContactMs*.001f/4.f;
        const auto Now=[&](float T,FPoint& B){
            B={P.BallX+700.f*(5*Frame-T),P.BallY,11.f};return true;};
        FChoice A;
        Search(I,Frame,1,850,1,0,3,11,-15,82,Now,Free,A);
        assert(A.Profile==I && A.Frames==0 && A.Gap<=7);
        FChoice X;
        Search(I,Frame,1,850,1,0,3,11,-15,82,Now,Block,X);
        assert(X.Profile==-1);
        for(int Add=1;Add<=110;++Add)
        {
            const auto Later=[&](float T,FPoint& B){Now(T,B);B.X+=Add;return true;};
            FChoice B;
            Search(I,Frame,1,850,1,0,3,11,-15,82,Later,Free,B);
            if(B.Profile<0 || !B.Frames)continue;
            ++Timed;
            if(B.Speed<850)++Short;
            assert(B.Speed<=850 && B.Speed>0 && B.Frames<=3 && B.Gap<=7 && B.Cursor>=P.BeginMs && B.Cursor<=P.EndMs);
            FChoice D;
            Search(I,Frame,1,850,1,0,0,11,-15,82,Later,Free,D);
            assert(D.Profile==-1);
            Search(I,Frame,1,850,0,1,3,11,-15,82,Later,Free,D);
            assert(D.Profile==-1);
            // Re-evaluate after the planned approach, with no reliance on cached eligibility.
            const auto Arrived=[&](float T,FPoint& Pt){Later(T+B.Frames*Frame,Pt);Pt.X-=B.Travel;return true;};
            Search(I,Frame,1,B.Speed,1,0,0,11,-15,82,Arrived,Free,D);
            assert(D.Profile==I && !D.Frames);
        }
        const auto High=[&](float T,FPoint& B){Now(T,B);B.Z=27;return true;};
        Search(I,Frame,1,850,1,0,3,11,-15,82,High,Free,X);
        Search(I,Frame,1,850,1,0,3,11,-15,82,[](float,FPoint&){return false;},Free,X);
        assert(X.Profile==-1);
    }
    assert(Timed>0 && Short>0);
    // Missed unplanned fast attempts, captures 817C346D and 55F77776.
    assert(Late(711.15f,.905f,10.16f,25.59f));
    assert(Late(799.17f,.970f,8.55f,23.76f));
    assert(Late(769.35f,.993f,10.06f,22.79f));
    assert(Late(917.33f,.999f,10.14f,24.56f));
    assert(!Late(570,.586f,20.04f,17.68f));
    assert(!Late(664,.646f,27.04f,6.68f));
    assert(!Late(720,-1,0,23));
    assert(!Late(450,1,0,23));
    std::printf("6 profiles, %d future starts including %d shorter steps\n",Timed,Short);
}
