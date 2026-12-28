#include "../../Source/ThirdPersonCpp/SoccerApproachUC764.h"
#include <cassert>
#include <cstdio>
int main()
{
    using namespace SoccerApproachUC764;
    using namespace SoccerInverseUC763;
    assert(!Clear({-100,0},{60,0},{0,0},53));
    assert(Clear({-100,0},{-53,0},{0,0},53));
    assert(!Clear({0,0},{0,0},{0,0},53));
    assert(Offset({80,60},{20,30},{0,1})==30);
    const int Hz[]={20,30,45,60,90,120};
    int N=0;
    for(int I=0;I<6;++I) for(int Angle=-180;Angle<180;Angle+=5)
    for(int FPS:Hz) for(int Delta=-75;Delta<=75;Delta+=15)
    {
        const float Dt=1.f/FPS,Rad=Angle*.01745329252f;
        const FPoint Axis={std::cos(Rad),std::sin(Rad)},Ball={100,-120};
        const FPoint Target={Ball.X+1000*Axis.X,Ball.Y+1000*Axis.Y};
        FSolution G{};
        assert(Solve(I,Ball,Target,Ball,0,G));
        float Yaw=Wrap(G.Yaw+Delta);
        const FPoint Start={G.Center.X-500*Axis.X,G.Center.Y-500*Axis.Y};
        assert(std::fabs(Offset(Ball,G.Center,Axis)-
            ((Ball.X-Start.X)*Axis.X+(Ball.Y-Start.Y)*Axis.Y-500))<.001f);
        FPoint P=Start;
        int J=0;
        for(;J<FPS;++J)
        {
            assert(Solve(I,Ball,Target,P,Yaw,G));
            const FStep S=Step(G.Travel,G.Turn,540,Dt,960);
            assert(std::fabs(S.Turn)<=540*Dt+.001f && S.Cap<=960 && S.Cap>=0);
            Yaw=Wrap(Yaw+S.Turn);
            if(S.Close && std::fabs(G.Turn-S.Turn)<=2) break;
            if(!S.Close)
            {
                const float K=S.Cap*Dt/G.Travel;
                assert(K<=1.0001f);
                P.X+=(G.Center.X-P.X)*K;
                P.Y+=(G.Center.Y-P.Y)*K;
            }
        }
        assert(J<FPS && G.Travel<=3 && std::fabs(Wrap(Yaw-G.Yaw))<=2.001f);
        ++N;
    }
    std::printf("%d ideal movement simulations OK\n",N);
}
