#pragma once

#include "SoccerLocomotionMovePlanner3431.h"
#include "SoccerTurnPlanner3422.h"
#include "Templates/Function.h"
#include "SoccerTurnFramePredictionUC55.h"

// Read-only two-stage search. The caller owns the authored contact geometry
// and a fresh ball trajectory. No actor, controller or animation side effects.
namespace SoccerTurnApproachPlanner343101
{
    struct FContactPoseUC51
    {
        FVector Feet[4] = {FVector::ZeroVector,FVector::ZeroVector,FVector::ZeroVector,FVector::ZeroVector};
    };
    struct FInput
    {
        SoccerLocomotionMovePlanner3431::FInput Move;
        SoccerTurnPlanner3422::FInput Turn;
        FVector Target = FVector::ZeroVector;
        float MinSpeed = 700.f, MinAngle = 40.f, HardAngle = 120.f;
        float MaxSpeedExclusive343104 = 0.f; // zero = no upper bound (Fast Run)
        float StartReach = 157.f, Reach = 80.f;
        float MinHeight = -15.f, MaxHeight = 82.f;
        float RearTolerance = 10.f, Lateral = 65.f;
        float ReferenceAngle = 0.f;
        bool bReferenceRight = false, bDirectional = true;
        // Opt-in full contact uncertainty window (human match autopasses).
        // Default false preserves every existing AI and legacy caller.
        bool bFullContactWindow343105385 = false;
        // Human first reverse at normal-run speed only. Keep other callers unchanged.
        bool bFrameAlignedFirstNormal34310538523 = false;
        // UC4.3.3 optional pure launch filter; unbound for AI/legacy/dribble.
        // Arguments are the predicted ball center, actor origin and velocity
        // at the candidate's native contact window. Never saved in a reservation.
        TFunction<bool(const FVector&,const FVector&,const FVector&)> ExitClearUC433;
        // UC5.1 opt-in AI-only held-frame braking + authored pose after
        // the native marker. Argument: seconds past marker at authored
        // rate 1 (the adapter converts to montage time using RateScale).
        // The read-only callback lives only for the current search.
        bool bFrameContactUC51 = false;
        // UC5.2: enabled only by the open-play AI adapter. A future nonzero
        // wait models actual steering; immediate rechecks use the adapter's
        // record of a previously applied preparation command, not reservation.
        bool bPreparedFrameUC52 = false;
        bool bPreparationAppliedUC52 = false;
        TFunction<bool(float,FContactPoseUC51&)> SampleFeetUC51;
        // UC5.3 observation only. PhysicalReach is the live horizontal
        // envelope, not an alternative acceptance limit for this search.
        bool bObserveReachUC53 = false;
        float PhysicalReachUC53 = 0.f;
        // UC5.4: opt-in for open-play AI preparation only. Frame-aligned
        // executable starts, finer steering, and the existing live envelope
        // at the future montage start. No effect on immediate candidates.
        bool bPredictivePreparationUC54 = false;
        // UC5.5 opt-in, AI adapter only. No world state or history in search.
        bool bFrameContactUC55 = false;
        SoccerTurnFramePredictionUC55::FModel FrameModelUC55;
        // UC6.1: independent human position-only opt-in. Preserve the human
        // world clock, synchronized braking reference and existing pose window.
        // No new timing grid or AI launch interval is applied.
        bool bHumanFrameContactUC61 = false;
        bool bHumanContactScopeUC61 = false; // adapter diagnostic context only
        SoccerTurnFramePredictionUC55::FModel HumanFrameModelUC61;
        // UC6.2: human authored foot pose at each existing contact sample.
        // Separate opt-in from AI and position prediction. Offset is signed
        // seconds from the marker at authored rate 1 (adapter applies RateScale).
        bool bHumanDynamicPoseUC62 = false;
        TFunction<bool(float,FContactPoseUC51&)> SampleHumanFeetUC62;
    };
    enum class EReject : uint8 { None, Path, Speed, Family, Start, Body, Time, Height, Reach, Direction, Foot, SelfPathUC433, PoseUC51, Count };
    struct FCandidate
    {
        bool bValid = false;
        float Wait = 0.f, Offset = 0.f, Fraction = 1.f, Rate = 1.f;
        float Speed = 0.f, Angle = 0.f, StartDistance = 0.f, Hit = 0.f;
        float WorstFoot = -1.f, WorstReach = -1.f, Score = 0.f;
        int32 Side = INDEX_NONE;
        FVector Command = FVector::ZeroVector;
    };
    struct FReachSampleUC53
    {
        float Worst = -1.f, Early = -1.f, Marker = -1.f, Late = -1.f;
        float Rate = 0.f, Wait = 0.f, Start = -1.f, Speed = 0.f;
        float WorstTime = 0.f, BallAlong = 0.f, PlayerAlong = 0.f, RelativeAlong = 0.f;
    };
    struct FReachAuditUC53
    {
        int32 Total = 0, Complete = 0, WithinPhysical = 0, BeyondPhysical = 0;
        int32 FirstEarly = 0, FirstMarker = 0, FirstLate = 0;
        // Best (smallest maximum horizontal separation) among complete
        // reach-rejected candidates. This is not a playable candidate.
        FReachSampleUC53 Best;
        void Accumulate(const FReachAuditUC53& Other)
        {
            Total+=Other.Total; Complete+=Other.Complete;
            WithinPhysical+=Other.WithinPhysical; BeyondPhysical+=Other.BeyondPhysical;
            FirstEarly+=Other.FirstEarly; FirstMarker+=Other.FirstMarker; FirstLate+=Other.FirstLate;
            if (Other.Best.Worst>=0.f && (Best.Worst<0.f || Other.Best.Worst<Best.Worst))
                Best=Other.Best;
        }
    };
    struct FResult
    {
        FCandidate Immediate, Prepared, Executable;
        int32 Tested = 0, Near = 0, PreparedNear = 0;
        int32 ExitCandidatesUC433 = 0;
        // Future approach states discarded before sampling a montage rate.
        int32 PrepStartRejectUC54 = 0;
        int32 Rejected[static_cast<int32>(EReject::Count)] = {};
        int32 ImmediateRejected[static_cast<int32>(EReject::Count)] = {};
        float BestMiss = -1.f;
        FReachAuditUC53 ImmediateReachUC53, PreparedReachUC53;
    };
    // Sample only the clean prefix of a ground trajectory; allow a genuinely
    // stopped ball to remain at its last sample. No extrapolation otherwise.
    bool SampleGround(const TArray<FSoccerBallTrajectorySample>& Samples, float T, FVector& Out);
    // FixedCommand restricts the search to one live preparation command.
    // FixedWait == 0 evaluates immediate starts only; no re-planning of direction.
    FResult Search(const FInput& In, const TArray<FSoccerBallTrajectorySample>& Samples,
        const FVector* FixedCommand = nullptr, float FixedFraction = 1.f, float FixedWait = 0.f);

    // Search only the reserved remaining time, relative to the original incoming
    // direction. Never extend a reservation or make an incremental yaw drift.
    struct FReplan343103
    {
        FCandidate Best;
        int32 Commands = 0, Viable = 0, Tested = 0;
        FReachAuditUC53 PreparedReachUC53;
        int32 Rejected[static_cast<int32>(EReject::Count)] = {};
    };
    FReplan343103 SearchRemaining343103(const FInput& In,
        const TArray<FSoccerBallTrajectorySample>& Samples, const FVector& Anchor,
        const FVector& Current, float Fraction, float Wait);
}
