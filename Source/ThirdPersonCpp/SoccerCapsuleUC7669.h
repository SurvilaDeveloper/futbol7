#pragma once
#include "SoccerInverseUC763.h"
#include "SoccerPlantUC7667.h"

namespace SoccerCapsuleUC7669
{
    struct FPoint { float X,Y,Z; };
    // Actor-space heel and toe, in cm above capsule base. Quadratics around
    // ContactMs fitted to 314 measured poses within +/-18 ms from UC76682.
    // Used only inside the narrower authored windows, never to launch a shot.
    static constexpr float Curve[6][3][6]={
        {
            {36.487685f, -3.528707f, 11.573131f, 48.448329f, -7.327856f, 5.037288f},
            {1.027702f, 0.300340f, 0.301573f, 1.044355f, 0.203472f, 0.390868f},
            {0.005522f, -0.004207f, 0.006626f, 0.005577f, -0.003944f, 0.007890f}
        },
        {
            {34.968040f, -2.614070f, 11.595808f, 45.291299f, 3.434664f, 4.408142f},
            {1.093015f, -0.160508f, 0.344035f, 1.098233f, -0.095653f, 0.408621f},
            {0.008046f, 0.001077f, 0.008351f, 0.008225f, 0.001228f, 0.009307f}
        },
        {
            {38.026980f, -2.610499f, 11.419019f, 50.653173f, -0.168457f, 5.514090f},
            {0.709385f, 0.812495f, 0.267202f, 0.733531f, 0.899536f, 0.359169f},
            {-0.004503f, 0.009944f, 0.005751f, -0.005032f, 0.010797f, 0.006450f}
        },
        {
            {35.705638f, -2.961621f, 10.874771f, 48.339682f, -4.852613f, 5.264829f},
            {0.815696f, -0.865888f, 0.345237f, 0.837702f, -0.991202f, 0.443567f},
            {-0.003855f, -0.013425f, 0.008005f, -0.004526f, -0.014425f, 0.009005f}
        },
        {
            {38.813042f, -18.164909f, 12.648962f, 50.314126f, -17.520905f, 4.430186f},
            {0.748864f, -0.053329f, 0.250463f, 0.773705f, -0.035574f, 0.286957f},
            {0.002074f, -0.000046f, 0.003198f, 0.002183f, 0.000071f, 0.003487f}
        },
        {
            {38.873606f, 16.190258f, 12.586873f, 50.475083f, 16.670299f, 4.839223f},
            {0.810170f, 0.149812f, 0.273174f, 0.839326f, 0.119484f, 0.315203f},
            {0.000304f, -0.000303f, 0.003247f, 0.000294f, -0.000335f, 0.003458f}
        }
    };
    inline FPoint Residual(int Index,float Offset,FPoint Ball)
    {
        float Q[6];
        for(int I=0;I<6;++I)
            Q[I]=Curve[Index][0][I]+Offset*(Curve[Index][1][I]+Offset*Curve[Index][2][I]);
        const float A=Q[3]-Q[0],B=Q[4]-Q[1],C=Q[5]-Q[2];
        const float X=Ball.X-Q[0],Y=Ball.Y-Q[1],Z=Ball.Z-Q[2];
        const float U=std::fmax(0.f,std::fmin(1.f,(A*X+B*Y+C*Z)/std::fmax(.001f,A*A+B*B+C*C)));
        return {X-U*A,Y-U*B,Z-U*C};
    }
    struct FStep
    {
        float X=0.f,Y=0.f,Before=1.e6f,After=1.e6f,Ms=0.f,Height=0.f;
    };
    enum class EResult { Invalid, Path, Covered, Far, Reverse, Limit, Move };

