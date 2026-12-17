#pragma once

#include <cmath>
#include <initializer_list>

// Pure, bounded launch-shadow model. No engine writes or gameplay decisions.
// Units: centimetres, seconds. Capsule axis already includes its rotation.
namespace SoccerSelfContactAuditUC65
{
    inline float Min(float A,float B) { return A<B?A:B; }
    inline float Max(float A,float B) { return A>B?A:B; }
    inline float Clamp(float V,float A,float B) { return Max(A,Min(B,V)); }

    struct V
    {
        float X=0.f,Y=0.f,Z=0.f;
        V()=default;
        V(float InX,float InY,float InZ):X(InX),Y(InY),Z(InZ) {}
        V operator+(const V& B) const { return V(X+B.X,Y+B.Y,Z+B.Z); }
        V operator-(const V& B) const { return V(X-B.X,Y-B.Y,Z-B.Z); }
        V operator*(float S) const { return V(X*S,Y*S,Z*S); }
        float Dot(const V& B) const { return X*B.X+Y*B.Y+Z*B.Z; }
        float Size2() const { return Dot(*this); }
        float Size() const { return std::sqrt(Size2()); }
        bool Finite() const { return std::isfinite(X)&&std::isfinite(Y)&&std::isfinite(Z); }
    };
    inline V Lerp(const V& A,const V& B,float T) { return A+(B-A)*T; }

    struct FInput
    {
        V Ball,Velocity,AxisA,AxisB,PlayerVelocity;
        float Radius=0.f, GroundZ=0.f,Gravity=-980.f,GroundDrag=0.f,AirDrag=0.f;
        float GroundDistance=25.f,GroundVerticalSpeed=100.f,GroundBounce=.42f;
        float MinSpeed=900.f,MinApproach=80.f;
        bool bGroundKnown=false;
        bool Valid() const
        {
            return Ball.Finite()&&Velocity.Finite()&&AxisA.Finite()&&AxisB.Finite()&&PlayerVelocity.Finite()&&
                std::isfinite(Radius)&&Radius>0.f&&std::isfinite(GroundZ)&&std::isfinite(Gravity)&&
                std::isfinite(GroundDrag)&&std::isfinite(AirDrag)&&std::isfinite(GroundDistance)&&
                std::isfinite(GroundVerticalSpeed)&&std::isfinite(GroundBounce)&&
                std::isfinite(MinSpeed)&&std::isfinite(MinApproach);
        }
    };
    inline float Horizon() { return .15f; }
    inline V CapsuleNormalVector(const FInput& I,const V& P)
    {
        const V D=I.AxisB-I.AxisA;
        const float T=D.Size2()>1.e-8f?Clamp((P-I.AxisA).Dot(D)/D.Size2(),0.f,1.f):0.f;
        return P-(I.AxisA+D*T);
    }
    inline float Clearance(const FInput& I,const V& P) { return CapsuleNormalVector(I,P).Size()-I.Radius; }

    inline void Advance(const FInput& I,V& P,V& Velocity,float Dt)
    {
        const bool bNear=I.bGroundKnown&&P.Z-I.GroundZ<=Max(0.f,I.GroundDistance);
        const bool bRolling=bNear&&std::abs(Velocity.Z)<=Max(0.f,I.GroundVerticalSpeed);
        Velocity.Z+=I.Gravity*Dt;
        Velocity=Velocity*std::exp(-Max(0.f,bRolling?I.GroundDrag:I.AirDrag)*Dt);
        P=P+Velocity*Dt;
        if (I.bGroundKnown&&P.Z<I.GroundZ)
        {
            P.Z=I.GroundZ;
            if (Velocity.Z<0.f)
                Velocity.Z=std::abs(Velocity.Z)>Max(0.f,I.GroundVerticalSpeed)?
                    -Velocity.Z*Clamp(I.GroundBounce,0.f,1.f):0.f;
        }
    }
    struct FPrediction
    {
        bool bValid=false,bInitialOverlap=false,bGeometry=false,bEligible=false;
        float InitialClearance=0.f,MinClearance=0.f,GeometryTime=-1.f,HitTime=-1.f;
        float Approach=0.f,HitSpeed=0.f;
        V EndBall;
    };

