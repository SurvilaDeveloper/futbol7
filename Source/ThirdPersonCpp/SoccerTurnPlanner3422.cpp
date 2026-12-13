#include "SoccerTurnPlanner3422.h"
#include "SoccerTraceBridge83.h"
#include "SoccerTurnGeometry3421.h"
#include "SoccerTurnPhysics341.h"
#include "SoccerBall.h"
#include "GameFramework/Actor.h"

namespace SoccerTurnPlanner3422
{
    bool SampleBall(const TArray<FSoccerBallTrajectorySample>& Samples, float T, FVector& Out)
    {
        if (!FMath::IsFinite(T) || T < 0.f || Samples.Num() == 0) return false;
        if (T < Samples[0].TimeFromNow - .0001f || T > Samples.Last().TimeFromNow + .0001f) return false;
        for (int32 I = 0; I < Samples.Num(); ++I)
        {
            const auto& B = Samples[I];
            if (T > B.TimeFromNow + .0001f) continue;
            if (I == 0) { Out = B.Location; return !Out.ContainsNaN(); }
            const auto& A = Samples[I-1];
            const float Span = B.TimeFromNow-A.TimeFromNow;
            if (Span <= KINDA_SMALL_NUMBER) return false;
            Out = FMath::Lerp(A.Location,B.Location,FMath::Clamp((T-A.TimeFromNow)/Span,0.f,1.f));
            return !Out.ContainsNaN();
        }
        return false;
    }

    float PredictYaw(const FInput& In, const FCandidate& Candidate, float T)
    {
        const float Start = In.Actor.Rotator().Yaw;
        const float Delta = FMath::FindDeltaAngleDegrees(Start, In.Direction.Rotation().Yaw);
        const float Total = FMath::Max(In.QuickTime, FMath::Max(.01f,
            FMath::Max(In.QuickTime, In.AuthoredDuration/Candidate.Rate)*In.Agility));
        return Start + SoccerTurnPhysics341::TurnYawDelta(Delta, T-Candidate.Wait,
            Total, In.QuickTime, In.QuickDegrees);
    }

    FVector PredictPlayer(const FInput& In, const FCandidate& Candidate, float T)
    {
        // Wait is hypothetical coast in the original direction; no path or collision solver yet.
        const float Coast = FMath::Clamp(T,0.f,Candidate.Wait);
        const float E = FMath::Max(0.f,T-Candidate.Wait);
        const float Distance = In.Velocity.Size2D()*Coast + SoccerTurnPhysics341::BrakeDistance(
            In.Velocity.Size2D(), E, Candidate.BrakeTime, In.bStrong, Candidate.BrakeReference3431053852);
        return In.Actor.GetLocation() + In.Velocity.GetSafeNormal2D()*Distance;
    }

    float SegmentDistance(const FVector& Ball, const FVector& Foot, const FVector& Toe)
    {
        const FVector D = Toe-Foot;
        const float L2 = D.SizeSquared();
        if (L2 <= KINDA_SMALL_NUMBER) return FVector::Dist(Ball,Foot);
        const float A = FMath::Clamp(FVector::DotProduct(Ball-Foot,D)/L2,0.f,1.f);
        return FVector::Dist(Ball,Foot+D*A);
    }

    static void Distances(const FInput& In, const FVector& Ball, const FTransform& Pose, float (&Out)[2])
    {
        for (int32 Side=0; Side<2; ++Side)
            Out[Side] = SegmentDistance(Ball,Pose.TransformPosition(In.Feet[2*Side]),Pose.TransformPosition(In.Feet[2*Side+1]));
    }

    FCandidate Evaluate(const FInput& In, const TArray<FSoccerBallTrajectorySample>& Samples,
        float Rate, float Wait, float BrakeScale)
    {
        FCandidate C;
        if (!FMath::IsFinite(Rate) || Rate < 1.f || In.AuthoredHit <= 0.f ||
            In.AuthoredDuration < In.AuthoredHit || In.ContactDistance <= 0.f ||
            Wait < 0.f || BrakeScale <= 0.f || In.Direction.IsNearlyZero()) return C;
        C.Rate=Rate; C.Wait=Wait; C.BrakeScale=BrakeScale;
        C.Hit=Wait+In.AuthoredHit/Rate;
        C.BrakeTime=SoccerTurnPhysics341::BrakeDuration(In.Brake*BrakeScale,In.AuthoredHit/Rate,In.bSyncBrakeToContact3431053852);
        C.BrakeReference3431053852=In.bSyncBrakeToContact3431053852?
            SoccerTurnPhysics341::BrakeDuration(In.Brake*BrakeScale,In.AuthoredHit/Rate):0.f;
        // One foot must be plausible throughout the window; do not mix sides across samples.
        for (int32 K=0; K<3; ++K)
        {
            const float T=C.Hit+In.Frame*.5f*K;
            FVector B;
            if (!SampleBall(Samples,T,B)) return FCandidate();
            const FTransform P(FRotator(0.f,PredictYaw(In,C,T),0.f),PredictPlayer(In,C,T),In.Actor.GetScale3D());
            float D[2]; Distances(In,B,P,D);
            for (int32 Side=0; Side<2; ++Side)
            {
                if (!FMath::IsFinite(D[Side])) return FCandidate();
                if (K==0) C.AtHit[Side]=D[Side];
                C.Worst[Side]=FMath::Max(C.Worst[Side],D[Side]);
            }
        }
        C.Side = C.Worst[0] <= C.Worst[1] ? 0 : 1;
        C.bValid=true;
        C.bNear=C.Worst[C.Side] <= In.ContactDistance;
        // Distances in cm; modest equivalent penalties for wait, speed-up, brake changes.
        C.Score=C.Worst[C.Side]+Wait*40.f+(Rate-1.f)*8.f+FMath::Abs(BrakeScale-1.f)*8.f;
        return C;
    }

