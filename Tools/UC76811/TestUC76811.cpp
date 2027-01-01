#include "../../Source/ThirdPersonCpp/SoccerSetupUC76811.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace SoccerSetupUC76811;
// Ideal velocity follower. Tests the geometry, not UE acceleration or pose blending.
static float Sim(int I,float F,float L,float Dt)
{
    float Yaw=0.f,Travel=0.f;
    const float Sign=L<0.f?-1.f:1.f;
    for(int N=0;N*Dt<1.f;++N)
    {
        FSolution Q{};
        assert(SoccerInverseUC763::Solve(I,{F,L},{F+1000.f,L},{0,0},Yaw,Q));
        if(Ready(Q.Travel,Q.Turn)) return Travel;
        const auto S=Step(F,L,Sign,Q.Center.X,Q.Center.Y,Dt,960.f);
        assert(S.Cap<=250.f && S.Cap>=0.f);
        F-=S.Forward*S.Cap*Dt;
        L-=S.Right*S.Cap*Dt;
        Travel+=S.Cap*Dt;
        assert(Travel<=130.f);
        Yaw+=std::fmax(-(S.Done?360.f:180.f)*Dt,std::fmin(Q.Turn,(S.Done?360.f:180.f)*Dt));
    }
    assert(false);
    return -1;
}
int main()
{
    assert(Ready(3,3) && !Ready(3.01f,0) && !Ready(1,-3.1f));
    assert(!SoccerInverseUC763::Stationary(10.39f,11,11));
    assert(!SoccerInverseUC763::Stationary(0,45,11));
    FSolution Q{};
    assert(SoccerInverseUC763::Solve(1,{34.93f,29.14f},{1000,29.14f},{0,0},0,Q));
    assert(!Ready(Q.Travel,Q.Turn) && Q.Center.X<0 && Q.Center.Y>0);
    assert(Cost(Q,true)>Cost(Q,false));
    std::printf("charge 30, right pass: correction %.2f %.2f cm, turn %.2f deg\n",Q.Center.X,Q.Center.Y,Q.Turn);
    for(int I=0;I<6;++I)
    for(float Dt:{.01f,.016667f,.033333f,.05f})
    {
        assert(Sim(I,34.93f,29.14f,Dt)>0);
        assert(Sim(I,-22.48f,-10.91f,Dt)>0);
        assert(Sim(I,-23.09f,10.03f,Dt)>0);
        assert(Sim(I,70.f,0.f,Dt)>0);
        FSolution A{},B{};
        assert(SoccerInverseUC763::Solve(I,{0,0},{900,0},{0,0},0,A));
        assert(SoccerInverseUC763::Solve(I,{0,0},{900,0},A.Center,A.Yaw,B));
        assert(Ready(B.Travel,B.Turn));
    }
    std::puts("UC76811 OK");
}
