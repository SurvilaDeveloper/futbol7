#include "SoccerAutoPassDestination34310535.h"
#include "SoccerBall.h"

namespace SoccerAutoPassDestination34310535
{
	FPreview Evaluate(const TArray<FSoccerBallTrajectorySample>& Samples,
		const FVector& Target, const FVector& Player, float Cap, float Reach, float Arrival,
		float GroundZ, float MinHeight, float MaxHeight, float StopSpeed)
	{
		FPreview Result;
		for (const FSoccerBallTrajectorySample& Sample : Samples)
		{
			if (Sample.Location.ContainsNaN() || Sample.Velocity.ContainsNaN() || !FMath::IsFinite(Sample.TimeFromNow))
            { Result.bCleanGroundPath = false; break; }
            if (!Sample.bNearGround || Sample.bHitObstacle || Sample.bTrajectoryTerminated)
                Result.bCleanGroundPath = false;
			const float Distance = FVector::Dist2D(Sample.Location, Target);
			Result.End = Distance;
			const float Height = Sample.Location.Z - GroundZ;
			const bool bPlayable = Height >= MinHeight && Height <= MaxHeight;
			const bool bStopped = Sample.bBallStopped || (Sample.bNearGround &&
				Sample.Velocity.Size2D() <= StopSpeed && FMath::Abs(Sample.Velocity.Z) <= 60.f);
			const bool bReachable = FVector::Dist2D(Player, Sample.Location) <= Reach + Cap * FMath::Max(0.f, Sample.TimeFromNow);
			if (bPlayable && (bReachable || bStopped))
			{
				Result.Best = FMath::Min(Result.Best, Distance);
				if (Distance <= Arrival)
                {
                    if (!Result.bArrival) Result.EntrySpeed = Sample.Velocity.Size2D();
                    Result.bArrival = true;
                }
			}
			if (Sample.bBallStopped || Sample.bTrajectoryTerminated)
			{
				Result.bComplete = true;
				break;
			}
		}
		return Result;
	}

	bool NeedsCorrection(bool bValid, const FPreview& Preview,
		bool bSlowGround, bool bToward, float Distance)
	{
		if (!bValid) return bSlowGround;
		if (Preview.bArrival) return false;
		const bool bStillAdvancing = !Preview.bComplete && bToward && Preview.End < Distance - 50.f;
		return !bStillAdvancing || bSlowGround;
	}

	// A rolling correction tries the entire remaining distance, never a fixed
	// dribble increment. The normal target kick remains a second candidate.
	float RollingInputForDistance(float Distance, float Damping, float Scale, float StopSpeed, float Cap)
	{
		if (!FMath::IsFinite(Distance) || !FMath::IsFinite(Damping) || !FMath::IsFinite(Scale) ||
			!FMath::IsFinite(Cap) || Distance <= 0.f || Damping <= 0.f || Scale <= .01f || Cap <= 0.f) return 0.f;
		return FMath::Clamp((Distance * Damping + FMath::Max(0.f, StopSpeed)) / Scale, 0.f, Cap);
	}
    FUpdate FState::Update(const ASoccerBall& Ball, const FInput& In, float Now, bool& bFinished)
    {
        FUpdate R;
        const FVector BallLocation = Ball.GetActorLocation();
        const FVector BallVelocity = Ball.GetBallPhysicsVelocity();
        R.Distance = FVector::Dist2D(BallLocation, In.Target);
        R.Speed = BallVelocity.Size2D();
        if (ProgressTime < 0.f) { ProgressTime = Now; BestDistance = R.Distance; }
        if (R.Distance <= BestDistance - 50.f) { BestDistance = R.Distance; ProgressTime = Now; }
        const bool bWasFinished = bFinished;
        bFinished = R.Distance <= In.Arrival;
        R.bEntered = bFinished && !bWasFinished;
        R.bExited = !bFinished && bWasFinished;
        if (bFinished)
        {
            bNeedsCorrection = false;
            ContactWait = -1.f;
            ProgressTime = Now;
            NextForecast = -1.f;
            return R;
        }
        if (bWasFinished) { BestDistance = R.Distance; ProgressTime = Now; }
        const int32 LiveRevision = Ball.GetTrajectoryRevision();
        const bool bNear = FVector::Dist2D(In.Player, BallLocation) <= 350.f;
        if (NextForecast < 0.f || bWasFinished ||
            (bNear && (Now >= NextForecast || LiveRevision != Revision)))
        {
            R.bForecast = true;
            NextForecast = Now + (bNear ? .18f : .08f);
            Revision = LiveRevision;
            TArray<FSoccerBallTrajectorySample> Samples;
            R.bUsedTwoPhase343105383 = In.bCanPredict && In.bUseTwoPhase343105383 &&
                Ball.BuildPredictedTwoPhaseLive343105383(4.f,.08f,Samples) && Samples.Num()>1;
            R.bValid = R.bUsedTwoPhase343105383 ||
                (In.bCanPredict && Ball.BuildPredictedTrajectory(4.f, .08f, Samples) && Samples.Num() > 1);
            if (R.bValid) R.Preview = Evaluate(Samples, In.Target, In.Player, In.Cap, In.Reach,
                In.Arrival, In.GroundZ, In.MinHeight, In.MaxHeight, In.StopSpeed);
            const bool bSlowGround = Ball.IsNearGroundForPrediction() && R.Speed <= In.StopSpeed;
            const bool bToward = FVector::DotProduct(BallVelocity, (In.Target-BallLocation).GetSafeNormal2D()) > 0.f;
            bNeedsCorrection = NeedsCorrection(R.bValid, R.Preview, bSlowGround, bToward, R.Distance);
            if (!bNeedsCorrection) ContactWait = -1.f;
        }
        R.bStall = Now - ProgressTime >= 4.f && R.Speed < 220.f && bNear;
        return R;
    }

