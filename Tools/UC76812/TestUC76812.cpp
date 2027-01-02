#include "../../Source/ThirdPersonCpp/SoccerSetupUC76811.h"
#include "../../Source/ThirdPersonCpp/SoccerShotUC7614.h"
#include <cstdio>
#include <cassert>
#include <initializer_list>
#include <limits>
using namespace SoccerSetupUC76812;
using namespace SoccerSetupUC76811;

// The first row of each case is a measured local position in the shot frame.
// The rest is an ideal follower without UE acceleration or montage blending.
static void Approach(int Profile,float F,float L,float Yaw,float Dt)
{
    bool Behind=F<0;
    float Max=BaseCm,Travel=0.f;
    const float Sign=L<0?-1.f:1.f;
    for(int N=0;N*Dt<=1.f;++N)
    {
        FSolution Q{};
        assert(SoccerInverseUC763::Solve(Profile,{F,L},{F+1000.f,L},{0,0},Yaw,Q));
        if(Crossed(Behind,F)) Max=Limit(Travel,Q.Travel);
        assert(Travel<=Max);
        if(Ready(Q.Travel,Q.Turn)) return;
        auto S=Step(F,L,Sign,Q.Center.X,Q.Center.Y,Dt,960.f);
        float D=std::fmin(Max-Travel,S.Cap*Dt);
        F-=S.Forward*D;
        L-=S.Right*D;
        Travel+=D;
        const float Turn=(S.Done?360.f:180.f)*Dt;
        Yaw+=std::fmax(-Turn,std::fmin(Q.Turn,Turn));
    }
    assert(false);
}
static int Strike(float L)
{
    float Costs[2];
    for(int J=0;J<2;++J)
    {
        FSolution Q{};
        assert(SoccerInverseUC763::Solve(4+J,{12,L},{1012,L},{0,0},0,Q));
        Costs[J]=Cost(Q,false);
    }
    return Costs[0]<Costs[1]?4:5;
}
int main()
{
    bool Pending=true;
    assert(!Crossed(Pending,-.37f));
    assert(Crossed(Pending,2.86f));
    assert(!Crossed(Pending,-1.f) && !Crossed(Pending,1.f));
    const float Allowed=Limit(67.23f,77.25f);
    assert(std::fabs(Allowed-164.48f)<.01f);
    assert(131.65f>BaseCm && 131.65f+26.57f<Allowed);
    assert(Limit(10,5)==130 && Limit(125,110)==180);
    assert(Limit(130,25)==130 && Limit(60,std::numeric_limits<float>::quiet_NaN())==130);
    using namespace SoccerShotUC7614;
    assert(Family(3000,4000,true,false)==EFamily::Strike);
    assert(Family(2999,4000,true,false)!=EFamily::Strike);
    assert(Family(4000,4000,true,true)!=EFamily::Strike);
    assert(Strike(-25)==4 && Strike(25)==5);
    for(float Dt:{.01f,.016667f,.033333f,.05f})
    {
        Approach(2,-57.06f,2.05f,-126.36f-50.45f,Dt);
        Approach(4,12,-25,0,Dt);
        Approach(5,12,25,0,Dt);
    }
    std::puts("UC76812: detour, bounds, left/right Strike, geometry OK");
}
