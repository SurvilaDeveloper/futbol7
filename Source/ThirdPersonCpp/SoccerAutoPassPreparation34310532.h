#pragma once

#include "SoccerTurnApproachPlanner343101.h"

class ACharacter;
class ASoccerBall;
class UAnimMontage;

// Per-character native component, called from the existing character update.
// No independent Tick, navigation orders, rules, possession or kick side effects.
// Adapters own action arbitration; after Continue they call ApplyMovement exactly once.
namespace SoccerAutoPassPreparation34310532
{
    namespace Prep = SoccerTurnApproachPlanner343101;

    enum class EInitial : uint8 { None, Commit, Prepare };
    enum class EDecision : uint8 { Cancel, Continue, Commit };
    // The human's legacy Fast Run immediate path has priority even if it does
    // not satisfy the preparation margin. Keep that policy at the adapter.
    EInitial SelectInitial(const Prep::FResult& Result, float ContactDistance,
        bool bMayArm, bool bLegacyImmediate);
    bool IsReady(const Prep::FCandidate& Candidate, float ContactDistance);
    bool IsBodyClear(const FVector& Offset, const FVector& Velocity, float CapsuleRadius);

    struct FTiming
    {
        float Remaining = 0.f, Wait = 0.f, Frame = 0.f;
        bool bDue = false;
    };
    struct FStep
    {
        EDecision Decision = EDecision::Cancel;
        const TCHAR* Reason = TEXT("REPLAN");
        Prep::FResult Search;
        Prep::FReplan343103 Alternative;
        Prep::FCandidate Chosen;
        bool bSearchedAlternative = false, bSwitched = false, bCurrentValid = false;
        float OldFoot = -1.f;
        // UC5.4.1: extra observations are separate from the original
        // fixed-time search and its alternatives (UC5.3 telemetry).
        bool bSearchedEarlierUC541 = false, bRetimedUC541 = false;
        bool bRetimeChangedCommandUC541 = false;
        int32 RetimeFixedWaitsUC541 = 0, RetimeAltWaitsUC541 = 0, RetimeTestedUC541 = 0;
        float RetimeNewWaitUC541 = 0.f, RetimeAdvanceUC541 = 0.f;
    };

    class FComponent
    {
    public:
        bool IsActive() const { return Start >= 0.f; }
        bool CanArm() const { return !bAttempted && !IsActive(); }
        void MarkAttempted() { bAttempted = true; }
        void ClearReservation(); // retains the one-attempt-per-order guard
        void ResetOrder();
        bool Arm(ASoccerBall* InBall, UAnimMontage* InMontage, int32 InRevision,
            uint32 InSequence, uint32 InId, const FVector& InTarget, bool bInStrong,
            float Now, const FVector& Velocity, const Prep::FCandidate& Candidate);
        bool MatchesContext(const ASoccerBall* InBall, int32 InRevision,
            uint32 InSequence, const FVector& InTarget) const;
        bool MatchesMontage(const UAnimMontage* InMontage) const;
        bool IsTimeValid(float Now, float Frame) const;
        FTiming Timing(float Now, float Frame) const; // after IsTimeValid
        FStep Evaluate(const Prep::FInput& In, const TArray<FSoccerBallTrajectorySample>& Samples,
            float Now, const FTiming& Time, bool bDynamic, bool bEarlierRecoveryUC541 = false);
        // Invoke only after Continue; the caller must own locomotion for this frame.
        // No speed overrides, teleports, direct velocity writes or navigation calls.
        void ApplyMovement(ACharacter& Character, float Frame) const;

        float GetStart() const { return Start; }
        uint32 GetId() const { return Id; }
        bool IsStrong() const { return bStrong; }
        int32 GetChanges() const { return Changes; }
        int32 GetRetimesUC541() const { return RetimesUC541; }
        const FVector& GetCommand() const { return Command; }
        float GetFraction() const { return Fraction; }
    private:
        bool bAttempted = false, bStrong = true;
        TWeakObjectPtr<ASoccerBall> Ball;
        TWeakObjectPtr<UAnimMontage> Montage;
        FVector Target = FVector::ZeroVector, Command = FVector::ZeroVector, Anchor = FVector::ZeroVector;
        float Fraction = 1.f, Start = -1.f, Due = -1.f, LastChange = -1.f;
        int32 Revision = -1, Changes = 0, RetimesUC541 = 0;
        bool TryEarlierUC541(const Prep::FInput& In, const TArray<FSoccerBallTrajectorySample>& Samples,
            float Now, const FTiming& Time, FStep& Step);
        uint32 Sequence = 0, Id = 0;
    };
}
