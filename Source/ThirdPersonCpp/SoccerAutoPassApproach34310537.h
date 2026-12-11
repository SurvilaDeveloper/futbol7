#pragma once
#include "CoreMinimal.h"

// HumanChain3439/34391/34392: shared decisions only. Adapters own input,
// rules, navigation, possession and logging. No persistent CMC settings.
namespace SoccerAutoPassApproach34310537
{
	// Relative closing speed budget, including one frame of reaction time.
	// a is a conservative estimate, not a guarantee of engine stopping distance.
	inline float ChainedClosingBudget3439(float Gap, float Deceleration, float Reaction)
	{
		const float AR = Deceleration * Reaction;
		return FMath::Max(0.f, FMath::Sqrt(AR * AR + 2.f * Deceleration * FMath::Max(0.f, Gap)) - AR);
	}

	inline float ChainedWantedSpeed3439(float Long, float Lat, float Lead, float BallForward,
		float Speed, float Cap, float Decel, float Reaction, bool bNeedContact, bool bBrake, bool bRecover)
	{
		const float Gap = FMath::Max(0.f, Long - Lead);
		const float Budget = ChainedClosingBudget3439(Gap, Decel, Reaction);
		// A close ball decelerates on its own; keep a modest reserve instead of
		// matching its current speed exactly while already inside the lead zone.
		const float Reserve = FMath::Max(0.f, BallForward) * .05f * (1.f - FMath::Clamp(Gap / 60.f, 0.f, 1.f));
		const float Deficit = FMath::Clamp((Lead - Long) * 4.f, 0.f, 300.f);
		float Wanted = FMath::Clamp(BallForward + Budget - Reserve - Deficit, 0.f, Cap);
		if (bNeedContact && Speed < 180.f && !bBrake)
			Wanted = FMath::Max(Wanted, FMath::Min(Cap, 120.f + FMath::Min(60.f, FMath::Abs(Lat))));
		if (bRecover) Wanted = FMath::Min(Wanted, 220.f);
		return bBrake ? 0.f : Wanted;
	}

	// Only a genuinely approaching, nearly aligned ball needs the emergency
	// governor. Leave ordinary stride preparation to the existing predictor.
	inline bool ChainedEmergency34391(bool bActive, float Long, float Lat, float Closing,
		float Decel, float Reaction, float& OutStop, float& OutGap)
	{
		OutGap = FMath::Max(0.f, Long - 12.f);
		const float PositiveClosing = FMath::Max(0.f, Closing);
		OutStop = PositiveClosing * Reaction + PositiveClosing * PositiveClosing / (2.f * FMath::Max(250.f, Decel));
		const bool bInLane = FMath::Abs(Lat) <= FMath::Max(65.f, FMath::Max(0.f, Long) * .65f);
		if (!bInLane) return false;
		if (bActive)
		{
			// A close emergency remains latched until real separation is restored.
			// This prevents alternating full input and brake at matching speeds.
			if (Closing < -100.f || OutStop + 25.f < OutGap) return false;
			return Closing > 35.f || OutGap < 25.f;
		}
		return Closing > 80.f && OutStop >= OutGap;
	}

