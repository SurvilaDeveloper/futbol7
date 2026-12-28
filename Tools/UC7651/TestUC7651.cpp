#include "../../Source/ThirdPersonCpp/SoccerTimingUC765.h"
#include <cassert>
#include <cstdio>
int main()
{
    // D37C53C5. Recorded per-frame delta in ms through the prelaunch sample.
    const double Shots[][6]={
{6,69.75,20.91,12.906,16.867,19.067},
{5,68.58,20.942,14.93,14.172,18.537},
{6,72.87,19.933,19.463,17.131,16.341},
{5,53.92,20.742,15.458,17.724},
{6,69.13,20.663,15.252,15.939,17.273},
{4,54.59,19.921,16.092,18.576},
{4,53.45,22.044,15.202,16.202},
{3,38.19,24.148,14.039},
    };
    for (const auto& Shot:Shots)
    {
        const int Index=int(Shot[0])-1;
        const auto& Profile=SoccerInverseUC763::Profiles[Index];
        float Cursor=0,Normal=0;
        int Changed=0;
        for(int I=2;I<6 && Shot[I]>0;++I)
        {
            const float Dt=float(Shot[I]);
            const float Rate=Changed?1.f:SoccerTimingUC765::Factor(Index,Cursor,Dt);
            if(Rate!=1.f) ++Changed;
            Cursor+=Dt*Rate;
            Normal+=Dt;
        }
        std::printf("profile %d: logged %.2f, estimated %.3f, target %d\n",Index+1,Shot[1],Cursor,Profile.ContactMs);
        assert(std::fabs(Normal-Shot[1])<.02);
        assert(Changed==1 && Cursor>=Profile.BeginMs && Cursor<=Profile.EndMs);
        assert(std::fabs(Cursor-Profile.ContactMs)<std::fabs(Normal-Profile.ContactMs));
    }
}
