#include "SoccerTurnApproachPlanner343101.h"
#include "SoccerTurnPhysics341.h"

namespace SoccerTurnApproachPlanner343101
{
    namespace Loco = SoccerLocomotionMovePlanner3431;
    namespace Turn = SoccerTurnPlanner3422;

    bool SampleGround(const TArray<FSoccerBallTrajectorySample>& Samples, float T, FVector& Out)
    {
        if (!FMath::IsFinite(T) || T < 0.f || Samples.Num() < 2 || T < Samples[0].TimeFromNow - .0001f) return false;
        for (int32 I=0; I<Samples.Num(); ++I)
        {
            const auto& S=Samples[I];
            if (!FMath::IsFinite(S.TimeFromNow) || S.Location.ContainsNaN() || S.bTrajectoryTerminated ||
                S.bHitObstacle || S.bAfterBounce || !S.bNearGround) return false;
            if (T <= S.TimeFromNow + .0001f)
            {
                if (I==0) { Out=S.Location; return true; }
                const auto& Prev=Samples[I-1];
                const float Span=S.TimeFromNow-Prev.TimeFromNow;
                if (Span<=KINDA_SMALL_NUMBER) return false;
                Out=FMath::Lerp(Prev.Location,S.Location,FMath::Clamp((T-Prev.TimeFromNow)/Span,0.f,1.f));
                return !Out.ContainsNaN();
            }
            if (S.bBallStopped) { Out=S.Location; return true; }
        }
        return false;
    }

    static bool SpeedInFamily343104(const FInput& In, float Speed)
    {
        return FMath::IsFinite(Speed) && Speed>=In.MinSpeed &&
            (In.MaxSpeedExclusive343104==0.f || Speed<In.MaxSpeedExclusive343104);
    }
    static float MinFraction343104(const FInput& In)
    {
        return In.MaxSpeedExclusive343104>0.f?.1f:.899f;
    }
    static int32 Fractions343104(const FInput& In, float (&Out)[6])
    {
        Out[0]=1.f; Out[1]=.9f; Out[2]=.8f; Out[3]=.7f;
        if (In.MaxSpeedExclusive343104<=0.f)
            // Only these two fractions can actually reserve a Fast Run.
            return In.bPredictivePreparationUC54?2:4;
        const float High=FMath::Min(In.MaxSpeedExclusive343104-1.f,In.Move.MaxSpeed);
        if (High<In.MinSpeed || In.Move.MaxSpeed<=0.f) return 4;
        const float Span=High-In.MinSpeed;
        const float Speeds[]={High-.10f*Span,High-.35f*Span,High-.60f*Span,High-.85f*Span};
        for (int32 I=0; I<4; ++I) Out[I]=FMath::Clamp(Speeds[I]/In.Move.MaxSpeed,.1f,1.f);
        int32 Count=4;
        if (In.bFrameAlignedFirstNormal34310538523 || In.bPredictivePreparationUC54)
        {
            // Retain the old interior candidates and include the actual cap
            // and current speed if distinct. No speed-family limit changes.
            const float Current=FMath::Clamp(In.Move.Velocity.Size2D(),In.MinSpeed,High);
            for (float Speed : {High,Current})
            {
                const float F=FMath::Clamp(Speed/In.Move.MaxSpeed,.1f,1.f);
                bool bDuplicate=false;
                for (int32 I=0;I<Count;++I) bDuplicate|=FMath::Abs(Out[I]-F)<.001f;
                if (!bDuplicate) Out[Count++]=F;
            }
        }
        return Count;
    }

