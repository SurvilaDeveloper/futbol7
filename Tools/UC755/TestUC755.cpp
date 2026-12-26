// Offline C++14 tests. Compile with Source/ThirdPersonCpp on the include path.
#include "SoccerStrideProbeUC755.h"
#include <cassert>
#include <cstdio>
#include <limits>
int main()
{
    using namespace SoccerStrideProbeUC755;
    Base::FInput i;
    i.BallId=1;
    i.Velocity={960,0,0};
    i.Ball={500,0,11};
    auto e=Predict(i,0,-1,0,69.3f);
    assert(e.Status==Ready && std::fabs(e.Need-430.7f)<.001f);
    Choose(e,0,1);
    assert(e.Available==6 && e.Compatible==2 && e.Pick==2);
    Choose(e,0,0);
    assert(e.Compatible==4 && e.Pick==3);
    Choose(e,0,-1);
    assert(e.Compatible==0 && e.Pick==2);
    i.Ball.X=250;
    e=Predict(i,0,-1,0,69.3f);
    Choose(e,0,1);
    assert(e.Available==1 && !e.Compatible && !e.Pick);
    assert(Predict(i,-1,1,0,69.3f).Status==UnknownFoot);
    i.Ball.X=100; assert(Predict(i,0,1,0,69.3f).Status==TooClose);
    i.Ball.X=950; assert(Predict(i,0,1,0,69.3f).Status==TooFar);
    i.BallVelocity.X=-300;
    assert(Predict(i,0,-1,0,69.3f).Status==NoModel);
    assert(Predict(i,0,1,20,69.3f).Status==Ready);
    i.Ball.Z=80; assert(Predict(i,0,1,20,69.3f).Status==Airborne);
    i.Ball.Z=11; i.Velocity.X=720;
    assert(Predict(i,0,1,20,69.3f).Status==SpeedRange);
    i.Velocity={0,960,0}; i.Ball={-10,500,11};
    i.BallVelocity={-40,300,0};
    e=Predict(i,1,2,20,69.3f);
    assert(e.Status==Ready && e.Need>430.7f && e.Side>10 && e.Body.X==0);
    i.Ball.X=std::numeric_limits<float>::quiet_NaN();
    assert(Predict(i,1,2,20,69.3f).Status==Invalid);
    i.Velocity={960,0,0};
    int tested=0;
    for (int cm=0;cm<=1400;++cm)
        for (int speed=-1200;speed<=1200;speed+=50)
        {
            i.Ball={float(cm),0,11};
            i.BallVelocity={float(speed),0,0};
            e=Predict(i,0,2,20,69.3f);
            if (e.Status!=Ready) continue;
            const double t=speed?std::fmin(e.Seconds,std::log(std::abs(speed)/20.)/2.):0.;
            const double travel=speed*(1.-std::exp(-2.*t))/2.;
            assert(std::fabs(cm+travel-69.3-e.Need)<.02);
            for (int leg=0;leg<=1;++leg)
                for (int kick=0;kick<=1;++kick)
                {
                    Choose(e,leg,kick);
                    if (e.Pick)
                    {
                        const auto* p=e.Options[e.Pick-1];
                        assert(p && p->ExpectedKicker(leg)==kick && std::fabs(p->DistanceCm()-e.Need)<.544f);
                    }
                    else assert(!e.Compatible);
                }
            ++tested;
        }
    std::printf("Feasible cases: %d\n",tested);
    assert(tested>10000);
}
