#include "../../Source/ThirdPersonCpp/SoccerFootUC76610.h"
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
using namespace SoccerFootUC76610;
int main()
{
    const V67 up{0,0,1},zero{};
    for(int p=0;p<6;++p)
    {
        auto prof=SoccerInverseUC763::Profiles[p];
        assert(Phase(p,prof.BeginMs-1)==Setup);
        assert(Phase(p,prof.BeginMs)==Live && Phase(p,prof.EndMs)==Live);
        assert(Phase(p,prof.EndMs+1)==Release && Phase(p,0)==Release);
    }
    assert(Phase(6,40)==Release && Phase(-1,40)==Release);
    assert(Goal(V67{21,0,0},up,11).Size()==0);
    assert(Goal(V67{0,0,29},up,11).z==8);
    assert(Goal(V67{0,0,-27},up,11).Size()==0);
    assert(Goal(V67{27,0,0},up,11).Size()==0);
    assert(Goal(V67{NAN,0,0},up,11).Size()==0);
    assert(Goal(V67{24,0,0},up,11).x>3.99f);
    assert(Residual(V67{6,3,4},zero,V67{12,0,0}).Size()==5.f);
    const V67 hip{0,0,95},knee{25,0,48},foot{12,0,10};
    int ok=0;
    for(int x=-30;x<=30;++x)for(int y=-30;y<=30;y+=2)for(int z=-20;z<=32;z+=2)
    {
        const V67 e{float(x),float(y),float(z)},g=Goal(e,up,11);
        if (g.IsNearlyZero()) continue;
        assert(e.Size()>21 && (e-g).Size()<=21.001f);
        assert(std::hypot(g.x,g.y)<=5.001f && g.z>=0 && g.z<=8.001f);
        V67 prev{};
        for (int i=0;i<4;i++)
        {
            const V67 step=Advance(prev,g,.016f,false);
            assert((step-prev).Size()<=3.841f && step.Size()<=9.001f);
            V67 k,a;
            assert(SoccerPlantUC7667::Solve(hip,knee,foot,step,k,a));
            assert(std::fabs((hip-k).Size()-(hip-knee).Size())<.001f);
            assert(std::fabs((a-k).Size()-(foot-knee).Size())<.001f);
            assert((e-(a-foot)).Size()<e.Size());
            prev=a-foot;
        }
        for(int i=0;i<5;++i)prev=Advance(prev,zero,.016f,true);
        assert(prev.IsNearlyZero());
        ++ok;
    }
    printf("UC76610: 6 windows, %d targets, rigid chains and return OK\n",ok);
}
