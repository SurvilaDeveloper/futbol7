#include "../../Source/ThirdPersonCpp/SoccerShotGateUC7616.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace SoccerShotGateUC7616;
int main()
{
    FFoot a{25,20,3,true},b{30,8,3,true};
    assert(Choose(a,b,true,false)==EChoice::Switch);
    assert(Choose(a,b,false,false)==EChoice::Adjust);
    b.Quality=2;
    assert(Choose(a,b,true,false)==EChoice::Adjust);
    b.Quality=3;
    a.Gap=12;
    assert(Choose(a,b,true,false)==EChoice::Keep);
    a.Gap=13;
    assert(Choose(a,b,true,false)==EChoice::Switch);
    a.Gap=18;
    assert(Choose(a,b,false,false)==EChoice::Keep);
    a.Gap=10;b.Gap=1;
    assert(Choose(a,b,true,true)==EChoice::Keep);
    a.Quality=0;
    assert(Choose(a,b,false,false)==EChoice::Keep);
    assert(Choose(a,b,false,true)==EChoice::Adjust);
    a.Covered=false;
    assert(Choose(a,b,true,true)==EChoice::Keep);
    a.Covered=true;a.Live=10;
    assert(Choose(a,b,true,true)==EChoice::Keep);
    a.Live=std::numeric_limits<float>::quiet_NaN();
    assert(Choose(a,b,true,true)==EChoice::Keep);
    assert(!Expired(10,-1,-1) && !Expired(.29f,0,-1) && Expired(.30f,0,-1));
    assert(!Expired(1.24f,-1,0) && Expired(1.25f,-1,0) && Expired(2,3,-1));
    int ac,bc;
    while(std::scanf("%f%f%d%d%f%f%d%d",&a.Live,&a.Gap,&a.Quality,&ac,&b.Live,&b.Gap,&b.Quality,&bc)==8)
    {
        a.Covered=ac!=0;b.Covered=bc!=0;
        const auto result=Choose(a,b,true,false);
        std::puts(result==EChoice::Keep?"KEEP":result==EChoice::Switch?"SWITCH":"ADJUST");
    }
}
