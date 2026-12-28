#pragma once
#include <cmath>

// Local X forward, Y right. World XY in cm, yaw in degrees.
// Stateless, independent of UWorld and of human controls.
namespace SoccerInverseUC763
{
    struct FProfile
    {
        const char* Asset;
        int BeginMs, ContactMs, EndMs;
        float Angle, BallX, BallY, FootX, FootY, FootZ, SupportX, SupportY, SupportZ, Speed;
    };
    static constexpr FProfile Profiles[] = {
    // BEGIN UC762
        {"AM_Soccer_Running_Left_Leg_Pass", 30, 38, 46, 13.49f, 57.97f, -2.19f, 42.99f, -5.78f, 11.04f, 16.62f, 13.91f, 4.34f, 1062.43f},
        {"AM_Soccer_Running_Right_Leg_Pass", 43, 52, 59, -6.68f, 55.86f, -1.35f, 41.47f, 0.33f, 10.97f, 28.36f, -17.42f, 4.57f, 1093.39f},
        {"AM_Soccer_Running_Left_Leg_Side_Pass", 40, 44, 52, 50.45f, 53.37f, 10.55f, 43.99f, -0.80f, 10.89f, 13.58f, 5.16f, 3.02f, 1098.40f},
        {"AM_Soccer_Running_Right_Leg_Side_Pass", 43, 51, 57, -49.71f, 51.62f, -16.02f, 42.19f, -4.90f, 10.81f, 16.87f, -9.94f, 3.01f, 1205.33f},
        {"AM_Strike_Left_Leg_Foward_Jog", 51, 63, 73, -3.04f, 60.73f, -18.58f, 44.82f, -17.73f, 11.02f, 11.63f, 9.21f, 4.42f, 747.95f},
        {"AM_Strike_Right_Leg_Foward_Jog", 64, 75, 84, 8.97f, 60.47f, 18.88f, 44.63f, 16.38f, 10.97f, 19.25f, -16.62f, 4.54f, 829.53f},
    // END UC762
    };
    static_assert(sizeof(Profiles)/sizeof(Profiles[0])==6,"Expected six kick profiles");

    struct FPoint { float X,Y; };
    struct FSolution
    {
        FPoint Center, Foot, Support;
        float Yaw, Turn, Travel, ExitYaw;
    };

    inline float Wrap(float Degrees)
    {
        const float A=std::fmod(Degrees,360.f);
        return A>=180.f?A-360.f:(A< -180.f?A+360.f:A);
    }

    inline bool Stationary(float Speed,float Height,float Radius)
    {
        return Speed>=0.f && Speed<=1.f && std::fabs(Radius-11.f)<=.1f &&
               std::fabs(Height-Radius)<=3.f;
    }

    inline bool Solve(int Index,FPoint Ball,FPoint Target,FPoint Actor,float CurrentYaw,FSolution& Out)
    {
        if (Index<0 || Index>=6 || !std::isfinite(CurrentYaw)) return false;
        const float DX=Target.X-Ball.X,DY=Target.Y-Ball.Y;
        if (!std::isfinite(DX) || !std::isfinite(DY) || DX*DX+DY*DY<1.f) return false;
        const FProfile& P=Profiles[Index];
        constexpr float Rad=0.017453292519943295f;
        const float Aim=std::atan2(DY,DX)/Rad;
        const float Yaw=Wrap(Aim-P.Angle);
        const float C=std::cos(Yaw*Rad),S=std::sin(Yaw*Rad);
        const FPoint Center={Ball.X-(C*P.BallX-S*P.BallY),Ball.Y-(S*P.BallX+C*P.BallY)};
        const auto World=[&](float X,float Y)->FPoint
        {
            return {Center.X+C*X-S*Y,Center.Y+S*X+C*Y};
        };
        const float X=Center.X-Actor.X,Y=Center.Y-Actor.Y;
        const float Travel=std::sqrt(X*X+Y*Y);
        if (!std::isfinite(Travel)) return false;
        Out={Center,World(P.FootX,P.FootY),World(P.SupportX,P.SupportY),Yaw,
             Wrap(Yaw-Wrap(CurrentYaw)),Travel,Wrap(Aim)};
        return true;
    }
}