    inline FPrediction Predict(const FInput& I,bool bMoving)
    {
        FPrediction R;
        if (!I.Valid()) return R;
        R.bValid=true;
        const V PlayerVelocity=bMoving?I.PlayerVelocity:V();
        R.InitialClearance=R.MinClearance=Clearance(I,I.Ball);
        R.bInitialOverlap=R.InitialClearance<=0.f;
        V P=I.Ball, Velocity=I.Velocity;
        constexpr int Steps=15;
        const float Dt=Horizon()/Steps;
        for (int N=0;N<Steps;++N)
        {
            const float T=N*Dt;
            const V A=P-PlayerVelocity*T;
            Advance(I,P,Velocity,Dt);
            const V B=P-PlayerVelocity*(T+Dt);
            // Convex squared distance along each chord, including rounded caps.
            // An overlap at chord start cannot create a new entry (as in the
            // passive solver); a later exit/re-entry may still be detected.
            const float Start=Clearance(I,A);
            float Left=0.f,Right=1.f;
            for (int J=0;J<15;++J)
            {
                const float U=(2.f*Left+Right)/3.f,W=(Left+2.f*Right)/3.f;
                if (Clearance(I,Lerp(A,B,U))<=Clearance(I,Lerp(A,B,W))) Right=W;
                else Left=U;
            }
            float At=(Left+Right)*.5f, Low=Clearance(I,Lerp(A,B,At));
            const float End=Clearance(I,B);
            if (End<Low) { At=1.f; Low=End; }
            R.MinClearance=Min(R.MinClearance,Min(Start,Low));
            if (Start<=0.f||Low>0.f) continue;
            Left=0.f;Right=At;
            for (int J=0;J<17;++J)
            {
                const float Mid=(Left+Right)*.5f;
                if (Clearance(I,Lerp(A,B,Mid))<=0.f) Right=Mid;
                else Left=Mid;
            }
            const float HitT=T+Right*Dt;
            const V Normal=CapsuleNormalVector(I,Lerp(A,B,Right));
            const float NormLen=Normal.Size();
            const float Approach=NormLen>1.e-6f?-(Velocity-PlayerVelocity).Dot(Normal)*(1.f/NormLen):0.f;
            if (!R.bGeometry)
            {
                R.bGeometry=true;R.GeometryTime=HitT;R.Approach=Approach;R.HitSpeed=Velocity.Size();
            }
            if (!R.bEligible&&Velocity.Size()>=Max(0.f,I.MinSpeed)&&Approach>=Max(0.f,I.MinApproach))
            {
                R.bEligible=true;R.HitTime=HitT;
                R.Approach=Approach;R.HitSpeed=Velocity.Size();
            }
        }
        R.EndBall=P;
        return R;
    }

    // These are geometric alternatives ONLY: no assertion that the foot,
    // intended target or animation can achieve the alternative.
    struct FAlternatives
    {
        bool bEvaluated=false,bAngleFound=false,bShiftFound=false;
        float AngleDeg=0.f,AngleClearance=0.f,ShiftCm=0.f,ShiftClearance=0.f;
    };
    inline FAlternatives Alternatives(const FInput& I,const FPrediction& Original)
    {
        FAlternatives R;
        if (!Original.bValid||(!Original.bGeometry&&!Original.bInitialOverlap)) return R;
        const float SpeedXY=std::sqrt(I.Velocity.X*I.Velocity.X+I.Velocity.Y*I.Velocity.Y);
        if (SpeedXY<1.f) return R;
        R.bEvaluated=true;
        const bool bMove=true;
        const V Side(-I.Velocity.Y/SpeedXY,I.Velocity.X/SpeedXY,0.f);
        for (float Angle : {15.f,30.f,45.f,60.f,90.f})
        {
            for (float Sign : {-1.f,1.f})
            {
                FInput A=I;
                const float Rad=Sign*Angle*0.017453292519943295f;
                A.Velocity=V(I.Velocity.X*std::cos(Rad)-I.Velocity.Y*std::sin(Rad),
                    I.Velocity.X*std::sin(Rad)+I.Velocity.Y*std::cos(Rad),I.Velocity.Z);
                const auto P=Predict(A,bMove);
                if (P.bValid&&!P.bInitialOverlap&&!P.bGeometry&&P.MinClearance>=1.f&&
                    (!R.bAngleFound||P.MinClearance>R.AngleClearance))
                { R.bAngleFound=true;R.AngleDeg=Sign*Angle;R.AngleClearance=P.MinClearance; }
            }
            if (R.bAngleFound) break;
        }
        for (float Shift : {10.f,20.f,30.f,40.f})
        {
            for (float Sign : {-1.f,1.f})
            {
                FInput A=I;
                A.AxisA=A.AxisA+Side*(Sign*Shift);A.AxisB=A.AxisB+Side*(Sign*Shift);
                const auto P=Predict(A,bMove);
                if (P.bValid&&!P.bInitialOverlap&&!P.bGeometry&&P.MinClearance>=1.f&&
                    (!R.bShiftFound||P.MinClearance>R.ShiftClearance))
                { R.bShiftFound=true;R.ShiftCm=Sign*Shift;R.ShiftClearance=P.MinClearance; }
            }
            if (R.bShiftFound) break;
        }
        return R;
    }
    inline V BallAt(const FInput& I,float T)
    {
        V P=I.Ball,Velocity=I.Velocity;
        T=Clamp(T,0.f,Horizon());
        for (int N=0;N<15&&T>1.e-6f;++N)
        { const float Dt=Min(.01f,T); Advance(I,P,Velocity,Dt); T-=Dt; }
        return P;
    }
}
