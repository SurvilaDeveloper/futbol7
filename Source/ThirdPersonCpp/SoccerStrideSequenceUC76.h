#pragma once
#include "SoccerStrideTableUC754.h"
#include <cmath>

namespace SoccerStrideSequenceUC76
{
    using FPlan = SoccerStrideTableUC754::FPlan;
    struct FSequence
    {
        const FPlan* Plan=nullptr; // immutable UC754 static storage
        unsigned Order=0,Source=0,Ball=0;
        int Revision=-1,Leg=-1,Index=0;
        float AimX=0,AimY=0,AxisX=0,AxisY=0,X=0,Y=0,Start=0;
        float Local=0,Elapsed=0,Previous=1;
        bool Running() const { return Plan && Index<Plan->Count; }

        bool Begin(const FPlan* P,unsigned Command,unsigned Sample,int Support,int Kicker,float Side)
        {
            if (Running() || !Command || (Plan && Command==Order) || !P ||
                P->Count<2 || P->Count>4 || Kicker<0 || P->ExpectedKicker(Support)!=Kicker ||
                !(std::fabs(Side)<=30.f) || P->ActualMilliCm>=P->Count*217000) return false;
            *this=FSequence();
            Plan=P; Order=Command; Source=Sample; Leg=Support;
            return true;
        }

        // Integrate a linear entry ramp and a plateau. Their combined mean
        // is the tabulated rate. At 50% there is no headroom for a ramp.
        static float Area(float T,float Ramp,float From,float Peak)
        {
            if (T>=Ramp) return Peak*T+.5f*(From-Peak)*Ramp;
            return From*T+.5f*(Peak-From)*T*T/Ramp;
        }

        // Returns the average multiplier over the actual animation frame.
        // Time beyond the final step runs at natural cadence.
        float Advance(float Dt)
        {
            if (!Running()) return 1.f;
            if (!(Dt>0.f && Dt<=.080f)) { Index=Plan->Count; return 1.f; }
            float Left=Dt,Extra=0;
            while (Running() && Left>0.f)
            {
                const float Duration=Plan->StepMs(Index)*.001f;
                const float Rate=1.f/(1.f-.01f*Plan->CutPercent(Index));
                float Ramp=Index==0?.050f:.030f;
                if (Rate>Previous)
                    Ramp=std::fmin(Ramp,2.f*Duration*(2.f-Rate)/(2.f-Previous));
                if (Rate<Previous)
                    Ramp=std::fmin(Ramp,2.f*Duration*(Rate-1.f)/(Previous-1.f));
                const float Peak=(Rate*Duration-.5f*Ramp*Previous)/(Duration-.5f*Ramp);
                const float Remaining=Duration-Local;
                const float Slice=std::fmin(Left,Remaining);
                Extra+=Area(Local+Slice,Ramp,Previous,Peak)-Area(Local,Ramp,Previous,Peak)-Slice;
                Left-=Slice;
                Elapsed+=Slice;
                if (Slice>=Remaining) { ++Index; Local=0; Previous=Peak; }
                else Local+=Slice;
            }
            return std::fmax(1.f,std::fmin(2.f,1.f+Extra/Dt));
        }
    };
}
