#include <initializer_list>
#include "../../Source/ThirdPersonCpp/SoccerReverseShotUC7611.h"
#include <cassert>
#include <cstdio>
using namespace SoccerReverseShotUC7611;
float Front(float Error,float X,float Y)
{
    const float R=Error*.01745329252f;
    return X*std::cos(R)-Y*std::sin(R);
}
float Run(float Error,float X,float Y,float Max,bool Locked)
{
    const float Sign=Direction(Error,X,Y);
    for (int I=0;I<100;++I)
    {
        const float F=Front(Error,X,Y);
        if (std::fabs(Error)<=90 && !Behind(F,12)) return F;
        const float Change=Step(Error,Locked?Sign:Direction(Error,X,Y),Max,std::fabs(Error)>90);
        assert(std::fabs(Change)<=Max+.001f);
        Error=std::remainder(Error-Change,360.f);
    }
    assert(false);return -999;
}
int main()
{
    assert(!Behind(-7.23f,12) && Behind(-53.6f,12));
    assert(Direction(-176.73f,-.45f,-53.60f)>0);
    assert(Direction(176.73f,-.45f,53.60f)<0);
    assert(Direction(-176.73f,-.45f,53.60f)<0);
    int N=0;
    for (float Rate:{30.f,60.f,120.f})
        for (bool Lock:{true,false})
        {
            const float X=Run(-176.73f,-.45f,-53.6f,540.f/Rate,Lock);
            assert(X>53);
            assert(std::fabs(X-Run(176.73f,-.45f,53.6f,540.f/Rate,Lock))<.01f);
            for (int E=-180;E<=180;E+=2)
                for(int A=-12;A<=76;A+=4)
                    for(int B=-55;B<=55;B+=5)
                    {
                        if(A*A+B*B>76*76)continue;
                        assert(!Behind(Run(float(E),float(A),float(B),540.f/Rate,Lock),12));
                        ++N;
                    }
        }
    std::printf("PASS %d stationary configurations\n",N);
}
