#include "../../Source/ThirdPersonCpp/SoccerContactUC7617.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace SoccerContactUC7617;
int main()
{
    // UC76610, seven direct Side Pass alignment cancellations.
    struct Row { int id; float gap,distance,body,forward,side; bool expected; };
    const Row rows[]={
        {16,5.151f,66.771f,66.573f,-1.265f,-66.759f, false},
        {323,6.462f,46.436f,42.856f,-13.015f,-44.575f, false},
        {337,9.795f,67.648f,66.488f,1.703f,67.626f, false},
        {560,9.008f,59.530f,59.309f,21.876f,55.364f, true},
        {565,9.556f,67.237f,66.777f,29.189f,-60.571f, true},
        {578,9.851f,61.729f,61.383f,22.839f,57.349f, true},
        {600,8.970f,58.202f,57.417f,9.129f,-57.481f, true}
    };
    for(const auto& r:rows)
    {
        assert(!Lateral(r.gap,r.distance,r.body,r.forward,r.side,76,55));
        const bool allow=ExtraDirectUC766101(true,.05f,r.gap,r.distance,r.body,r.forward,r.side,76,55);
        assert(allow==r.expected);
        assert(!ExtraDirectUC766101(false,.05f,r.gap,r.distance,r.body,r.forward,r.side,76,55));
        std::printf("%d %d\n",r.id,int(allow));
    }
    int count=0;
    for(bool direct:{false,true})
    for(float age:{0.f,.05f,.12f,.121f,NAN})
    for(float gap:{-999.f,8.f,8.001f,9.f,10.f,10.001f,NAN})
    for(float dist:{0.f,60.f,76.f,76.01f})
    for(float body:{-1.f,0.f,20.f})
    for(float aim:{-.1f,0.f,5.f})
    for(float side:{-65.1f,-65.f,-60.f,-55.f,55.f,55.01f,65.f,65.1f})
    {
        const bool ok=dist>0 && dist<=76 && body>0 && aim>=0 && std::fabs(side)>55 && std::fabs(side)<=65;
        assert(Lateral(gap,dist,body,aim,side,76,55)==(ok && gap<=8));
        assert(ExtraDirectUC766101(direct,age,gap,dist,body,aim,side,76,55)==
            (ok && direct && age>0 && age<=.12f && gap>8 && gap<=10));
        ++count;
    }
    std::printf("%d combinations OK\n",count);
}
