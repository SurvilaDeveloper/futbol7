#include "../../Source/ThirdPersonCpp/SoccerSweepUC76683.h"
#include <cassert>
#include <cstdio>
#include <limits>
struct V
{
    float X=0,Y=0,Z=0;
    V operator-(V B)const{return {X-B.X,Y-B.Y,Z-B.Z};}
    V operator+(V B)const{return {X+B.X,Y+B.Y,Z+B.Z};}
    V operator*(float S)const{return {X*S,Y*S,Z*S};}
    static float DotProduct(V A,V B){return A.X*B.X+A.Y*B.Y+A.Z*B.Z;}
    float Size()const{return std::sqrt(DotProduct(*this,*this));}
};
float Distance(V P,V A,V B)
{
    const V D=B-A;
    const float U=V::DotProduct(P-A,D)/V::DotProduct(D,D);
    return (P-(A+D*std::fmin(1.f,std::fmax(0.f,U)))).Size();
}
struct Frame
{
    float Age=.04f,Cursor=40,Half=96,Gap=12;
    V Heel{20,-5,11},Toe{20,5,11},Ball{43,0,11},Body{0,0,96},Vel{};
};
using namespace SoccerSweepUC76683;
int main()
{
    for (int I=0;I<6;++I)
    {
        const auto& P=SoccerInverseUC763::Profiles[I];
        Frame A,B;
        A.Cursor=P.BeginMs-2.f; B.Cursor=P.EndMs+2.f;
        A.Age=A.Cursor*.001f; B.Age=B.Cursor*.001f;
        B.Heel.X=B.Toe.X=66;
        auto Test=[&](Frame C,Frame D){return Find(I,C,D,11,-15,82,Distance);};
        const auto H=Test(A,B);
        assert(H.Status==EStatus::Candidate && H.Cursor>=P.BeginMs && H.Cursor<=P.EndMs && H.Gap< -10.9f);
        Frame C=A,D=B;
        C.Cursor-=25; D.Cursor-=25;assert(Test(C,D).Status!=EStatus::Candidate);
        C=A;D=B; C.Cursor+=25; D.Cursor+=25;assert(Test(C,D).Status!=EStatus::Candidate);
        C=A;D=B; C.Cursor=0;assert(Test(C,D).Status==EStatus::Invalid);
        C=A;C.Vel.Z=-150;D.Vel.Z=120;assert(Test(C,D).Status==EStatus::Rebound);
        C=A;D=B; D.Ball.X+=15;assert(Test(C,D).Status==EStatus::Discontinuity);
        D=B; D.Body.X=12;assert(Test(C,D).Status==EStatus::Discontinuity);
        D=B;D.Gap=22.1f;assert(Test(C,D).Status==EStatus::Remote);
        D=B;D.Age=.121f;assert(Test(C,D).Status==EStatus::Invalid);
        D=B;D.Age=A.Age+.041f;assert(Test(C,D).Status==EStatus::Invalid);
        D=B;C.Ball.Z=D.Ball.Z=27;assert(Test(C,D).Status==EStatus::Remote);
        D=B;C=A;C.Ball.Z=D.Ball.Z=6;assert(Test(C,D).Status==EStatus::Rebound);
        D=B;C=A;D.Heel.X=std::numeric_limits<float>::quiet_NaN();assert(Test(C,D).Status!=EStatus::Candidate);
        D=B;C=A;C.Ball.Y=D.Ball.Y=26;assert(Test(C,D).Status==EStatus::Miss);
        D=B;C=A;C.Ball.Y=D.Ball.Y=23;assert(Test(C,D).Status==EStatus::Candidate);
        // A proximity occurring entirely before opening must be ignored.
        C=A;D=B;C.Cursor=P.BeginMs-12.f;D.Cursor=P.BeginMs+2.f;
        C.Age=C.Cursor*.001f;D.Age=D.Cursor*.001f;
        C.Heel.X=C.Toe.X=43; D.Heel.X=D.Toe.X=73;
        assert(Test(C,D).Status==EStatus::Miss);
    }
    // Recorded pairs, geometry only. Alignment and ownership are checked by the character.
    {
        const Frame A={0.0349270f,34.9270f,96.f,1.3840f,{1204.9953610f,-85.5644380f,11.7369800f},{1207.5827640f,-97.7809910f,5.0797470f},{1199.2227780f,-74.6330570f,11.0000000f},{1211.8184810f,-54.0293120f,98.1499860f},{-304.1190000f,-40.3660000f,-0.0000000f}};
        const Frame B={0.0484350f,48.4350f,96.f,17.7800f,{1215.9254150f,-94.7799990f,14.9102630f},{1219.6621090f,-107.2825780f,9.4348640f},{1195.2335210f,-75.1625520f,11.0000000f},{1211.8184810f,-54.0293120f,98.1499860f},{-295.3160000f,-39.1970000f,-0.0000000f}};
        assert(Find(2,A,B,11,-15,82,Distance).Status==EStatus::Candidate);
    }
    {
        const Frame A={0.0326920f,32.6940f,96.f,10.1830f,{2835.2785640f,356.9663700f,12.3717730f},{2847.4499510f,355.0325320f,5.4164330f},{2856.9855960f,345.9756770f,22.0222130f},{2803.5893550f,358.6849980f,98.1499860f},{-867.8280000f,199.2310000f,167.6210000f}};
        const Frame B={0.0531920f,53.1960f,96.f,12.2170f,{2856.4855960f,364.7690120f,19.8868290f},{2869.2177730f,360.9833680f,15.0065400f},{2839.3293460f,350.0290530f,25.1256430f},{2803.5893550f,358.6849980f,98.1499860f},{-858.9550000f,197.1940000f,145.9690000f}};
        assert(Find(0,A,B,11,-15,82,Distance).Status==EStatus::Candidate);
    }
    {
        const Frame A={0.0215760f,21.5790f,96.f,15.4500f,{2679.9953610f,367.3079530f,10.5445480f},{2691.0708010f,362.9623110f,2.8823250f},{2695.9230960f,373.0855410f,30.8557530f},{2661.1457520f,380.8418580f,98.1499860f},{-793.2880000f,155.2920000f,80.7480000f}};
        const Frame B={0.0370330f,37.0360f,96.f,11.3970f,{2695.4536130f,370.2863460f,13.4788930f},{2706.4572750f,364.3341060f,6.8648000f},{2683.7553710f,375.4674380f,31.8619290f},{2661.1457520f,380.8418580f,98.1499860f},{-787.1560000f,154.0920000f,65.0920000f}};
        assert(Find(0,A,B,11,-15,82,Distance).Status==EStatus::Remote);
    }
    {
        const Frame A={0.0351560f,35.1560f,96.f,20.0390f,{1874.4487300f,159.6225890f,10.3804660f},{1883.4614260f,166.6678770f,2.3811800f},{1908.1650390f,153.1576390f,15.4434250f},{1856.1009520f,155.2523190f,98.1499860f},{-1113.4020000f,148.9290000f,-524.4150000f}};
        const Frame B={0.0507810f,52.0000f,96.f,-2.8510f,{1891.0422360f,160.0527040f,13.8513450f},{1899.8626710f,168.1459050f,6.6713450f},{1890.9052730f,155.4663090f,7.0766670f},{1856.1009520f,155.2523190f,98.1499860f},{-1104.7040000f,147.7660000f,-535.5100000f}};
        assert(Find(1,A,B,11,-15,82,Distance).Status==EStatus::Rebound);
    }
    {
        const Frame A={0.0507810f,52.0000f,96.f,-2.8510f,{1891.0422360f,160.0527040f,13.8513450f},{1899.8626710f,168.1459050f,6.6713450f},{1890.9052730f,155.4663090f,7.0766670f},{1856.1009520f,155.2523190f,98.1499860f},{-1104.7040000f,147.7660000f,-535.5100000f}};
        const Frame B={0.0652390f,66.4550f,96.f,17.8500f,{1907.9672850f,161.5485080f,20.2081600f},{1916.7351070f,170.5552830f,14.1373840f},{1881.1066890f,156.7769780f,10.8235270f},{1856.1009520f,155.2523190f,98.1499860f},{-677.8720000f,90.6720000f,259.2090000f}};
        assert(Find(1,A,B,11,-15,82,Distance).Status==EStatus::Rebound);
    }
    {
        const Frame A={0.0702970f,70.3070f,96.f,13.8200f,{1985.0032960f,-38.9822430f,13.7065430f},{1996.4873050f,-38.6566280f,5.7779700f},{2005.3798830f,-52.2142450f,24.9707150f},{1949.4514160f,-53.5542300f,98.1499860f},{-812.9240000f,120.3460000f,142.8720000f}};
        const Frame B={0.0847020f,84.7100f,96.f,5.3330f,{1996.4284670f,-37.1275480f,17.8135680f},{2008.3059080f,-37.2283100f,10.4809400f},{1993.7554930f,-50.4933590f,26.8118630f},{1949.4514160f,-53.5542300f,98.1499860f},{-807.0700000f,119.4800000f,127.8300000f}};
        assert(Find(5,A,B,11,-15,82,Distance).Status==EStatus::Candidate);
    }
    std::puts("UC76683 OK, six clipped windows and rejection checks");
}
