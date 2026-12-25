#pragma once
#include "CoreMinimal.h"

namespace SoccerLegSolveUC75
{
    // Solve in component space. Keep the knee on the original bend side.
    // A nearly straight leg gets a forward pole to avoid numerical flips.
    inline bool Solve(const FVector& Hip,const FVector& Knee,const FVector& Ankle,
        const FVector& Center,const FVector& Forward,float Cut,FVector& OutKnee,FVector& OutAnkle)
    {
        const FVector Upper=Knee-Hip,Lower=Ankle-Knee,Axis=Ankle-Hip;
        const float A=Upper.Size(),B=Lower.Size(),L=Axis.Size();
        if (!(A>1.f && B>1.f && L>1.f && Cut>0.f && Cut<=.10001f)) return false;
        const FVector Unit=Axis/L;
        FVector Pole=Upper-Unit*FVector::DotProduct(Upper,Unit);
        const FVector Front=Forward-Unit*FVector::DotProduct(Forward,Unit);
        if (Pole.SizeSquared()<1.f && Front.SizeSquared()>.01f) Pole=Front;
        const float Dx=-Cut*FVector::DotProduct(Ankle-Center,Forward);
        // Keep the original ankle height. If a target would require stretching
        // the leg, reduce the displacement instead of extending the bones.
        float Fraction=1.f;
        for (int It=0;It<10;++It)
        {
            OutAnkle=Ankle+Forward*(Dx*Fraction);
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
}