    // X and Y are measured along the original facing and right axes.
    // Corrections are relative to the CURRENT actor. Keep an independent
    // budget on total path length even if successive forecasts differ.
    template<class Sample>
    EResult Plan(int Profile,float Cursor,float Rate,float Dt,float Radius,
                 float UsedX,float UsedY,float Spent,Sample Read,FStep& Out)
    {
        Out=FStep{};
        if (Profile<0 || Profile>=6 || !(Cursor>0.f && Dt>=.002f && Dt<=.03334f &&
            Rate>=.5f && Rate<=2.f && std::fabs(Radius-11.f)<=.1f &&
            std::fabs(UsedX)<=6.f && std::fabs(UsedY)<=5.f && Spent>=0.f && Spent<7.f))
            return EResult::Invalid;
        const auto& P=SoccerInverseUC763::Profiles[Profile];
        if (Cursor>=P.BeginMs || Cursor+Dt*Rate*1000.f>P.EndMs) return EResult::Invalid;
        float X=0.f,Y=0.f,Z=0.f;
        for (int Ms=P.BeginMs;Ms<=P.EndMs;++Ms)
        {
            FPoint Ball{};
            const float Time=(Ms-Cursor)*.001f/Rate;
            if (!Read(Time,Ball) || !std::isfinite(Ball.X) || !std::isfinite(Ball.Y) ||
                !std::isfinite(Ball.Z)) return EResult::Path;
            const FPoint Error=Residual(Profile,float(Ms-P.ContactMs),Ball);
            const float DX=Error.X,DY=Error.Y,DZ=Error.Z;
            const float Gap=std::sqrt(DX*DX+DY*DY+DZ*DZ)-Radius;
            if (Gap<Out.Before)
            {
                Out.Before=Gap;Out.Ms=float(Ms);Out.Height=Ball.Z;
                X=DX;Y=DY;Z=DZ;
            }
        }
        if (Out.Before<=10.f) return EResult::Covered;
        const float Live=Radius+10.f;
        if (Out.Before>17.f || std::fabs(Z)>=Live || Out.Height<Radius-3.f ||
            Out.Height>Radius+15.f) return EResult::Far;
        const float D=std::sqrt(X*X+Y*Y);
        if (D<=.001f || UsedX*X+UsedY*Y<0.f) return EResult::Reverse;
        const float Goal=Radius+9.f;
        const float Need=D-std::sqrt(std::fmax(0.f,Goal*Goal-Z*Z));
        const float Remaining=(Out.Ms-Cursor)*.001f/Rate;
        const float Fraction=SoccerPlantUC7667::Smooth(Dt/Remaining);
        const float Limit=std::fmin(7.f-Spent,std::fmin(2.5f,Dt*150.f));
        const float Step=std::fmin(Limit,Need*Fraction);
        Out.X=std::fmax(-6.f-UsedX,std::fmin(6.f-UsedX,Step*X/D));
        Out.Y=std::fmax(-5.f-UsedY,std::fmin(5.f-UsedY,Step*Y/D));
        Out.After=std::sqrt((X-Out.X)*(X-Out.X)+(Y-Out.Y)*(Y-Out.Y)+Z*Z)-Radius;
        if (Out.Before-Out.After<.08f || Out.X*Out.X+Out.Y*Out.Y<.01f) return EResult::Limit;
        // Do not spend the support budget on an unreachable point.
        const float RemainingTravel=std::fmin(7.f-Spent,Limit+150.f*std::fmax(0.f,Remaining-Dt));
        const float FullX=std::fmax(-6.f-UsedX,std::fmin(6.f-UsedX,RemainingTravel*X/D));
        const float FullY=std::fmax(-5.f-UsedY,std::fmin(5.f-UsedY,RemainingTravel*Y/D));
        if ((X-FullX)*(X-FullX)+(Y-FullY)*(Y-FullY)+Z*Z>Live*Live) return EResult::Far;
        return EResult::Move;
    }

    // Simulate the incremental compensation on the support leg before moving.
    template<class V>
    bool Support(V Hip,V Knee,V Ankle,V Drift,V Delta,float Alpha)
    {
        if (!(Drift.Size()<=3.5f && Alpha>0.f && Alpha<=1.f)) return false;
        const V Error=Drift+Delta;
        const float L=Error.Size();
        if (L<=1.f) return true;
        const float Shift=SoccerPlantUC7667::Shift(L,0.f,Alpha);
        if (Shift<=.001f) return L<=2.f;
        V K,F;
        return SoccerPlantUC7667::Solve(Hip,Knee,Ankle,Error*(-Shift/L),K,F) &&
            (Error+(F-Ankle)).Size()<=2.f;
    }
}