    bool Search(FSnapshot& State)
    {
        const FInput& In=State.Input;
        State.Evaluated=0; State.Near=0;
        State.Baseline=Evaluate(In,State.Samples,In.Rate,0.f,1.f);
        State.Best=State.Baseline;
        if (State.Baseline.bValid) { ++State.Evaluated; if (State.Baseline.bNear) ++State.Near; }
        const float Waits[]={0.f,.05f,.10f};
        const float Brakes[]={.75f,1.f,1.25f};
        const float MaxRate=FMath::Clamp(In.MaxRate,1.f,2.1f);
        for (int32 R=0; R<=11; ++R)
        {
            const float Rate=FMath::Min(MaxRate,1.f+.1f*R);
            for (float Wait:Waits) for (float Brake:Brakes)
            {
                if (FMath::IsNearlyEqual(Rate,In.Rate) && Wait==0.f && Brake==1.f) continue;
                const FCandidate C=Evaluate(In,State.Samples,Rate,Wait,Brake);
                if (!C.bValid) continue;
                ++State.Evaluated; if (C.bNear) ++State.Near;
                if (!State.Best.bValid || (C.bNear && !State.Best.bNear) ||
                    (C.bNear==State.Best.bNear && C.Score<State.Best.Score)) State.Best=C;
            }
            if (Rate>=MaxRate) break;
        }
        State.bValid=State.Baseline.bValid && State.Best.bValid;
        return State.bValid;
    }

    bool Capture(FSnapshot& State, const AActor* Owner, USkeletalMeshComponent* TurnMesh,
        UAnimMontage* Montage, float Marker, ASoccerBall* Ball, uint32 Id, const FInput& In)
    {
        State=FSnapshot();
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (!IsValid(Owner) || !IsValid(Ball)) return false;
        State.Id=Id; State.Ball=Ball; State.Input=In;
        if (!SoccerTurnGeometry3421::SampleContactLocal(Owner,TurnMesh,Montage,Marker,State.Input.Feet))
        {
            SOCCER_TRACE_EVENT83(Owner,Id,INDEX_NONE,TEXT("SHADOW_PLAN_SKIP"),FString(TEXT("GEOMETRY")));
            UE_LOG(LogTemp,Display,TEXT("[TurnPlan3422] SKIP id=%u why=GEOMETRY"),Id); return false;
        }
        // Use the existing full ball trajectory predictor once per accepted montage.
        // Capture occurs after SetPossessed(false), before the turn starts moving.
        const float Horizon=FMath::Clamp(In.AuthoredHit+.30f,.30f,1.5f);
        if (!Ball->BuildPredictedTrajectory(Horizon,.02f,State.Samples) || !Search(State))
        {
            SOCCER_TRACE_EVENT83(Owner,Id,INDEX_NONE,TEXT("SHADOW_PLAN_SKIP"),FString(TEXT("TRAJECTORY")));
            UE_LOG(LogTemp,Display,TEXT("[TurnPlan3422] SKIP id=%u why=TRAJECTORY"),Id); return false;
        }
        const auto& Base=State.Baseline; const auto& Best=State.Best;
        SOCCER_TRACE_EVENT83(Owner,Id,INDEX_NONE,TEXT("SHADOW_PLAN_CAPTURE"),FString::Printf(TEXT("limit=%.6f baselineHitS=%.6f baselineLeft=%.6f baselineRight=%.6f baselineWorstL=%.6f baselineWorstR=%.6f bestHitS=%.6f bestRate=%.6f bestWaitS=%.6f bestWorstL=%.6f bestWorstR=%.6f"),In.ContactDistance,Base.Hit,Base.AtHit[0],Base.AtHit[1],Base.Worst[0],Base.Worst[1],Best.Hit,Best.Rate,Best.Wait,Best.Worst[0],Best.Worst[1]));
        UE_LOG(LogTemp,Display,TEXT("[TurnPlan3422] START id=%u n=%d near=%d lim=%.1f"),Id,State.Evaluated,State.Near,In.ContactDistance);
        const FVector Rel = In.Actor.InverseTransformPosition(Ball->GetActorLocation());
        UE_LOG(LogTemp,Display,TEXT("[TurnPlan3422] INIT id=%u x=%.1f y=%.1f z=%.1f"),Id,Rel.X,Rel.Y,Rel.Z);
        UE_LOG(LogTemp,Display,TEXT("[TurnPlan3422] SPEED id=%u p=%.1f b=%.1f dt=%.1f"),Id,
            In.Velocity.Size2D(),Ball->GetBallPhysicsVelocity().Size2D(),In.Frame*1000.f);
        UE_LOG(LogTemp,Display,TEXT("[TurnPlan3422] BASE id=%u L=%.1f R=%.1f ok=%d"),Id,Base.Worst[0],Base.Worst[1],Base.bNear?1:0);
        UE_LOG(LogTemp,Display,TEXT("[TurnPlan3422] BEST id=%u L=%.1f R=%.1f ok=%d"),Id,Best.Worst[0],Best.Worst[1],Best.bNear?1:0);
        UE_LOG(LogTemp,Display,TEXT("[TurnPlan3422] OPT id=%u r=%.2f w=%.0f br=%.0f side=%s"),Id,Best.Rate,Best.Wait*1000.f,Best.BrakeTime*1000.f,Best.Side==0?TEXT("L"):TEXT("R"));
        UE_LOG(LogTemp,Display,TEXT("[TurnPlan3422] TIME id=%u base=%.1f best=%.1f"),Id,Base.Hit*1000.f,Best.Hit*1000.f);
        return true;
#else
        return false;
#endif
    }

