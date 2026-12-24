#pragma once

// Pure C++14 observer. Coordinates in world cm. Local X/Y are projected
// onto the player's heading at the end of each short interval.
#include <cmath>

namespace SoccerStrideAuditUC71
{
    struct FPoint
    {
        float X=0, Y=0, Z=0;
    };
    struct FSample
    {
        float Time=0, Speed=0, Yaw=0, Floor=0;
        FPoint Body, Pelvis, Bones[4]; // ankle, toe, ankle, toe
        unsigned Mask=0, Notify=0;
    };
    struct FWindow
    {
        bool Active=false;
        float Start=0, End=0, Travel=0, Toe=0, Ankle=0, Side=0, Path=0;
        float FlatTravel=0, FlatToe=0, FlatTime=0;
        int Count=0, Flat=0, Seen=0, Dual=0;
        unsigned First=0;
        float Factor() const
        {
            const float Back=FlatTravel-FlatToe;
            return Flat>=2 && FlatTime>=.04f && FlatTravel>2.f && Back>2.f ?
                FlatTravel/Back : -1.f;
        }
    };
    struct FResult
    {
        unsigned Mask=0, Low=0, Flat=0;
        float Dt=0, Forward=0, Lateral=0, Turn=0;
        float X[4]={}, Y[4]={}, Rel[4]={}, Z[4]={};
        FWindow Closed[2];
        int Land=-1;
        float Step=-1, Length=-1, Cycle=-1, Swing=-1;
    };
    struct FTracker
    {
        FSample Prev;
        bool Ready=false, Armed[2]={};
        int Last=-1;
        float Landed[2]={-1,-1}, Lift[2]={-1,-1}, Distance=0, SinceLand=0;
        float StartYaw=0, StartSpeed=0;
        FWindow Foot[2];

        static float Angle(float A,float B)
        {
            return std::remainder(A-B,360.f);
        }
        void ClearRun()
        {
            Last=-1;
            Distance=SinceLand=0;
            for (int J=0;J<2;++J)
            {
                Armed[J]=false;
                Landed[J]=Lift[J]=-1;
                Foot[J]=FWindow();
            }
        }
        FResult Push(const FSample& S,unsigned Id)
        {
            FResult R;
            R.Mask=S.Mask;
            R.Dt=Ready?S.Time-Prev.Time:0.f;
            if (!Ready || R.Dt<.001f || R.Dt>.085f) R.Mask|=1u;
            if (Ready) R.Mask|=Prev.Mask;
            const float Rad=S.Yaw*.01745329252f;
            const float C=std::cos(Rad), D=std::sin(Rad);
            auto Along=[&](const FPoint& A,const FPoint& B){return (A.X-B.X)*C+(A.Y-B.Y)*D;};
            auto Across=[&](const FPoint& A,const FPoint& B){return (A.Y-B.Y)*C-(A.X-B.X)*D;};
            if (!(R.Mask&1u))
            {
                R.Forward=Along(S.Body,Prev.Body);
                R.Lateral=Across(S.Body,Prev.Body);
                R.Turn=Angle(S.Yaw,Prev.Yaw);
                if (std::fabs(R.Turn)>2.f || std::fabs(R.Lateral)>.12f*R.Forward+.2f) R.Mask|=64u;
                if (std::fabs(S.Speed-Prev.Speed)>12.f ||
                    std::fabs(R.Forward/R.Dt-.5f*(S.Speed+Prev.Speed))>25.f+.06f*S.Speed ||
                    std::fabs(S.Floor-Prev.Floor)>1.5f) R.Mask|=128u;
                for (int J=0;J<4;++J)
                {
                    R.X[J]=Along(S.Bones[J],Prev.Bones[J])/R.Dt;
                    R.Y[J]=Across(S.Bones[J],Prev.Bones[J])/R.Dt;
                    R.Rel[J]=R.X[J]-Along(S.Pelvis,Prev.Pelvis)/R.Dt;
                    R.Z[J]=(S.Bones[J].Z-Prev.Bones[J].Z)/R.Dt;
                }
                if (Last>=0 && (std::fabs(Angle(S.Yaw,StartYaw))>5.f ||
                    std::fabs(S.Speed-StartSpeed)>18.f)) R.Mask|=256u;
            }
            for (int J=0;J<2;++J)
            {
                const float Ankle=S.Bones[J*2].Z-S.Floor, Toe=S.Bones[J*2+1].Z-S.Floor;
                if (Toe< -6.f || Ankle<2.f) R.Mask|=512u;
                // Toe pivot may continue after the ankle rises. Never use
                // horizontal slip itself to decide whether a foot is planted.
                if (Foot[J].Active ? Toe<=4.f : (Toe<=.5f && Ankle<=12.f)) R.Low|=1u<<J;
                if (Toe<=2.5f && Ankle<=12.f) R.Flat|=1u<<J;
            }
            if (R.Mask || (R.Low==3u && !Foot[0].Active && !Foot[1].Active))
            {
                if (!R.Mask) R.Mask=1024u;
                ClearRun();
            }
            else
            {
                Distance+=R.Forward;
                for (int J=0;J<2;++J)
                {
                    const unsigned Bit=1u<<J;
                    FWindow& W=Foot[J];
                    const int A=J*2, T=A+1;
                    if (!(R.Low&Bit))
                    {
                        Armed[J]=true;
                        if (W.Active)
                        {
                            R.Closed[J]=W;
                            Lift[J]=S.Time;
                            W=FWindow();
                        }
                        continue;
                    }
                    if (!W.Active)
                    {
                        if (!Armed[J]) continue; // no partial window at trace start
                        Armed[J]=false;
                        W.Active=true;
                        W.Start=W.End=S.Time;
                        W.First=Id;
                        R.Land=J;
                        if (Last==1-J)
                        {
                            R.Step=S.Time-Landed[Last];
                            R.Length=Distance-SinceLand;
                            if (Landed[J]>=0.f) R.Cycle=S.Time-Landed[J];
                            if (Lift[J]>=0.f) R.Swing=S.Time-Lift[J];
                        }
                        else if (Last==J) Landed[1-J]=-1.f;
                        Landed[J]=S.Time;
                        Last=J;
                        SinceLand=Distance;
                        StartYaw=S.Yaw;
                        StartSpeed=S.Speed;
                    }
                    else
                    {
                        W.End=S.Time;
                        W.Travel+=R.Forward;
                        W.Toe+=R.X[T]*R.Dt;
                        W.Ankle+=R.X[A]*R.Dt;
                        W.Side+=R.Y[T]*R.Dt;
                        W.Path+=std::sqrt(R.X[T]*R.X[T]+R.Y[T]*R.Y[T])*R.Dt;
                        if ((R.Flat&Bit) && Prev.Bones[A].Z-Prev.Floor<=12.f &&
                            Prev.Bones[T].Z-Prev.Floor<=2.5f)
                        {
                            ++W.Flat;
                            W.FlatTime+=R.Dt;
                            W.FlatTravel+=R.Forward;
                            W.FlatToe+=R.X[T]*R.Dt;
                        }
                    }
                    ++W.Count;
                    if (S.Notify&Bit) ++W.Seen;
                    if (S.Notify==3u) ++W.Dual;
                }
            }
            Prev=S;
            Ready=true;
            return R;
        }
    };
}
