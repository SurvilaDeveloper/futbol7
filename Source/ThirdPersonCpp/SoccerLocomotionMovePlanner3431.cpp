#include "SoccerLocomotionMovePlanner3431.h"
#include "SoccerTurnPlanner3422.h"
#include <initializer_list>

namespace SoccerLocomotionMovePlanner3431
{
    namespace
    {
        constexpr float StepSize=1.f/120.f;
        FVector Flat(FVector V) { V.Z=0.f; return V; }
        FVector Unit(FVector V) { V=Flat(V); const float S=V.Size(); return S>SMALL_NUMBER?V*(1.f/S):FVector::ZeroVector; }
        float Heading(const FVector& V) { return FMath::RadiansToDegrees(FMath::Atan2(V.Y,V.X)); }
        FVector Limit(const FVector& V,float Cap) { const float S=V.Size(); return S>Cap && S>SMALL_NUMBER?V*(Cap/S):V; }
        bool Nonnegative(float X) { return FMath::IsFinite(X) && X>=0.f; }
        // Approximation to walking braking, without collision, slopes or path following.
        FVector BrakeVelocity(const FInput& In,const FVector& V,float Dt)
        {
            const float Speed=V.Size();
            if (Speed<=SMALL_NUMBER) return FVector::ZeroVector;
            const float Next=FMath::Max(0.f,Speed-(In.Brake+In.BrakeFriction*Speed)*Dt);
            return V*(Next/Speed);
        }
        bool Better(const FCandidate& A,const FCandidate& B)
        {
            if (!A.bValid) return false;
            if (!B.bValid) return true;
            if (A.bNear!=B.bNear) return A.bNear;
            if (A.bNear && A.bBodyRisk!=B.bBodyRisk) return !A.bBodyRisk;
            return A.Score<B.Score;
        }
        struct FSlice
        {
            FVector Ball=FVector::ZeroVector;
            FVector Point[4]={FVector::ZeroVector,FVector::ZeroVector,FVector::ZeroVector,FVector::ZeroVector};
            float Adv[2]={0.f,0.f};
            bool Eligible[2]={false,false};
            bool bBall=false;
        };
        struct FSteerProbe3436
        {
            bool bEligible=false,bNear=false,bClear=false,bOutside=false;
        };
        FCandidate Evaluate(const FInput& In,const FCommand& C,const TArray<FSlice>& Slices,float Dt, FCandidate* Direct3435, float MinDirectTime3435, FSteerProbe3436* Probe)
        {
            FCandidate Best; Best.Command=C;
            FState State=Start(In);
            bool bPriorBody=false;
            const float LimitDistance=In.BallRadius+10.f;
            for (int32 I=0;I<Slices.Num();++I)
            {
                if (I>0) Step(In,C,Dt,State);
                const auto& S=Slices[I];
                if (!S.bBall) break;
                const float T=I*Dt;
                for (int32 Side=0;Side<2;++Side)
                {
                    if (!S.Eligible[Side]) continue;
                    const int32 J=2*Side;
                    const FVector F=MovePoint(In,State,S.Point[J]);
                    const FVector Toe=MovePoint(In,State,S.Point[J+1]);
                    const float D=SoccerTurnPlanner3422::SegmentDistance(S.Ball,F,Toe);
                    if (!FMath::IsFinite(D)) continue;
                    FCandidate Q; Q.Command=C; Q.Contact=State; Q.Time=T; Q.Distance=D;
                    Q.Side=Side; Q.Advance=S.Adv[Side]; Q.bValid=true;
                    Q.bNear=D<=LimitDistance; Q.bBodyRisk=bPriorBody;
                    // Prefer a feasible, earlier, low-risk encounter; otherwise rank near misses.
                    // Risk is only a capsule overlap proxy, not a prediction of real collision.
                    Q.Score=(Q.bNear?0.f:1000.f)+(Q.bBodyRisk?200.f:0.f)+D+40.f*T;
                    Q.Score+=.04f*FMath::Abs(YawDelta(In.Yaw,State.Yaw));
                    if (Better(Q,Best)) Best=Q;
                    if (Probe)
                    {
                        if (T>=.08f && T<=.30f)
                        {
                            Probe->bEligible=true;
                            Probe->bNear|=Q.bNear;
                            Probe->bClear|=Q.bNear && !Q.bBodyRisk;
                        }
                        else Probe->bOutside|=Q.bNear && !Q.bBodyRisk;
                    }
                    // Select among eligible samples, not just the global winner.
                    // The extra lead time allows the next game-thread tick to act.
                    if (Direct3435 && T>=MinDirectTime3435 && T<=.30f && Q.bNear && !Q.bBodyRisk &&
                        Better(Q,*Direct3435)) *Direct3435=Q;
                }
                // Check the 3D capsule axis (not an infinite horizontal cylinder). Do not
                // classify initial overlap or the contact sample itself as prior obstruction.
                if (I>0 && In.CapsuleRadius>0.f)
                {
                    const float Axis=FMath::Max(0.f,In.HalfHeight-In.CapsuleRadius);
                    const FVector A=State.Position+FVector(0,0,-Axis), B=State.Position+FVector(0,0,Axis);
                    bPriorBody |= SoccerTurnPlanner3422::SegmentDistance(S.Ball,A,B)<In.CapsuleRadius+In.BallRadius;
                }
            }
            return Best;
        }
    }
    bool ValidInput(const FInput& In)
    {
        return !In.Origin.ContainsNaN() && !In.Velocity.ContainsNaN() && !In.Acceleration.ContainsNaN() &&
            FMath::IsFinite(In.Yaw) && Nonnegative(In.MaxSpeed) && In.MaxSpeed>0.f &&
            Nonnegative(In.MinAnalogSpeed3437) && Nonnegative(In.MaxAcceleration) && Nonnegative(In.Brake) && Nonnegative(In.Friction) &&
            Nonnegative(In.BrakeFriction) && Nonnegative(In.TurnRate) && Nonnegative(In.CapsuleRadius) &&
            Nonnegative(In.HalfHeight) && In.HalfHeight>=In.CapsuleRadius && Nonnegative(In.BallRadius) && In.BallRadius>0.f;
    }
    float YawDelta(float A,float B)
    {
        float D=FMath::Fmod(B-A,360.f);
        if (D>180.f) D-=360.f;
        if (D<-180.f) D+=360.f;
        return D;
    }
    FVector RotateYaw(const FVector& V,float Degrees)
    {
        const float A=FMath::DegreesToRadians(Degrees), C=FMath::Cos(A), S=FMath::Sin(A);
        return FVector(C*V.X-S*V.Y,S*V.X+C*V.Y,V.Z);
    }
    FState Start(const FInput& In)
    {
        FState S; S.Position=In.Origin; S.Velocity=Flat(In.Velocity); S.Yaw=In.Yaw; return S;
    }
    void Step(const FInput& In,const FCommand& C,float Dt,FState& State)
    {
        if (Dt<=0.f || Dt>.05f || !FMath::IsFinite(Dt)) return;
        if (C.Mode==EMode::Constant) { State.Position+=State.Velocity*Dt; return; }
        const FVector Old=State.Velocity;
        FVector Dir=Unit(C.Direction);
        float Accel=In.MaxAcceleration;
        float Cap=In.MaxSpeed*FMath::Clamp(C.SpeedFraction,0.f,1.f);
        if (C.Mode==EMode::Steer && C.bAnalog3437)
        {
            // Approximate UE walking CalcVelocity with analog input: both
            // acceleration and input speed cap scale with input magnitude.
            // Above the cap, brake instead of clipping the current velocity.
            const float Fraction=FMath::Clamp(C.SpeedFraction,0.f,1.f);
            Accel*=Fraction;
            Cap=FMath::Max(Cap,In.MinAnalogSpeed3437);
            const float OldSpeed=Old.Size();
            if (OldSpeed>Cap*1.01f)
            {
                State.Velocity=BrakeVelocity(In,Old,Dt);
                if (State.Velocity.Size()<Cap && FVector::DotProduct(Dir,Old)>0.f)
                    State.Velocity=Old*(Cap/OldSpeed);
            }
            else
                State.Velocity=Old+(Dir*OldSpeed-Old)*FMath::Clamp(In.Friction*Dt,0.f,1.f);
            const float InputCap=FMath::Max(Cap,State.Velocity.Size());
            State.Velocity=Limit(State.Velocity+Dir*(Accel*Dt),InputCap);
        }
        else
        {
            if (C.Mode==EMode::Observed)
            {
                Dir=Unit(In.Acceleration);
                Accel=FMath::Min(In.MaxAcceleration,Flat(In.Acceleration).Size());
                // Actual analog-input cap is not available from this observer.
                Cap=In.MaxSpeed;
            }
            const bool bBrake=C.Mode==EMode::Brake || Accel<=SMALL_NUMBER || Dir.SizeSquared()<.5f;
            if (bBrake || Old.Size()>Cap+1.f)
            {
                State.Velocity=BrakeVelocity(In,Old,Dt);
            }
            else
            {
                // UE walking friction changes the direction of velocity before acceleration.
                State.Velocity=Old+(Dir*Old.Size()-Old)*FMath::Clamp(In.Friction*Dt,0.f,1.f);
                State.Velocity=Limit(State.Velocity+Dir*(Accel*Dt),Cap);
            }
        }
        State.Position+=(Old+State.Velocity)*(.5f*Dt);
        // Observed mode approximates orientation-to-movement only. The project also
        // has explicit SetActorRotation calls: those are not predicted from acceleration.
        if (Dir.SizeSquared()>.5f && (C.Mode!=EMode::Observed || In.bOrientToMovement))
        {
            const float D=YawDelta(State.Yaw,Heading(Dir));
            State.Yaw+=FMath::Clamp(D,-In.TurnRate*Dt,In.TurnRate*Dt);
        }
    }
    FState Simulate(const FInput& In,const FCommand& C,float T)
    {
        FState S=Start(In);
        if (!ValidInput(In) || !FMath::IsFinite(T) || T<=0.f || T>1.f) return S;
        const int32 N=FMath::Max(1,FMath::CeilToInt(T/StepSize));
        for (int32 I=0;I<N;++I) Step(In,C,T/N,S);
        return S;
    }
    FVector MovePoint(const FInput& In,const FState& State,const FVector& WorldAtOrigin)
    {
        return State.Position+RotateYaw(WorldAtOrigin-In.Origin,YawDelta(In.Yaw,State.Yaw));
    }
    FResult Search(const FInput& In,const FTransform& MeshWorld,float FloorZ,
        const TArray<SoccerLocomotionTiming342241::FWeightedClip>& Clips,
        const TArray<FSoccerBallTrajectorySample>& BallSamples,float Horizon,
        const FVector* DirectReference3435, bool bTryReduced3437)
    {
        FResult Result;
        if (!ValidInput(In) || Clips.Num()==0 || !FMath::IsFinite(FloorZ) || !FMath::IsFinite(Horizon) || Horizon<=0.f || Horizon>.6f) return Result;
        const int32 N=FMath::Max(1,FMath::CeilToInt(Horizon/StepSize));
        const float Dt=Horizon/N;
        const FVector Forward=RotateYaw(FVector(1,0,0),In.Yaw);
        TArray<FSlice> Slices;
        for (int32 I=0;I<=N;++I)
        {
            FSlice S;
            const float T=I*Dt;
            S.bBall=SoccerTurnPlanner3422::SampleBall(BallSamples,T,S.Ball);
            if (!S.bBall) break;
            SoccerLocomotionGeometry34224::FPose P,Prev;
            float L,R,PL,PR;
            if (SoccerLocomotionTiming342241::BlendPose(Clips,T,P,L,R) &&
                SoccerLocomotionTiming342241::BlendPose(Clips,T-StepSize,Prev,PL,PR))
            {
                for (int32 J=0;J<4;++J) S.Point[J]=MeshWorld.TransformPosition(P.Point[J]);
                for (int32 Side=0;Side<2;++Side)
                {
                    const int32 J=2*Side;
                    const FVector Old=MeshWorld.TransformPosition((Prev.Point[J]+Prev.Point[J+1])*.5f);
                    S.Adv[Side]=FVector::DotProduct((S.Point[J]+S.Point[J+1])*.5f-Old,Forward)/StepSize;
                    const float Height=FMath::Min(S.Point[J].Z,S.Point[J+1].Z)-FloorZ;
                    S.Eligible[Side]=(Side==0?L:R)>=.5f && S.Adv[Side]>=30.f && Height>=0.f && Height<=30.f;
                }
            }
            Slices.Add(S);
        }
        if (Slices.Num()<2) return Result;
        auto Add=[&](const FCommand& C)
        {
            FCandidate* Direct=nullptr;
            float MinDirectTime=0.f;
            if (DirectReference3435 && !DirectReference3435->IsNearlyZero())
            {
                if (C.Mode==EMode::Constant) Direct=&Result.DirectBase3435;
                else if (C.Mode==EMode::Observed) Direct=&Result.DirectObserved3435;
                else if (C.Mode==EMode::Steer && C.SpeedFraction>=.99f)
                {
                    const float Dot=FVector::DotProduct(Unit(C.Direction),Unit(*DirectReference3435));
                    if (Dot>=.9993908f) Direct=&Result.DirectPursuit3435; // <=2 degrees: normal pursuit
                    else if (Dot>=.9396926f) { Direct=&Result.Direct3435; MinDirectTime=.08f; }
                }
            }
            FSteerProbe3436 Probe;
            const bool bProbe=DirectReference3435 && !DirectReference3435->IsNearlyZero() && C.Mode==EMode::Steer;
            const auto Q=Evaluate(In,C,Slices,Dt,Direct,MinDirectTime,bProbe?&Probe:nullptr);
            if (bProbe)
            {
                auto& D=Result.Steer3436;
                const float Dot=FVector::DotProduct(Unit(C.Direction),Unit(*DirectReference3435));
                if (C.SpeedFraction>=.99f && Dot>=.9396926f && Dot<.9993908f)
                {
                    ++D.Bounded; D.Eligible+=Probe.bEligible?1:0; D.Near+=Probe.bNear?1:0;
                    D.Clear+=Probe.bClear?1:0; D.Outside+=Probe.bOutside?1:0;
                }
                else if (C.SpeedFraction<.99f && Dot>=.9396926f && Probe.bClear) ++D.ReducedClear;
                else if (C.SpeedFraction>=.99f && Dot<.9396926f && Probe.bClear) ++D.WideClear;
            }
            ++Result.Evaluated;
            if (Q.bValid) ++Result.Valid;
            if (Q.bNear) { ++Result.Near; if (!Q.bBodyRisk) ++Result.ClearNear; }
            if (Better(Q,Result.Best)) Result.Best=Q;
            return Q;
        };
        FCommand C;
        Result.Baseline=Add(C);
        C.Mode=EMode::Observed; C.Direction=Unit(In.Acceleration); Result.Observed=Add(C);
        // Candidate directions are discrete, not a navmesh path or optimal control solver.
        TArray<FVector> Directions;
        auto AddDirection=[&](const FVector& Raw)
        {
            const FVector D=Unit(Raw);
            if (D.SizeSquared()<.5f) return;
            for (const auto& Old:Directions) if (FVector::DotProduct(D,Old)>.998f) return;
            Directions.Add(D);
        };
        // Put the exact pursuit direction first: deduplication must not silently
        // replace it with a nearby candidate when testing the no-assist path.
        if (DirectReference3435) AddDirection(*DirectReference3435);
        AddDirection(Forward); AddDirection(In.Velocity); AddDirection(In.Acceleration);
        if (DirectReference3435)
            for (float Offset: {-15.f,15.f}) AddDirection(RotateYaw(*DirectReference3435,Offset));
        for (float T: {0.f,.15f,.30f,.45f})
        {
            FVector Ball;
            if (!SoccerTurnPlanner3422::SampleBall(BallSamples,FMath::Min(T,Horizon),Ball)) continue;
            const FVector D=Unit(Ball-In.Origin);
            for (float Offset: {-30.f,-15.f,0.f,15.f,30.f}) AddDirection(RotateYaw(D,Offset));
        }
        for (const auto& D:Directions)
        {
            C.Direction=D; C.Mode=EMode::Steer;
            for (float Fraction: {.5f,.75f,1.f}) { C.SpeedFraction=Fraction; Add(C); }
        }
        // Extra gameplay search uses the analog motion model only if the
        // normal and full-speed steering solutions fail. Keep BEST and old
        // diagnostic counts comparable. Reuse the sampled animation slices:
        // this is conditional on unchanged blend weights/phase rates.
        if (bTryReduced3437 && DirectReference3435 && !DirectReference3435->IsNearlyZero() &&
            !Result.Direct3435.bValid && !Result.DirectBase3435.bValid &&
            !Result.DirectObserved3435.bValid && !Result.DirectPursuit3435.bValid)
        {
            for (float Fraction: {.90f,.80f,.75f})
            {
                FCandidate BestAtFraction;
                for (const auto& D:Directions)
                {
                    if (FVector::DotProduct(D,Unit(*DirectReference3435))<.9396926f) continue;
                    FCommand Analog; Analog.Mode=EMode::Steer; Analog.Direction=D;
                    Analog.SpeedFraction=Fraction; Analog.bAnalog3437=true;
                    // If the analog floor erases the reduction it is not a useful candidate.
                    if (FMath::Max(In.MaxSpeed*Fraction,In.MinAnalogSpeed3437)>=In.MaxSpeed-1.f) continue;
                    ++Result.ReducedTested3437;
                    FCandidate Candidate;
                    Evaluate(In,Analog,Slices,Dt,&Candidate,.08f,nullptr);
                    if (Candidate.bValid) ++Result.ReducedValid3437;
                    if (Better(Candidate,BestAtFraction)) BestAtFraction=Candidate;
                }
                // Prefer the smallest sufficient intervention, not the most aggressive one.
                if (BestAtFraction.bValid) { Result.Reduced3437=BestAtFraction; break; }
            }
        }
        C.Mode=EMode::Brake; C.SpeedFraction=0.f; C.Direction=FVector::ZeroVector; Add(C);
        C.Direction=Unit(Slices.Last().Ball-In.Origin); if (C.Direction.SizeSquared()>.5f) Add(C);
        return Result;
    }
}
