#include "../../Source/ThirdPersonCpp/SoccerRollingSetupUC7682.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace SoccerRollingSetupUC7682;

// Ideal movement follower. Recorded start states, synthetic ground trajectory.
static bool Run(int Profile,FInput I,FPoint Ball,FPoint V,float Dt,float Drag)
{
    float Travel=0;
    const float Side=Ball.Y-I.Body.Y<0?-1.f:1.f;
    for(int N=0;N*Dt<1.f;N++)
    {
        FPlan P{};
        auto Sample=[&](float T,FPoint& B){
            float U=Drag>0?(1.f-std::exp(-Drag*T))/Drag:T;
            B={Ball.X+V.X*U,Ball.Y+V.Y*U};
            return true;
        };
        I.Seconds=1.f-N*Dt;
        I.Distance=N==0?110.f:130.f-Travel;
        if(!Solve(Profile,1.f,I,Sample,P))return false;
        if(!P.Setup)
        {
            assert(SoccerSetupUC76811::Ready(P.Pose.Travel,P.Pose.Turn));
            assert(std::fabs(P.Contact-.001f*SoccerInverseUC763::Profiles[Profile].ContactMs)<.0001f);
            return true;
        }
        const float A=std::atan2(I.Aim.Y-Ball.Y,I.Aim.X-Ball.X);
        const float C=std::cos(A),S=std::sin(A);
        const float BX=Ball.X-I.Body.X,BY=Ball.Y-I.Body.Y;
        const float X=P.Pose.Center.X-I.Body.X,Y=P.Pose.Center.Y-I.Body.Y;
        const float Front=BX*C+BY*S;
        auto Step=SoccerSetupUC76811::Step(Front,BY*C-BX*S,Side,X*C+Y*S,Y*C-X*S,Dt,I.Cap);
        if (Front>=0 && !Step.Done && P.Setup<=.08f) Step.Cap=TrackingCap(P.Pose.Travel,Dt,I.Cap);
        I.Velocity={(Step.Forward*C-Step.Right*S)*Step.Cap,(Step.Right*C+Step.Forward*S)*Step.Cap};
        I.Body.X+=Dt*I.Velocity.X;I.Body.Y+=Dt*I.Velocity.Y;Travel+=Dt*Step.Cap;
        float Turn=(Step.Done?360.f:180.f)*Dt;
        I.Yaw+=std::fmin(Turn,std::fmax(-Turn,P.Pose.Turn));
        FPoint Next{}; Sample(Dt,Next); Ball=Next;
        V.X*=std::exp(-Drag*Dt);V.Y*=std::exp(-Drag*Dt);
    }
    return false;
}
int main()
{
    assert(!Rolling(1,0,11,11) && Rolling(1.1f,0,8.85f,11) && Rolling(100,0,11,11));
    assert(!Rolling(101,0,11,11) && !Rolling(55.91f,-47.19f,14.23f,11) && !Rolling(25,0,20,11));
    FInput I{{0,0},{1500,0},{0,0},0,250,2764.8f,1,110};
    FPlan P{};
    auto Cut=[](float T,FPoint& B){B={10,20};return T<.08f;};
    assert(!Solve(0,1,I,Cut,P) && !Solve(1,0,I,Cut,P));
    for(float Dt:{1.f/30,1.f/60})
    {
        assert(Run(0,{{2813.958f,-350.989f},{4031.749f,-143.172f},{-177.087f,176.464f},11.19f,250,2764.8f,1,110},{2820.374f,-383.016f},{-62.849f,-16.474f},Dt,2));
        assert(Run(5,{{1958.624f,-638.048f},{3894.114f,-132.427f},{-193.688f,-158.069f},13.53f,250,2764.8f,1,110},{1953.714f,-599.559f},{-52.948f,-23.852f},Dt,2));
        assert(Run(3,{{1797.745f,248.388f},{3585.805f,52.284f},{-96.784f,239.613f},79.21f,250,2764.8f,1,110},{1811.475f,300.36f},{-21.753f,27.968f},Dt,2));
        for(float Drag:{0.f,1.8f})
        for(int J=0;J<6;J++)
        for(float Speed:{10.f,50.f,100.f})
        for(FPoint V:{FPoint{Speed,0},FPoint{-Speed,0},FPoint{0,Speed},FPoint{0,-Speed}})
        {
            if (!Run(J,I,{24,10},V,Dt,Drag)){std::printf("fail %d %.2f %.2f %.3f\n",J,V.X,V.Y,Dt);return 1;}
        }
    }
    std::puts("UC7682 OK: 288 synthetic cases + 3 recorded starts at both rates");
}
