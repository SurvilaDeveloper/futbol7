#include "../../Source/ThirdPersonCpp/SoccerApproachUC7663.h"
#include "../../Source/ThirdPersonCpp/SoccerInverseUC763.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace SoccerApproachUC7663;
using SoccerInverseUC763::Wrap;
int main()
{
    assert(!Aligned(0) && !Aligned(-1) && Aligned(1));
    int N=0;
    for(float Dt:{.012f,.016f,.023f,.033f,.05f})
    for(float Rate:{360.f,540.f,720.f})
    for(float Path:{-179.f,-90.f,0.f,90.f,179.f})
    for(float Initial:{-135.f,-95.f,0.f,90.f,135.f})
    for(float Delta:{-80.f,-45.f,0.f,45.f,80.f})
    {
        float Yaw=Wrap(Path+Initial);
        // Model the default ground turn before a profile can be locked.
        for(int J=0;J<100&&!Aligned(std::cos(Wrap(Path-Yaw)*.01745329252f));++J)
        {
            const float E=Wrap(Path-Yaw);
            Yaw=Wrap(Yaw+std::copysign(std::fmin(Rate*Dt,std::fabs(E)),E));
        }
        assert(std::fabs(Wrap(Path-Yaw))<=10.f);
        bool Final=false;
        for(float Travel=540;Travel>0;Travel-=960*Dt)
        {
            const bool Was=Final;
            const float Move=Turn(Travel,Wrap(Path-Yaw),Wrap(Path+Delta-Yaw),Rate,Dt,960,Final);
            assert(std::fabs(Move)<=Rate*Dt+.001f && (!Was||Final));
            Yaw=Wrap(Yaw+Move);
            if(!Final) assert(std::fabs(Wrap(Path-Yaw))<=10.f);
        }
        assert(Final && std::fabs(Wrap(Path+Delta-Yaw))<.01f);
        ++N;
    }
    std::printf("%d orientation sequences OK\n",N);
}
