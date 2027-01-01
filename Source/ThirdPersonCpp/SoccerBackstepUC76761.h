#pragma once
#include <cmath>

namespace SoccerBackstepUC76761
{
    // Vector from player to ball, resolved along the shot and to its right.
    constexpr float Reach=100.f, Tolerance=3.f, Speed=250.f;
    inline float Length(float X,float Y){return std::sqrt(X*X+Y*Y);}
    inline bool CanStart(float Front,float Side,float Dot,float PlayerSpeed,float BallSpeed)
    {
        return std::isfinite(Dot) && Dot>=.8660254f &&
            PlayerSpeed>=0.f && PlayerSpeed<=35.f && BallSpeed>=0.f && BallSpeed<=1.f &&
            Front<15.f && std::fabs(Side)>=15.f && Length(Front,Side)<=80.f &&
            Length(46.f-Front,std::fabs(Side)-14.f)<=Reach;
    }
    struct FStep {float Forward,Right,Cap; bool Done;};
    inline FStep Plan(float Front,float Side,float Sign,float Dt,float MaxSpeed)
    {
        const float X=Front-46.f,Y=Side-Sign*14.f;
        const float Left=Length(X,Y);
        if (Left<=Tolerance) return {0,0,0,true};
        if (!(Dt>0 && Dt<=.05f && MaxSpeed>0 && std::isfinite(Left))) return {0,0,0,false};
        // Hold the same flank until the ball is alongside, then close diagonally.
        const float DX=Front<0.f?Front-6.f:X;
        const float DY=Front<0.f?Side-Sign*41.f:Y;
        const float D=Length(DX,DY);
        const float Cap=std::fmin(std::fmin(Speed,MaxSpeed),std::fmin(D/Dt,Left*15.f));
        return {DX/D,DY/D,Cap,false};
    }
    inline float Rate(float Measured,float Reference)
    {
        return Reference>0.f?std::fmin(1.75f,std::fmax(.1f,Measured/Reference)):1.f;
    }
}
