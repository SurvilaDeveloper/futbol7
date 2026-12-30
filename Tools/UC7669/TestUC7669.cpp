#include "../../Source/ThirdPersonCpp/SoccerCapsuleUC7669.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
struct V67
{
    float x,y,z;
    V67 operator+(V67 b)const{return {x+b.x,y+b.y,z+b.z};}
    V67 operator-(V67 b)const{return {x-b.x,y-b.y,z-b.z};}
    V67 operator*(float k)const{return {x*k,y*k,z*k};}
    V67 operator/(float k)const{return *this*(1.f/k);}
    static float DotProduct(V67 a,V67 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
    float Size()const{return std::sqrt(DotProduct(*this,*this));}
    bool IsNearlyZero()const{return Size()<.0001f;}
    bool ContainsNaN()const{return !std::isfinite(Size());}
    V67 GetSafeNormal()const{return IsNearlyZero()?V67{}:*this/Size();}
};
using namespace SoccerCapsuleUC7669;
int main()
{
    FStep s;
    for(int p=0;p<6;p++)
    {
        auto clip=SoccerInverseUC763::Profiles[p];
        float sep=23.f;
        auto ball=[&](float t,FPoint& b){
            float u=t*1000.f+20.f-clip.ContactMs;
            auto val=[&](int j){return Curve[p][0][j]+u*(Curve[p][1][j]+u*Curve[p][2][j]);};
            b={val(3)+sep,val(4),11.f};
            return true;
        };
        assert(Plan(p,20,1,.01f,11,0,0,0,ball,s)==EResult::Move);
        assert(s.Before>s.After && s.X>0 && s.X<=1.5f);
        assert(Plan(p,20,1,.01f,11,-1,0,1,ball,s)==EResult::Reverse);
        assert(Plan(p,20,1,.01f,11,0,0,6.99f,ball,s)!=EResult::Move);
        assert(Plan(p,clip.BeginMs,1,.01f,11,0,0,0,ball,s)==EResult::Invalid);
        assert(Plan(p,20,1,.05f,11,0,0,0,ball,s)==EResult::Invalid);
        assert(Plan(p,20,1,.01f,11,0,0,0,[](float,FPoint&){return false;},s)==EResult::Path);
        sep=12;
        assert(Plan(p,20,1,.01f,11,0,0,0,ball,s)==EResult::Covered);
        sep=33;
        assert(Plan(p,20,1,.01f,11,0,0,0,ball,s)==EResult::Far);
        sep=NAN;
        assert(Plan(p,20,1,.01f,11,0,0,0,ball,s)==EResult::Path);
        for(int x=20;x<=90;++x)for(int y=-50;y<=50;++y)for(float z:{11.f,24.f,27.f})
        {
            float a=0,b=0,total=0;
            for(int ms=12;ms<clip.BeginMs;ms+=10){
                auto sample=[&](float,FPoint& q){q={x-a,y-b,z};return true;};
                if(Plan(p,ms,1,.01f,11,a,b,total,sample,s)!=EResult::Move)continue;
                float step=std::sqrt(s.X*s.X+s.Y*s.Y);
                assert(z<=26 && step<=1.5001f && s.Before>10 && s.Before>s.After);
                assert(a*s.X+b*s.Y>=-.0001f);
                a+=s.X;b+=s.Y;total+=step;
                assert(std::fabs(a)<=6.001f && std::fabs(b)<=5.001f && total<=7.001f);
            }
        }
    }
    V67 h{0,0,90},k{14,0,49},f{0,0,10},d{2,0,0};
    assert(Support(h,k,f,{},d,1));
    assert(!Support(h,k,f,{},d,0));
    assert(!Support(h,k,f,d*2,d,1));
    assert(!Support(h,{0,0,50},f,d,d,1));
    puts("UC7669 six profiles, guards, horizontal limits and support OK");
}
