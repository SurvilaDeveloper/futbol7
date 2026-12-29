#include "../../Source/ThirdPersonCpp/SoccerPlantUC7667.h"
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
using namespace SoccerPlantUC7667;
int main()
{
    for(int i=0;i<6;i++){
        assert(Weight(i,20,10)==0 && Weight(i,20,20)==0 && Weight(i,20,32)==.5f);
        assert(Weight(i,20,50)==1 && Weight(i,20,100)==1);
        assert(Weight(i,20,145)==0 || i<4);
        assert(Weight(i,20,185)==0 && Weight(i,60,70)==0);
    }
    assert(Weight(-1,20,70)==0 && Weight(6,20,70)==0);
    assert(Shift(1,0,1)==0 && Shift(11,0,1)==9 && Shift(24,0,1)==0);
    assert(Shift(5,5,1)==2 && Shift(5,6,1)==0 && Shift(5,0,0)==0);
    V67 n{},f{},h{0,0,90},a{0,0,10};
    assert(!Solve(h,V67{0,0,50},a,V67{3,0,0},n,f));
    int total=0;
    for(float bend:{1.f,3.f,8.f,14.f,22.f})for(int deg=0;deg<360;deg+=3)
    for(float cm:{.1f,1.f,4.f,6.f,8.9f}){
        const float theta=deg*.01745329252f;
        const V67 k={bend,0,49},d={cm*std::cos(theta),cm*std::sin(theta),0};
        assert(Solve(h,k,a,d,n,f));
        assert(std::fabs((n-h).Size()-(k-h).Size())<.001f);
        assert(std::fabs((f-n).Size()-(a-k).Size())<.001f);
        assert(std::fabs(f.z-a.z)<.0001f && (f-a).Size()<=cm+.001f);
        assert(V67::DotProduct(f-a,d)>0 && n.x-f.x*(n.z-h.z)/(f.z-h.z)>0);
        ++total;
    }
    printf("%d rigid-chain support tests OK\n",total);
}
