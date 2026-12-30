#include "../../Source/ThirdPersonCpp/SoccerWindowUC7668.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace SoccerWindowUC7668;
int main()
{
    for (int I=0;I<6;++I)
    {
        const auto& P=SoccerInverseUC763::Profiles[I];
        const float Frame=P.ContactMs*.001f/4.f;
        const auto Incoming=[&](float T,FPoint& B){
            B={P.BallX+700.f*(Frame+.001f*P.ContactMs-T),P.BallY,11.f};
            return true;
        };
        const auto W=Evaluate(I,Frame,1.f,true,Incoming);
        assert(W.Complete && W.Cursor>=P.BeginMs && W.Cursor<=P.EndMs);
        assert(W.Time>Frame && W.Time<=.14f && Anticipate(W,.9f,700.f));
        assert(!Anticipate(W,-.9f,700.f) && !Anticipate(W,1.f,480.f));
        assert(!Reposition(W,700.f,700.f,20.f,true));
        auto Far=[](float T,FPoint& B){ B={85.f+T*500.f,0.f,11.f};return true; };
        const auto Out=Evaluate(I,.017f,1.f,false,Far);
        assert(Out.Complete && Out.Count==3 && !Anticipate(Out,1.f,750.f));
        assert(Reposition(Out,500.f,500.f,120.f,false));
        assert(!Reposition(Out,500.f,-500.f,120.f,false));
        assert(!Reposition(Out,0.f,0.f,0.f,true));
        assert(!Evaluate(I,.02f,1.f,false,[](float,FPoint&){return false;}).Complete);
        assert(!Evaluate(I,.02f,1.f,false,[](float,FPoint& B){
            B.X=std::numeric_limits<float>::quiet_NaN();return true;}).Complete);
        assert(!Evaluate(I,.02f,0.f,true,Incoming).Complete);
        assert(!Evaluate(I,.06f,1.f,true,Incoming).Complete);
        assert(!Evaluate(6,.02f,1.f,true,Incoming).Complete);
    }
    std::puts("UC7668 OK");
}