    FChoice Choose(const ASoccerBall& Ball, const FInput& In)
    {
        FChoice R;
        const FVector BallLocation = Ball.GetActorLocation();
        const float Remaining = FVector::Dist2D(BallLocation, In.Target);
        const FVector Direction = (In.Target - BallLocation).GetSafeNormal2D();
        TArray<FSoccerBallTrajectorySample> Samples;
        const auto Preview = [&](const TArray<FSoccerBallTrajectorySample>& Path)
        {
            return Evaluate(Path, In.Target, In.Player, In.Cap, In.Reach, In.Arrival,
                In.GroundZ, In.MinHeight, In.MaxHeight, In.StopSpeed);
        };
        if (Ball.BuildPredictedTargetKickTrajectory(In.Target, In.RawTargetInput, In.MinTravelTime,
            In.MaxTravelTime, false, 4.f, .08f, Samples)) R.TargetPreview = Preview(Samples);
        float Scale = 0.f, Damping = 0.f, RollingInput = 0.f;
        if (Ball.GetRollingDribbleModel34391(Scale, Damping))
        {
            float Seed=0.f;
            if (In.bUseTwoPhase343105383 && Ball.FindTwoPhaseAutoPassInput343105383(Direction,Remaining,In.RawTargetInput,false,Seed))
            {
                const float Factors[]={1.f,.94f,1.06f};
                float Score=TNumericLimits<float>::Max();
                for (float Factor:Factors)
                {
                    const float Input=FMath::Min(In.RawTargetInput,Seed*Factor);
                    if (!Ball.BuildPredictedTwoPhaseAutoPass343105383(Direction,Input,false,4.f,.08f,Samples)) continue;
                    const FPreview P=Preview(Samples);
                    if (!P.bComplete || !P.bCleanGroundPath || !P.bArrival || P.End>In.Arrival) continue;
                    const float Cost=P.End+.15f*P.EntrySpeed+
                        (P.EntrySpeed>FMath::Max(120.f,2.f*In.StopSpeed)?200.f:0.f);
                    if (Cost<Score) { Score=Cost; RollingInput=Input; R.RollingPreview=P; R.bUsedTwoPhase343105383=true; }
                }
            }
            if (!R.bUsedTwoPhase343105383)
            {
                RollingInput = RollingInputForDistance(Remaining, Damping, Scale, Ball.GetRollingStopSpeed34393(), In.RawTargetInput);
                if (RollingInput > 0.f && Ball.BuildPredictedRollingAutoPass34393(Direction, RollingInput, 4.f, .08f, Samples))
                    R.RollingPreview = Preview(Samples);
            }
        }
        R.bRolling = R.RollingPreview.Best < TNumericLimits<float>::Max() &&
            ((R.RollingPreview.bArrival && !R.TargetPreview.bArrival) ||
            (R.RollingPreview.bArrival == R.TargetPreview.bArrival && R.RollingPreview.Best + 10.f < R.TargetPreview.Best));
        // If both reach the accepted zone, don't buy a few centimetres of
        // precision with a much faster ball. Require a complete, unobstructed
        // grounded prediction which settles inside that same zone.
        if (In.bPreferSettledRolling343105381 && !R.bRolling && R.RollingPreview.bArrival &&
            R.TargetPreview.bArrival && R.RollingPreview.bComplete && R.RollingPreview.bCleanGroundPath &&
            R.RollingPreview.End <= In.Arrival && R.RollingPreview.EntrySpeed <= FMath::Max(120.f, 2.f*In.StopSpeed) &&
            R.RollingPreview.EntrySpeed + 60.f < R.TargetPreview.EntrySpeed)
        {
            R.bRolling = true;
            R.bPreferredRolling343105381 = true;
        }
        const FPreview& Chosen = R.bRolling ? R.RollingPreview : R.TargetPreview;
        R.bProgress = !(Chosen.Best >= Remaining - 10.f && !Chosen.bArrival);
        R.Input = R.bRolling ? RollingInput : In.RawTargetInput;
        return R;
    }
}
