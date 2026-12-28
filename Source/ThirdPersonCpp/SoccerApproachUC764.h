#pragma once
#include "SoccerInverseUC763.h"

namespace SoccerApproachUC764
{
    using SoccerInverseUC763::FPoint;
    // Closest distance from the stationary ball to the proposed straight run.
    inline bool Clear(FPoint Start,FPoint End,FPoint Ball,float Limit)
    {
        const float X=End.X-Start.X,Y=End.Y-Start.Y,D=X*X+Y*Y;
        const float U=Ball.X-Start.X,V=Ball.Y-Start.Y;
        const float T=D>0.f?std::fmin(1.f,std::fmax(0.f,(U*X+V*Y)/D)):0.f;
        const float A=U-T*X,B=V-T*Y;
        return A*A+B*B>=Limit*Limit;
    }

    // Distance still occupied by the ball offset along the stride predictor axis.
    inline float Offset(FPoint Ball,FPoint Center,FPoint Axis)
    {
        return (Ball.X-Center.X)*Axis.X+(Ball.Y-Center.Y)*Axis.Y;
    }

    struct FStep { float Turn,Cap; bool Close; };
    inline FStep Step(float Travel,float Error,float Rate,float Dt,float MaxSpeed)
    {
        const float Budget=Rate*Dt;
        const float Remaining=std::fabs(Error);
        // Start rotating only when the remaining run leaves at most 70 ms of slack.
        const float Time=Travel/MaxSpeed;
        const bool Face=Time<=Remaining/Rate+.070f || Travel<=75.f;
        const float Turn=Face?std::copysign(std::fmin(Budget,Remaining),Error):0.f;
        const float Duration=std::fmax(Dt,Remaining/Rate);
        return {Turn,std::fmin(MaxSpeed,Travel/Duration),Travel<=3.f};
    }
}
