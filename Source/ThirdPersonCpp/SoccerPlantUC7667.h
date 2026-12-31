#pragma once
#include <cmath>

// Independent of Unreal objects. Distances in cm, montage cursor in ms.
namespace SoccerPlantUC7667
{
    inline float Smooth(float X)
    {
        const float T=std::fmax(0.f,std::fmin(1.f,X));
        return T*T*(3.f-2.f*T);
    }
    inline float Weight(int Profile,float Start,float Cursor)
    {
        if (Profile<0 || Profile>=6 || !(Start>0.f && Start<=55.f && Cursor>=Start)) return 0.f;
        const float Release=Profile>=4?100.f:115.f;
        const float End=Profile>=4?145.f:185.f;
        return Smooth((Cursor-Start)/24.f)*Smooth((End-Cursor)/(End-Release));
    }
    inline float Shift(float Error,float Height,float Alpha)
    {
        // Allow 1 cm of natural horizontal motion. Fade near lift-off.
        if (!(Error>1.f && Error<24.f && std::fabs(Height)<6.f && Alpha>0.f && Alpha<=1.f)) return 0.f;
        return Alpha*std::fmin(9.f,Error-1.f)*Smooth((6.f-std::fabs(Height))/2.f)*
            Smooth((24.f-Error)/6.f);
    }

    // Two rigid links, original knee plane, no stretch. Shorten an infeasible
    // translation instead of projecting the ankle vertically onto a sphere.
    template<class V>
    bool Solve(const V& Hip,const V& Knee,const V& Ankle,const V& Delta,V& OutKnee,V& OutAnkle,bool StrikerLift=false)
    {
        const V Upper=Knee-Hip,Lower=Ankle-Knee,Axis=Ankle-Hip;
        const float A=Upper.Size(),B=Lower.Size(),L=Axis.Size();
        if (!(A>1.f && B>1.f && L>1.f && Delta.Size()>.001f && Delta.Size()<=(StrikerLift?16.77f:9.001f))) return false;
        const V U=Axis/L;
        const V Pole=Upper-U*V::DotProduct(Upper,U);
        if (!(Pole.Size()>.5f)) return false;
        const auto Try=[&](float Fraction)
        {
            const V Target=Ankle+Delta*Fraction;
            const V To=Target-Hip;
            const float D=To.Size();
            if (!(D>std::fabs(A-B)+.01f && D<A+B-.001f)) return false;
            const V N=To/D;
            const V Bend=(Pole-N*V::DotProduct(Pole,N)).GetSafeNormal();
            if (Bend.IsNearlyZero()) return false;
            const float Along=(A*A-B*B+D*D)/(2.f*D);
            const float Lift=std::sqrt(std::fmax(0.f,A*A-Along*Along));
            const V Joint=Hip+N*Along+Bend*Lift;
            // Keep support at 12 degrees. Allow 20 only during an elevated strike.
            const float Limit=StrikerLift?.93969262f:.9781476f;
            if (Joint.ContainsNaN() || Target.ContainsNaN() ||
                V::DotProduct(Joint-Hip,Upper)<Limit*A*A ||
                V::DotProduct(Target-Joint,Lower)<Limit*B*B) return false;
            OutKnee=Joint;
            OutAnkle=Target;
            return true;
        };
        if (Try(1.f)) return true;
        float Lo=0.f,Hi=1.f;
        for (int I=0;I<10;++I)
        {
            const float Mid=.5f*(Lo+Hi);
            if (Try(Mid)) Lo=Mid; else Hi=Mid;
        }
        return Lo*Delta.Size()>.01f;
    }
}
