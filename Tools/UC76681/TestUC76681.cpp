#include "../../Source/ThirdPersonCpp/SoccerRecoveryUC76681.h"
#include "../../Source/ThirdPersonCpp/SoccerRunningContactUC7613.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace SoccerRecoveryUC76681;
int main()
{
    // POST_WORLD_ACTOR_TICK. Local Z uses 96 cm capsule half height.
    // Instance 29 has two close samples. Only the first is in the window.
    struct FCase { float Cursor,Age,Gap,Forward,Height; bool Accept; };
    const FCase Cases[]={
        {82.128f,.082127f,.453f,63.38f,14.737f,true},
        {96.167f,.096165f,-3.345f,56.24f,15.647f,false},
        {73.415f,.073418f,6.076f,43.63f,21.842f,true},
        {75.f,.077759f,-5.993f,40.57f,15.776f,true}
    };
    for (auto C:Cases)
    {
        const bool Ok=Contact(5,C.Cursor,C.Age,C.Gap,C.Forward,C.Height,11,-15,82);
        assert(Ok==C.Accept);
        const auto Decision=SoccerRunningContactUC7613::Evaluate(C.Age,Ok,C.Gap,false);
        assert((Decision==SoccerRunningContactUC7613::EDecision::Contact)==C.Accept);
    }
    for (int I=0;I<6;++I)
    {
        const auto& P=SoccerInverseUC763::Profiles[I];
        for(int Ms=0;Ms<=125;++Ms)
        {
            const bool In=Ms>=P.BeginMs && Ms<=P.EndMs;
            assert(Contact(I,float(Ms),Ms*.001f,10,45,26,11,-15,82)==In);
        }
        const float T=float(P.ContactMs);
        assert(!Contact(I,T,.121f,0,45,20,11,-15,82));
        assert(!Contact(I,T,.08f,10.01f,45,20,11,-15,82));
        assert(!Contact(I,T,.08f,-999,45,20,11,-15,82));
        assert(!Contact(I,T,.08f,1,-1,20,11,-15,82));
        assert(!Contact(I,T,.08f,1,45,26.01f,11,-15,82));
        assert(!Contact(I,T,.08f,1,45,20,11,-15,19));
        assert(!Contact(I,T,.08f,1,45,14,11,-15,82)); // old path
        assert(!Contact(I,T,.08f,1,45,std::numeric_limits<float>::quiet_NaN(),11,-15,82));
    }
    assert(Check(.15f,0,-1,0,false,true,false)==EAction::Continue);
    assert(Check(.15f,0,-1,0,false,true,true)==EAction::Resume);
    assert(Check(.31f,0,-1,0,false,true,false)==EAction::Resume);
    assert(Check(.31f,0,-1,0,false,false,false)==EAction::Cancel);
    assert(Check(.31f,0,-1,-1,false,true,false)==EAction::Cancel);
    assert(Check(.65f,.32f,-1,0,true,true,true)==EAction::Cancel);
    assert(Check(1.24f,-1,-1,0,true,true,true)==EAction::Continue);
    assert(Check(1.25f,-1,-1,0,true,true,true)==EAction::Cancel);
    assert(Check(1.25f,1,0,1,false,true,true)==EAction::Cancel);
    assert(Check(.1f,.2f,-1,.2f,false,true,true)==EAction::Cancel);
    std::puts("UC76681 OK: 3 replay candidates, late pose rejected, 6 windows, bounded recovery");
}
