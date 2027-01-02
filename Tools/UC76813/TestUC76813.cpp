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
    unsigned Frame813=1,Touch813=2; int Revision813=4; bool Known813=true;
    float Age=.04f,Cursor=40,Half=96,Gap=12;
    V Heel{20,-5,11},Toe{20,5,11},Ball{43,0,11},Body{0,0,96},Vel{};
};
using namespace SoccerSweepUC76683;

static void Replay(int Charge,int Profile,Frame A,Frame B,float Expected)
{
    const auto Old=Find(Profile,A,B,11,-15,82,Distance);
    const auto Hit=Find(Profile,A,B,11,-15,82,Distance,false,true);
    std::printf("charge %d old=%d new=%d gap=%.3f lag=%.3f ms\n",Charge,int(Old.Status),int(Hit.Status),Hit.Gap,1000.f*(B.Age-Hit.Age));
    assert(Old.Status==EStatus::Late && Hit.Status==EStatus::Candidate);
    assert(std::fabs(Hit.Gap-Expected)<.02f);
}
int main()
{
    {
        Frame A,B;
        A.Age=0.038414f; A.Cursor=1000.f*A.Age; A.Gap=3.425583f;
        A.Heel={1861.985840f,-325.245178f,19.339451f};
        A.Toe={1872.207031f,-318.848053f,12.189444f};
        A.Ball={1871.932739f,-334.775726f,11.000000f};
        A.Body={1819.645020f,-352.097595f,98.149986f};
        A.Vel={0.000000f,0.000000f,0.000000f};
        B.Age=0.073356f; B.Cursor=1000.f*B.Age; B.Gap=11.379620f;
        B.Heel={1882.118774f,-331.882324f,30.715992f};
        B.Toe={1890.475220f,-322.243469f,24.985865f};
        B.Ball={1871.932739f,-334.775726f,11.000000f};
        B.Body={1819.645020f,-352.097595f,98.149986f};
        B.Vel={0.000000f,0.000000f,-0.000001f};
        Replay(10,1,A,B,2.68f);
    }
    {
        Frame A,B;
        A.Age=0.038653f; A.Cursor=1000.f*A.Age; A.Gap=8.050508f;
        A.Heel={1635.524048f,-403.863922f,12.396893f};
        A.Toe={1646.183838f,-410.652252f,6.029426f};
        A.Ball={1662.128540f,-401.488098f,11.000002f};
        A.Body={1614.567017f,-376.558258f,98.149986f};
        A.Vel={0.000000f,0.000000f,0.000000f};
        B.Age=0.077791f; B.Cursor=1000.f*B.Age; B.Gap=17.686604f;
        B.Heel={1677.209351f,-386.419128f,30.194183f};
        B.Toe={1690.715576f,-390.072571f,28.074812f};
        B.Ball={1662.128540f,-401.488098f,11.000002f};
        B.Body={1614.567017f,-376.558258f,98.149986f};
        B.Vel={0.000000f,0.000000f,0.000000f};
        Replay(43,2,A,B,-7.584f);
    }
    {
        Frame A,B;
        A.Age=0.034983f; A.Cursor=1000.f*A.Age; A.Gap=2.435414f;
        A.Heel={2241.080811f,179.315231f,16.275013f};
        A.Toe={2252.275391f,179.798096f,7.845090f};
        A.Ball={2249.618164f,166.247864f,11.000001f};
        A.Body={2193.379150f,166.829559f,98.149986f};
        A.Vel={0.000000f,0.000000f,0.000000f};
        B.Age=0.069618f; B.Cursor=1000.f*B.Age; B.Gap=10.479876f;
        B.Heel={2261.595215f,169.456345f,28.539696f};
        B.Toe={2273.306641f,175.107025f,23.383503f};
        B.Ball={2249.618164f,166.247864f,11.000001f};
        B.Body={2193.379150f,166.829559f,98.149986f};
        B.Vel={0.000000f,0.000000f,0.000000f};
        Replay(51,1,A,B,1.514f);
    }
    Frame A,B;
    B.Frame813=2;
    assert(Continuous813(A,B));
    B.Touch813++;assert(!Continuous813(A,B));B.Touch813--;
    B.Revision813++;assert(!Continuous813(A,B));B.Revision813--;
    B.Frame813++;assert(!Continuous813(A,B));B.Frame813--;
    B.Known813=false;assert(!Continuous813(A,B));
    assert(LagLimit813(.016f)==.018f && LagLimit813(.05f)==.036f);
    for(int I=0;I<6;++I)
    {
        const auto& P=SoccerInverseUC763::Profiles[I];
        A.Cursor=P.BeginMs-6.f;
        A.Age=A.Cursor*.001f;
        B.Cursor=A.Cursor+42.f; B.Age=A.Age+.042f;
        A.Heel.X=A.Toe.X=33.f;
        B.Heel.X=B.Toe.X=66.f;
        auto Test=[&](){return Find(I,A,B,11,-15,82,Distance,false,true).Status;};
        assert(Test()==EStatus::Candidate);
        assert(Find(I,A,B,11,-15,82,Distance).Status==EStatus::Invalid);
        B.Vel.Z=50.f; assert(Test()==EStatus::Rebound); B.Vel.Z=0.f;
        B.Ball.X+=6.f;assert(Test()==EStatus::Discontinuity); B.Ball.X-=6.f;
        B.Gap=23.f;assert(Test()==EStatus::Remote);B.Gap=12.f;
        B.Age=A.Age+.051f;assert(Test()==EStatus::Invalid);
        B.Age=A.Age+.049f;B.Cursor=A.Cursor+49.f;
        A.Heel.X=A.Toe.X=40.f;assert(Test()==EStatus::Late);
    }
    std::puts("UC76813 OK");
}
