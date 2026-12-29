#include "../../Source/ThirdPersonCpp/SoccerContactUC7662.h"
#include "../../Source/ThirdPersonCpp/SoccerSyncUC7661.h"
#include "../../Source/ThirdPersonCpp/SoccerContactUC76131.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace SoccerContactUC7662;
using namespace SoccerRunningContactUC7613;
static EDecision Poll(int Profile,float AgeMs,float Cursor,float Left,float Right,bool Finish=false)
{
    const float Age=AgeMs*.001f;
    return Evaluate(Age,!Early(Profile,Cursor,Age,true),Leg(Profile,true)==0?Left:Right,Finish);
}
int main()
{
    int IDs[6]={};
    int* Clips[6]={IDs,IDs+1,IDs+2,IDs+3,IDs+4,IDs+5};
    int Changes=0;
    for(int I=0;I<Count;++I)
    {
        const auto& P=SoccerInverseUC763::Profiles[I];
        assert(Index(IDs+I,Clips)==I);
        assert(Leg(I,true)==I%2 && Leg(I,false)==(I<4?I%2:-1));
        assert(Choose(I,35,1,true)==I && Choose(I,35,1,false)==(I^1));
        assert(Choose(I,35,-1,false)==I);
        assert(Poll(I,0,0,0,0)==EDecision::Wait);
        assert(Poll(I,0,0,0,0,true)==EDecision::Miss);
        assert(Poll(I,15,0,0,0)==EDecision::Wait);
        assert(Poll(I,40,P.BeginMs-.01f,0,0)==EDecision::Wait);
        assert(Poll(I,P.ContactMs,P.ContactMs,I%2?0:11,I%2?11:0)==EDecision::Wait);
        assert(Poll(I,P.ContactMs,P.ContactMs,I%2?100:10,I%2?10:100)==EDecision::Contact);
        assert(Poll(I,121,0,0,0)==EDecision::Miss);
        assert(Poll(I,121,P.ContactMs,0,0)==EDecision::Miss);
        assert(Early(I,std::numeric_limits<float>::quiet_NaN(),.02f,true));
        for (int C=0;C<90;++C) for(int D=2;D<=100;++D)
        {
            const float K=SoccerSyncUC7661::Step(I,C,D,D*.001f,(C+D)*.001f,true,true);
            if(K==1.f) continue;
            assert(C<P.BeginMs && C+D*K>=P.BeginMs && C+D*K<=P.EndMs);
            assert(K>=(D>50?.5f:.8f) && K<=1.2f);
            ++Changes;
        }
        assert(SoccerSyncUC7661::Step(I,0,90,.090f,.090f,true,true)<1.f);
    }
    Clips[5]=Clips[4];
    assert(Index(IDs+4,Clips)==-1 && Leg(-1,true)==-1);
    // Actual initial gaps. Subsequent gaps use the exported constant-speed reference.
    assert(Poll(4,0,0,107.933f,.303f)==EDecision::Wait);
    assert(Poll(4,43.449f,43.45f,11.683f,0)==EDecision::Wait);
    assert(Poll(4,60.959f,60.96f,1.755f,100)==EDecision::Contact);
    assert(Poll(4,0,0,.464f,97.961f)==EDecision::Wait);
    assert(Poll(4,41.664f,41.67f,7.751f,100)==EDecision::Wait);
    assert(Poll(4,63.942f,63.95f,-3.604f,100)==EDecision::Contact);
    assert(SoccerContactUC76131::CanRetry(false,true,false));
    assert(!SoccerContactUC76131::CanRetry(true,true,false));
    std::printf("6 profiles, 2 reference sequences, %d timing adjustments OK\n",Changes);
}
