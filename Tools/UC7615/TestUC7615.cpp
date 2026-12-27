#include "../../Source/ThirdPersonCpp/SoccerShotAuditUC7615.h"
#include <cassert>
#include <cstdio>
#include <limits>
int main()
{
    using SoccerShotAuditUC7615::Window;
    Window A;
    A.Add(0,0,0,1,3,true);
    A.Add(20,0,std::numeric_limits<float>::quiet_NaN(),2,3,true);
    A.Add(30,0,0,1,0,true);
    A.Add(190,90,0,1,3,true);
    assert(A.Samples==0 && !A.Contact());
    A.Add(20,0,1,1,3,false);
    assert(A.Samples==1 && A.Eligible==0 && !A.Contact());
    A.Add(0,-60,35,2,3,true);
    assert(!A.Contact() && A.Gap==35);
    A.Add(0,-70,9,35,1,true);
    assert(A.Contact() && A.Start==-70 && A.Quality==1);
    A.Add(10,-80,10,45,3,true);
    assert(A.Contact() && A.Start==-80 && A.Quality==3);
    A.Add(40,0,9,30,3,true);
    A.Add(30,0,8,45,3,true);
    assert(A.Start==0 && A.Hit==30 && A.Support==45);
    for (int age=20;age<=120;age+=10)
        for (int impact=0;impact<=180;impact+=10)
        {
            Window B;
            for (int t=0;t<=180;t+=10)
                B.Add(t,t-age,float(11*std::abs(t-impact)),25.f,3,true);
            assert(B.Contact() && B.Hit==impact && B.Start==impact-age);
        }
    std::puts("UC7615 PASS");
}
