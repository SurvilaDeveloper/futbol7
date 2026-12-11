#include "SoccerAutoPassPreparation34310532.h"
#include "SoccerBall.h"
#include "Animation/AnimMontage.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace SoccerAutoPassPreparation34310532
{
    bool IsReady(const Prep::FCandidate& Candidate, float ContactDistance)
    {
        return Candidate.bValid && Candidate.WorstFoot <= FMath::Max(0.f, ContactDistance - 2.f);
    }

    EInitial SelectInitial(const Prep::FResult& Result, float ContactDistance,
        bool bMayArm, bool bLegacyImmediate)
    {
        if (!bMayArm) return EInitial::None;
        if (!bLegacyImmediate && IsReady(Result.Immediate, ContactDistance)) return EInitial::Commit;
        if (!Result.Executable.bValid || (bLegacyImmediate && Result.Immediate.bValid)) return EInitial::None;
        return EInitial::Prepare;
    }

    bool IsBodyClear(const FVector& Offset, const FVector& Velocity, float CapsuleRadius)
    {
        return !(FVector::DotProduct(Offset, Velocity.GetSafeNormal2D()) < 0.f ||
            Offset.Size2D() < FMath::Max(12.f, CapsuleRadius * .45f));
    }

    void FComponent::ClearReservation()
    {
        Start = Due = -1.f;
        Ball.Reset(); Montage.Reset();
        Target = Command = FVector::ZeroVector;
        Fraction = 1.f; Revision = -1; Sequence = 0; Id = 0;
        Anchor = FVector::ZeroVector; Changes = 0; LastChange = -1.f; bStrong = true;
    }

    void FComponent::ResetOrder()
    {
        ClearReservation(); bAttempted = false;
    }

    bool FComponent::Arm(ASoccerBall* InBall, UAnimMontage* InMontage, int32 InRevision,
        uint32 InSequence, uint32 InId, const FVector& InTarget, bool bInStrong,
        float Now, const FVector& Velocity, const Prep::FCandidate& Candidate)
    {
        // Enforce ownership of the reservation as well as the adapter's policy.
        if (!CanArm() || !IsValid(InBall) || !IsValid(InMontage) ||
            !Candidate.bValid || !FMath::IsFinite(Now) || Now < 0.f ||
            !FMath::IsFinite(Candidate.Wait) || Candidate.Wait <= 0.f || Candidate.Wait > .1501f ||
            Candidate.Command.ContainsNaN() || Candidate.Command.IsNearlyZero() ||
            !FMath::IsFinite(Candidate.Fraction) || Candidate.Fraction <= 0.f || Candidate.Fraction > 1.f ||
            InTarget.ContainsNaN() || Velocity.ContainsNaN()) return false;
        bAttempted = true; bStrong = bInStrong;
        Start = Now; Due = Now + Candidate.Wait;
        Ball = InBall; Montage = InMontage; Revision = InRevision;
        Sequence = InSequence; Id = InId; Target = InTarget;
        Command = Candidate.Command; Fraction = Candidate.Fraction;
        Anchor = Velocity.GetSafeNormal2D(); Changes = 0; LastChange = -1.f;
        return true;
    }

    bool FComponent::MatchesContext(const ASoccerBall* InBall, int32 InRevision,
        uint32 InSequence, const FVector& InTarget) const
    {
        return IsActive() && InBall && Ball.Get() == InBall && Revision == InRevision && Sequence == InSequence &&
            !(FVector::DistSquared2D(Target, InTarget) > 1.f);
    }

    bool FComponent::MatchesMontage(const UAnimMontage* InMontage) const
    {
        return IsActive() && InMontage && Montage.Get() == InMontage;
    }

    bool FComponent::IsTimeValid(float Now, float Frame) const
    {
        return IsActive() && FMath::IsFinite(Now) && !(!FMath::IsFinite(Frame) || Frame <= 0.f || Frame > .08f ||
            Now < Start || Now - Start > .23f );
    }

    FTiming FComponent::Timing(float Now, float Frame) const
    {
        FTiming T;
        T.Remaining = FMath::Max(0.f, Due - Now);
        T.bDue = T.Remaining <= .5f * Frame;
        T.Wait = T.bDue ? 0.f : FMath::Min(.20f, Frame * FMath::Max(1, FMath::CeilToInt(T.Remaining / Frame - .5f)));
        return T;
    }

    FStep FComponent::Evaluate(const Prep::FInput& In, const TArray<FSoccerBallTrajectorySample>& Samples,
        float Now, const FTiming& Time, bool bDynamic)
    {
        FStep S;
        S.Search = Prep::Search(In, Samples, &Command, Fraction, Time.Wait);
        const bool bReady = IsReady(S.Search.Immediate, In.Turn.ContactDistance);
        if (Time.bDue || (bDynamic && bReady))
        {
            S.Reason = bReady ? TEXT("COMMIT") : TEXT("FINAL_GEOMETRY");
            S.Decision = bReady ? EDecision::Commit : EDecision::Cancel;
            S.Chosen = S.Search.Immediate;
            return S;
        }
        S.Chosen = S.Search.Prepared;
        S.bCurrentValid = S.Chosen.bValid && S.Chosen.WorstFoot <= In.Turn.ContactDistance &&
            FVector::DotProduct(Command, In.Move.Velocity.GetSafeNormal2D()) >= .75f;
        S.OldFoot = S.bCurrentValid ? S.Chosen.WorstFoot : -1.f;
        if (bDynamic && (!S.bCurrentValid || S.Chosen.WorstFoot > In.Turn.ContactDistance - 5.f) &&
            Changes < 2 && (LastChange < 0.f || Now - LastChange >= .04f))
        {
            S.bSearchedAlternative = true;
            S.Alternative = Prep::SearchRemaining343103(In, Samples, Anchor, Command, Fraction, Time.Wait);
            if (S.Alternative.Best.bValid && (!S.bCurrentValid || S.Alternative.Best.WorstFoot + 3.f <= S.Chosen.WorstFoot))
            {
                S.Chosen = S.Alternative.Best;
                Command = S.Chosen.Command; Fraction = S.Chosen.Fraction;
                ++Changes; LastChange = Now; S.bSwitched = true;
            }
        }
        if (!S.Chosen.bValid || S.Chosen.WorstFoot > In.Turn.ContactDistance) return S;
        if (Command.IsNearlyZero() || FVector::DotProduct(Command, In.Move.Velocity.GetSafeNormal2D()) < .75f)
        {
            S.Reason = TEXT("DIRECTION"); return S;
        }
        S.Decision = EDecision::Continue; S.Reason = TEXT("STEP");
        return S;
    }

    void FComponent::ApplyMovement(ACharacter& Character, float Frame) const
    {
        // Same analog command and optional bounded yaw previously in the human.
        if (!IsActive() || !Character.GetCharacterMovement()) return;
        Character.AddMovementInput(Command, Fraction);
        if (!Character.GetCharacterMovement()->bOrientRotationToMovement)
        {
            const float Yaw = Character.GetActorRotation().Yaw;
            const float MaxYaw = FMath::Clamp(Character.GetCharacterMovement()->RotationRate.Yaw, 0.f, 540.f) * Frame;
            Character.SetActorRotation(FRotator(0.f, Yaw + FMath::Clamp(
                FMath::FindDeltaAngleDegrees(Yaw, Command.Rotation().Yaw), -MaxYaw, MaxYaw), 0.f));
        }
    }

}