    void ReportImpact(const FSnapshot& State, const AActor* Owner, const ASoccerBall* Ball,
        uint32 Id, float Elapsed, bool bNotify)
    {
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (!State.bValid || State.Id!=Id || !IsValid(Owner) || !IsValid(Ball) || State.Ball.Get()!=Ball) return;
        const FInput& In=State.Input; const FCandidate& Base=State.Baseline;
        const FVector ActualBall=Ball->GetActorLocation();
        float Actual[2]; Distances(In,ActualBall,Owner->GetActorTransform(),Actual);
        UE_LOG(LogTemp,Display,TEXT("[TurnPlan3422] REAL id=%u L=%.1f R=%.1f notify=%d"),Id,Actual[0],Actual[1],bNotify?1:0);
        FVector PredBall;
        if (!SampleBall(State.Samples,Elapsed,PredBall))
        {
            SOCCER_TRACE_EVENT83(Owner,Id,INDEX_NONE,TEXT("SHADOW_PLAN_IMPACT_SKIP"),FString::Printf(TEXT("elapsedS=%.6f reason=TRAJECTORY_RANGE"),Elapsed));
            UE_LOG(LogTemp,Display,TEXT("[TurnPlan3422] COMP_SKIP id=%u ms=%.1f"),Id,Elapsed*1000.f); return;
        }
        const FVector PredPlayer=PredictPlayer(In,Base,Elapsed);
        const float Yaw=PredictYaw(In,Base,Elapsed);
        const FTransform PredPose(FRotator(0.f,Yaw,0.f),PredPlayer,In.Actor.GetScale3D());
        float Pred[2]; Distances(In,PredBall,PredPose,Pred);
        SOCCER_TRACE_EVENT83(Owner,Id,INDEX_NONE,TEXT("SHADOW_PLAN_IMPACT"),FString::Printf(TEXT("elapsedS=%.6f predictedBall=%s actualBall=%s predictedActor=%s actualActor=%s predictedYaw=%.6f actualYaw=%.6f predictedLeft=%.6f predictedRight=%.6f markerAtActualActorLeft=%.6f markerAtActualActorRight=%.6f"),Elapsed,*PredBall.ToString(),*ActualBall.ToString(),*PredPlayer.ToString(),*Owner->GetActorLocation().ToString(),Yaw,Owner->GetActorRotation().Yaw,Pred[0],Pred[1],Actual[0],Actual[1]));
        UE_LOG(LogTemp,Display,TEXT("[TurnPlan3422] PRED id=%u L=%.1f R=%.1f ms=%.1f"),Id,Pred[0],Pred[1],Elapsed*1000.f);
        UE_LOG(LogTemp,Display,TEXT("[TurnPlan3422] ERR id=%u ball=%.1f bot=%.1f yaw=%.1f"),Id,
            FVector::Dist(PredBall,ActualBall),FVector::Dist(PredPlayer,Owner->GetActorLocation()),
            FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw,Owner->GetActorRotation().Yaw)));
#endif
    }
}
