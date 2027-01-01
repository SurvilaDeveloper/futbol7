#include "../../Source/ThirdPersonCpp/SoccerReleaseUC7675.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace SoccerReleaseUC7675;
int main()
{
    assert(Candidate(.08f,.35f,120,0,1,40,45,true,true));
    for (int i=0;i<9;++i)
        assert(!Candidate(i==0?.07f:i==1?.35f:.12f,.35f,i==2?151:120,i==3?-61:0,
            i==4?.25f:1.f,i==5?19:40,i==6?19:45,i!=7,i!=8));
    assert(!Candidate(.1f,.35f,std::numeric_limits<float>::quiet_NaN(),0,1,40,40,true,true));
    float prev=-1;
    assert(!Confirm(.1f,true,prev) && !Confirm(.1f,true,prev));
    assert(!Confirm(.2f,true,prev) && !Confirm(.21f,false,prev));
    assert(!Confirm(.23f,true,prev) && Confirm(.24f,true,prev));
    for (int fps=25;fps<=240;++fps)
    {
        prev=-1;
        int releases=0;
        for(int frame=0;frame<fps;++frame)
        {
            float age=float(frame)/fps;
            if(Confirm(age,Candidate(age,.35f,120,0,1,45,46,true,true),prev))
            {
                assert(age>.08f && age<.35f);
                ++releases;
                break;
            }
        }
        assert(releases==1);
    }
    puts("UC7675 OK");
}
