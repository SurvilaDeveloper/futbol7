#pragma once
#include <cmath>

// Select only a short first touch. The kick target and charge are never outputs.
namespace SoccerCushionUC7674
{
    constexpr float Settle=.14f;
    constexpr float Angles[]={0.f,30.f,-30.f,60.f,-60.f,90.f,-90.f};
    inline bool Incoming(float Speed,float Range,float Ahead,float Height,float Closing,float Vz)
    {
        return Speed>=480.f && Speed<=2200.f && Range>=10.f && Range<=92.f &&
            Ahead>0.f && Height>=8.f && Height<=40.f && std::fabs(Vz)<=450.f &&
            Closing>=.20f && Closing<=1.001f && Range*Closing<=Speed*.12f;
    }
    inline bool Contact(float Gap,float Radius)
    {
        return std::fabs(Radius-11.f)<=.1f && Gap>=-Radius && Gap<=10.f;
    }
    inline float SpeedFor(float Range,float Outward)
    {
        // Solve for a 76 cm radius after rolling, with a conservative initial
        // estimate. The physical preview below decides which paths are usable.
        const float Along=Range*Outward;
        const float Travel=std::sqrt(std::fmax(0.f,76.f*76.f-Range*Range+Along*Along))-Along;
        return std::fmin(160.f,std::fmax(65.f,20.f+1.8f*Travel));
    }
    struct FChoice
    {
        int Index=-1;
        float Score=-1.e6f,Margin=0.f,Range=0.f,Speed=0.f;
        void Consider(int I,float Distance,float Facing,float Advantage,float Launch)
        {
            if (!(I>=0 && I<7 && Distance>=55.f && Distance<=100.f &&
                Facing>=.25f && Facing<=1.001f && Advantage>=.20f &&
                std::isfinite(Advantage) && Launch>=65.f && Launch<=160.f)) return;
            const float S=std::fmin(1.2f,Advantage)+.22f*Facing-
                .005f*std::fabs(Distance-72.f)-.001f*std::fabs(Angles[I]);
            if (S>Score)
            {
                Score=S;Index=I;Margin=Advantage;Range=Distance;Speed=Launch;
            }
        }
    };
}
