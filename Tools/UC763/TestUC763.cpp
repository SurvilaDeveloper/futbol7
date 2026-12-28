#include "../../Source/ThirdPersonCpp/SoccerInverseUC763.h"
#include <cassert>
#include <limits>
#include <cstdio>
using namespace SoccerInverseUC763;
int main(){
    FSolution S{};
    const FPoint B={1248.f,-3276.f};
    const float Bad=std::numeric_limits<float>::quiet_NaN();
    assert(!Solve(-1,B,{0,0},B,0,S) && !Solve(6,B,{0,0},B,0,S));
    assert(!Solve(0,B,B,B,0,S) && !Solve(0,B,{Bad,0},B,0,S));
    assert(!Solve(0,B,{1,0},{Bad,0},0,S) && !Solve(0,B,{1,0},B,Bad,S));
    assert(Stationary(1,11,11) && !Stationary(2,11,11) && !Stationary(0,23,11));
    assert(!Stationary(0,12,12) && !Stationary(Bad,11,11));
    assert(Solve(3,B,{B.X,B.Y-200},B,0,S) && std::fabs(S.Turn+40.29f)<.001f);
    assert(Solve(2,B,{B.X,B.Y+200},B,0,S) && std::fabs(S.Turn-39.55f)<.001f);
    int Count=0;
    for(int I=0;I<6;++I) for(int D=-180;D<180;++D) for(int Y=-180;Y<180;Y+=15){
        const auto& P=Profiles[I];
        const double Rad=3.141592653589793/180;
        const FPoint Target={B.X+float(2100*std::cos(D*Rad)),B.Y+float(2100*std::sin(D*Rad))};
        assert(Solve(I,B,Target,{113,-227},float(Y),S));
        assert(S.Turn>=-180 && S.Turn<180);
        assert(std::fabs(Wrap(Y+S.Turn+P.Angle-D))<.001);
        const double C=std::cos(Rad*S.Yaw),N=std::sin(Rad*S.Yaw);
        auto check=[&](FPoint Q,float X,float Z){
            const float DX=Q.X-S.Center.X,DY=Q.Y-S.Center.Y;
            assert(std::fabs(C*DX+N*DY-X)<.001 && std::fabs(C*DY-N*DX-Z)<.001);
        };
        check(B,P.BallX,P.BallY);check(S.Foot,P.FootX,P.FootY);check(S.Support,P.SupportX,P.SupportY);
        FSolution Aligned{};
        assert(Solve(I,B,Target,S.Center,S.Yaw,Aligned) && Aligned.Travel==0 && Aligned.Turn==0);
        ++Count;
    }
    std::printf("UC763 PASS %d poses\n",Count);
}