    struct FApproach
    {
        bool bValid=false, bOwn=false, bCloseControl=false;
        float FacingLong=0.f, FacingLat=0.f, Closing=0.f, Wanted=0.f, Scale=0.f;
        float Gap=0.f, Long=0.f, AxisClosing=0.f, Stop=0.f, GuardGap=0.f;
        FVector Direction=FVector::ZeroVector;
    };
    inline FApproach Evaluate(const FVector& Offset, const FVector& BallVel, const FVector& PlayerVel,
        const FVector& Facing, const FVector& FallbackDirection, float Cap, float Frame,
        float LeadInput, float BrakingDecel, float Friction, float BrakingFactor, float AnalogMin,
        float ExtraBrake34392, float BallDamping34391, bool bFlow34391, bool bTerminal34391,
        bool bPending, bool bNeedContact, FVector& ChainedAutoPassAxis3439,
        bool& bChainedAutoPassBrake3439, bool& bChainedAutoPassRecover3439,
        bool& bChainedAutoPassOvershot3439, bool& bChainedAutoPassEmergency34391)
    {
        const float Distance=Offset.Size2D(), Speed=PlayerVel.Size2D();
        const FVector LiveDir=Offset.GetSafeNormal2D();
	const bool bCruise34391 = bFlow34391 && !bTerminal34391;
	const float Closing34391 = FVector::DotProduct(PlayerVel - BallVel, LiveDir);
	const FVector Outgoing34391 = BallVel.GetSafeNormal2D();
	if (ChainedAutoPassAxis3439.IsNearlyZero())
	{
		// In the near zone preserve the incoming direction, not the direction
		// to the center of the ball which can reverse as the capsule crosses it.
		ChainedAutoPassAxis3439 = Speed > 140.f ? PlayerVel.GetSafeNormal2D() : Facing;
		// After a real touch use the outgoing direction if compatible with the
		// incoming run, or if there is little inertia left to preserve.
		if (bCruise34391 && BallVel.Size2D() > 150.f && !Outgoing34391.IsNearlyZero() &&
			(Speed <= 140.f || FVector::DotProduct(Outgoing34391, ChainedAutoPassAxis3439) > .50f))
			ChainedAutoPassAxis3439 = Outgoing34391;
		if (ChainedAutoPassAxis3439.IsNearlyZero()) ChainedAutoPassAxis3439 = LiveDir;
		if (ChainedAutoPassAxis3439.IsNearlyZero()) ChainedAutoPassAxis3439 = FallbackDirection.GetSafeNormal2D();
		if (ChainedAutoPassAxis3439.IsNearlyZero()) return FApproach();
	}
	const float FacingLong = FVector::DotProduct(Offset, Facing);
	const float FacingLat = FVector::DotProduct(Offset, FVector(-Facing.Y, Facing.X, 0.f));
	const float Closing = FVector::DotProduct(PlayerVel - BallVel, LiveDir);
	if (!bChainedAutoPassOvershot3439 && FacingLong < -18.f && Distance < 180.f)
	{
		bChainedAutoPassOvershot3439 = true;
	}
	else if (bChainedAutoPassOvershot3439 && (FacingLong > 35.f || Distance > 200.f))
		bChainedAutoPassOvershot3439 = false;

	float Long = FVector::DotProduct(Offset, ChainedAutoPassAxis3439);
	// A departing ball can be sideways relative to the old axis. Do not
	// classify that as catching up to it or keep projecting speed on a stale axis.
	if (bCruise34391 && Distance > 35.f && Closing34391 < -80.f &&
		FVector::DotProduct(BallVel, LiveDir) > 100.f &&
		FVector::DotProduct(ChainedAutoPassAxis3439, LiveDir) < .50f)
	{
		ChainedAutoPassAxis3439 = LiveDir;
		Long = Distance;
		bChainedAutoPassBrake3439 = false;
		bChainedAutoPassRecover3439 = false;
	}
	if (!bChainedAutoPassBrake3439 && Long < -18.f)
		bChainedAutoPassBrake3439 = true;
	if (bChainedAutoPassBrake3439 && (Speed <= 140.f || (Long > 45.f && Closing <= 0.f)))
	{
		bChainedAutoPassBrake3439 = false;
		if (Long < 35.f && !LiveDir.IsNearlyZero())
		{
			ChainedAutoPassAxis3439 = LiveDir;
			bChainedAutoPassRecover3439 = true;
		}
	}
	Long = FVector::DotProduct(Offset, ChainedAutoPassAxis3439);
	if (bChainedAutoPassRecover3439 && Long > 75.f && (Distance > 140.f || BallVel.Size2D() > 300.f))
		bChainedAutoPassRecover3439 = false;
	// Far enough to steer toward the ball without flipping the near axis.
	if (!bChainedAutoPassBrake3439 && !bChainedAutoPassRecover3439 && Distance > 150.f &&
		FVector::DotProduct(ChainedAutoPassAxis3439, LiveDir) > .50f)
	{
		ChainedAutoPassAxis3439 = (ChainedAutoPassAxis3439 * .75f + LiveDir * .25f).GetSafeNormal2D();
		Long = FVector::DotProduct(Offset, ChainedAutoPassAxis3439);
	}
	const FVector Right(-ChainedAutoPassAxis3439.Y, ChainedAutoPassAxis3439.X, 0.f);
	const float Lat = FVector::DotProduct(Offset, Right);
	const float Lead = FMath::Clamp(LeadInput, 15.f, 60.f);
	const float BallForward = FVector::DotProduct(BallVel, ChainedAutoPassAxis3439);
	const float Decel = FMath::Clamp(BrakingDecel + .5f * FMath::Max(0.f, Friction) *
        FMath::Max(0.f, BrakingFactor) * Speed, 250.f, 2400.f) + ExtraBrake34392;
	const float Reaction = FMath::Clamp(Frame + .045f, .06f, .15f);
	const float Gap = FMath::Max(0.f, Long - Lead);
	float Wanted = ChainedWantedSpeed3439(Long, Lat, Lead, BallForward, Speed, Cap, Decel, Reaction,
		bNeedContact, bChainedAutoPassBrake3439, bChainedAutoPassRecover3439);
	const float AxisClosing34391 = FVector::DotProduct(PlayerVel - BallVel, ChainedAutoPassAxis3439);
	float Stop34391 = 0.f, GuardGap34391 = 0.f;
	bool bCloseControl34391 = false;
	if (bCruise34391)
	{
		const float RelativeDecel34391 = FMath::Max(250.f, Decel -
			FMath::Min(Decel * .45f, FMath::Max(0.f, BallForward) * BallDamping34391));
		bChainedAutoPassEmergency34391 = ChainedEmergency34391(bChainedAutoPassEmergency34391,
			Long, Lat, AxisClosing34391, RelativeDecel34391, Reaction, Stop34391, GuardGap34391);
		bCloseControl34391 = Distance < 90.f && BallVel.Size2D() < 180.f;
		if (!bChainedAutoPassBrake3439 && !bChainedAutoPassRecover3439 && !bCloseControl34391)
		{
			Wanted = bChainedAutoPassEmergency34391
				? ChainedWantedSpeed3439(Long, Lat, 12.f, BallForward, Speed, Cap, RelativeDecel34391, Reaction,
					bNeedContact, false, false)
				: Cap;
		}
	}
	else bChainedAutoPassEmergency34391 = false;
	const float MinAnalog = FMath::Max(0.f, AnalogMin);
	const float Scale = Wanted < FMath::Max(25.f, MinAnalog) ? 0.f : FMath::Clamp(Wanted / Cap, 0.f, 1.f);
	// Aim at a moving strike zone, not the capsule center. A positive look
	// ahead maintains the incoming heading even during a close overlap.
	const float Ahead = FMath::Max(24.f, Long - Lead + FMath::Max(0.f, BallForward) * .08f);
	const float SideLimit = FMath::Min(160.f, Ahead * 1.2f);
	const float Side = FMath::Clamp(Lat + FVector::DotProduct(BallVel, Right) * .08f, -SideLimit, SideLimit);
	const FVector Direction = (ChainedAutoPassAxis3439 * Ahead + Right * Side).GetSafeNormal2D();
	// Preserve the existing direct/dynamic planner where no guard is needed.
	// Do not request a plan and then silently override its command.
	const bool bOwn = bCruise34391
		? (!bPending || bChainedAutoPassBrake3439 || bChainedAutoPassRecover3439 || bCloseControl34391 || bChainedAutoPassEmergency34391)
		: (!bPending || bChainedAutoPassBrake3439 || bChainedAutoPassRecover3439 || Scale < .98f || Distance < 105.f);
        FApproach R;
        R.bValid=true; R.bOwn=bOwn; R.bCloseControl=bCloseControl34391;
        R.FacingLong=FacingLong; R.FacingLat=FacingLat; R.Closing=Closing; R.Wanted=Wanted; R.Scale=Scale;
        R.Gap=Gap; R.Long=Long; R.AxisClosing=AxisClosing34391; R.Stop=Stop34391; R.GuardGap=GuardGap34391;
        R.Direction=Direction;
        return R;
    }
    inline float BoundedBrake(float Speed,float Wanted,float Extra,float Delta)
    {
        return FMath::Max(Wanted, Speed-Extra*FMath::Clamp(Delta,0.f,.10f));
    }
    inline float CarryStartSpeed(float Speed,float Multiplier,float Minimum)
    {
        return FMath::Max(Speed*FMath::Max(0.f,Multiplier),FMath::Max(0.f,Minimum));
    }
    inline float CarrySpeed(float StartSpeed,float Elapsed,float Duration)
    {
        const float Alpha=FMath::Clamp(Elapsed/Duration,0.f,1.f);
        return FMath::Lerp(StartSpeed,0.f,FMath::InterpEaseOut(0.f,1.f,Alpha,2.f));
    }
    inline FVector CarryDirection(const FVector& Velocity,const FVector& Facing)
    {
        const FVector Direction=Velocity.GetSafeNormal2D();
        return Direction.IsNearlyZero()?Facing.GetSafeNormal2D():Direction;
    }
}