    FResult Search(const FInput& In, const TArray<FSoccerBallTrajectorySample>& Samples,
        const FVector* FixedCommand, float FixedFraction, float FixedWait)
    {
        FResult R;
        if (In.bFrameContactUC51 && (!In.bFullContactWindow343105385 || !In.SampleFeetUC51)) return R;
        if (In.bPredictivePreparationUC54 && (!In.bFrameContactUC51 ||
            !FMath::IsFinite(In.PhysicalReachUC53) || In.PhysicalReachUC53<In.Reach ||
            !FMath::IsFinite(In.Turn.Frame) || In.Turn.Frame<.008f)) return R;
        if (FixedCommand && (FixedCommand->ContainsNaN() || FixedCommand->IsNearlyZero() ||
            !FMath::IsFinite(FixedFraction) || FixedFraction<MinFraction343104(In) || FixedFraction>1.f ||
            !FMath::IsFinite(FixedWait) || FixedWait<0.f || FixedWait>.20f)) return R;
        if (!Loco::ValidInput(In.Move) || In.Target.ContainsNaN() || In.Turn.Actor.ContainsNaN() ||
            !FMath::IsFinite(In.Turn.AuthoredHit) || In.Turn.AuthoredHit<=0.f || In.Turn.AuthoredHit>.60f ||
            !FMath::IsFinite(In.Turn.AuthoredDuration) || In.Turn.AuthoredDuration<In.Turn.AuthoredHit ||
            !FMath::IsFinite(In.Turn.Frame) || In.Turn.Frame<=0.f || In.Turn.Frame>.08f ||
            !FMath::IsFinite(In.Turn.MaxRate) || !FMath::IsFinite(In.Turn.ContactDistance) ||
            In.Turn.ContactDistance<=0.f || Samples.Num()<2) return R;
        const float Params[]={In.MinSpeed,In.MaxSpeedExclusive343104,In.MinAngle,In.HardAngle,In.StartReach,In.Reach,
            In.MinHeight,In.MaxHeight,In.RearTolerance,In.Lateral,In.ReferenceAngle,
            In.Turn.Brake,In.Turn.QuickTime,In.Turn.QuickDegrees,In.Turn.Agility};
        for (float Param:Params) if (!FMath::IsFinite(Param)) return R;
        if (In.MinSpeed<=0.f || In.MaxSpeedExclusive343104<0.f ||
            (In.MaxSpeedExclusive343104>0.f && In.MaxSpeedExclusive343104<=In.MinSpeed) || In.MinAngle<0.f || In.HardAngle<In.MinAngle ||
            In.HardAngle>180.f || In.StartReach<In.Reach || In.Reach<=0.f || In.MinHeight>In.MaxHeight ||
            In.RearTolerance<0.f || In.Lateral<=0.f || In.Turn.Brake<0.f || In.Turn.QuickTime<0.f ||
            In.Turn.QuickDegrees<0.f || In.Turn.Agility<=0.f) return R;
        const FVector Incoming=In.Move.Velocity.GetSafeNormal2D();
        if (Incoming.IsNearlyZero() || !SpeedInFamily343104(In,In.Move.Velocity.Size2D())) return R;
        for (const FVector& Foot : In.Turn.Feet) if (Foot.ContainsNaN()) return R;
        const float Floor=In.Move.Origin.Z-In.Move.HalfHeight;
        const float MaxRate=FMath::Clamp(In.Turn.MaxRate,1.f,2.1f);
        const int32 RateSteps=FMath::Max(0,FMath::CeilToInt((MaxRate-1.f)*10.f-.0001f));
        const float Offsets[]={0.f,-10.f,10.f,-20.f,20.f,-5.f,5.f,-15.f,15.f};
        const int32 OffsetCount=(In.bFrameAlignedFirstNormal34310538523 || In.bPredictivePreparationUC54)?9:5;
        float Fractions[6]; const int32 FractionCount=Fractions343104(In,Fractions);
        float Waits[19]={.05f,.10f,.15f,.20f};
        int32 WaitCount=4;
        if (In.bFrameAlignedFirstNormal34310538523 || In.bPredictivePreparationUC54)
        {
            // Match FComponent::Timing at reservation creation. No extension
            // of the existing 150 ms maximum executable preparation. Bound
            // the search even if a different caller supplies a tiny frame.
            WaitCount=0;
            const int32 Frames=FMath::Min(19,FMath::FloorToInt(.1501f/FMath::Max(.008f,In.Turn.Frame)));
            for (int32 N=1;N<=Frames;++N) Waits[WaitCount++]=N*In.Turn.Frame;
        }
        auto Reject=[&](EReject Why,bool bImmediate)
        {
            ++R.Rejected[static_cast<int32>(Why)];
            if (bImmediate) ++R.ImmediateRejected[static_cast<int32>(Why)];
        };
        auto Evaluate=[&](const Loco::FState& State, float Wait, float Offset, float Fraction, const FVector& Command)
        {
            const bool bImmediate=Wait<=0.f;
            const bool bPreparedUC52=In.bPreparedFrameUC52 &&
                (!bImmediate || In.bPreparationAppliedUC52);
            FVector AtStart;
            if (!SampleGround(Samples,Wait,AtStart)) { Reject(EReject::Path,bImmediate); return; }
            const float Speed=State.Velocity.Size2D();
            const FVector VelocityDir=State.Velocity.GetSafeNormal2D();
            if (!SpeedInFamily343104(In,Speed) || VelocityDir.IsNearlyZero()) { Reject(EReject::Speed,bImmediate); return; }
            const FVector Direction=(In.Target-AtStart).GetSafeNormal2D();
            if (Direction.IsNearlyZero()) { Reject(EReject::Family,bImmediate); return; }
            const float Angle=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(VelocityDir,Direction),-1.f,1.f)));
            const bool bRight=FVector::CrossProduct(VelocityDir,Direction).Z>0.f;
            // Do not silently use the wrong montage after changing approach direction.
            if (Angle<In.MinAngle || (Angle>=In.HardAngle)!=(In.ReferenceAngle>=In.HardAngle) || bRight!=In.bReferenceRight)
                { Reject(EReject::Family,bImmediate); return; }
            const float StartDistance=FVector::Dist2D(AtStart,State.Position);
            // A future start is useful only if it can pass the adapter's
            // existing live physical gate then, as well as all five later
            // foot/contact samples. Never widen the planning envelope.
            if (In.bPredictivePreparationUC54 && !bImmediate &&
                !SoccerTurnPhysics341::WithinEnvelope(StartDistance,AtStart.Z-Floor,
                    In.PhysicalReachUC53,In.MinHeight,In.MaxHeight))
            {
                ++R.PrepStartRejectUC54;
                Reject(EReject::Start,false); return;
            }
            const FVector ToBall=(AtStart-State.Position).GetSafeNormal2D();
            const FVector Forward=Loco::RotateYaw(FVector(1.f,0.f,0.f),State.Yaw);
            if (StartDistance>In.StartReach || ToBall.IsNearlyZero() ||
                FVector::DotProduct(VelocityDir,ToBall)<.75f || FVector::DotProduct(VelocityDir,Forward)<.82f)
                { Reject(EReject::Start,bImmediate); return; }
            Turn::FInput T=In.Turn;
            T.Actor=FTransform(FRotator(0.f,State.Yaw,0.f),State.Position,In.Turn.Actor.GetScale3D());
            T.Velocity=State.Velocity; T.Direction=Direction;
            const FVector Right=FVector::CrossProduct(FVector::UpVector,Direction).GetSafeNormal();
            for (int32 Step=0; Step<=RateSteps; ++Step)
            {
                const float Rate=Step==RateSteps ? MaxRate : FMath::Min(MaxRate,1.f+.1f*Step);
                ++R.Tested;
                Turn::FCandidate C;
                C.Rate=Rate; C.Hit=T.AuthoredHit/Rate; C.Wait=0.f;
                C.BrakeTime=SoccerTurnPhysics341::BrakeDuration(T.Brake,C.Hit,T.bSyncBrakeToContact3431053852);
                C.BrakeReference3431053852=T.bSyncBrakeToContact3431053852?
                    SoccerTurnPhysics341::BrakeDuration(T.Brake,C.Hit):0.f;
                if (C.Hit+T.Frame>T.AuthoredDuration/Rate) { Reject(EReject::Time,bImmediate); continue; }
                // UC5.1 uses a physical elapsed clock for displacement and
                // ball trajectory, and a world clock for commanded yaw/speed.
                // Non-opt-in callers use precisely their previous prediction.
                const auto ContactPlayer=[&](float LocalTime)
                {
                    if (!In.bFrameContactUC51)
                    {
                        if (In.bHumanFrameContactUC61 && In.HumanFrameModelUC61.IsValid())
                        {
                            const float Travel=SoccerTurnFramePredictionUC55::HumanDistanceUC6(
                                T.Velocity.Size2D(),LocalTime,C.BrakeTime,T.bStrong,
                                C.BrakeReference3431053852,In.HumanFrameModelUC61,false);
                            return T.Actor.GetLocation()+T.Velocity.GetSafeNormal2D()*Travel;
                        }
                        return Turn::PredictPlayer(T,C,LocalTime);
                    }
                    const float Travel=In.bFrameContactUC55?
                        SoccerTurnFramePredictionUC55::DistanceUC551(T.Velocity.Size2D(),LocalTime,C.BrakeTime,
                            T.bStrong,T.Frame,In.FrameModelUC55,bPreparedUC52):
                        SoccerTurnPhysics341::FrameBrakeDistanceUC52(T.Velocity.Size2D(),LocalTime,C.BrakeTime,T.bStrong,T.Frame,bPreparedUC52);
                    return T.Actor.GetLocation()+T.Velocity.GetSafeNormal2D()*Travel;
                };
                const auto ContactWorldTime=[&](float LocalTime)
                {
                    return In.bFrameContactUC51?SoccerTurnPhysics341::ContactWorldClockUC51(LocalTime,C.Hit,T.Frame):LocalTime;
                };
                float Worst[2]={0.f,0.f}, WorstReach=0.f;
                EReject Why=EReject::None;
                int32 FirstReachSampleUC53=0;
                // No swapping the selected foot between samples. UC5.1
                // samples the actual authored pose after the marker instead
                // of freezing the marker geometry for all five times.
                for (int32 K=In.bFullContactWindow343105385?-2:0; K<3; ++K)
                {
                    const float LocalTime=FMath::Max(0.f,C.Hit+T.Frame*.5f*K);
                    FVector Ball;
                    if (!SampleGround(Samples,Wait+LocalTime,Ball)) { Why=EReject::Path; break; }
                    const FVector P=ContactPlayer(LocalTime);
                    const float H=Ball.Z-Floor;
                    const FVector Rel=Ball-P;
                    WorstReach=FMath::Max(WorstReach,Rel.Size2D());
                    if (H<In.MinHeight || H>In.MaxHeight) { Why=EReject::Height; break; }
                    if (WorstReach>In.Reach) { Why=EReject::Reach; FirstReachSampleUC53=K; break; }
                    if (In.bDirectional && (FVector::DotProduct(Rel,Direction)<-In.RearTolerance ||
                        FMath::Abs(FVector::DotProduct(Rel,Right))>FMath::Min(In.Reach,In.Lateral)))
                        { Why=EReject::Direction; break; }
                    const FTransform Pose(FRotator(0.f,Turn::PredictYaw(T,C,ContactWorldTime(LocalTime)),0.f),P,T.Actor.GetScale3D());
                    FContactPoseUC51 SampledPose;
                    const FVector* LocalFeet=T.Feet;
                    if (In.bFrameContactUC51)
                    {
                        const float PoseOffsetUC51=SoccerTurnPhysics341::ContactPoseOffsetUC51(LocalTime,C.Hit,Rate);
                        if (PoseOffsetUC51>1.e-5f)
                        {
                            if (!In.SampleFeetUC51(PoseOffsetUC51,SampledPose)) { Why=EReject::PoseUC51; break; }
                            LocalFeet=SampledPose.Feet;
                        }
                    }
                    else if (In.bHumanDynamicPoseUC62 && In.bHumanFrameContactUC61 && In.HumanFrameModelUC61.IsValid())
                    {
                        // Same human clock and sample times as UC6.1. Only
                        // substitute the source foot/toe geometry, not yaw,
                        // motion, the ball trajectory or the contact limit.
                        const float PoseOffsetUC62=(LocalTime-C.Hit)*Rate;
                        if (FMath::Abs(PoseOffsetUC62)>1.e-5f)
                        {
                            if (!In.SampleHumanFeetUC62 || !In.SampleHumanFeetUC62(PoseOffsetUC62,SampledPose))
                                { Why=EReject::PoseUC51; break; }
                            for (const FVector& FootUC62 : SampledPose.Feet)
                                if (FootUC62.ContainsNaN()) { Why=EReject::PoseUC51; break; }
                            if (Why!=EReject::None) break;
                            LocalFeet=SampledPose.Feet;
                        }
                    }
                    for (int32 Side=0; Side<2; ++Side)
                    {
                        const float D=Turn::SegmentDistance(Ball,Pose.TransformPosition(LocalFeet[2*Side]),Pose.TransformPosition(LocalFeet[2*Side+1]));
                        if (!FMath::IsFinite(D)) { Why=EReject::Foot; break; }
                        Worst[Side]=FMath::Max(Worst[Side],D);
                    }
                    if (Why!=EReject::None) break;
                }
                if (Why!=EReject::None)
                {
                    Reject(Why,bImmediate);
                    // Observe only candidates whose actual first rejection
                    // was reach. Complete the geometric window without
                    // sampling more bones, invoking callbacks or modifying
                    // any active candidate, rank or rejection counter.
                    if (Why==EReject::Reach && In.bObserveReachUC53 && In.bFrameContactUC51 &&
                        In.bFullContactWindow343105385 && FMath::IsFinite(In.PhysicalReachUC53) &&
                        In.PhysicalReachUC53>=In.Reach)
                    {
                        FReachAuditUC53& Audit=bImmediate?R.ImmediateReachUC53:R.PreparedReachUC53;
                        ++Audit.Total;
                        if (FirstReachSampleUC53<0) ++Audit.FirstEarly;
                        else if (FirstReachSampleUC53>0) ++Audit.FirstLate;
                        else ++Audit.FirstMarker;
                        FReachSampleUC53 Observation;
                        Observation.Rate=Rate; Observation.Wait=Wait;
                        Observation.Start=StartDistance; Observation.Speed=Speed;
                        bool bComplete=true;
                        for (int32 K=-2; K<=2; ++K)
                        {
                            const float LocalTime=FMath::Max(0.f,C.Hit+T.Frame*.5f*K);
                            FVector Ball;
                            if (!SampleGround(Samples,Wait+LocalTime,Ball)) { bComplete=false; break; }
                            const FVector P=ContactPlayer(LocalTime);
                            const float Distance=FVector::Dist2D(Ball,P);
                            if (!FMath::IsFinite(Distance)) { bComplete=false; break; }
                            if (K==-2) Observation.Early=Distance;
                            if (K==0) Observation.Marker=Distance;
                            if (K==2) Observation.Late=Distance;
                            if (Distance>Observation.Worst)
                            {
                                Observation.Worst=Distance; Observation.WorstTime=LocalTime;
                                Observation.BallAlong=FVector::DotProduct(Ball-AtStart,VelocityDir);
                                Observation.PlayerAlong=FVector::DotProduct(P-State.Position,VelocityDir);
                                Observation.RelativeAlong=FVector::DotProduct(Ball-P,VelocityDir);
                            }
                        }
                        if (bComplete)
                        {
                            ++Audit.Complete;
                            if (Observation.Worst<=In.PhysicalReachUC53) ++Audit.WithinPhysical;
                            else ++Audit.BeyondPhysical;
                            if (Audit.Best.Worst<0.f || Observation.Worst<Audit.Best.Worst)
                                Audit.Best=Observation;
                        }
                    }
                    continue;
                }
                const int32 Side=Worst[0]<=Worst[1]?0:1;
                if (R.BestMiss<0.f || Worst[Side]<R.BestMiss) R.BestMiss=Worst[Side];
                // Keep the existing two-centimeter launch reserve, but in
                // UC5.1 apply it BEFORE ranking so a marginal slow rate
                // cannot hide a genuinely executable alternative rate.
                const float FootLimit=In.bFrameContactUC51?FMath::Max(0.f,T.ContactDistance-2.f):T.ContactDistance;
                if (Worst[Side]>FootLimit) { Reject(EReject::Foot,bImmediate); continue; }
                // Only evaluate the outgoing path for an otherwise plausible
                // foot contact. Use exactly the same uncertainty window as
                // the geometric test, and the same braking curve for velocity.
                if (In.ExitClearUC433)
                {
                    ++R.ExitCandidatesUC433;
                    bool bExitClear=true;
                    for (int32 K=In.bFullContactWindow343105385?-2:0; K<3; ++K)
                    {
                        const float LocalTime=FMath::Max(0.f,C.Hit+T.Frame*.5f*K);
                        FVector BallAtContact;
                        if (!SampleGround(Samples,Wait+LocalTime,BallAtContact))
                        { bExitClear=false; break; }
                        const FVector PlayerAtContact=ContactPlayer(LocalTime);
                        const float ContactSpeed=SoccerTurnPhysics341::BrakeSpeed(T.Velocity.Size2D(),
                            ContactWorldTime(LocalTime),C.BrakeTime,T.bStrong,C.BrakeReference3431053852);
                        const FVector VelocityAtContact=T.Velocity.GetSafeNormal2D()*ContactSpeed;
                        if (!In.ExitClearUC433(BallAtContact,PlayerAtContact,VelocityAtContact))
                        { bExitClear=false; break; }
                    }
                    if (!bExitClear) { Reject(EReject::SelfPathUC433,bImmediate); continue; }
                }
                ++R.Near; if (!bImmediate) ++R.PreparedNear;
                FCandidate Q;
                Q.bValid=true; Q.Wait=Wait; Q.Offset=Offset; Q.Fraction=Fraction; Q.Rate=Rate;
                Q.Speed=Speed; Q.Angle=Angle; Q.StartDistance=StartDistance; Q.Hit=Wait+C.Hit;
                Q.WorstFoot=Worst[Side]; Q.WorstReach=WorstReach; Q.Side=Side; Q.Command=Command;
                Q.Score=Q.WorstFoot+60.f*Wait+.20f*FMath::Abs(Offset)+20.f*(1.f-Fraction)+8.f*(Rate-1.f);
                FCandidate& Best=bImmediate?R.Immediate:R.Prepared;
                if (!Best.bValid || Q.Score<Best.Score) Best=Q;
                // First active experiment: short, high-speed preparation only.
                // Prefer 100% intensity when the geometry remains comparable.
                if (!bImmediate && Wait<=.1501f && Fraction>=MinFraction343104(In) &&
                    Q.WorstFoot<=FMath::Max(0.f,In.Turn.ContactDistance-2.f))
                {
                    FCandidate E=Q;
                    E.Score+=20.f*(1.f-Fraction);
                    // UC5.4: slightly favor less steering time when foot
                    // accuracy is comparable (4 cm extra penalty per 100 ms).
                    // The full window and 2 cm foot reserve remain hard gates.
                    if (In.bPredictivePreparationUC54) E.Score+=40.f*Wait;
                    if (!R.Executable.bValid || E.Score<R.Executable.Score) R.Executable=E;
                }
            }
        };
        Evaluate(Loco::Start(In.Move),0.f,0.f,1.f,Incoming);
        if (FixedCommand)
        {
            if (FixedWait<=KINDA_SMALL_NUMBER) return R;
            Loco::FCommand Command;
            Command.Mode=Loco::EMode::Steer; Command.bAnalog3437=true;
            Command.Direction=FixedCommand->GetSafeNormal2D(); Command.SpeedFraction=FixedFraction;
            if (Command.Direction.IsNearlyZero()) return R;
            if (In.MaxSpeedExclusive343104>0.f && !SpeedInFamily343104(In,In.Move.MaxSpeed*FixedFraction))
                { Reject(EReject::Speed,false); return R; }
            Loco::FState State=Loco::Start(In.Move);
            float Elapsed=0.f;
            while (Elapsed+KINDA_SMALL_NUMBER<FixedWait)
            {
                float StepEnd=FixedWait;
                if (In.bPredictivePreparationUC54)
                {
                    // Match the full search's segmented locomotion prefix
                    // at frame boundaries. Otherwise identical commands
                    // can yield different states solely from integration
                    // substep partitioning at intermediate wait samples.
                    const int32 NextFrame=1+FMath::FloorToInt((Elapsed+KINDA_SMALL_NUMBER)/In.Turn.Frame);
                    StepEnd=FMath::Min(FixedWait,NextFrame*In.Turn.Frame);
                }
                const float Dt=FMath::Min(1.f/120.f,StepEnd-Elapsed);
                Loco::Step(In.Move,Command,Dt,State); Elapsed+=Dt;
                if (In.MaxSpeedExclusive343104>0.f && !SpeedInFamily343104(In,State.Velocity.Size2D()))
                    { Reject(EReject::Speed,false); return R; }
                FVector Ball;
                if (!SampleGround(Samples,Elapsed,Ball)) { Reject(EReject::Path,false); return R; }
                const FVector Rel=Ball-State.Position;
                if (FVector::DotProduct(Rel,State.Velocity.GetSafeNormal2D())<0.f ||
                    Rel.Size2D()<FMath::Max(12.f,In.Move.CapsuleRadius*.45f))
                    { Reject(EReject::Body,false); return R; }
            }
            Evaluate(State,FixedWait,0.f,FixedFraction,Command.Direction);
            return R;
        }
        // Reuse a single simulated locomotion prefix per command. The
        // intermediate checks are conservative body/overrun proxies, NOT sweeps.
        for (int32 O=0;O<OffsetCount;++O) for (int32 F=0;F<FractionCount;++F)
        {
            const float Offset=Offsets[O], Fraction=Fractions[F];
            Loco::FCommand Command;
            Command.Mode=Loco::EMode::Steer; Command.bAnalog3437=true;
            Command.Direction=Loco::RotateYaw(Incoming,Offset);
            Command.SpeedFraction=Fraction;
            if (In.MaxSpeedExclusive343104>0.f && !SpeedInFamily343104(In,In.Move.MaxSpeed*Fraction)) continue;
            Loco::FState State=Loco::Start(In.Move);
            float Elapsed=0.f; bool bBlocked=false;
            for (int32 W=0;W<WaitCount;++W)
            {
                const float Wait=Waits[W];
                while (Elapsed+KINDA_SMALL_NUMBER<Wait)
                {
                    const float Dt=FMath::Min(1.f/120.f,Wait-Elapsed);
                    Loco::Step(In.Move,Command,Dt,State); Elapsed+=Dt;
                    if (In.MaxSpeedExclusive343104>0.f && !SpeedInFamily343104(In,State.Velocity.Size2D()))
                        { Reject(EReject::Speed,false); bBlocked=true; break; }
                    FVector Ball;
                    if (!SampleGround(Samples,Elapsed,Ball)) { Reject(EReject::Path,false); bBlocked=true; break; }
                    const FVector Rel=Ball-State.Position;
                    // Ball should remain ahead of the running direction, outside
                    // a small central body proxy. Real collisions are unmodelled.
                    if (FVector::DotProduct(Rel,State.Velocity.GetSafeNormal2D())<0.f ||
                        Rel.Size2D()<FMath::Max(12.f,In.Move.CapsuleRadius*.45f))
                        { Reject(EReject::Body,false); bBlocked=true; break; }
                }
                if (bBlocked) break;
                Evaluate(State,Wait,Offset,Fraction,Command.Direction);
            }
        }
        return R;
    }

    FReplan343103 SearchRemaining343103(const FInput& In,
        const TArray<FSoccerBallTrajectorySample>& Samples, const FVector& Anchor,
        const FVector& Current, float Fraction, float Wait)
    {
        FReplan343103 R;
        if (Anchor.ContainsNaN() || Current.ContainsNaN() || !FMath::IsFinite(Fraction) ||
            Fraction<MinFraction343104(In) || Fraction>1.f || !FMath::IsFinite(Wait) || Wait<=0.f || Wait>.20f) return R;
        const FVector Axis=Anchor.GetSafeNormal2D(), Old=Current.GetSafeNormal2D();
        const FVector Incoming=In.Move.Velocity.GetSafeNormal2D();
        if (Axis.IsNearlyZero() || Old.IsNearlyZero() || Incoming.IsNearlyZero()) return R;
        const float Offsets[]={0.f,-10.f,10.f,-20.f,20.f,-5.f,5.f,-15.f,15.f};
        const int32 OffsetCount=(In.bFrameAlignedFirstNormal34310538523 || In.bPredictivePreparationUC54)?9:5;
        float Fractions[6]; const int32 FractionCount=Fractions343104(In,Fractions);
        const int32 Count=In.MaxSpeedExclusive343104>0.f?FractionCount:2;
        for (int32 O=0;O<OffsetCount;++O) for (int32 Index=0; Index<Count; ++Index)
        {
            const float Offset=Offsets[O], F=Fractions[Index];
            const FVector Dir=Loco::RotateYaw(Axis,Offset).GetSafeNormal2D();
            const float Dot=FMath::Clamp(FVector::DotProduct(Dir,Old),-1.f,1.f);
            // Retain the existing safety angle. No reversal or widening of the
            // original +/-20 degree command envelope, even across replans.
            if (FVector::DotProduct(Dir,Incoming)<.75f ||
                (Dot>.9999f && FMath::Abs(F-Fraction)<.001f)) continue;
            ++R.Commands;
            const FResult Trial=Search(In,Samples,&Dir,F,Wait);
            R.Tested+=Trial.Tested;
            if (In.bObserveReachUC53) R.PreparedReachUC53.Accumulate(Trial.PreparedReachUC53);
            for (int32 I=0;I<static_cast<int32>(EReject::Count);++I)
                R.Rejected[I]+=Trial.Rejected[I]-Trial.ImmediateRejected[I];
            if (!Trial.Prepared.bValid || Trial.Prepared.WorstFoot>FMath::Max(0.f,In.Turn.ContactDistance-2.f)) continue;
            ++R.Viable;
            FCandidate C=Trial.Prepared;
            C.Offset=Offset;
            // Penalize changes from the current command and reductions in speed.
            const float Change=FMath::RadiansToDegrees(FMath::Acos(Dot));
            C.Score=C.WorstFoot+.10f*Change+20.f*(1.f-F)+8.f*(C.Rate-1.f);
            if (!R.Best.bValid || C.Score<R.Best.Score) R.Best=C;
        }
        return R;
    }

}
