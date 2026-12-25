#pragma once
#include "CoreMinimal.h"
#include "SoccerStrideDriveUC75.h"

namespace SoccerLegSolveUC75
{
    // Solve in component space. Keep the knee on the original bend side.
    // A nearly straight leg gets a forward pole to avoid numerical flips.
    inline bool Solve(const FVector& Hip,const FVector& Knee,const FVector& Ankle,
        const FVector& Center,const FVector& Forward,float Cut,FVector& OutKnee,FVector& OutAnkle,
        const FVector& Lowering=FVector::ZeroVector,bool Arm752=false)
    {
        const FVector Upper=Knee-Hip,Lower=Ankle-Knee,Axis=Ankle-Hip;
        const float A=Upper.Size(),B=Lower.Size(),L=Axis.Size();
        if (!(A>1.f && B>1.f && L>1.f && Cut>0.f && Cut<=SoccerStrideDriveUC75::MaxFixedCut)) return false;
        const FVector Unit=Axis/L;
        FVector Pole=Upper-Unit*FVector::DotProduct(Upper,Unit);
        const FVector Front=Forward-Unit*FVector::DotProduct(Forward,Unit);
        if (Pole.SizeSquared()<1.f && Front.SizeSquared()>.01f) Pole=Front*(Arm752?-1.f:1.f);
        const float Dx=-Cut*FVector::DotProduct(Ankle-Center,Forward);
        // Keep the horizontal target when vertical reach is limited. A rigid
        // end rotation moves the toe base by the same amount as the ankle.
        const FVector Horizontal=Forward*Dx;
        FVector Drop=Lowering;
        if (!Drop.IsNearlyZero() && (Axis+Horizontal+Drop).Size()>A+B)
        {
            float Lo=0.f,Hi=1.f;
            for (int N752=0;N752<12;++N752)
            {
                const float Mid=.5f*(Lo+Hi);
                if ((Axis+Horizontal+Drop*Mid).Size()<=A+B) Lo=Mid;
                else Hi=Mid;
            }
            Drop=Drop*Lo;
        }
        float Fraction=1.f;
        for (int It=0;It<10;++It)
        {
            OutAnkle=Ankle+(Horizontal+Drop)*Fraction;
            const FVector To=OutAnkle-Hip;
            const float D=To.Size();
            if (D>FMath::Abs(A-B)+.01f && D<=A+B)
            {
                const FVector N=To/D;
                const FVector Bend=(Pole-N*FVector::DotProduct(Pole,N)).GetSafeNormal();
                if (Bend.IsNearlyZero()) return false;
                const float Along=(A*A-B*B+D*D)/(2.f*D);
                const float Lift=FMath::Sqrt(FMath::Max(0.f,A*A-Along*Along));
                OutKnee=Hip+N*Along+Bend*Lift;
                return !OutKnee.ContainsNaN() && !OutAnkle.ContainsNaN();
            }
            Fraction*=.5f;
        }
        OutKnee=Knee;
        OutAnkle=Ankle;
        return true;
    }

    // Natural cycle minima in cm above capsule bottom, measured on the
    // unmodified player. Blend adjacent speeds without changing the low pose.
    inline float HandLow7521(float Speed,bool Right)
    {
        const float Walk=Right?82.98f:82.13f;
        const float Jog=Right?91.78f:86.69f;
        const float Run=Right?79.83f:75.34f;
        const float Sprint=Right?80.73f:76.36f;
        if (Speed<=216.f) return Walk;
        if (Speed<420.f) return Walk+(Jog-Walk)*((Speed-216.f)/204.f);
        if (Speed<720.f) return Jog+(Run-Jog)*((Speed-420.f)/300.f);
        if (Speed<960.f) return Run+(Sprint-Run)*((Speed-720.f)/240.f);
        return Sprint;
    }

    // Component space, unit-scale player. Arm chain starts at the shoulder.
    inline bool SolveBody752(const FVector& Root,const FVector& Joint,const FVector& End,
        const FVector& Toe,const FVector& Center,const FVector& Forward,const FVector& Up,
        const FVector& Floor,float Cut,bool IsArm,FVector& OutJoint,FVector& OutEnd,
        float Speed7521,bool Right7521)
    {
        if (IsArm)
        {
            const float LowZ=HandLow7521(Speed7521,Right7521);
            const float Rise=FMath::Max(0.f,FVector::DotProduct(End-Floor,Up)-LowZ);
            return Solve(Root,Joint,End,Root,Forward,Cut,OutJoint,OutEnd,Up*(-Cut*Rise),true);
        }

        // Heights relative to capsule bottom (cm). Never lower a planted toe.
        const float Lift=FMath::Max(0.f,FVector::DotProduct(End-Floor,Up)-7.f);
        const float ToeRoom=FMath::Max(0.f,FVector::DotProduct(Toe-Floor,Up)-2.5f);
        const float Down=FMath::Min(Lift*Cut,ToeRoom);
        return Solve(Root,Joint,End,Center,Forward,Cut,OutJoint,OutEnd,Up*(-Down));
    }
}
