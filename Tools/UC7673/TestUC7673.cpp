#include "../../Source/ThirdPersonCpp/SoccerSweepUC76683.h"
#include <cassert>
#include <cstdio>
#include <limits>
#include "../../Source/ThirdPersonCpp/SoccerLiftUC7673.h"
#include "../../Source/ThirdPersonCpp/SoccerRecoveryUC76681.h"
#include <initializer_list>
struct V
{
    float X=0,Y=0,Z=0;
    V operator-(V B)const{return {X-B.X,Y-B.Y,Z-B.Z};}
    V operator+(V B)const{return {X+B.X,Y+B.Y,Z+B.Z};}
    V operator*(float S)const{return {X*S,Y*S,Z*S};}
    static float DotProduct(V A,V B){return A.X*B.X+A.Y*B.Y+A.Z*B.Z;}
    float Size()const{return std::sqrt(DotProduct(*this,*this));}
    V operator/(float S)const{return *this*(1.f/S);}
    bool ContainsNaN()const{return !std::isfinite(Size());}
    V GetSafeNormal()const{return Size()>.0001f?*this/Size():V{};}
    bool IsNearlyZero()const{return Size()<.0001f;}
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
    using namespace SoccerLiftUC7673;
    const V Up{0,0,1};
    // PRE samples at 17 FLIGHT exits from export 201217. Rounded height, Vz and frame.
    // Tests eligibility for forecasting only, not the outcome of the future shot.
    const float samples[][3]={
        { 26.0f, 95.0f, .017f },
        { 26.7f, 90.0f, .014f },
        { 26.8f, 81.0f, .016f },
        { 27.0f, 65.0f, .018f },
        { 26.7f, 112.0f, .019f },
        { 26.2f, 115.0f, .020f },
        { 26.9f, 116.0f, .020f },
        { 26.8f, 101.0f, .015f },
        { 27.6f, 107.0f, .017f },
        { 26.7f, 89.0f, .016f },
        { 26.1f, 93.0f, .020f },
        { 26.8f, 82.0f, .021f },
        { 26.8f, 112.0f, .015f },
        { 12.8f, 149.0f, .022f },
        { 27.2f, 102.0f, .020f },
        { 26.4f, 39.0f, .020f },
        { 10.1f, -312.0f, .017f },
    };
    for(const auto& x:samples) assert(Forecast(x[0],x[1],x[2]));
    assert(!Forecast(85,0,.016f) && !Forecast(35,305,.016f));
    for(int i=0;i<6;++i)
    {
        const auto& p=SoccerInverseUC763::Profiles[i];
        assert(EstimatedGap(i,p.ContactMs,p.BallX,p.BallY,30,1,.016f)<=10);
        assert(EstimatedGap(i,p.ContactMs,p.BallX,p.BallY,41,1,.016f)>10);
        assert(EstimatedGap(i,p.ContactMs,p.BallX+50,p.BallY,32,1,.016f)>10);
        for(float z:{27.f,32.f,40.f})
        {
            using SoccerRecoveryUC76681::Contact;
            assert(!Contact(i,p.ContactMs,.08f,9,52,z,11,-15,82));
            assert(Contact(i,p.ContactMs,.08f,9,52,z,11,-15,82,true));
            assert(!Contact(i,p.ContactMs,.08f,10.01f,52,z,11,-15,82,true));
            assert(!Contact(i,p.EndMs+1,.08f,9,52,z,11,-15,82,true));
            Frame a,b;
            a.Cursor=p.BeginMs-2.f;b.Cursor=p.EndMs+2.f;
            a.Age=a.Cursor*.001f;b.Age=b.Cursor*.001f;
            a.Heel.Z=a.Toe.Z=b.Heel.Z=b.Toe.Z=z-6.f;
            a.Ball.Z=b.Ball.Z=z;b.Heel.X=b.Toe.X=66;
            assert(Find(i,a,b,11,-15,82,Distance).Status==EStatus::Remote);
            assert(Find(i,a,b,11,-15,82,Distance,true).Status==EStatus::Candidate);
            b.Vel.Z=100;
            assert(Find(i,a,b,11,-15,82,Distance,true).Status==EStatus::Rebound);
        }
        assert(!SoccerRecoveryUC76681::Contact(i,p.ContactMs,.06f,1,40,40.1f,11,-15,82,true));
    }
    V hip{0,0,95},knee{25,0,48},ankle{12,0,10},k,f;
    int solved=0;
    for(float dt:{.008f,.016f,.032f,.04f})for(int top=5;top<=45;++top)
    for(int z=21;z<=40;++z)for(int x=0;x<=24;x+=3)
    {
        const auto goal=Goal(V{float(x),0,float(z)},Up,11);
        V prev{};
        for(int j=0;j<10;++j)
        {
            V delta=Step(prev,goal,Up,dt,float(top),false);
            assert(!delta.ContainsNaN() && delta.Z<=std::fmax(0.f,40.f-top)+.001f);
            assert(delta.Z<=16.001f && delta.X<=5.001f && delta.Z-prev.Z<=6.001f);
            if(SoccerPlantUC7667::Solve(hip,knee,ankle,delta,k,f,true))
            {
                ++solved;
                assert(std::fabs((k-hip).Size()-(knee-hip).Size())<.001f);
                assert(std::fabs((f-k).Size()-(ankle-knee).Size())<.001f);
                assert((f-ankle).Z<=std::fmax(0.f,40.f-top)+.001f);
            }
            prev=delta;
        }
        for(int j=0;j<12;++j) prev=Step(prev,V{},Up,dt,float(top),true);
        assert(prev.IsNearlyZero());
    }
    assert(solved>0);
    std::printf("UC7673: 6 profiles, direct and swept contact, height and release, %d IK solves OK\n",solved);
}
