#pragma once
#include <cmath>

namespace SoccerStrideDriveUC75
{
    constexpr float MaxFixedCut = .50f; // UC7.5.1 spatial and cadence ceiling for Mode 1.

    struct FDrive
    {
        int Mode=0;
        float Amount=0.f,Goal=0.f,Base=1.f,Extra=1.f;
        float RampStart=0.f,RampGoal=0.f,RampTime=0.f;
        bool Seen=false,Connected=false;
        unsigned Ball=0,Order=0;
        int Revision=-1,Option=0;
        float TargetX=0,TargetY=0,Until=-1.f;
        bool ReadyToArm(unsigned NewOrder,int Rev,float X,float Y) const
        {
            return Mode==2 && Connected && Amount==0.f && Until<0.f &&
                (!Ball || Order!=NewOrder || Rev!=Revision ||
                std::fabs(TargetX-X)>1.f || std::fabs(TargetY-Y)>1.f);
        }
        void Arm(unsigned Id,unsigned NewOrder,int Rev,float X,float Y,float End,int Pick)
        {
            Ball=Id;Order=NewOrder;Revision=Rev;TargetX=X;TargetY=Y;Until=End;Option=Pick;
        }
        void Tick(int NewMode,float Percent,bool Sync,bool Allowed,float Dt,bool Active)
        {
            Connected=Seen; Seen=false;
            if (NewMode!=Mode)
            {
                Until=-1.f;Ball=0;Option=0;Amount=0.f;RampStart=RampGoal=RampTime=0.f;Mode=NewMode;
            }
            if (!Active || !Allowed || !Connected) Until=-1.f;
            Goal=0.f;
            if (Allowed && Connected && Mode==1 && std::isfinite(Percent))
                Goal=Percent<=0.f?0.f:(Percent>=100.f*MaxFixedCut?MaxFixedCut:Percent/100.f);
            if (Allowed && Connected && Mode==2 && Until>=0.f)
                Goal=Option==1?.025f:.05f;
            if (!Allowed || !Connected || (Mode!=1 && Mode!=2))
                Amount=RampStart=RampGoal=RampTime=0.f;
            else if (Mode==1 && Dt>0.f && std::isfinite(Dt))
            {
                if (Goal!=RampGoal)
                {
                    RampStart=Amount;
                    RampGoal=Goal;
                    RampTime=0.f;
                }
                RampTime+=Dt;
                const float T=RampTime/.25f;
                Amount=T>=1.f?Goal:RampStart+(Goal-RampStart)*(T*T*(3.f-2.f*T));
            }
            else if (Dt>0.f && std::isfinite(Dt))
            {
                const float Step=Dt*(.05f/.060f);
                const float Diff=Goal-Amount;
                Amount=std::fabs(Diff)<=Step?Goal:Amount+(Diff>0.f?Step:-Step);
            }
            Extra=Sync?1.f/(1.f-Amount):1.f;
        }
    };
}
