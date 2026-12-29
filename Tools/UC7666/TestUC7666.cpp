#include "../../Source/ThirdPersonCpp/SoccerSupportUC7666.h"
#include <cassert>
#include <cstdio>
using namespace SoccerSupportUC7666;
int main()
{
    FToe P{};
    assert(!Sample(-1,0,P) && !Sample(6,0,P) && !Sample(0,400,P));
    for(int I=0;I<6;++I)
    for(int J=Start[I];J<Start[I+1];++J)
    {
        assert(Sample(I,Samples[J].Ms,P));
        assert(std::fabs(P.X-Samples[J].X)<.0002f && std::fabs(P.Y-Samples[J].Y)<.0002f &&
            std::fabs(P.Z-Samples[J].Z)<.0002f);
    }
    FAnchor A;
    assert(!A.Track(0,{},0) && !A.Track(10,{},0) && !A.Track(10,{},0));
    assert(A.Track(20,{3,0,0},0) && A.Origin.X==0);
    assert(!A.Track(40,{},5) && !A.Track(50,{},0) && !A.Track(100,{},0));
    const auto Allow=[](FPoint){return true;};
    bool Found=false;
    const FPoint Heel={0,0,0},Toe={10,0,0},Ball={45,0,0};
    auto V=Search(Heel,Toe,Ball,11,{},10,8,12,Allow,Found);
    assert(Found && Fits(V) && V.Body.X>0 && V.Foot.X>0 && V.Support.X<0);
    assert(!Fits(Search(Heel,Toe,Ball,11,{},6,6,9,Allow,Found)));
    assert(!Fits(Search(Heel,Toe,Ball,11,{20,0,0},10,8,12,Allow,Found)));
    assert(!Fits(Search(Heel,Toe,{0,0,30},11,{},10,8,12,Allow,Found)));
    Search(Heel,Toe,Ball,11,{},10,8,12,[](FPoint){return false;},Found);
    assert(!Found);
    puts("713 curve samples, plant tracking and correction budgets OK");
}
