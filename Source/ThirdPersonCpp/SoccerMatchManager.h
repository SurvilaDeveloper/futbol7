//SoccerMatchManager.h

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SoccerTeamTypes.h"
#include "SoccerFormationTypes.h"
#include "SoccerTacticTypes.h"
#include "SoccerPlayerInstructionTypes.h"
#include "SoccerFoulTypes.h"
#include "SoccerRestartState.h"
#include "SoccerMatchState.h"
#include "SoccerMatchPeriod.h"
#include "SoccerOpponentCoachTypes.h"
#include "SoccerPenaltyKickRestart.h"
#include "SoccerFreeKickRestart.h"
#include "SoccerGoalLineRestart.h"
#include "SoccerCoachMatchPlanTypes.h"
#include "SoccerCoachRuntimeDecisionTypes.h"
#include "SoccerMatchSquadTypes.h"
#include "SoccerSimulationSpeedSIM4.h"
#include "Engine/EngineBaseTypes.h"
#include "ShowFlags.h"
#include "SoccerMatchManager.generated.h"

class ASoccerBall;
class ASoccerMatchManager;
class ASoccerField;
class ASoccerAICharacter;
class ASoccerCharacterBase;
class AThirdPersonCppCharacter;
class ASoccerOffsideLineActor;
class ASoccerRestartRadiusActor;
class ASoccerInstantReplayManager;
class ACameraActor;
class ATargetPoint;
class APawn;
class USoundBase;
class UCurveTable;
class USkeletalMesh;
class USoccerPlayerAppearanceCatalog;
class USoccerClubProfile;
class USoccerSquadCatalog;
class USoccerCoachProfile;
class UGameViewportClient;

// SIM1.1: values only, independent of widgets and runtime actor identity.
// This is the initial configuration actually materialized for a simulation.
// A future batch runner can use the same shape of data, but must still resolve
// and validate the IDs before applying a new experiment to a fresh match.
struct FSoccerSimulationTeamConfigSIM11
{
    FName ClubId = NAME_None;
    ESoccerFormationSystem FormationSystem = ESoccerFormationSystem::OneThreeTwoOne;
    FSoccerTeamTacticalPlan TacticalPlan;
    TArray<FSoccerSlotTacticalInstruction> SlotInstructions;
    TMap<FName, FName> StartingLineupBySlot;
    TArray<FName> BenchPlayerIds;
    int32 UnknownProfileSlots = 0;
    int32 MaximumSubstitutions = 0;
    bool bSquadInitialized = false;
};

struct FSoccerSimulationMatchConfigSIM11
{
    FSoccerSimulationTeamConfigSIM11 PlayerTeam;
    FSoccerSimulationTeamConfigSIM11 OpponentTeam;
    ESoccerTeam FirstKickoffTeam = ESoccerTeam::PlayerTeam;
    float HalfDurationSeconds = 0.0f;
    bool bOpponentCoachAdaptive = false;
    bool bOpponentCoachControlsFormation = false;
    bool bOpponentCoachControlsCollectiveTactics = false;
    bool bOpponentCoachControlsIndividualInstructions = false;
    bool bOpponentCoachAutomaticSubstitutions = false;
    bool bPreMatchMenus = false;
};

// SIM3: diagnostic state only. Index 1..7 follows ESoccerRestartType.
struct FSimulationRestartCountersSIM3
{
    int32 Started = 0, Execution = 0, Returned = 0, Marked = 0;
    int32 Interrupted = 0, Retries = 0, Slow = 0;
    float TotalSeconds = 0.0f, MaxSeconds = 0.0f;
};

struct FSimulationRuleAuditSIM3
{
    FSimulationRestartCountersSIM3 Restart[8];
    int32 Decisions[2][8] = {};
    int32 Goals[2] = {}, Subs[2] = {};
    int32 EnterFailures = 0, HumanClaims = 0, WaitWarnings = 0;
    int32 GoalKickoffs = 0, GoalKickoffMismatch = 0;
    int32 HalfTimes = 0, SecondHalves = 0;
    int32 RosterChecks = 0, RosterFailures = 0;
    int32 Family = 0;
    bool bExecution = false, bMarked = false, bSlow = false;
    float Elapsed = 0.0f;
    bool bGoalPending = false;
    ESoccerTeam ExpectedKickoff = ESoccerTeam::PlayerTeam;
    int32 WaitKind = 0;
    float WaitSeconds = 0.0f;
    bool bWaitWarned = false, bHumanClaim = false;
    float ReportSeconds = 0.0f;
    double LastRealTime = -1.0;
    bool bEnabled = false, bFinal = false;

    void Begin(int32 NewFamily);
    void EnterExecution();
    void Close(bool bReturned);
};

// IC3.1: cumulative observational counters, reset only at match initialization.
// Weak actor keys keep replacements separate, while names survive actor removal.
struct FAttackSpaceBreakdownIC44
{
    float Anchor = 0.0f, Mates = 0.0f, Rivals = 0.0f, Lane = 0.0f, Role = 0.0f;
    bool bBlocked = false;
};

// IC5.4.1: stack-local, observational result of the existing raw selector.
// A probe must never publish a move, reserve a role or modify live counters.
struct FVacancyProbeIC541
{
    const TCHAR* Stage = TEXT("context");
    int32 Candidates = 0, Scored = 0;
    bool bRawAccepted = false, bHasScore = false;
    bool bSilentIC542 = false; // real election: raw evaluation, no diagnostic output
    float BestScore = 0.0f;
    float Threat = 0.0f, Other = 0.0f, HomeThreat = 0.0f, OtherHome = 0.0f;
};

// IC6.1: a single policy snapshot per normal role rebuild. No movement order,
// possession change or extra presser is owned by this state.
struct FCollectiveCounterPressSnapshotIC61
{
    TWeakObjectPtr<ASoccerAICharacter> Pressure;
    TWeakObjectPtr<ASoccerCharacterBase> Carrier;
    float Time = -1000.0f, LossTime = -1000.0f;
    bool bValid = false, bRegroup = false;
    // IC6.3.2: raw IC6.1 remains the comparison reference. Only an eligible
    // covered authorization can seed the next evaluation of the same pair.
    bool bRawRegroupIC632 = false, bCanContinueIC632 = false;
};

// IC6.2: a read-only tactical preference for the current controlled carrier.
struct FCollectiveCounterAttackSnapshotIC62
{
    TWeakObjectPtr<ASoccerCharacterBase> Carrier;
    float Time = -1000.0f, GainTime = -1000.0f;
    bool bValid = false, bRetain = false;
    // IC6.3.1: only a freshly revalidated candidate can sustain the preference.
    TWeakObjectPtr<ASoccerCharacterBase> StableRunnerIC631;
    int32 StableSlotIC631 = -1;
    bool bStableKeepIC631 = false;
};

// IC6.2.2: observational counters, independent of the tactical snapshot.
struct FCollectiveAttackRaceDiagnosticsIC622
{
    int32 PlayerBudget=0, BallBudget=0, BothBudget=0, RivalEarlier=0, Margin=0, Invalid=0;
    int32 WindowOnly=0, OverCap=0, Carry=0, Pass=0;
};

// One episode per observed opponent-to-team possession switch with counterattack
// requested. Same-team passes and repeated evaluations never start an episode.
// Cumulative counters are updated once per episode as facts become known.
struct FCollectiveAttackEpisodesIC622
{
    int32 Started=0, Evaluated=0, FirstKeep=0, EverKeep=0, EverOld=0, BothEver=0;
    int32 Switches=0, Switched=0, Untracked=0;
    double FirstKeepDelay=0.0;
    float GainTime=-1000.0f;
    bool bTracking=false, bEvaluated=false, bEverKeep=false, bEverOld=false;
    bool bBothEver=false, bLastKeep=false, bSwitched=false;

    void End() { bTracking=false; }
    void Begin(float Gain)
    {
        ++Started; GainTime=Gain; bTracking=true;
        bEvaluated=bEverKeep=bEverOld=bBothEver=bLastKeep=bSwitched=false;
    }
    void Observe(float Gain,float Now,bool bKeep,bool bOldKeep)
    {
        if (!bTracking || Gain!=GainTime) { ++Untracked; return; }
        if (!bEvaluated)
        {
            bEvaluated=true; ++Evaluated;
            if (bKeep) ++FirstKeep;
        }
        else if (bKeep!=bLastKeep)
        {
            ++Switches;
            if (!bSwitched) { bSwitched=true; ++Switched; }
        }
        bLastKeep=bKeep;
        if (bKeep && !bEverKeep)
        {
            bEverKeep=true; ++EverKeep; FirstKeepDelay+=FMath::Max(0.0f,Now-GainTime);
        }
        if (bOldKeep && !bEverOld) { bEverOld=true; ++EverOld; }
        if (bEverKeep && bEverOld && !bBothEver) { bBothEver=true; ++BothEver; }
    }
};

// IC6.3.1.1: observational continuity only. Never consulted by a policy.
enum class ECollectiveAttackStopIC6311 : uint8
{
    None, Control, Carrier, Turnover, Stale, Deadline, Runner, Probe,
    Context, Reset, Emergency, Final, Count
};

struct FCollectiveAttackRunIC6311
{
    int32 Started=0, Closed=0;
    double Total=0.0, Max=0.0;
    float StartTime=0.0f;
    bool bActive=false;

    // Returns true exactly once when an observed authorization ends.
    bool Observe(float Now,bool bKeep)
    {
        if (!FMath::IsFinite(Now)) return false;
        if (bKeep)
        {
            if (!bActive) { bActive=true; StartTime=Now; ++Started; }
            return false;
        }
        if (!bActive) return false;
        const double Duration=static_cast<double>(FMath::Max(0.0f,Now-StartTime));
        Total+=Duration; Max=FMath::Max(Max,Duration); ++Closed; bActive=false;
        return true;
    }
    double OpenSeconds(float Now) const
    {
        return bActive && FMath::IsFinite(Now) ? FMath::Max(0.0f,Now-StartTime) : 0.0;
    }
};

struct FCollectiveAttackContinuityIC6311
{
    using E=ECollectiveAttackStopIC6311;
    FCollectiveAttackRunIC6311 Raw, Stable;
    int32 Stops[static_cast<int32>(E::Count)]={};
    int32 BoundaryStops[static_cast<int32>(E::Count)]={};
    int32 Episodes=0, Reached=0, Early=0, Ready=0, Never=0, Lost=0, NoEvalAtEdge=0;
    float Gain=-1000.0f;
    bool bEpisode=false, bBoundary=false, bEverStable=false;
    E LastStop=E::None;

    void Begin(float NewGain)
    {
        EndEpisode(); ++Episodes; Gain=NewGain; bEpisode=true;
        bBoundary=bEverStable=false; LastStop=E::None;
    }
    void EndEpisode()
    {
        if (bEpisode && !bBoundary) ++Early;
        bEpisode=false;
    }
    void Observe(float Now,bool bRaw,bool bStable,E Reason)
    {
        Raw.Observe(Now,bRaw);
        if (Stable.Observe(Now,bStable))
        {
            LastStop=Reason==E::None ? E::Context : Reason;
            ++Stops[static_cast<int32>(LastStop)];
        }
        if (bEpisode && bStable) bEverStable=true;
    }
    void Boundary(float Now,float Duration,bool bEligible,bool bEvaluated)
    {
        if (!bEpisode || bBoundary || !FMath::IsFinite(Now) ||
            !FMath::IsFinite(Duration) || Now-Gain<FMath::Max(0.0f,Duration)) return;
        bBoundary=true; ++Reached;
        if (bEligible) ++Ready;
        else if (!bEverStable) { ++Never; if (!bEvaluated) ++NoEvalAtEdge; }
        else { ++Lost; ++BoundaryStops[static_cast<int32>(LastStop)]; }
    }
    int32 Pending() const { return Episodes-Reached-Early; }
    int32 Stop(E Reason) const { return Stops[static_cast<int32>(Reason)]; }
    int32 BoundaryStop(E Reason) const { return BoundaryStops[static_cast<int32>(Reason)]; }
};

// IC6.3.2 observational state. The run accumulator is the same generic
// duration primitive used for the offensive comparison; it owns no roles.
struct FCollectiveDefenseStabilityDiagnosticsIC632
{
    FCollectiveAttackEpisodesIC622 RawEpisodes, StableEpisodes;
    FCollectiveAttackRunIC6311 RawRun, StableRun;
    int32 Checks=0, RawKeep=0, StableKeep=0, Held=0;
    int32 Late=0, NoCover=0, NoHistory=0, OverBudget=0;
    int32 SamePair=0, PresserChange=0, CarrierChange=0, RawSuppressed=0, Suppressed=0;
    int32 Stops[static_cast<int32>(ECollectiveAttackStopIC6311::Count)]={};
    double ExtraMs=0.0, MaxExtraMs=0.0;
    TWeakObjectPtr<ASoccerAICharacter> LastPressure;
    TWeakObjectPtr<ASoccerCharacterBase> LastCarrier;
    bool bHasPair=false;

    void Begin(float Loss)
    {
        RawEpisodes.Begin(Loss); StableEpisodes.Begin(Loss);
        bHasPair=false; LastPressure.Reset(); LastCarrier.Reset();
    }
    void End() { RawEpisodes.End(); StableEpisodes.End(); bHasPair=false; }
    void ObserveRuns(float Now,bool bRaw,bool bStable,ECollectiveAttackStopIC6311 Reason)
    {
        RawRun.Observe(Now,bRaw);
        if (StableRun.Observe(Now,bStable))
            ++Stops[static_cast<int32>(Reason==ECollectiveAttackStopIC6311::None ? ECollectiveAttackStopIC6311::Probe : Reason)];
    }
};

// IC5 diagnostics are independent of the offensive diagnostic switches.
// IC6.3.3: runtime-only sample of the positional transition modifier.
// No stored world-space destination or ownership of a tactical role.
struct FCollectiveReorganizationStateIC633
{
    TWeakObjectPtr<ASoccerCharacterBase> Carrier;
    FSoccerTeamTacticalPlan Plan;
    float Epoch=-1000.0f, LastActive=-1000.0f, Window=0.0f, Duration=0.0f;
    float Start=-1000.0f, Modifier=0.0f;
    bool bArmed=false, bAttack=false, bFading=false;
    // IC6.3.3.2: a registered pass may suspend this positional context only.
    // Carrier stays the source until actual teammate control is revalidated.
    bool bPassSuspendedIC6332=false, bResumedPassIC6332=false;
    TWeakObjectPtr<ASoccerCharacterBase> PassReceiverIC6332, PassContactIC6332;
    float PassDeadlineIC6332=-1000.0f, PassSuspendTimeIC6332=-1000.0f;
};

// IC6.3.3.1: diagnostics only. A closure has one primary cause;
// explicit reset sources and observed control at a reset are separate evidence.
enum class ECollectiveReorganizationCloseIC6331 : uint8
{
    Other, Control, Carrier, Turnover, PassIntent, Danger, Restart, Phase,
    Substitution, Plan, Keeper, Config, Epoch, ResetAI, ResetAttack,
    Neutral, Miss, Reactivated, Final, PassDeadline, PassBroken, PassOpponentTouch, Count
};

struct FCollectiveReorganizationDetailIC6331
{
    int32 Before[static_cast<int32>(ECollectiveReorganizationCloseIC6331::Count)] = {};
    int32 During[static_cast<int32>(ECollectiveReorganizationCloseIC6331::Count)] = {};
    int32 ResetAI=0, ResetAttack=0, ResetPass=0;
    int32 ResetNoControl=0, ResetSame=0, ResetMate=0, ResetRival=0, ResetWithPassIntent=0;
    // First confirmed field-player control after a control/intent interruption.
    // This is independent of the gameplay sample and never re-arms it.
    TWeakObjectPtr<ASoccerCharacterBase> FollowCarrier;
    float FollowDeadline=-1000.0f;
    bool bFollowPending=false, bFollowAttack=false, bFollowPass=false;
    int32 FollowStart=0, FollowSame=0, FollowMate=0, FollowRival=0, FollowTimeout=0, FollowStop=0;
    int32 FollowPassStart=0, FollowPassSame=0, FollowPassMate=0, FollowPassRival=0, FollowPassTimeout=0, FollowPassStop=0;
    void FinishFollow(int32 Outcome)
    {
        if (!bFollowPending) return;
        switch (Outcome)
        {
        case 1: ++FollowSame; if (bFollowPass) ++FollowPassSame; break;
        case 2: ++FollowMate; if (bFollowPass) ++FollowPassMate; break;
        case 3: ++FollowRival; if (bFollowPass) ++FollowPassRival; break;
        case 4: ++FollowTimeout; if (bFollowPass) ++FollowPassTimeout; break;
        default: ++FollowStop; if (bFollowPass) ++FollowPassStop; break;
        }
        bFollowPending=false; bFollowPass=false; FollowCarrier.Reset(); FollowDeadline=-1000.0f;
    }
    void BeginFollow(const FCollectiveReorganizationStateIC633& Sample,float Deadline,bool bPass)
    {
        FinishFollow(0);
        bFollowPending=true; bFollowAttack=Sample.bAttack; bFollowPass=bPass;
        FollowCarrier=Sample.Carrier; FollowDeadline=Deadline;
        ++FollowStart; if (bPass) ++FollowPassStart;
    }
    int32 AttackQueries=0, DefenseQueries=0, AttackAllowed=0, DefenseAllowed=0;
    int32 DefCompact=0, DefShape=0, DefPriority=0, DefComp=0, DefOther=0;
    int32 DefBadBase=0, DefZero=0, PreviewQueries=0, PreviewUses=0;
    int32 AttackUsed=0, AttackEmpty=0, AttackNoQuery=0;
    int32 DefenseUsed=0, DefenseEmpty=0, DefenseNoQuery=0;
    int32 OrphanUses=0;
    int32 CurrentQueries=0, CurrentUses=0;
    void Arm() { CurrentQueries=0; CurrentUses=0; }
    void Query(bool bAttack,bool bPreview)
    {
        ++CurrentQueries;
        if (bAttack) ++AttackQueries; else ++DefenseQueries;
        if (bPreview) ++PreviewQueries;
    }
    void Use(bool bPreview) { ++CurrentUses; if (bPreview) ++PreviewUses; }
    void Close(bool bAttack,bool bFading,bool bComplete,ECollectiveReorganizationCloseIC6331 Why)
    {
        if (!bFading)
        {
            ++Before[static_cast<int32>(Why)];
            OrphanUses+=CurrentUses;
        }
        else
        {
            if (!bComplete) ++During[static_cast<int32>(Why)];
            if (bAttack)
            {
                if (CurrentUses>0) ++AttackUsed; else if (CurrentQueries>0) ++AttackEmpty; else ++AttackNoQuery;
            }
            else
            {
                if (CurrentUses>0) ++DefenseUsed; else if (CurrentQueries>0) ++DefenseEmpty; else ++DefenseNoQuery;
            }
        }
        Arm();
    }
};

struct FCollectiveReorganizationPassDiagnosticsIC6332
{
    int32 Attempts=0, BlockSource=0, BlockContext=0, BlockTime=0;
    int32 Suspended=0, SuspendWait=0, SuspendFade=0;
    int32 Resumed=0, ResumeWait=0, ResumeFade=0, Intended=0, OtherMate=0;
    int32 Deadline=0, RivalControl=0, RivalTouch=0, Broken=0, Context=0;
    int32 AttackUses=0, DefenseUses=0, UsedContexts=0;
    bool bCurrentUsed=false;
    double ResumeSeconds=0.0;
    float MaxResumeSeconds=0.0f;
};

struct FCollectiveReorganizationDiagnosticsIC633
{
    FCollectiveReorganizationPassDiagnosticsIC6332 PassIC6332;
    FCollectiveReorganizationDetailIC6331 Detail;
    int32 Armed=0, BeforeStart=0;
    int32 AttackStarts=0, DefenseStarts=0, Complete=0, Cancel=0, Neutral=0, Miss=0;
    int32 AttackRetain=0, AttackCounter=0, DefenseRegroup=0, DefensePress=0;
    int32 AttackSamples=0, DefenseSamples=0, Protected=0, NavReject=0, GeometryReject=0;
    double AttackShift=0.0, DefenseShift=0.0;
    float MaxAttackShift=0.0f, MaxDefenseShift=0.0f;
};

// IC7.1: observed formation geometry, in percent of pitch length/width.
// The nominal formation is a reference, not a commanded destination.
struct FCollectiveShapeExtentIC71
{
    int32 Count=0;
    double SumX=0.0;
    float MinX=0.0f, MaxX=0.0f, MinY=0.0f, MaxY=0.0f;
    void Add(float X,float Y)
    {
        if (Count==0) { MinX=MaxX=X; MinY=MaxY=Y; }
        else
        {
            MinX=FMath::Min(MinX,X); MaxX=FMath::Max(MaxX,X);
            MinY=FMath::Min(MinY,Y); MaxY=FMath::Max(MaxY,Y);
        }
        ++Count; SumX+=X;
    }
    double Center() const { return Count>0?SumX/Count:0.0; }
    float Depth() const { return MaxX-MinX; }
    float Width() const { return MaxY-MinY; }
};

struct FCollectiveShapeSampleIC71
{
    FCollectiveShapeExtentIC71 Actual, Nominal, ActualLines[3], NominalLines[3];
    int32 Humans=0, Outside=0, RoleMismatch=0;
    void Add(int32 Line,float X,float Y,float RefX,float RefY)
    {
        Actual.Add(X,Y); Nominal.Add(RefX,RefY);
        ActualLines[Line].Add(X,Y); NominalLines[Line].Add(RefX,RefY);
        if (X<0.0f || X>100.0f || FMath::Abs(Y)>50.0f) ++Outside;
    }
};

struct FCollectiveShapeGapIC71
{
    int32 Count=0, Inverted=0;
    double Sum=0.0, RefSum=0.0, EdgeSum=0.0, EdgeMax=0.0;
    void Observe(const FCollectiveShapeExtentIC71& Rear,const FCollectiveShapeExtentIC71& Front,
        const FCollectiveShapeExtentIC71& RefRear,const FCollectiveShapeExtentIC71& RefFront)
    {
        if (!Rear.Count || !Front.Count || !RefRear.Count || !RefFront.Count) return;
        const double Gap=Front.Center()-Rear.Center();
        const double Edge=static_cast<double>(Front.MinX)-Rear.MaxX;
        EdgeMax=Count==0?Edge:FMath::Max(EdgeMax,Edge);
        ++Count; Sum+=Gap; RefSum+=RefFront.Center()-RefRear.Center(); EdgeSum+=Edge;
        if (Gap<0.0) ++Inverted;
    }
};

struct FCollectiveShapeBucketIC71
{
    int32 Samples=0, Fade=0, HumanSamples=0, OutsidePlayers=0, RoleMismatch=0;
    double DepthSum=0.0, WidthSum=0.0, RefDepthSum=0.0, RefWidthSum=0.0;
    float DepthMax=0.0f, WidthMax=0.0f;
    int32 Plans[4]={0,0,0,0}; // balanced, retain/regroup, counter, other; controlled samples only
    FCollectiveShapeGapIC71 Gaps[3]; // DM, MF, DF when midfield absent
    void Observe(const FCollectiveShapeSampleIC71& Sample,bool bFade,int32 PlanIndex)
    {
        ++Samples; if (bFade) ++Fade;
        if (PlanIndex>=0 && PlanIndex<4) ++Plans[PlanIndex];
        if (Sample.Humans>0) ++HumanSamples;
        OutsidePlayers+=Sample.Outside; RoleMismatch+=Sample.RoleMismatch;
        DepthSum+=Sample.Actual.Depth(); WidthSum+=Sample.Actual.Width();
        RefDepthSum+=Sample.Nominal.Depth(); RefWidthSum+=Sample.Nominal.Width();
        DepthMax=FMath::Max(DepthMax,Sample.Actual.Depth());
        WidthMax=FMath::Max(WidthMax,Sample.Actual.Width());
        Gaps[0].Observe(Sample.ActualLines[0],Sample.ActualLines[1],Sample.NominalLines[0],Sample.NominalLines[1]);
        Gaps[1].Observe(Sample.ActualLines[1],Sample.ActualLines[2],Sample.NominalLines[1],Sample.NominalLines[2]);
        if (!Sample.ActualLines[1].Count)
            Gaps[2].Observe(Sample.ActualLines[0],Sample.ActualLines[2],Sample.NominalLines[0],Sample.NominalLines[2]);
    }
};

struct FCollectiveShapeDiagnosticsIC71
{
    int32 Attempts=0, BadRoster=0, BadGeometry=0;
    FCollectiveShapeBucketIC71 Buckets[5]; // attack, attack transition, defense, defense transition, free
};


// IC7.2: read-only geometry shared with IC7.1. Positions are percent of pitch length.
struct FCollectiveBalanceRosterIC72
{
    FCollectiveShapeSampleIC71 Sample;
    TWeakObjectPtr<ASoccerCharacterBase> Players[6];
    FName Slots[6];
    int32 Lines[6]={0,0,0,0,0,0};
    float X[6]={0,0,0,0,0,0};
    FVector Goal=FVector::ZeroVector, Forward=FVector::ZeroVector;
    float Length=0.0f;
    bool SameAssignments(const FCollectiveBalanceRosterIC72& Other) const
    {
        if (Sample.Actual.Count!=6 || Other.Sample.Actual.Count!=6) return false;
        for (int32 I=0;I<6;++I)
        {
            bool bFound=false;
            for (int32 J=0;J<6;++J)
                if (Players[I]==Other.Players[J] && Slots[I]==Other.Slots[J] && Lines[I]==Other.Lines[J]) { bFound=true; break; }
            if (!bFound) return false;
        }
        return true;
    }
};

// Pure scalar policy. Only excessive positive gaps are triggers; the lower
// band is a safety constraint, not an instruction to expand a compact team.
struct FCollectiveLineBalanceMathIC72
{
    static int32 Rear(int32 Pair) { return Pair==1?1:0; }
    static int32 Front(int32 Pair) { return Pair==0?1:2; }
    static bool HasPair(const FCollectiveShapeSampleIC71& S,int32 Pair)
    {
        if (Pair<0 || Pair>2 || (Pair==2 && S.ActualLines[1].Count)) return false;
        const int32 R=Rear(Pair), F=Front(Pair);
        return S.ActualLines[R].Count>0 && S.ActualLines[F].Count>0 &&
            S.NominalLines[R].Count>0 && S.NominalLines[F].Count>0 && Reference(S,Pair)>1.0;
    }
    static double Reference(const FCollectiveShapeSampleIC71& S,int32 Pair)
    { return S.NominalLines[Front(Pair)].Center()-S.NominalLines[Rear(Pair)].Center(); }
    static double Gap(const FCollectiveShapeSampleIC71& S,int32 Pair,int32 Line,double Offset)
    {
        const int32 R=Rear(Pair), F=Front(Pair);
        double Value=S.ActualLines[F].Center()-S.ActualLines[R].Center();
        if (Line==F) Value+=Offset/S.ActualLines[F].Count;
        else if (Line==R) Value-=Offset/S.ActualLines[R].Count;
        return Value;
    }
    static double Excess(const FCollectiveShapeSampleIC71& S,int32 Pair,double Value)
    { return FMath::Max(0.0,Value-(1.10*Reference(S,Pair)+2.0)); }
    static double Violation(const FCollectiveShapeSampleIC71& S,int32 Pair,double Value)
    { return Excess(S,Pair,Value)+FMath::Max(0.0,0.65*Reference(S,Pair)-Value); }
    static bool Improves(const FCollectiveShapeSampleIC71& S,int32 Pair,int32 Line,double BaseOffset,
        double Shift,double& Before,double& After)
    {
        Before=After=0.0;
        if (!HasPair(S,Pair) || Line<0 || Line>2 || !S.ActualLines[Line].Count ||
            (Line!=Rear(Pair) && Line!=Front(Pair)) || !FMath::IsFinite(BaseOffset) || !FMath::IsFinite(Shift)) return false;
        // Both the observed structure and the ordinary destination must have
        // an excessive gap. Do not fight an ordinary destination closing it.
        if (Excess(S,Pair,Gap(S,Pair,Line,0.0))<=0.0) return false;
        Before=Excess(S,Pair,Gap(S,Pair,Line,BaseOffset));
        After=Excess(S,Pair,Gap(S,Pair,Line,BaseOffset+Shift));
        if (Before<=0.0 || After>=Before-0.0001) return false;
        for (int32 P=0;P<3;++P)
        {
            if (!HasPair(S,P)) continue;
            const double Old=Gap(S,P,Line,BaseOffset), New=Gap(S,P,Line,BaseOffset+Shift);
            const double Actual=Gap(S,P,Line,0.0);
            if (Violation(S,P,New)>Violation(S,P,Old)+0.0001 ||
                (New<FMath::Min(0.0,Old)-0.0001)) return false;
            // The correction itself must not aggravate a second gap in the
            // current structure, even if the ordinary destination is distant.
            if (Violation(S,P,Actual+New-Old)>Violation(S,P,Actual)+0.0001) return false;
        }
        return true;
    }
    static float FindShift(const FCollectiveShapeSampleIC71& S,int32 Pair,int32 Line,double BaseOffset,
        float Cap,bool bAttack,double& Benefit)
    {
        Benefit=0.0;
        if (!HasPair(S,Pair) || Line<0 || Line>2 || !S.ActualLines[Line].Count ||
            !FMath::IsFinite(Cap) || Cap<=0.0f || !FMath::IsFinite(BaseOffset)) return 0.0f;
        const int32 Sign=Line==Rear(Pair)?1:(Line==Front(Pair)?-1:0);
        if (!Sign || (!bAttack && Sign>0)) return 0.0f; // never advance the defensive block in IC7.2
        const double ExcessNow=Excess(S,Pair,Gap(S,Pair,Line,0.0));
        const double ExcessBase=Excess(S,Pair,Gap(S,Pair,Line,BaseOffset));
        float Magnitude=static_cast<float>(FMath::Min(static_cast<double>(Cap),
            0.5*FMath::Min(ExcessNow,ExcessBase)*S.ActualLines[Line].Count));
        for (int32 Attempt=0;Attempt<5 && Magnitude>=0.10f;++Attempt,Magnitude*=0.5f)
        {
            const float Shift=Sign*Magnitude;
            double Before=0.0,After=0.0;
            if (Improves(S,Pair,Line,BaseOffset,Shift,Before,After)) { Benefit=Before-After; return Shift; }
        }
        return 0.0f;
    }
};

struct FCollectiveBalanceStateIC72
{
    FCollectiveBalanceRosterIC72 Roster;
    TWeakObjectPtr<ASoccerCharacterBase> Candidate, Carrier;
    FSoccerTeamTacticalPlan Plan;
    ESoccerFormationSystem Formation=ESoccerFormationSystem::OneThreeTwoOne;
    uint32 Generation=0;
    int32 Pair=-1, Line=-1;
    bool bAttack=false;
    float First=-1000.0f, Last=-1000.0f, Shift=0.0f;
};
struct FCollectiveBalanceDiagnosticsIC72
{
    int32 Samples=0, Context=0, BadRoster=0, NoExcess=0, NoCandidate=0, Pending=0, Ready=0;
    int32 BlockContext[4]={0,0,0,0}; // other, control, transition, danger
    int32 Queries=0, Stale=0, Priority=0, NoBenefit=0, Geometry=0, Nav=0, Used=0;
    int32 AttackUses=0, DefenseUses=0, Pairs[3]={0,0,0};
    double ShiftSum=0.0, BeforeSum=0.0, AfterSum=0.0;
    double SampleMs=0.0, SampleMaxMs=0.0, QueryMs=0.0, QueryMaxMs=0.0;
    float MaxShift=0.0f;
};

// IC6.4: observed coach requests at actual controlled-team switches.
struct FCollectiveTransitionRequestsIC64
{
    int32 GainBalanced=0, GainRetain=0, GainCounter=0, GainOther=0;
    int32 LossBalanced=0, LossRegroup=0, LossPress=0, LossOther=0;
    void Gain(ESoccerAttackingTransition Requested)
    {
        if (Requested==ESoccerAttackingTransition::Balanced) ++GainBalanced;
        else if (Requested==ESoccerAttackingTransition::RetainPossession) ++GainRetain;
        else if (Requested==ESoccerAttackingTransition::CounterAttack) ++GainCounter;
        else ++GainOther;
    }
    void Loss(ESoccerDefensiveTransition Requested)
    {
        if (Requested==ESoccerDefensiveTransition::Balanced) ++LossBalanced;
        else if (Requested==ESoccerDefensiveTransition::Regroup) ++LossRegroup;
        else if (Requested==ESoccerDefensiveTransition::CounterPress) ++LossPress;
        else ++LossOther;
    }
};

struct FCollectiveReorganizationTimingIC64
{
    int32 Calls=0;
    double TotalMs=0.0, MaxMs=0.0;
};

struct FCollectiveDefenseDiagnosticsIC5
{
    FCollectiveTransitionRequestsIC64 RequestsIC64;
    FCollectiveReorganizationDiagnosticsIC633 ReorganizationIC633;
    // IC6.1 counts observed possession switches and normal role rebuilds.
    int32 TransitionLossesIC61 = 0, TransitionCounterPressLossesIC61 = 0;
    int32 TransitionChecksIC61 = 0, TransitionBypassIC61 = 0;
    int32 TransitionKeepIC61 = 0, TransitionRegroupIC61 = 0;
    int32 TransitionCommittedIC61 = 0, TransitionLateIC61 = 0, TransitionNoCoverIC61 = 0;
    int32 TransitionPressSuppressedIC61 = 0;
    double TransitionArrivalIC61 = 0.0, TransitionBudgetIC61 = 0.0;
    double TransitionMsIC61 = 0.0, TransitionMaxMsIC61 = 0.0;
    float LastTransitionLogIC61 = -1000.0f;
    FCollectiveDefenseStabilityDiagnosticsIC632 DefenseStabilityIC632;
    // IC6.2 uses the same cumulative match diagnostic lifecycle as IC6.1.
    int32 AttackTransitionGainsIC62 = 0, AttackTransitionRequestedIC62 = 0;
    int32 AttackTransitionChecksIC62 = 0, AttackTransitionBypassIC62 = 0;
    int32 AttackTransitionKeepIC62 = 0, AttackTransitionRetainIC62 = 0;
    int32 AttackTransitionCarryIC62 = 0, AttackTransitionOutletIC62 = 0, AttackTransitionBothIC62 = 0;
    int32 AttackTransitionProbesIC62 = 0, AttackTransitionSafeIC62 = 0;
    int32 AttackTransitionLaneRejectIC62 = 0, AttackTransitionRaceRejectIC62 = 0;
    int32 AttackTransitionOffsideIC62 = 0, AttackTransitionAdvancedIC62 = 0;
    int32 AttackTransitionInferiorIC62 = 0, AttackTransitionNoProbeIC62 = 0;
    double AttackTransitionMsIC62 = 0.0, AttackTransitionMaxMsIC62 = 0.0;
    float LastAttackTransitionLogIC62 = -1000.0f;
    // IC6.2.1: shadow comparison on the same role rebuild, not a second decision.
    int32 AttackDynamicChecksIC621 = 0, AttackLegacyKeepIC621 = 0, AttackDynamicKeepIC621 = 0;
    int32 AttackDynamicRescuedIC621 = 0, AttackDynamicLostIC621 = 0, AttackDynamicChangedPathIC621 = 0;
    int32 AttackLegacyProbesIC621 = 0, AttackLegacySafeIC621 = 0;
    int32 AttackDynamicExtraIC621 = 0, AttackDynamicExtraSafeIC621 = 0;
    int32 AttackDynamicLaneRescueIC621 = 0, AttackDynamicRaceRescueIC621 = 0, AttackDynamicNewRejectIC621 = 0;
    int32 AttackDynamicShortSafeIC621 = 0, AttackDynamicEscapeSafeIC621 = 0;
    int32 AttackDynamicPathRejectIC621 = 0, AttackDynamicRaceRejectIC621 = 0, AttackDynamicOriginRejectIC621 = 0;
    int32 AttackDynamicPathTestsIC621 = 0;
    double AttackDynamicMsIC621 = 0.0, AttackDynamicMaxMsIC621 = 0.0;
    FCollectiveAttackRaceDiagnosticsIC622 AttackRaceIC622;
    FCollectiveAttackEpisodesIC622 AttackEpisodesIC622;
    FCollectiveAttackEpisodesIC622 AttackStableEpisodesIC631;
    int32 AttackStableChecksIC631=0, AttackStableRawKeepIC631=0, AttackStableKeepIC631=0;
    int32 AttackStableSavedIC631=0, AttackStableWindowIC631=0, AttackStableMarginIC631=0;
    int32 AttackStableExtendedChecksIC631=0, AttackStableExtendedKeepIC631=0;
    int32 AttackStableRevalidationFailIC631=0, AttackStableBypassIC631=0;
    int32 AttackStablePathTestsIC631=0;
    double AttackStableMsIC631=0.0, AttackStableMaxMsIC631=0.0;
    FCollectiveAttackContinuityIC6311 AttackContinuityIC6311;
    int32 Searches = 0, Candidates = 0, Pairs = 0, Changed = 0, Swapped = 0;
    int32 BelowGain = 0, NoBetter = 0, Insufficient = 0;
    int32 Protected = 0, LaneLoss = 0, WrongSide = 0, LegacyLoss = 0;
    double LaneDelta = 0.0, CenterDelta = 0.0, ReadingDelta = 0.0, Gain = 0.0, TotalMs = 0.0, MaxMs = 0.0;
    float LastChangeLog = -1000.0f;
    int32 SpatialSearches = 0, SpatialCandidates = 0, SpatialChanged = 0, SpatialNoNeed = 0;
    int32 SpatialUnsafe = 0, SpatialLate = 0, SpatialNavRejected = 0, SpatialNoGain = 0;
    int32 SpatialCrowded = 0, SpatialHumanClaim = 0;
    double SpatialLaneDelta = 0.0, SpatialPressureDelta = 0.0, SpatialVacancyGain = 0.0;
    double SpatialArrivalDelta = 0.0, SpatialShift = 0.0, SpatialGain = 0.0;
    double SpatialMs = 0.0, SpatialMaxMs = 0.0;
    float LastSpatialLog = -1000.0f;
    // IC5.2 counts rebuild requests, not individual match plays.
    int32 MarkSearches = 0, MarkContextRejected = 0, MarkMixed = 0, MarkZonal = 0;
    int32 MarkAssigned = 0, MarkPairs = 0, MarkChanged = 0, MarkInsufficient = 0, MarkNoBetter = 0, MarkBelowGain = 0;
    int32 MarkProtected = 0, MarkWrongSide = 0, MarkLegacyLoss = 0, MarkIndividualLoss = 0;
    // IC5.2.1: mutually exclusive first protection reasons per exchange.
    int32 MarkProtectExplicit = 0, MarkProtectHold = 0, MarkProtectCenter = 0, MarkProtectPress = 0;
    int32 MarkProtectOtherInstruction = 0, MarkProtectMarkerSub = 0, MarkProtectTargetSub = 0;
    int32 MarkProtectInvalid = 0, MarkProtectCover = 0;
    int32 MarkActualHandover = 0;
    double MarkLegacyDelta = 0.0, MarkForecastDelta = 0.0, MarkGain = 0.0;
    double MarkDistanceDelta = 0.0, MarkFutureDistanceDelta = 0.0, MarkMs = 0.0, MarkMaxMs = 0.0;
    float LastMarkLog = -1000.0f;
    // IC5.3: cumulative target requests, not unique plays or interceptions.
    int32 PassLaneSearches = 0, PassLaneNoReceivers = 0, PassLaneReceivers = 0;
    int32 PassLaneCandidates = 0, PassLaneChanged = 0, PassLaneNoGain = 0;
    int32 PassLaneUnsafe = 0, PassLaneLate = 0, PassLaneNoBenefit = 0, PassLaneNavRejected = 0;
    int32 PassLaneHumanClaim = 0;
    double PassLaneDelta = 0.0, PassLaneCurrentDelta = 0.0, PassLaneFutureDelta = 0.0;
    double PassLaneShift = 0.0, PassLaneArrivalDelta = 0.0, PassLaneGain = 0.0;
    double PassLaneMs = 0.0, PassLaneMaxMs = 0.0;
    float LastPassLaneLog = -1000.0f;
    // IC5.4 counts target requests, not unique departures or completed movements.
    int32 VacancySearches = 0, VacancyNoDeparture = 0, VacancyOtherPlayer = 0, VacancyNoNeed = 0;
    int32 VacancySignals = 0, VacancyCandidates = 0, VacancyChanged = 0, VacancyNoGain = 0;
    int32 VacancyUnsafe = 0, VacancyLate = 0, VacancyNoBenefit = 0, VacancyNavRejected = 0, VacancyHumanClaim = 0;
    double VacancyDelta = 0.0, VacancyHomeLoss = 0.0, VacancyGain = 0.0, VacancyShift = 0.0;
    double VacancyArrivalDelta = 0.0, VacancyDeparture = 0.0, VacancyThreat = 0.0, VacancyMs = 0.0, VacancyMaxMs = 0.0;
    float LastVacancyLog = -1000.0f;
    int32 VacancyRelativeRescuedIC542 = 0, VacancyRelativeRejectedIC542 = 0;
    int32 VacancyTacticalElectionsIC542 = 0, VacancyTacticalChangedIC542 = 0, VacancyTacticalNoRawIC542 = 0;
    int32 VacancyPartialChangedIC542 = 0;
    double VacancyCoreDeltaIC542 = 0.0, VacancyPartialDeltaIC542 = 0.0;
    // IC5.4.3: added temporal candidates, not completed movements.
    int32 VacancyTemporalRaysIC543 = 0, VacancyTemporalTestsIC543 = 0;
    int32 VacancyTemporalTriggeredIC543 = 0, VacancyTemporalAddedIC543 = 0;
    int32 VacancyTemporalScoredIC543 = 0, VacancyTemporalAdmittedIC543 = 0;
    int32 VacancyTemporalChangedIC543 = 0, VacancyTemporalRescuedIC543 = 0;
    double VacancyTemporalShiftIC543 = 0.0, VacancyTemporalArrivalIC543 = 0.0;
    // IC5.4.1: first-failure counters and bounded raw shadow comparisons.
    int32 VacancyDiagSearches = 0, VacancyDiagValidDeparture = 0, VacancyDiagInvalidAnchor = 0;
    int32 VacancyDiagRadius = 0, VacancyDiagDepth = 0, VacancyDiagGap = 0, VacancyDiagReturn = 0;
    int32 VacancyDiagNotCloser = 0, VacancyDiagAway = 0, VacancyDiagWeak = 0;
    double VacancyDiagGapSum = 0.0, VacancyDiagFutureGapSum = 0.0, VacancyDiagDepthSum = 0.0;
    int32 VacancyDiagNoCompensator = 0, VacancyDiagOtherChosen = 0, VacancyDiagElections = 0;
    int32 VacancyDiagEligible = 0, VacancyDiagRanked = 0, VacancyDiagRankNear = 0, VacancyDiagRankFar = 0, VacancyDiagHomeInvalid = 0;
    int32 VacancyDiagAnchor = 0, VacancyDiagThreat = 0, VacancyDiagCovered = 0, VacancyDiagBaseNear = 0;
    int32 VacancyDiagValueInvalid = 0, VacancyDiagNoDelta = 0, VacancyDiagHomeLoss = 0, VacancyDiagBelowGain = 0;
    int32 VacancyDiagScored = 0, VacancyDiagDepartureSamples = 0, VacancyDiagElectionSamples = 0, VacancyDiagActualSamples = 0;
    int32 VacancyDiagShadowPlayers = 0, VacancyDiagShadowComparable = 0, VacancyDiagShadowNominalAccepted = 0;
    int32 VacancyDiagShadowAlternativeAccepted = 0, VacancyDiagShadowRescued = 0, VacancyDiagShadowBetter = 0;
    double VacancyDiagShadowMs = 0.0, VacancyDiagShadowMaxMs = 0.0;
    float LastVacancyDiagDeparture = -1000.0f, LastVacancyDiagElection = -1000.0f, LastVacancyDiagActual = -1000.0f;
};

struct FCollectiveTriangleDiagnosticsIC31
{
    FString PlayerName;
    int32 TeamIndex = 0;
    int32 Searches = 0;
    int32 ContextRejected = 0;
    int32 NoPossession = 0;
    int32 Emergency = 0;
    int32 CarrierRejected = 0;
    int32 SelfRejected = 0;
    int32 NoControl = 0;
    int32 NoMates = 0;
    int32 Evaluated = 0;
    int32 Changed = 0;
    int32 SameTarget = 0;
    int32 BelowGain = 0;
    int32 MateSlots = 0;
    int32 MateIdentity = 0;
    int32 MateIneligible = 0;
    int32 MateOffside = 0;
    int32 MateRange = 0;
    int32 MateAccepted = 0;
    int32 Candidates = 0;
    int32 CandidateOffside = 0;
    int32 CandidateRange = 0;
    int32 CandidateValid = 0;
    int32 CandidateZeroQuality = 0;
    int32 CandidateZeroAngle = 0;
    int32 CandidateZeroLanes = 0;
    // IC3.2 counts per raw candidate request, not unique geometry calls.
    int32 RawCandidateOffsideIC32 = 0;
    int32 ProjectedCandidatesIC32 = 0;
    int32 RescuedCandidatesIC32 = 0;
    int32 RescuedPositiveIC32 = 0;
    int32 GeometryCacheHitsIC32 = 0;
    int32 RescuedBaseIC32 = 0;
    int32 SelectedProjectedIC32 = 0;
    int32 ChangedProjectedIC32 = 0;
    int32 BaseOffside = 0;
    int32 BaseRange = 0;
    int32 BaseValid = 0;
    int32 BaseZeroQuality = 0;
    int32 SelectedPositive = 0;
    double SumBaseQuality = 0.0;
    double SumSelectedQuality = 0.0;
    double SumGain = 0.0;
    double SumShift = 0.0;
    double SumGeometryMs = 0.0;
    double MaxGeometryMs = 0.0;
    double SumSpaceMs = 0.0;
    double MaxSpaceMs = 0.0;
    // IC4: separate observational counters; IC3.2 statistics remain intermediate.
    int32 ReleaseSearchesIC4 = 0;
    int32 ReleaseMovingMatesIC4 = 0;
    int32 ReleaseSignalsIC4 = 0;
    int32 ReleaseSearchesWithSignalIC4 = 0;
    int32 ReleaseCandidatesIC4 = 0;
    int32 ReleasePositiveIC4 = 0;
    int32 ReleaseChangedIC4 = 0;
    int32 ReleaseBelowGainIC4 = 0;
    double ReleaseSumGainIC4 = 0.0;
    double ReleaseSumShiftIC4 = 0.0;
    double ReleaseSumQualityIC4 = 0.0;
    double ReleaseSumMsIC4 = 0.0;
    double ReleaseMaxMsIC4 = 0.0;
    // IC4.2: candidate-level and search-level counters (cumulative).
    int32 ReleaseExtraTriedIC42 = 0;
    int32 ReleaseExtraEnvelopeIC42 = 0;
    int32 ReleaseExtraNavIC42 = 0;
    int32 ReleaseExtraDuplicateIC42 = 0;
    int32 ReleaseExtraAcceptedIC42 = 0;
    int32 ReleaseExtraChangedIC42 = 0;
    int32 ReleaseInvalidIC42 = 0;
    int32 ReleaseInvalidOffsideIC42 = 0;
    int32 ReleaseInvalidRangeIC42 = 0;
    int32 ReleaseSignalNoClearanceIC42 = 0;
    int32 ReleaseSignalNoReliefIC42 = 0;
    int32 ReleaseSignalOccupiedIC42 = 0;
    int32 ReleaseSignalOtherZeroIC42 = 0;
    int32 ReleaseSignalPositiveIC42 = 0;
    int32 ReleaseFarIC42 = 0;
    int32 ReleaseZeroIC42 = 0;
    int32 ReleaseCreditedIC42 = 0;
    int32 ReleaseNoBetterIC42 = 0;
    int32 ReleaseOutscoredIC42 = 0;
    int32 ReleaseComparedIC42 = 0;
    double ReleasePositiveQualityIC42 = 0.0;
    double ReleasePositiveBonusIC42 = 0.0;
    double ReleasePositiveCreditIC42 = 0.0;
    double ReleaseBestGainIC42 = 0.0;
    double ReleaseBestBaseDeltaIC42 = 0.0;
    int32 ReleaseSeedProposalsIC43 = 0;
    int32 ReleaseSeedEnvelopeIC43 = 0;
    int32 ReleaseSeedArrivalIC43 = 0;
    int32 ReleaseSeedQualityIC43 = 0;
    int32 ReleaseSeedRankedIC43 = 0;
    int32 ReleaseCandidateArrivalIC43 = 0;
    double ReleaseSelectedArrivalIC43 = 0.0;
    int32 CausalCountIC44 = 0, CausalSamplesIC44 = 0, CausalMismatchIC44 = 0;
    int32 CausalLaneLossIC44 = 0, CausalRawOpenIC44 = 0, CausalEffectiveOpenIC44 = 0;
    int32 CausalRawNewIC44 = 0, CausalEffectiveNewIC44 = 0, CausalFutureNewIC44 = 0;
    double CausalAnchorIC44 = 0, CausalMatesIC44 = 0, CausalRivalsIC44 = 0, CausalLaneIC44 = 0;
    double CausalRoleIC44 = 0, CausalSpacingIC44 = 0, CausalTriangleIC44 = 0;
    double CausalActualIC44 = 0, CausalEffectiveIC44 = 0, CausalRawFutureIC44 = 0, CausalEffectiveFutureIC44 = 0;
    double CausalMsIC44 = 0, CausalMaxMsIC44 = 0;
    float CausalLastSampleIC44 = -1000.0f;
    int32 DynamicCandidatesIC45 = 0, DynamicRelievedIC45 = 0, DynamicThreatenedIC45 = 0;
    int32 DynamicComparedIC45 = 0, DynamicNewIC45 = 0, DynamicPreventedIC45 = 0, DynamicDifferentIC45 = 0;
    double DynamicReliefIC45 = 0.0, DynamicRiskIC45 = 0.0, DynamicLegacyCreditIC45 = 0.0;
    double DynamicLegacyGainIC45 = 0.0, DynamicGainIC45 = 0.0;
    float LastSampleTime = -1000.0f;
};

// Stable off-ball decision retained during a live restart wait. The committed
// target is intentionally independent from frame-to-frame opponent movement;
// defenders may react to it, while attackers reconsider it only on their own
// scheduled decision and with hysteresis.
struct FRestartLivePositioningPlan
{
	FVector BaseTargetLocation = FVector::ZeroVector;
	FVector CommittedTargetLocation = FVector::ZeroVector;
	float LastEvaluatedScore = -BIG_NUMBER;
	float NextDecisionWorldTime = -1000.0f;
	int32 DecisionIndex = 0;
	int32 RepositionCount = 0;

	TWeakObjectPtr<ASoccerCharacterBase> MarkedAttacker;
	float MarkCommitUntilWorldTime = -1000.0f;
};

enum class ESoccerRestartRestrictionShape : uint8
{
	None,
	Circle,
	PenaltyArea
};

// Internal open-play pass alternatives. Kept as a plain C++ enum because the
// choice is calculated at runtime and does not need to be authored as an asset.
enum class ESoccerAttackPassType : uint8
{
	ToFeet,
	ForwardSpace,
	RetentionSpace
};

// PasesBots5: one prediction copied by value from the winning spatial sample.
struct FBotPassPlan5
{
    bool bValid = false;
    FVector Reception = FVector::ZeroVector;
    float ReceptionTime = 0.0f;
    float ContactDelay = 0.0f;
    float Continuity = 0.0f;
    float Margin = 0.0f;
};

struct FBotPassTrace5
{
    int32 Id = 0;
    TWeakObjectPtr<ASoccerAICharacter> Passer;
    TWeakObjectPtr<ASoccerCharacterBase> Receiver;
    FVector Target = FVector::ZeroVector;
    FBotPassPlan5 Plan;
    ESoccerAttackPassType Type = ESoccerAttackPassType::ToFeet;
    bool bAerial = false;
    float DecisionTime = 0.0f;
    float KickTime = -1.0f;
    uint32 LaunchSerial = 0;
    int32 LaunchRevision = 0;
    float TouchTime = -1.0f;
    bool bAerialContactConfirmed52 = false;
    float ControlWait52 = 0.50f;
    FVector TouchLocation = FVector::ZeroVector;
    float SpeedAtKick = -1.0f;
    float MinimumSpeed = -1.0f;
    float SpeedAtTouch = -1.0f;
};

// Optional, short-lived reference for the existing shared ground pursuit solver.
struct FBotPassReceptionHint5
{
    int32 Id = 0;
    FVector Reception = FVector::ZeroVector;
    float MaxExtraTime = 0.0f;
    float ContinuityWeight = 0.0f;
    const ASoccerMatchManager* Manager = nullptr;
};

// Diagnostic result for one requested-pass evaluation. Not persisted or replicated.
struct FHumanRequestedPassSelection
{
	FString Intent = TEXT("TO_FEET");
	FString RejectReason;
	FVector Target = FVector::ZeroVector;
	FVector Reception = FVector::ZeroVector;
	float IntentSpeed = 0.0f;
	float LeadDistance = 0.0f;
	float SafetyScore = 0.0f;
	float Score = -BIG_NUMBER;
	float ContactDelay = 0.0f;
	float BallTravelTime = 0.0f;
	float ReceiverArrivalTime = 0.0f;
	float ReceptionTime = 0.0f;
	float OpponentMargin = 0.0f;
	float Continuity = 0.0f;
	int32 Generated = 0;
	int32 StaticValid = 0;
	int32 Predicted = 0;
	int32 Valid = 0;
	int32 BlockedLanes = 0;
	int32 Intercepted = 0;
	int32 NoReception = 0;
	int32 RefinedGenerated = 0;
	int32 LowContinuitySamples = 0;
	int32 NegativeMarginSamples = 0;
	bool bEmergency = false;
};

// Observational only: does not drive possession, kick timing or referee state.
struct FHumanRequestedPassTrace
{
	int32 Id = 0;
	TWeakObjectPtr<ASoccerAICharacter> Passer;
	TWeakObjectPtr<AThirdPersonCppCharacter> Human;
	FHumanRequestedPassSelection Prediction;
	bool bAerial = false;
	float DecisionTime = -1.0f;
	float KickTime = -1.0f;
	float FirstTouchTime = -1.0f;
	float PreviousSpeed = 0.0f;
	float SpeedAtKick = 0.0f;
	float MinimumSpeed = BIG_NUMBER;
	float SpeedBeforeTouch = 0.0f;
	float SpeedAtTouch = 0.0f;
	FVector TouchBallLocation = FVector::ZeroVector;
	bool bIntentionalTouch = false;
};

enum class ESoccerVisualSubstitutionPhase : uint8
{
	None,
	OutgoingLeaving,
	IncomingEntering
};


// The referee's most recent confirmed event. The HUD observes Revision and
// draws the banner for DurationSeconds using real time (including pauses).
struct FSoccerMatchAnnouncement
{
    uint32 Revision = 0;
    FString Title;
    FString Detail;
    FLinearColor Accent = FLinearColor(0.90f, 0.77f, 0.29f, 1.0f);
    float DurationSeconds = 3.5f;
};

// Stage 5D: match analytics use authoritative decisions and controlled-ball time.
// Possession percentages exclude loose-ball intervals; no shots are inferred.
struct FSoccerMatchTeamStatistics5D
{
    float ControlledPossessionSeconds = 0.0f;
    int32 FreeKicksWon = 0; // includes free kicks awarded for offside
    int32 OffsidesCommitted = 0;
    int32 PenaltiesWon = 0;
    int32 CornersWon = 0;
    int32 ThrowInsWon = 0;
    int32 GoalKicksWon = 0;
    // Stage 5E. These counters are cumulative over both halves.
    int32 Shots = 0;
    int32 ShotsOnTarget = 0;
    int32 GoalkeeperSaves = 0;
};

struct FSoccerMatchStatistics5D
{
    FSoccerMatchTeamStatistics5D PlayerTeam;
    FSoccerMatchTeamStatistics5D OpponentTeam;
};

// Stage 5G: in-memory statistics for a stable player identity. No actor
// references are retained in the public history (substitutions can reuse actors).
struct FSoccerPlayerMatchStatistics5G
{
    FString PlayerKey;
    FName PlayerId = NAME_None;
    FString DisplayName;
    ESoccerTeam Team = ESoccerTeam::PlayerTeam;
    int32 ShirtNumber = 0;
    int32 Goals = 0;
    int32 OwnGoals = 0;
    int32 Assists = 0;
    int32 Shots = 0;
    int32 ShotsOnTarget = 0;
    int32 Saves = 0;
    // Stage 5H: actions confirmed by the pass/touch, possession and tackle systems.
    int32 PassesAttempted = 0;
    int32 PassesCompleted = 0;
    int32 Recoveries = 0;
    int32 Interceptions = 0;
    int32 CleanTackles = 0;
};

// 5I: chronological, in-memory record of confirmed match events. It holds
// only values (never character pointers), so substitutions cannot invalidate it.
struct FSoccerMatchTimelineEvent5I
{
    int32 Sequence = 0;
    float MatchSeconds = 0.0f;
    ESoccerMatchPeriod Period = ESoccerMatchPeriod::FirstHalf;
    bool bHasTeam = false;
    ESoccerTeam Team = ESoccerTeam::PlayerTeam;
    FString Title;
    FString Detail;
};

// Stage 5K: a complete, value-only final report. No Actor / UObject pointers:
// safe to serialize in a future history feature without needing the level.
// BuildFinalMatchReport5K populates it only after the match has ended.
struct FSoccerFinalMatchReport5K
{
    FString LocalClubName;
    FString RivalClubName;
    int32 LocalScore = 0;
    int32 RivalScore = 0;
    float PlayedSeconds = 0.0f;
    FSoccerMatchStatistics5D TeamStatistics;
    TArray<FSoccerPlayerMatchStatistics5G> Players;
    TArray<FSoccerMatchTimelineEvent5I> Events;
    FString BestPlayerName;
    ESoccerTeam BestPlayerTeam = ESoccerTeam::PlayerTeam;
    float BestPlayerRating = 0.0f;
    bool bHasBestPlayer = false;
};

enum class ESoccerConfirmedDecision5D : uint8
{
    Offside,
    FreeKick,
    Penalty,
    Corner,
    ThrowIn,
    GoalKick
};

UCLASS()
class THIRDPERSONCPP_API ASoccerMatchManager : public AActor
{
	GENERATED_BODY()

	friend class FSoccerPlayingState;
	friend class FSoccerBallOutOfPlayDelayState;
	friend class FSoccerPenaltyFoulDelayState;
	friend class FSoccerOffsideReviewFreezeState;
	friend class FSoccerPenaltyKickRestart;
	friend class FSoccerFreeKickRestart;
	friend class FSoccerGoalLineRestart;
	friend class FSoccerPenaltyConfigurationState;
	friend class FSoccerPenaltyPreparationState;
	friend class FSoccerPenaltyExecutionState;
	friend class FSoccerOffsideConfigurationState;
	friend class FSoccerOffsidePreparationState;
	friend class FSoccerOffsideExecutionState;
	friend class FSoccerFaultConfigurationState;
	friend class FSoccerFaultPreparationState;
	friend class FSoccerFaultExecutionState;
	friend class FSoccerCornerConfigurationState;
	friend class FSoccerCornerPreparationState;
	friend class FSoccerCornerExecutionState;
	friend class FSoccerGoalKickConfigurationState;
	friend class FSoccerGoalKickPreparationState;
	friend class FSoccerGoalKickExecutionState;
	friend class FSoccerThrowInConfigurationState;
	friend class FSoccerThrowInPreparationState;
	friend class FSoccerThrowInExecutionState;
	friend class FSoccerKickoffConfigurationState;
	friend class FSoccerKickoffPreparationState;
	friend class FSoccerKickoffExecutionState;

public:
	ASoccerMatchManager();

    const FSoccerMatchAnnouncement& GetLatestMatchAnnouncement() const
    {
        return LatestMatchAnnouncement;
    }

    // Read-only cumulative statistics for the current match.
    const FSoccerMatchStatistics5D& GetMatchStatistics5D() const
    {
        return MatchStatistics5D;
    }

    // Individual totals for both clubs, retaining player identity after changes.
    const TArray<FSoccerPlayerMatchStatistics5G>& GetPlayerStatistics5G() const
    {
        return PlayerStatistics5G;
    }

    // 5J: deterministic, reusable estimate based only on confirmed match events.
    // Returns a score between 1.0 and 10.0, rounded to one decimal. A missing
    // player record is NOT an automatic 6.0: the UI lists only tracked players.
    static float CalculatePlayerRating5J(const FSoccerPlayerMatchStatistics5G& Player);

    // Stage 5I: events are in time-of-occurrence order, with a stable sequence.
    const TArray<FSoccerMatchTimelineEvent5I>& GetMatchTimeline5I() const
    {
        return MatchTimeline5I;
    }

    // A standalone snapshot for the final report. Does not write to disk or
    // interfere with the live statistics / confirmed-event counters.
    bool BuildFinalMatchReport5K(FSoccerFinalMatchReport5K& OutReport) const;

    // Stage 5E: call only AFTER a genuine shot has launched the physical ball.
    // Passing, dribbling and goalkeeper clearances must not call this.
    void RegisterShot5E(ASoccerCharacterBase* ShootingCharacter);

    // Call at actual goalkeeper contact, BEFORE the ball is caught/rebounded.
    // A pass or a loose ball is never recorded as a save.
    void RegisterGoalkeeperSave5E(ASoccerAICharacter* SavingCharacter);

	virtual void Tick(float DeltaTime) override;

    // SIM1 is selected before Play, never switched during a running match.
    UFUNCTION(BlueprintPure, Category = "Soccer|Simulation|SIM1")
    bool IsSimulationModeSIM1() const { return bSimulationModeCapturedSIM1 ? bSimulationModeSelectedSIM1 : bEnableBotMatchSimulationSIM1; }

    // Only the explicit confirmation callbacks may advance pre-match menus.
    bool IsSimulationChoosingOpponentSIM11() const;
    bool IsSimulationChoosingFormationSIM11() const;
    void NotifySimulationClubConfirmedSIM11();
    void NotifySimulationFormationConfirmedSIM11();

    // Immutable initial configuration, available after a successful startup.
    const FSoccerSimulationMatchConfigSIM11* GetInitialSimulationConfigSIM11() const
    {
        return bSimulationConfigCapturedSIM11 ? &InitialSimulationConfigSIM11 : nullptr;
    }


	UFUNCTION(BlueprintPure, Category = "Soccer|Match")
		ASoccerBall* GetSoccerBall() const;

	/** Stage 9B central BodyVariantId -> SkeletalMesh resolver. */
	USkeletalMesh* ResolvePlayerBodyVariantMesh(FName BodyVariantId) const;

	/**
	 * Club identity occupying a temporary match side. PlayerTeam/OpponentTeam
	 * describe this match only and are not permanent club identities.
	 */
	UFUNCTION(BlueprintPure, Category = "Soccer|Club")
	USoccerClubProfile* GetClubProfileForTeam(ESoccerTeam Team) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Club")
	FName GetClubIdForTeam(ESoccerTeam Team) const;

	void SetClubProfileForTeam(
		ESoccerTeam Team,
		USoccerClubProfile* ClubProfile
	);

	UFUNCTION(BlueprintPure, Category = "Soccer|Club Selection")
	bool ShouldShowClubSelectionAtMatchStart() const;

	/** Applies both selected rosters and their match kits to existing actors. */
	UFUNCTION(BlueprintCallable, Category = "Soccer|Match Setup")
	bool MaterializeConfiguredMatchTeams();

	UFUNCTION(BlueprintPure, Category = "Soccer|AI Coach|Planning")
	FSoccerCoachMatchPlan GetOpponentTeamCoachPlan() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|AI Coach|Runtime")
	FSoccerCoachRuntimeDecision GetLastOpponentCoachRuntimeDecision() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Match Squad")
	FSoccerMatchSquadState GetMatchSquadState(ESoccerTeam Team) const;

	/** Queues a valid substitution and executes it at the next safe match pause. */
	UFUNCTION(BlueprintCallable, Category = "Soccer|Match Squad")
	bool RequestMatchSubstitution(
		ESoccerTeam Team,
		FName OutgoingPlayerId,
		FName IncomingPlayerId
	);

	UFUNCTION(BlueprintCallable, Category = "Soccer|Match Squad")
	bool CancelPendingMatchSubstitution(ESoccerTeam Team);

	UFUNCTION(BlueprintPure, Category = "Soccer|Match Squad")
	bool HasPendingMatchSubstitution(ESoccerTeam Team) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Match Squad")
	bool GetPendingMatchSubstitution(
		ESoccerTeam Team,
		FSoccerMatchSubstitutionRequest& OutRequest
	) const;

	bool IsCharacterInVisualSubstitution(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	/** Temporary Stage 9K keyboard tests. */
	void DebugRequestAutomaticSubstitution(ESoccerTeam Team);
	void DebugCyclePlayerTeamOutgoingSubstitute();
	void DebugCyclePlayerTeamIncomingSubstitute();
	void DebugConfirmPlayerTeamSubstitution();
	void DebugCancelPlayerTeamSubstitution();
	void DebugForceOpponentCoachSubstitutionDecision();

	/* Instant-replay recorder/playback manager. */
	ASoccerInstantReplayManager* GetInstantReplayManager() const;

	// Stage 10C geometry authority. Gameplay resolves goals and restarts from
	// ASoccerField instead of editor Target Points.
	const ASoccerField* GetSoccerField() const;

	float GetOwnGoalLineSign(ESoccerTeam Team) const;
	float GetOpponentGoalLineSign(ESoccerTeam Team) const;

	// Public field-space query used by AI decisions. Keeping this on the
	// MatchManager preserves team-side semantics while ASoccerField remains
	// the source of the underlying pitch geometry.
	FVector GetFieldAttackDirectionForTeam(
		ESoccerTeam Team
	) const;

	// Static level references such as HomePositionActor are authored for the
	// initial field ends. This keeps them tactical, while ASoccerField owns the
	// geometry and can rotate them 180 degrees after a future side swap.
	FVector GetTeamRebasedFieldReferenceLocation(
		ESoccerTeam Team,
		const FVector& ReferenceWorldLocation
	) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Match")
		ESoccerPossessionTeam GetPossessionTeam() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Match")
		ASoccerCharacterBase* GetPossessingCharacter() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Match")
		bool HasActiveAttack() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Match")
		ESoccerTeam GetCurrentAttackingTeam() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Match")
		ESoccerTeam GetCurrentDefendingTeam() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Match")
		ASoccerCharacterBase* GetLastTouchCharacter() const;

	// Shared pitch-geometry query used by match states and AI risk decisions.
	bool IsLocationInsidePenaltyAreaForTeam(
		const FVector& Location,
		ESoccerTeam DefendingTeam,
		float ExtraDepth = 0.0f,
		float ExtraHalfWidth = 0.0f
	) const;

	bool IsLocationInsideGoalAreaForTeam(
		const FVector& Location,
		ESoccerTeam DefendingTeam,
		float MarginCm = 0.0f
	) const;

	void RegisterIntentionalBallTouch(
		ASoccerCharacterBase* TouchingCharacter
	);

	// Records a physical body deflection without treating it as deliberate
	// play. This updates restart ownership while preserving an opponent's
	// pending offside snapshot, as required for rebounds from a defensive wall.
	bool RegisterPassiveBallDeflection(
		ASoccerCharacterBase* DeflectingCharacter,
		const FVector& ContactLocation
	);

	// A goalkeeper deflection/body rebound is an intentional touch but the ball
	// remains loose. Besides recording the rules touch, clear stale possession and
	// refresh open-play roles immediately so defenders react in the same frame.
	bool RegisterGoalkeeperReboundTouch(
		ASoccerAICharacter* Goalkeeper
	);

	// Records exactly one rules touch and turns the current possession into a
	// physical loose ball. Claiming is briefly locked while everyone may chase.
	bool BeginIntentionalLooseBallTouch(
		ASoccerCharacterBase* TouchingCharacter
	);

	// Ends logical control without manufacturing another touch. Used when a
	// physically simulated ball naturally escapes an AI carrier's reach.
	void ReleaseControlledBallPossession(
		ASoccerCharacterBase* ReleasingCharacter
	);

	bool CanCharacterClaimLooseBallNow(
		const ASoccerCharacterBase* Character
	) const;

	bool TryRegisterIntentionalBallTouch(
		ASoccerCharacterBase* TouchingCharacter
	);

	/* Tackle referee: evaluates, records and may start the corresponding match restart. */
	UFUNCTION(BlueprintCallable, Category = "Soccer|Fouls")
	FSoccerFoulDecision SubmitFoulIncident(const FSoccerFoulIncident& Incident);

    // Called once when a sliding tackle ends with a valid ball-only contact.
    // Does not alter physics or referee decisions.
    void RecordBallOnlyTackle5H(ASoccerCharacterBase* Tackler);

	UFUNCTION(BlueprintPure, Category = "Soccer|Match")
		ESoccerTeamPhase GetTeamPhase(ESoccerTeam Team) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Match")
		ESoccerMatchPlayState GetMatchPlayState() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Score")
		int32 GetPlayerTeamScore() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Score")
		int32 GetOpponentTeamScore() const;

	// Match clock / period API. The clock starts when the kickoff of each half
	// is actually taken, then runs continuously until that half expires.
	UFUNCTION(BlueprintPure, Category = "Soccer|Match|Time")
    ESoccerMatchPeriod GetCurrentMatchPeriod() const;
    /** Does not score, finalize, or archive this abandoned match. */
    void AbortMatch5M();
    bool IsMatchAborted5M() const { return bMatchAborted5M; }
    // At full-time, keep the pitch visible until the final whistle audio
    // finishes plus three additional seconds (uses wall-clock time).
    bool IsFullTimeSummaryDelayComplete5M() const;
    void SetSessionPaused5M(bool bPaused) { bSessionPaused5M = bPaused; }

	UFUNCTION(BlueprintPure, Category = "Soccer|Match|Time")
	float GetCurrentHalfElapsedSeconds() const;

	// Additional seconds awarded for lengthy restarts in the current half.
	UFUNCTION(BlueprintPure, Category = "Soccer|Match|Time")
	float GetCurrentHalfAddedTimeSeconds() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Match|Time")
	bool IsCurrentHalfInAddedTime() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Match|Time")
	float GetTotalMatchElapsedSeconds() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Match|Time")
	float GetCurrentHalfProgress() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Match|Time")
	float GetMatchProgress() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Match|Time")
	float GetHalfTimeRemainingSeconds() const;

	// Stage 5F. The break remains active until the player requests the
	// second-half kickoff. Requesting early never skips the field-side swap.
	UFUNCTION(BlueprintCallable, Category = "Soccer|Match|Time")
	void RequestHalfTimeContinue5F();

	UFUNCTION(BlueprintPure, Category = "Soccer|Match|Time")
	bool IsHalfTimeContinueRequested5F() const;


	UFUNCTION(BlueprintPure, Category = "Soccer|Match|Time")
	bool IsMatchPeriodGameplayActive() const;

	// Half-time field transition is deliberately exposed only to C++. During the
	// break the normal football AI is disabled, but AI controllers may still ask
	// for their staged corridor target so both teams can exchange ends without
	// converging through the centre of the pitch.
	bool IsHalfTimeFieldTransitionActive() const;
	bool GetHalfTimeFieldTransitionMoveTarget(
		const ASoccerAICharacter* SoccerAICharacter,
		FVector& OutMoveLocation,
		float& OutAcceptanceRadius
	) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Match|Time")
	bool ShouldShowMatchClockHUD() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Coach|Opponent")
	bool IsOpponentCoachAIEnabled() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Coach|Opponent")
	ESoccerOpponentCoachMode GetOpponentCoachMode() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Coach|Opponent")
	FString GetOpponentCoachModeDisplayName() const;

	// Formation selection/assignment is shared by editor/UI and now drives open-play structural anchors.
	UFUNCTION(BlueprintPure, Category = "Soccer|Formation")
	ESoccerFormationSystem GetFormationSystemForTeam(ESoccerTeam Team) const;

	UFUNCTION(BlueprintCallable, Category = "Soccer|Formation")
	void SetFormationSystemForTeam(
		ESoccerTeam Team,
		ESoccerFormationSystem FormationSystem
	);

	UFUNCTION(BlueprintPure, Category = "Soccer|Formation")
	FSoccerFormationDefinition GetFormationDefinitionForTeam(ESoccerTeam Team) const;

	// Team tactics are deliberately independent from the structural formation.
	// Stage 9: the stored plan now feeds the existing open-play AI decisions.
	UFUNCTION(BlueprintPure, Category = "Soccer|Tactics")
	FSoccerTeamTacticalPlan GetTacticalPlanForTeam(ESoccerTeam Team) const;

	UFUNCTION(BlueprintCallable, Category = "Soccer|Tactics")
	void SetTacticalPlanForTeam(
		ESoccerTeam Team,
		const FSoccerTeamTacticalPlan& TacticalPlan
	);

	bool ShouldUseCollectiveTacticsForOpenPlay(ESoccerTeam Team) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Tactics|Individual")
	FSoccerSlotTacticalInstruction GetSlotTacticalInstructionForTeam(
		ESoccerTeam Team,
		FName SlotId
	) const;

	UFUNCTION(BlueprintCallable, Category = "Soccer|Tactics|Individual")
	void SetSlotTacticalInstructionForTeam(
		ESoccerTeam Team,
		const FSoccerSlotTacticalInstruction& Instruction
	);

	// Replaces the complete instruction snapshot for the current formation.
	// Preset loading uses this instead of leaving stale instructions from slots
	// that belonged to a previously selected formation. Missing current slots are
	// rebuilt with their default Balanced instruction.
	UFUNCTION(BlueprintCallable, Category = "Soccer|Tactics|Individual")
	void SetSlotTacticalInstructionsForTeam(
		ESoccerTeam Team,
		const TArray<FSoccerSlotTacticalInstruction>& Instructions
	);

	UFUNCTION(BlueprintPure, Category = "Soccer|Tactics|Individual")
	TArray<FSoccerSlotTacticalInstruction> GetSlotTacticalInstructionsForTeam(
		ESoccerTeam Team
	) const;

	/**
	 * Pulls the persistent Director Technical setup into the live PlayerTeam.
	 * Lineup profile application can be disabled for in-match menu refreshes.
	 */
	UFUNCTION(BlueprintCallable, Category = "Soccer|Director Technical|Match Integration")
	bool ApplyPersistentDirectorTechnicalSetupToPlayerTeam(
		bool bApplyStartingLineupProfiles
	);

	UFUNCTION(BlueprintPure, Category = "Soccer|Formation|Menu")
	bool ShouldShowFormationMenuAtMatchStart() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Formation|Menu")
	bool ShouldPauseGameWhileFormationMenuOpen() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Formation")
	FVector GetFormationSlotWorldLocation(
		ESoccerTeam Team,
		const FSoccerFormationSlot& Slot
	) const;

	/* Stable runtime assignment used by the Stage 3 open-play structural layer. */
	UFUNCTION(BlueprintPure, Category = "Soccer|Formation")
	FName GetAssignedFormationSlotId(ASoccerCharacterBase* Character) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Formation")
	bool GetAssignedFormationSlotForCharacter(
		ASoccerCharacterBase* Character,
		FSoccerFormationSlot& OutSlot
	) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Formation")
	ASoccerCharacterBase* GetFormationSlotAssignedCharacter(
		ESoccerTeam Team,
		FName SlotId
	) const;

	bool IsKickoffTaker(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	bool IsKickoffFinalRunActiveForCharacter(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	float GetKickoffRunUpMoveAcceptanceRadius() const;

	FVector GetKickoffMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	// Destino comun usado por la IA durante cualquier reanudacion.
	// Devuelve la asignacion estable capturada para ese bot.
	FVector GetActiveRestartMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	// Comparte con los consumidores visuales el mismo criterio de llegada que
	// bloquea o habilita una reanudacion: destino, radio y velocidad residual.
	bool IsActiveRestartCharacterSettled(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	bool IsPenaltyKickRestartActive() const;
	bool IsPenaltyKickTaker(const ASoccerCharacterBase* Character) const;
	bool IsHumanPenaltyTaker(const AThirdPersonCppCharacter* Character) const;
	bool IsPenaltyKickDefendingGoalkeeper(const ASoccerAICharacter* Character) const;
	float GetPenaltyKickRunUpMoveAcceptanceRadius() const;
	float GetPenaltyKickGoalkeeperMoveAcceptanceRadius() const;

	// Debug/test helper: starts a penalty without requiring a foul incident.
	UFUNCTION(BlueprintCallable, Category = "Soccer|Fouls|Penalty|Debug")
	bool DebugStartPenaltyKickForTeam(ESoccerTeam RestartTeam);

	void HandleGoalScored(ESoccerTeam ScoringTeam);

	ESoccerAIOrder GetAIOrderForCharacter(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	FVector GetMaintainTeamShapeMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	//defense
	FVector GetDefensiveMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	bool IsGoalAreaDefenderCoordinationActiveForCharacter(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	bool TryGetGoalAreaAttackerHoldingWaitLocation(
		const ASoccerAICharacter* SoccerAICharacter,
		FVector& OutMoveLocation
	) const;

	bool TryAdjustGoalAreaAttackerBallChaseLocation(
		const ASoccerAICharacter* SoccerAICharacter,
		const FVector& DesiredBallLocation,
		FVector& OutMoveLocation
	) const;

	FVector GetGoalkeeperMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;


    uint32 GetCollectiveDestinationGenerationIC2() const { return CollectiveDestinationGenerationIC2; }

	FVector GetAttackShapeMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	FVector GetShotTargetLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	// Open-play carrying keeps the local dribble grid subordinate to the team
	// tactic. Shooting still uses GetShotTargetLocation(); only dribble/autopass
	// direction consumes this tactical intent target.
	FVector GetOpenPlayCarryIntentTargetLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	// Centro del arco propio de un equipo. Se expone para que la presion
	// defensiva pueda preferir el costado interior sin duplicar la geometria
	// del campo dentro de cada AIController.
	FVector GetOwnGoalCenterLocation(ESoccerTeam Team) const;

	ESoccerFieldZone GetFieldZoneForTeam(
		const FVector& WorldLocation,
		ESoccerTeam Team
	) const;

	ESoccerFieldZone GetCharacterFieldZone(
		const ASoccerCharacterBase* Character
	) const;

	ESoccerFieldZone GetBallFieldZoneForTeam(
		ESoccerTeam Team
	) const;

	ESoccerBallSituation GetBallSituationForCharacter(
		const ASoccerCharacterBase* Character
	) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Attack Shape")
		float GetBallCarrierForwardFreedomScore(
			const ASoccerAICharacter* BallCarrier
		) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Attack Shape")
		bool CanBallCarrierAdvanceAggressively(
			const ASoccerAICharacter* BallCarrier
		) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Attack Shape")
		bool ShouldBallCarrierPreferConservativeAction(
			const ASoccerAICharacter* BallCarrier
		) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Attack Shape")
		bool IsCharacterBreakingAttackingRole(
			const ASoccerCharacterBase* Character
		) const;

	FVector GetAttackCompensateCoverMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	// PasesBots2: disable the legacy simple fallback while the predictive path is enabled,
	// unless explicitly enabled for comparison in the editor.
	bool ShouldAllowSimpleAttackPassFallback() const
	{
		return !bEnableAttackPassSpatialPrediction || bAllowAttackPassSpatialLegacyFallback ||
			MatchPlayState != ESoccerMatchPlayState::Playing;
	}
	// Same settings are used in the preview and the actual aerial kick.
	void GetAttackPassAerialKickSettings(float& OutSpeed, float& OutMinTime, float& OutMaxTime) const
	{
		OutSpeed = FMath::Max(100.0f, AttackPassAerialHorizontalSpeed);
		OutMinTime = FMath::Max(0.05f, AttackPassAerialMinTravelTime);
		OutMaxTime = FMath::Max(OutMinTime, AttackPassAerialMaxTravelTime);
	}
	bool IsAttackPassSpatialPredictionEnabled() const { return bEnableAttackPassSpatialPrediction; }
	bool IsAttackPassSpatialLoggingEnabled() const { return bLogAttackPassSpatialEvaluation; }
	float GetAttackPassSpatialRetryInterval() const { return FMath::Clamp(AttackPassSpatialRetryInterval, 0.0f, 1.0f); }

	bool FindBestAttackPassOption(
		const ASoccerAICharacter* BallCarrier,
		ASoccerCharacterBase*& OutReceiver,
		FVector& OutTargetLocation,
		ESoccerAttackPassType& OutPassType,
		float& OutScore,
		bool bUsePossessionRetentionThreshold = false,
		bool bRequireCurrentPossession = true,
		bool* OutAerial = nullptr, FBotPassPlan5* OutPlan5 = nullptr
	) const;

	/*
	 * Toggles one of the two mutually exclusive human pass requests. Pressing
	 * the already active type disables it; pressing the other type switches it.
	 */
	UFUNCTION(BlueprintCallable, Category = "Soccer|Human Pass Request")
		bool ToggleHumanPassRequest(
			AThirdPersonCppCharacter* RequestingHuman,
			ESoccerHumanPassRequestType RequestType
		);

	// Compatibility wrapper for callers created during the first pass-request checkpoint.
	// Evaluated before the ball carrier's normal shot/pass/autopass decision.
	bool TryExecuteActiveHumanPassRequest(
		ASoccerAICharacter* Passer
	);

	// Called by the actual immediate or montage kick path, never by a preview.
	void NotifyHumanRequestedPassKick(ASoccerAICharacter* Passer, ASoccerBall* Ball,
		const FVector& PlannedTarget, bool bAerial);

	// During the initial request window, an unpressured teammate may keep carrying.
	bool ShouldWaitForHumanPassRequestIntent(const ASoccerAICharacter* Passer) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Human Pass Request")
		bool HasActiveHumanPassRequest() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Human Pass Request")
		ESoccerHumanPassRequestType GetActiveHumanPassRequestType() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Human Pass Request")
		float GetActiveHumanPassRequestRemainingTime() const;

	bool ShouldShowHumanPassRequestHUD() const;

	bool GetHumanPassRequestHUDBrief(
		FString& OutMessage,
		FLinearColor& OutColor
	) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Attack Decision")
		bool ShouldBallCarrierPreferShot(
			const ASoccerAICharacter* BallCarrier
		) const;

	bool ShouldDefensivePressureAttemptSteal(
		const ASoccerAICharacter* PressureCharacter,
		const ASoccerCharacterBase* InPossessingCharacter,
		const ASoccerBall* InSoccerBall
	) const;

	bool CanCharacterTouchBallNow(
		const ASoccerCharacterBase* Character
	) const;

	// Direct human ball actions are allowed only while open play is active,
	// except for the dedicated human penalty-taker execution window. This is a
	// stronger gate than CanCharacterTouchBallNow(): it is used before a click,
	// chase, tackle or charged kick can arm an action that might otherwise remain
	// pending until a restart finishes.
	bool CanHumanStartBallActionNow(
		const AThirdPersonCppCharacter* Character
	) const;

	// Devuelve true mientras la pelota está físicamente
	// adjunta a las manos de un arquero que posee la pelota.
	bool IsBallSecuredByGoalkeeperHands() const;

	// Protege una pelota asegurada en las manos del arquero frente a cualquier
	// otro jugador, incluido un compañero humano. La protección desaparece al
	// soltarla o colocarla en el piso.
	bool IsBallProtectedFromCharacter(
		const ASoccerCharacterBase* Character
	) const;

	// Registra el toque y actualiza la posesión inmediatamente,
	// sin esperar al próximo intervalo táctico de Playing.
	bool RegisterControlledBallPossession(
		ASoccerCharacterBase* NewPossessingCharacter
	);

	void StartNoRetouchRestriction(
		ASoccerCharacterBase* RestrictedCharacter
	);

	void ClearNoRetouchRestriction();

	bool CanCharacterBePassReceiverNow(
		const ASoccerCharacterBase* Passer,
		const ASoccerCharacterBase* Receiver
	) const;

	// Registra que una pelota libre no es un autopase: fue enviada a un
	// receptor concreto. Mientras la intencion siga siendo valida, el
	// pasador deja de ser candidato a recuperar y vuelve a su funcion tactica.
	void RegisterOpenPlayPassIntent(
		ASoccerCharacterBase* Passer,
		ASoccerCharacterBase* IntendedReceiver,
		const FVector& PassTargetLocation
	);

    // PasesBots5: live launch telemetry and optional reception coordination.
    void BeginBotPassTrace5(ASoccerAICharacter* Passer, ASoccerCharacterBase* Receiver,
        const FVector& Target, ESoccerAttackPassType Type, bool bAerial, const FBotPassPlan5& Plan);
    void NotifyBotPassKick5(ASoccerAICharacter* Passer, ASoccerBall* Ball, const FVector& Target, bool bAerial,
        const FVector& ExecutedTarget, float SpeedBeforeError, float SpeedAfterError);
    bool IsOpenPlayPassContactPreparationEnabled52() const { return bEnableOpenPlayPassContactPreparation52; }
    void NotifyBotPassAerialContact52(const ASoccerCharacterBase* Receiver, const ASoccerBall* Ball,
        int32 Surface, float RecoveryDelay);
    void LogBotPassKickIssue51(const ASoccerAICharacter* Passer, const FVector& Target, bool bAerial,
        const TCHAR* Reason, const ASoccerBall* Ball) const;
    int32 GetBotPassAerialDiagnosticId51(const ASoccerCharacterBase* Receiver, const ASoccerBall* Ball) const;
    void LogBotPassHintGate51(const ASoccerCharacterBase* Receiver, const TCHAR* Reason) const;
    bool TryGetBotPassReceptionHint5(const ASoccerCharacterBase* Receiver, const ASoccerBall* Ball,
        FBotPassReceptionHint5& OutHint) const;
    void LogBotPassReceptionChoice5(int32 Id, const FVector& First, const FVector& Selected,
        float ExtraTime, float QualityGain) const;
    bool IsBotPassReceptionSampleSafe5(const ASoccerCharacterBase* Receiver, const FVector& Location, float BallTime) const;

	// PasesBots4.1: preventive open-play selection, never a referee decision.
	bool IsAIPassReceiverOffside(const ASoccerAICharacter* Passer,
		const ASoccerCharacterBase* Receiver, float ContactDelay = 0.0f, bool bLog = true) const;
	bool CanAIExecuteOpenPlayPass(const ASoccerAICharacter* Passer,
		const ASoccerCharacterBase* Receiver, const FVector& Target, float Speed) const;
	void NotifyDelayedOpenPlayPassContact(ASoccerAICharacter* Passer, ASoccerBall* Ball);

	// PasesBots4.2: optional recovery of legal receiving positions in open play.
	bool ShouldConsiderAIOffsideRecovery(const ASoccerAICharacter* Character, ESoccerAIOrder Order) const;
	bool TryBuildAIOffsideRecoveryTarget(const ASoccerAICharacter* Character, const FVector& TacticalTarget,
		bool bAlreadyRecovering, const FVector& PreviousTarget, FVector& OutTarget,
		float& OutMargin, float& OutFutureMargin, float& OutReactionDelay) const;
	float GetAIOffsideRecoverySampleInterval() const { return FMath::Clamp(AIOffsideRecoverySampleInterval, 0.10f, 0.40f); }
	bool IsAIOffsideRecoveryLoggingEnabled() const { return bLogAIOffsideRecovery; }

	//offside

	void StartAttackRunReleaseForTeam(ESoccerTeam Team);

	void ClearAttackRunRelease();

	bool IsAttackRunReleaseActiveForTeam(ESoccerTeam Team) const;

	void ClearPendingOffsideSnapshot();

	bool IsOffsideRestartActive() const;

	bool IsOffsideRestartTaker(
		const ASoccerAICharacter* SoccerAICharacter
	) const;
	bool ShouldDefendingFreeKickCharacterFaceBall(
		const ASoccerAICharacter* SoccerAICharacter
	) const;
	bool IsFreeKickDefensiveWallMember(
		const ASoccerAICharacter* SoccerAICharacter
	) const;
	float GetFreeKickWallMoveAcceptanceRadius() const;

	bool IsHumanFreeKickTaker(
		const AThirdPersonCppCharacter* HumanCharacter
	) const;

	bool CanHumanFreeKickTakerExecuteNow(
		const AThirdPersonCppCharacter* HumanCharacter
	) const;

	// Common human execution query for stationary foot restarts. Free kicks keep
	// their dedicated runtime, while kickoff/goal kick/corner use the shared
	// non-free-kick claimant below. Input code should use this broader query.
	bool IsHumanFootRestartTaker(
		const AThirdPersonCppCharacter* HumanCharacter
	) const;

	bool CanHumanFootRestartTakerExecuteNow(
		const AThirdPersonCppCharacter* HumanCharacter
	) const;

	bool IsOffsideRestartFinalRunActiveForCharacter(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	float GetOffsideRestartRunUpMoveAcceptanceRadius() const;

	FVector GetOffsideRestartMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	bool IsThrowInRestartActive() const;

	// The human is never moved by this system. This query only exposes whether
	// AI off-ball targets may use the human as a receiver/coverage observation.
	bool IsActiveRestartLivePositioningActive() const;
	bool HasActiveRestartLivePositioningPlan(
		const ASoccerAICharacter* SoccerAICharacter
	) const;
	float GetActiveRestartLivePositioningMoveAcceptanceRadius() const;
	void CommitActiveRestartLivePositioningForHumanAction();

	// During the out-of-play continuation the ball remains physically outside,
	// but the AI may already move to the fixed throw-in tactical targets.
	bool IsThrowInDelayPositioningActive() const;

	bool IsThrowInTaker(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	bool IsHumanThrowInTaker(
		const AThirdPersonCppCharacter* HumanCharacter
	) const;

	bool CanHumanThrowInTakerExecuteNow(
		const AThirdPersonCppCharacter* HumanCharacter
	) const;

	bool IsHumanThrowInMovementLocked(
		const AThirdPersonCppCharacter* HumanCharacter
	) const;

	bool TryStartHumanThrowInToTarget(
		AThirdPersonCppCharacter* HumanCharacter,
		const FVector& RequestedTargetLocation
	);

	float GetThrowInPickupMoveAcceptanceRadius() const;

	bool IsThrowInTakerAnimationLocked(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	FVector GetThrowInMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	bool IsGoalLineRestartActive() const;

	bool IsGoalLineRestartTaker(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	bool IsGoalLineRestartTakerMovementLocked(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	bool IsGoalKickTakerFinalApproach(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	float GetGoalKickRunUpMoveAcceptanceRadius() const;

	FVector GetGoalLineRestartMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Goal Line Restart")
		ESoccerGoalLineRestartType GetGoalLineRestartType() const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Debug")
		bool ShouldDebugFreezeAICharacter(
			const ASoccerAICharacter* SoccerAICharacter
		) const;

	UFUNCTION(BlueprintPure, Category = "Soccer|Debug")
		bool ShouldDebugFrozenAIReleaseBall() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    // SIM1: runtime-only replacement before formation assignment and kickoff.
    UPROPERTY(EditAnywhere, Category = "Soccer|Simulation|SIM1")
    bool bEnableBotMatchSimulationSIM1 = false;

    // Empty: reuse an existing same-team field player's Blueprint class.
    UPROPERTY(EditAnywhere, Category = "Soccer|Simulation|SIM1")
    TSubclassOf<ASoccerAICharacter> SimulationFieldPlayerClassSIM1;

    // Empty: reuse session opponent, map opponent, or first available rival.
    UPROPERTY(EditAnywhere, Category = "Soccer|Simulation|SIM1")
    FName SimulationOpponentClubIdSIM1 = NAME_None;

    UPROPERTY(EditAnywhere, Category = "Soccer|Simulation|SIM1", meta = (ClampMin = "20.0", ClampMax = "70.0"))
    float SimulationCameraElevationSIM1 = 35.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Simulation|SIM1", meta = (ClampMin = "40.0", ClampMax = "90.0"))
    float SimulationCameraFOVSIM1 = 65.0f;

    // Percentage of the rendered 16:9 image reserved on each edge.
    UPROPERTY(EditAnywhere, Category = "Soccer|Simulation|SIM1.1.1", meta = (DisplayName = "Simulation Camera Screen Margin Percent SIM1.1.1", ClampMin = "0.5", ClampMax = "15.0"))
    float SimulationCameraScreenMarginPercentSIM111 = 2.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Simulation|SIM1")
    bool bSimulationCameraOppositeSideSIM1 = false;

    UPROPERTY(EditAnywhere, Category = "Soccer|Simulation|SIM1")
    bool bSimulationArchiveMatchSIM1 = false;

    // Interactive by default, with the original SIM1 unattended path retained.
    UPROPERTY(EditAnywhere, Category = "Soccer|Simulation|SIM1.1", meta = (DisplayName = "Show Pre Match Menus SIM1"))
    bool bShowPreMatchMenusSIM1 = true;

    enum class ESimulationPreMatchStageSIM11 : uint8
    {
        None, OpenClub, AwaitClub, OpenFormation, AwaitFormation, Confirmed
    };
    ESimulationPreMatchStageSIM11 SimulationPreMatchStageSIM11 = ESimulationPreMatchStageSIM11::None;
    bool bSimulationShowPreMatchMenusSelectedSIM11 = false;
    bool bSimulationConfigCapturedSIM11 = false;
    FSoccerSimulationMatchConfigSIM11 InitialSimulationConfigSIM11;
    void ProcessSimulationPreMatchSIM11();
    void CompleteSimulationStartupSIM11();
    void CaptureSimulationConfigSIM11();

    bool bSimulationModeCapturedSIM1 = false;
    bool bSimulationModeSelectedSIM1 = false;
    bool bSimulationClubsConfiguredSIM1 = false;
    bool bSimulationStartedSIM1 = false;
    bool bSimulationStartupFailedSIM1 = false;
    double SimulationStartupDeadlineSIM1 = 0.0;
    UPROPERTY(Transient)
    ACameraActor* SimulationCameraSIM1 = nullptr;
    UPROPERTY(Transient)
    ATargetPoint* SimulationHomeSIM1 = nullptr;
    UPROPERTY(Transient)
    APawn* SimulationViewerPawnSIM1 = nullptr;

    void InitializeMatchSIM1();
    void TryStartSimulationSIM1();
    void FailSimulationSIM1(const TCHAR* Reason);
    bool ConfigureSimulationClubsSIM1();
    bool BuildSimulationCameraTransformSIM1(FTransform& OutTransform, float& OutFOV) const;
    bool LogSimulationRosterSIM1(const TCHAR* Event, bool bPrint = true) const;

    // SIM4: capture once after the pre-match menus; default x1 is observational.
    UPROPERTY(EditAnywhere, Category = "Soccer|Simulation|SIM4", meta = (DisplayName = "Simulation Speed Multiplier SIM4", ClampMin = "1.0", ClampMax = "4.0", UIMin = "1.0", UIMax = "4.0"))
    float SimulationSpeedMultiplierSIM4 = 1.0f;
    UPROPERTY(EditAnywhere, Category = "Soccer|Simulation|SIM4")
    bool bUseSimulationFrameGuardSIM4 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Simulation|SIM4", meta = (DisplayName = "Simulation Max Frame Milliseconds SIM4", ClampMin = "40.0", ClampMax = "100.0"))
    float SimulationMaxFrameMillisecondsSIM4 = 60.0f;
    FSimulationSpeedRuntimeSIM4 SimulationSpeedRuntimeSIM4;
    void InitializeSimulationSpeedSIM4();
    void UpdateSimulationSpeedSIM4();
    void ApplySimulationSpeedSIM4(float DesiredRate, const TCHAR* Reason);
    void ReportSimulationSpeedSIM4(const TCHAR* Reason) const;
    void FinishSimulationSpeedSIM4(const TCHAR* Reason);

    // SIM4.1: local viewport optimization, independent of SIM4 time dilation.
    UPROPERTY(EditAnywhere, Category = "Soccer|Simulation|SIM4.1", meta = (DisplayName = "Use Simulation Unlit Rendering SIM4.1"))
    bool bUseSimulationUnlitRenderingSIM41 = true;
    bool bSimulationRenderingCapturedSIM41 = false;
    bool bOwnSimulationViewModeSIM41 = false;
    int32 SimulationOriginalViewModeSIM41 = -1;
    TWeakObjectPtr<UGameViewportClient> SimulationViewportSIM41;
    FEngineShowFlags SimulationOriginalShowFlagsSIM41{ESFIM_Game};
    void InitializeSimulationRenderingSIM41();
    void UpdateSimulationRenderingSIM41();
    void FinishSimulationRenderingSIM41(const TCHAR* Reason);

    // SIM3 only observes the existing referee and match-state machine.
    UPROPERTY(EditAnywhere, Category = "Soccer|Simulation|SIM3")
    bool bLogSimulationRulesSIM3 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Simulation|SIM3", meta = (ClampMin = "10.0", ClampMax = "180.0"))
    float SimulationStoppageWarningSecondsSIM3 = 45.0f;
    UPROPERTY(EditAnywhere, Category = "Soccer|Simulation|SIM3", meta = (ClampMin = "15.0", ClampMax = "180.0"))
    float SimulationRulesReportIntervalSIM3 = 60.0f;
    FSimulationRuleAuditSIM3 SimulationRulesSIM3;
    bool IsSimulationRulesActiveSIM3() const;
    void InitializeSimulationRulesSIM3();
    void ObserveSimulationStateSIM3(ESoccerMatchStateId StateId, ESoccerStatePhase Phase, bool bEntered);
    void ObserveSimulationLiveSIM3();
    void UpdateSimulationRulesSIM3(float DeltaTime);
    void ReportSimulationRulesSIM3(const TCHAR* Reason, bool bFinal);

	// Ground contacts are resolved centrally so each opposing pair is evaluated
	// exactly once. Strength supplies force/resistance, WeightKg supplies moderate
	// momentum/inertia, Balance supplies stability, and the response is swept.
	void UpdateGroundBodyContests(float DeltaTime);

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground")
	bool bEnableGroundBodyContests = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground", meta = (ClampMin = "0.01", ClampMax = "0.20"))
	float GroundBodyContestUpdateInterval = 0.04f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground", meta = (ClampMin = "0.0", ClampMax = "40.0"))
	float GroundBodyContestContactExtraRadius = 6.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground", meta = (ClampMin = "0.0", ClampMax = "200.0"))
	float GroundBodyContestMaximumVerticalSeparation = 70.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GroundBodyContestMomentumDriveWeight = 0.65f;

	// WeightKg contributes moderately to running momentum and inversely to the
	// acceleration suffered on impact. Strength remains the primary attribute.
	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground|Weight", meta = (ClampMin = "40.0", ClampMax = "120.0"))
	float GroundBodyContestReferenceWeightKg = 75.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground|Weight", meta = (ClampMin = "30.0", ClampMax = "100.0"))
	float GroundBodyContestMinimumWeightKg = 45.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground|Weight", meta = (ClampMin = "80.0", ClampMax = "180.0"))
	float GroundBodyContestMaximumWeightKg = 115.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground|Weight", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GroundBodyContestWeightMomentumInfluence = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground|Weight", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GroundBodyContestWeightInertiaInfluence = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GroundBodyContestMinimumDrive = 0.08f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GroundBodyContestNetDriveDeadZone = 0.03f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground", meta = (ClampMin = "0.0", ClampMax = "3000.0"))
	float GroundBodyContestPushAcceleration = 720.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground", meta = (ClampMin = "0.0", ClampMax = "600.0"))
	float GroundBodyContestMaximumPushSpeed = 165.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground", meta = (ClampMin = "0.0", ClampMax = "300.0"))
	float GroundBodyContestMaximumTranslationSpeed = 125.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground", meta = (ClampMin = "0.04", ClampMax = "0.50"))
	float GroundBodyContestPersistentPushHoldTime = 0.16f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GroundBodyContestOpposingVelocitySuppression = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground", meta = (ClampMin = "0.50", ClampMax = "1.50"))
	float GroundBodyBalanceReactionMultiplierAtZero = 1.08f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground", meta = (ClampMin = "0.50", ClampMax = "1.50"))
	float GroundBodyBalanceReactionMultiplierAtHundred = 0.92f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground", meta = (ClampMin = "0.50", ClampMax = "1.50"))
	float GroundBodyStrengthReactionMultiplierAtZero = 1.15f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Ground", meta = (ClampMin = "0.50", ClampMax = "1.50"))
	float GroundBodyStrengthReactionMultiplierAtHundred = 0.70f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Brace", meta = (ClampMin = "-1.0", ClampMax = "0.0"))
	float GroundBodyBraceRearDotThreshold = -0.20f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Brace", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GroundBodyBraceMaximumOwnMovementAlpha = 0.24f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Brace", meta = (ClampMin = "0.0", ClampMax = "0.50"))
	float GroundBodyRearSurpriseReactionDelay = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Brace", meta = (ClampMin = "0.10", ClampMax = "2.0"))
	float GroundBodyRearAwarenessHoldTime = 0.60f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Brace", meta = (ClampMin = "1.0", ClampMax = "3.0"))
	float GroundBodyRearSurpriseResponseMultiplier = 1.35f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Brace", meta = (ClampMin = "0.10", ClampMax = "1.0"))
	float GroundBodyBraceIncomingReactionScale = 0.68f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Brace", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GroundBodyBraceHoldTime = 0.22f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Physical Contest|Debug")
	bool bDrawGroundBodyContestDebug = false;

	float GroundBodyContestUpdateAccumulator = 0.0f;

	/** Shared visual catalog used by human and AI player profiles in this match. */
	UPROPERTY(EditAnywhere, Category = "Soccer|Player Appearance")
	USoccerPlayerAppearanceCatalog* PlayerAppearanceCatalog = nullptr;

	/** Club controlled by the human side for this match. */
	UPROPERTY(EditAnywhere, Category = "Soccer|Clubs")
	USoccerClubProfile* PlayerTeamClubProfile = nullptr;

	/** Rival club occupying OpponentTeam for this match. */
	UPROPERTY(EditAnywhere, Category = "Soccer|Clubs")
	USoccerClubProfile* OpponentTeamClubProfile = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Clubs")
	bool bShowClubSelectionAtMatchStart = true;

	UPROPERTY(Transient)
	FSoccerCoachMatchPlan OpponentTeamCoachPlan;

	UPROPERTY(Transient)
	USoccerCoachProfile* OpponentCoachProfile = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soccer|Coach|Opponent", meta = (AllowPrivateAccess = "true"))
	FSoccerCoachRuntimeDecision LastOpponentCoachRuntimeDecision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "Soccer|Match Squad", meta = (AllowPrivateAccess = "true"))
	FSoccerMatchSquadState PlayerTeamMatchSquadState;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "Soccer|Match Squad", meta = (AllowPrivateAccess = "true"))
	FSoccerMatchSquadState OpponentTeamMatchSquadState;

	UPROPERTY(Transient)
	TArray<FSoccerMatchSubstitutionRequest> PendingMatchSubstitutions;

	UPROPERTY(EditAnywhere, Category = "Soccer|Match Squad", meta = (ClampMin = "0", UIMin = "0", UIMax = "7"))
	int32 MaximumSubstitutionsPerTeam = 3;

	FName DebugSelectedPlayerTeamOutgoingId = NAME_None;
	FName DebugSelectedPlayerTeamIncomingId = NAME_None;

	FSoccerMatchSquadState& GetMutableMatchSquadState(ESoccerTeam Team);
	const FSoccerMatchSquadState& GetMatchSquadStateRef(ESoccerTeam Team) const;
	void InitializeMatchSquadState(
		ESoccerTeam Team,
		FName ClubId,
		const TMap<FName, FName>& StartingLineupBySlot,
		const TArray<FName>& BenchPlayerIds
	);
	void UpdatePendingMatchSubstitutions();
	bool IsSafeMomentForSubstitution() const;
	bool ExecuteMatchSubstitution(const FSoccerMatchSubstitutionRequest& Request);
	bool ExecuteMatchSubstitutionImmediate(
		const FSoccerMatchSubstitutionRequest& Request
	);
	bool TryStartVisualSubstitution(
		const FSoccerMatchSubstitutionRequest& Request
	);
	void UpdateVisualSubstitution(float DeltaTime);
	void BeginVisualSubstitutionIncomingEntry();
	void CompleteVisualSubstitution();
	void ResetVisualSubstitution(bool bRestoreOutgoingCharacter);
	bool MoveVisualSubstitutionCharacterTowards(
		ASoccerCharacterBase* SoccerCharacter,
		const FVector& TargetLocation,
		float MovementSpeed,
		float AcceptanceRadius,
		float DeltaTime
	);
	FVector BuildSubstitutionFieldLocation(
		float LocalLongitudinalOffset,
		float OutsideTouchlineDistance,
		float CharacterWorldZ
	) const;
	void ShowDebugPlayerTeamSubstitutionSelection(const FString& Prefix) const;

	UPROPERTY(EditAnywhere, Category = "Soccer|Match Squad|Visual Substitution", meta = (DisplayName = "Enable Visual Substitutions"))
	bool bEnableVisualBotSubstitutions = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Match Squad|Visual Substitution", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float SubstitutionBenchTouchlineSign = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Match Squad|Visual Substitution", meta = (ClampMin = "50.0"))
	float SubstitutionOutsideTouchlineDistanceCm = 150.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Match Squad|Visual Substitution", meta = (ClampMin = "0.0"))
	float SubstitutionIncomingWaitingLongitudinalOffsetCm = 150.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Match Squad|Visual Substitution", meta = (ClampMin = "50.0"))
	float SubstitutionOutgoingMovementSpeedCmPerSecond = 430.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Match Squad|Visual Substitution", meta = (ClampMin = "50.0"))
	float SubstitutionIncomingMovementSpeedCmPerSecond = 480.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Match Squad|Visual Substitution", meta = (ClampMin = "5.0"))
	float SubstitutionMovementAcceptanceRadiusCm = 35.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Match Squad|Visual Substitution", meta = (ClampMin = "1.0"))
	float SubstitutionVisualSequenceTimeoutSeconds = 18.0f;

	UPROPERTY(Transient)
	ASoccerCharacterBase* VisualSubstitutionOutgoingCharacter = nullptr;

	UPROPERTY(Transient)
	ASoccerAICharacter* VisualSubstitutionIncomingProxy = nullptr;

	FSoccerMatchSubstitutionRequest ActiveVisualSubstitutionRequest;
	ESoccerVisualSubstitutionPhase VisualSubstitutionPhase =
		ESoccerVisualSubstitutionPhase::None;
	FVector VisualSubstitutionOutgoingTarget = FVector::ZeroVector;
	FVector VisualSubstitutionIncomingTarget = FVector::ZeroVector;
	float VisualSubstitutionElapsedSeconds = 0.0f;
	bool bVisualSubstitutionAppliedHumanMoveInputLock = false;
	bool bVisualSubstitutionUsesHumanActorForEntry = false;

	int32 ApplySquadCatalogProfilesToTeam(
		ESoccerTeam Team,
		USoccerSquadCatalog* SquadCatalog
	);
	int32 ApplyCoachMatchPlanToTeam(
		ESoccerTeam Team,
		const FSoccerCoachMatchPlan& CoachPlan
	);
	int32 ApplySelectedClubKitsToTeam(ESoccerTeam Team);
	void ApplySelectedClubKitToCharacter(ASoccerCharacterBase* Character);
	void ApplySelectedClubKitToCharacter(
		ASoccerCharacterBase* Character,
		ESoccerTeam UniformTeam,
		ESoccerPlayerRole UniformPlayerRole
	);

	// Explicit match-state machine. Concrete restart families and Playing are
	// migrated incrementally; MatchPlayState remains only as a compatibility bridge.
	bool ActivateMatchState(TUniquePtr<ISoccerMatchState> NewState);
	void UpdateActiveMatchState(float DeltaTime);
	void RequestMatchStateTransition(ESoccerMatchStateTransition Transition);
	void ApplyPendingMatchStateTransition();
	void ClearActiveMatchState();
bool IsPenaltyMatchStateActive() const;
	bool IsOffsideMatchStateActive() const;
	bool IsFaultMatchStateActive() const;
	bool IsCornerMatchStateActive() const;
	bool IsGoalKickMatchStateActive() const;
	bool IsThrowInMatchStateActive() const;
	bool IsKickoffMatchStateActive() const;

    void PublishMatchAnnouncement(
        const FString& Title,
        const FString& Detail,
        const FLinearColor& Accent,
        float DurationSeconds = 3.5f
    );
    FString GetAnnouncementClubName(ESoccerTeam Team) const;
    FSoccerMatchAnnouncement LatestMatchAnnouncement;

    void AppendMatchTimeline5I(const FString& Title, const FString& Detail,
        bool bHasTeam = false, ESoccerTeam Team = ESoccerTeam::PlayerTeam);
    TArray<FSoccerMatchTimelineEvent5I> MatchTimeline5I;
    bool bFinalMatchArchived5L = false;
    double FullTimeSummaryRevealAtRealTime5M = -1.0;
    bool bMatchAborted5M = false;
    bool bSessionPaused5M = false;

    void RecordConfirmedDecision5D(ESoccerTeam BenefitingTeam,
        ESoccerConfirmedDecision5D DecisionType);
    void UpdateControlledPossession5D(float DeltaTime);
    FSoccerMatchStatistics5D MatchStatistics5D;
    TArray<FSoccerPlayerMatchStatistics5G> PlayerStatistics5G;

    FSoccerPlayerMatchStatistics5G* FindOrAddPlayerStatistics5G(
        ASoccerCharacterBase* Character);
    void ClearAssistCandidate5G();
    // Physical, controlled possession only (not loose-ball tactical ownership).
    void TrackControlledPossession5H(ASoccerCharacterBase* NewController);
    bool bHasPreviousControllerTeam5H = false;
    ESoccerTeam PreviousControllerTeam5H = ESoccerTeam::PlayerTeam;
    TWeakObjectPtr<ASoccerCharacterBase> PreviousController5H;
    float PreviousControllerTime5H = -1000.0f;
    // A confirmed completed pass can provide an assist, but never an attempted
    // or intercepted pass. Candidate expires and is checked at the shot.
    TWeakObjectPtr<ASoccerCharacterBase> AssistPasser5G;
    TWeakObjectPtr<ASoccerCharacterBase> AssistReceiver5G;
    float AssistPassWorldTime5G = -1000.0f;
    TWeakObjectPtr<ASoccerCharacterBase> PendingShotShooter5G;
    TWeakObjectPtr<ASoccerCharacterBase> PendingShotAssister5G;


    // One shot at a time: stores ownership and whether the outgoing physics
    // trajectory was heading into the opponent's goal mouth.
    bool bPendingShot5E = false;
    bool bPendingShotProjectedOnGoal5E = false;
    bool bPendingShotClassifiedOnTarget5E = false;
    ESoccerTeam PendingShotTeam5E = ESoccerTeam::PlayerTeam;
    float PendingShotWorldTime5E = -1000.0f;
    bool IsPendingShotRecent5E() const;
    bool IsBallHeadingIntoOpponentGoal5E(ESoccerTeam ShootingTeam) const;

	TUniquePtr<ISoccerMatchState> ActiveMatchState;
	ESoccerMatchStateTransition PendingMatchStateTransition = ESoccerMatchStateTransition::None;

	void FindSoccerBall();
	void InitializeInstantReplayRecorder();
	void ShutdownInstantReplayRecorder();
	void TryStartGoalInstantReplay(ESoccerTeam ScoringTeam);
	void StartPendingGoalInstantReplay();
	void FindSoccerField();
	void InitializeTeamFieldSides();
	void CaptureInitialHumanFieldReferences();
	void ApplySecondHalfFieldSideSwap();
	void RepositionHumansForCurrentFieldSide();

	void InitializeMatchClock();
	void UpdateMatchClock(float DeltaTime);
	void TryEndMatchPeriodIfTimeElapsed();
	bool IsBallLiveForPeriodEnd() const;
	float GetMaximumAllowedAddedTimeSeconds() const;
	float GetCurrentHalfEndTimeSeconds() const;
	void StartCurrentHalfClockIfNeeded();
	void PlayRefereeWhistle(USoundBase* SoundToPlay) const;
	void BeginHalfTime();
	void CompleteHalfTime();
	void BeginFullTime();
	void PrepareForMatchPeriodBreak();
	void SetMatchPeriodHumanMoveLock(bool bLocked);

	void InitializeHalfTimeFieldTransition();
	void UpdateHalfTimeFieldTransition();
	void ResetHalfTimeFieldTransition();
	bool AreAllHalfTimeFieldTransitionBotsComplete() const;

	void InitializeOpponentCoachAI();
	void UpdateOpponentCoachAI(float DeltaTime);
	void UpdateOpponentCoachSubstitutionAI(float DeltaTime);
	void SynchronizeMatchSquadActiveSlotsFromActors(ESoccerTeam Team);
	bool CanOpponentCoachChangePlanNow() const;
	ESoccerOpponentCoachMode DetermineDesiredOpponentCoachMode(
		float& OutEffectiveThreshold,
		FString& OutReason
	) const;
	USoccerCoachProfile* ResolveOpponentCoachProfile() const;
	float GetOpponentCoachEffectiveDecisionInterval() const;
	float GetOpponentCoachEffectiveMinimumChangeGap() const;
	float GetOpponentCoachAdjustedModeThreshold(
		ESoccerOpponentCoachMode Mode,
		bool bLargeScoreDifference
	) const;
	float CalculateFormationAttackBias(
		ESoccerFormationSystem FormationSystem
	) const;
	void ApplyOpponentCoachMode(ESoccerOpponentCoachMode NewMode);
	ESoccerFormationSystem GetOpponentCoachFormationForMode(
		ESoccerOpponentCoachMode Mode
	) const;
	FSoccerTeamTacticalPlan BuildOpponentCoachTacticalPlanForMode(
		ESoccerOpponentCoachMode Mode
	) const;
	TArray<FSoccerSlotTacticalInstruction> BuildOpponentCoachIndividualInstructionsForMode(
		ESoccerOpponentCoachMode Mode,
		ESoccerFormationSystem FormationSystem
	) const;
	FString GetOpponentCoachModeDisplayNameForMode(ESoccerOpponentCoachMode Mode) const;

	void UpdateHumanPassRequestState();
	void BeginHumanRequestedPassTrace(ASoccerAICharacter* Passer, AThirdPersonCppCharacter* Human,
		const FHumanRequestedPassSelection& Selection, bool bAerial);
	void UpdateHumanRequestedPassTrace();
	void ObserveHumanRequestedPassTouch(ASoccerCharacterBase* Character, bool bIntentional, bool bOffside);
	void FinishHumanRequestedPassTrace(const TCHAR* Outcome, bool bControlled = false);

	void ClearActiveHumanPassRequest(
		const FString& FeedbackMessage,
		const FLinearColor& FeedbackColor,
		bool bShowFeedback
	);

	void SetHumanPassRequestHUDBrief(
		const FString& Message,
		const FLinearColor& Color
	);

	ASoccerAICharacter* FindCurrentHumanPassRequestPasser(
		const AThirdPersonCppCharacter* RequestingHuman
	) const;


    void UpdateBotPassTrace5();
    void ObserveBotPassTouch5(ASoccerCharacterBase* Toucher, bool bIntentional, bool bOffside);
    void FinishBotPassTrace5(const TCHAR* Outcome, bool bControlled = false);
    bool HasBotPassReceiverControl5() const;

	void UpdateOpenPlayPassIntent();

	void ClearOpenPlayPassIntent();
    void ClearOpenPlayPassIntentInternalIC6332(bool bReorganizationTouchPendingIC6332);

	bool IsOpenPlayPassIntentValid() const;

	bool HasOpenPlayPassIntentForTeam(ESoccerTeam Team) const;

	void DetectPossession();

	void AssignFreeBallRoles();

	void AssignAttackDefenseRoles();

	void StartKickoff(ESoccerTeam TeamTakingKickoff);

	ASoccerAICharacter* FindKickoffTaker(
		ESoccerTeam TeamTakingKickoff
	) const;

	ASoccerAICharacter* FindKickoffReceiver(
		ESoccerTeam TeamTakingKickoff,
		const ASoccerAICharacter* KickoffTaker
	) const;

	void RecalculateKickoffRunUpGeometry();




	void ResetKickoffRunUpState();

	bool BuildRestartKickRunGeometryFromCurrentTaker(
		const ASoccerAICharacter* Taker,
		float RunThroughDistance,
		FVector& OutRunDirection,
		FVector& OutRunThroughLocation
	) const;

	void InitializeRestartKickContactTracking(
		FRestartKickContactTracker& Tracker,
		const ASoccerAICharacter* Taker
	) const;

	void ResetRestartKickContactTracking(
		FRestartKickContactTracker& Tracker
	) const;

	ERestartKickContactResult EvaluateRestartKickContact(
		const ASoccerAICharacter* Taker,
		const FVector& RunDirection,
		float MaxBallSurfaceGap,
		float MinimumFacingDot,
		FRestartKickContactTracker& Tracker
	) const;


	///////

	bool AreKickoffPlayersInLegalPositions() const;

	bool IsCharacterInLegalKickoffPosition(
		const ASoccerCharacterBase* Character
	) const;

	bool IsCharacterInOwnHalfForKickoff(
		const ASoccerCharacterBase* Character
	) const;

	bool IsCharacterInsideKickoffCenterCircle(
		const ASoccerCharacterBase* Character
	) const;

	FVector GetKickoffCenterLocation() const;
	FVector BuildLegalKickoffHomeLocation(
		const ASoccerAICharacter* SoccerAICharacter,
		const FVector& DesiredHomeLocation
	) const;

	//////

	FVector ProjectLocationToNavigation(
		const FVector& DesiredLocation,
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	ESoccerTeam GetOppositeTeam(ESoccerTeam Team) const;

	float GetFieldLateralOffsetForTeam(
		const FVector& WorldLocation,
		ESoccerTeam Team
	) const;

	FVector GetFieldRightDirectionForTeam(
		ESoccerTeam Team
	) const;

	void DrawFormationDebug() const;

	void DrawFormationDebugForTeam(
		ESoccerTeam Team
	) const;

	void DrawIndividualMarkingDebug() const;

	void DrawIndividualMarkingDebugForTeam(
		ESoccerTeam Team
	) const;

	void RebuildFormationAssignmentsForTeam(
		ESoccerTeam Team,
		ESoccerFormationSystem PreviousFormationSystem,
		bool bPreserveExistingAssignments
	);

	void EnsureSlotTacticalInstructionsForTeam(ESoccerTeam Team);

	TArray<FSoccerSlotTacticalInstruction>&
	GetMutableSlotTacticalInstructionsForTeam(ESoccerTeam Team);

	const TArray<FSoccerSlotTacticalInstruction>&
	GetSlotTacticalInstructionsForTeamInternal(ESoccerTeam Team) const;

	// Stage 7: resolve the instruction owned by the formation slot currently
	// occupied by this character. Individual instructions only participate in
	// open play; restart positioning and emergency restart logic stay isolated.
	bool TryGetOpenPlayIndividualInstructionForCharacter(
		const ASoccerCharacterBase* Character,
		FSoccerSlotTacticalInstruction& OutInstruction
	) const;

	ESoccerAIOrder ApplyIndividualAttackInstructionToOrder(
		const ASoccerAICharacter* SoccerAICharacter,
		ESoccerAIOrder BaseOrder
	) const;

	// Stage 8: explicit man-marking requests are coordinated at team level.
	// A slot may request one opponent slot, but emergency pressure/cover roles
	// remain authoritative and duplicate target assignments are avoided.
	void ClearExplicitIndividualMarkingAssignmentsForTeam(ESoccerTeam Team);

	void RebuildExplicitIndividualMarkingAssignmentsForTeam(
		ESoccerTeam DefendingTeam,
		const TArray<const ASoccerAICharacter*>& ExcludedCharacters,
        bool bAllowCollectiveExchangeIC52
	);

	ASoccerCharacterBase* ResolveRequestedIndividualMarkingTarget(
		const ASoccerAICharacter* Marker
	) const;

	ASoccerCharacterBase* GetExplicitIndividualMarkingTarget(
		const ASoccerAICharacter* Marker
	) const;

	ASoccerCharacterBase* GetCollectiveManMarkingTarget(
		const ASoccerAICharacter* Marker
	) const;

	ASoccerCharacterBase* GetDefensiveMarkedReceiverForCharacter(
		const ASoccerAICharacter* Marker
	) const;

	TMap<ASoccerAICharacter*, ASoccerCharacterBase*>&
	GetMutableExplicitIndividualMarkingAssignmentsForTeam(ESoccerTeam Team);

	const TMap<ASoccerAICharacter*, ASoccerCharacterBase*>&
	GetExplicitIndividualMarkingAssignmentsForTeamInternal(
		ESoccerTeam Team
	) const;

	TMap<ASoccerAICharacter*, ASoccerCharacterBase*>&
	GetMutableCollectiveManMarkingAssignmentsForTeam(ESoccerTeam Team);

	const TMap<ASoccerAICharacter*, ASoccerCharacterBase*>&
	GetCollectiveManMarkingAssignmentsForTeamInternal(ESoccerTeam Team) const;

	void CollectFormationPlayersForTeam(
		ESoccerTeam Team,
		TArray<ASoccerCharacterBase*>& OutPlayers
	) const;

	FVector2D GetFormationReferenceCoordinatesForCharacter(
		ESoccerTeam Team,
		const ASoccerCharacterBase* Character
	) const;

	float CalculateFormationAssignmentCost(
		ESoccerTeam Team,
		const ASoccerCharacterBase* Character,
		const FSoccerFormationSlot& CandidateSlot,
		const FSoccerFormationSlot* PreviousSlot,
		FName PreviousSlotId
	) const;

	const FSoccerFormationSlot* FindFormationSlotById(
		const FSoccerFormationDefinition& Definition,
		FName SlotId
	) const;

	TMap<ASoccerCharacterBase*, FName>& GetMutableFormationAssignmentsForTeam(
		ESoccerTeam Team
	);

	const TMap<ASoccerCharacterBase*, FName>& GetFormationAssignmentsForTeamInternal(
		ESoccerTeam Team
	) const;

	bool ShouldUseFormationForOpenPlayStructure(
		const ASoccerCharacterBase* Character
	) const;

	bool TryGetFormationStructuralReference(
		const ASoccerCharacterBase* Character,
		FSoccerFormationSlot& OutSlot,
		FVector& OutWorldLocation
	) const;

	FVector BuildDynamicTeamShapeLocation(
		ESoccerTeam Team,
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	FVector BuildDynamicTeamShapeLocationRaw(
		ESoccerTeam Team,
		const ASoccerAICharacter* SoccerAICharacter,
        bool bProjectToNav = true, float ExtraDepthAlphaIC633 = 0.0f
	) const;

	void BeginLiveTacticalShapeTransitionForTeam(ESoccerTeam Team);
	void UpdateLiveTacticalShapeTransitions();
	void ClearLiveTacticalShapeTransitionForTeam(ESoccerTeam Team);
	float GetLiveTacticalShapeTransitionAlpha(ESoccerTeam Team) const;
	FVector ApplyLiveTacticalShapeTransitionToLocation(
		ESoccerTeam Team,
		const ASoccerAICharacter* SoccerAICharacter,
		const FVector& DesiredLocation
	) const;
	bool AreTeamTacticalPlansEqual(
		const FSoccerTeamTacticalPlan& A,
		const FSoccerTeamTacticalPlan& B
	) const;

	float GetDynamicShapeBaseDepthAlpha(
		ESoccerTeam Team,
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	float GetDynamicShapeBaseDepthAlphaForRole(
		ESoccerTeamPhase TeamPhase,
		ESoccerPlayerRole PlayerRole
	) const;

	float GetFormationNeutralDepthAlphaForRole(
		ESoccerPlayerRole PlayerRole
	) const;

	// Stage 9: the collective plan modifies the existing open-play systems.
	// These helpers deliberately return neutral values outside Playing/restarts.
	const FSoccerTeamTacticalPlan& GetTacticalPlanForTeamInternal(
		ESoccerTeam Team
	) const;

	bool ShouldApplyCollectiveTacticsToOpenPlay(ESoccerTeam Team) const;
	void UpdateCollectiveTacticalTransitionTracking();
	bool IsCollectiveAttackingTransitionActiveForTeam(ESoccerTeam Team) const;
	bool IsCollectiveDefensiveTransitionActiveForTeam(ESoccerTeam Team) const;

    void UpdateCollectiveCounterPressIC61(ESoccerTeam Team, ASoccerAICharacter* Pressure);
    ECollectiveAttackStopIC6311 GetCollectiveDefenseSampleBlockIC632(ESoccerTeam Team,
        const FCollectiveCounterPressSnapshotIC61& Snapshot,float Now) const;
    void ObserveCollectiveDefenseStabilityIC632(ESoccerTeam Team,
        ECollectiveAttackStopIC6311 Forced=ECollectiveAttackStopIC6311::None,bool bEndEpisode=false);
    void ObserveAllCollectiveDefenseStabilityIC632(
        ECollectiveAttackStopIC6311 Forced=ECollectiveAttackStopIC6311::None,bool bEndEpisode=false);
    ESoccerDefensiveTransition GetEffectiveDefensiveTransitionIC61(ESoccerTeam Team,
        const ASoccerAICharacter* Pressure = nullptr) const;
    bool HasControlledCounterPressCarrierIC61(ESoccerTeam Team) const;
    bool IsCollectiveAttackStabilityEnabledIC631() const;
    bool CanContinueCollectiveAttackIC631(ESoccerTeam Team, const FCollectiveCounterAttackSnapshotIC62& Snapshot) const;
    // Observers only: no changes to snapshots, role assignment or tactical decisions.
    ECollectiveAttackStopIC6311 GetCollectiveAttackSampleBlockIC6311(ESoccerTeam Team,
        const FCollectiveCounterAttackSnapshotIC62& Snapshot,float Now) const;
    void ObserveCollectiveAttackContinuityIC6311(ESoccerTeam Team,
        ECollectiveAttackStopIC6311 Forced=ECollectiveAttackStopIC6311::None,bool bEndEpisode=false);
    void ObserveAllCollectiveAttackContinuityIC6311(
        ECollectiveAttackStopIC6311 Forced=ECollectiveAttackStopIC6311::None,bool bEndEpisode=false);
    void UpdateCollectiveCounterAttackIC62(ESoccerTeam Team);
    ESoccerAttackingTransition GetEffectiveAttackingTransitionIC62(ESoccerTeam Team) const;

    bool CanObserveCollectiveReorganizationIC633(ESoccerTeam Team, bool bAttack) const;
    bool MatchesCollectiveReorganizationIC633(ESoccerTeam Team, bool bAttack,
        const FCollectiveReorganizationStateIC633& Sample,float Epoch,float Window,float Duration) const;
    void UpdateCollectiveReorganizationIC633();
    bool ShouldLogReorganizationPassIC6332() const;
    ECollectiveReorganizationCloseIC6331 GetReorganizationPassContextBlockIC6332(ESoccerTeam Team,
        const FCollectiveReorganizationStateIC633& Sample) const;
    void SuspendCollectiveReorganizationForPassIC6332();
    bool UpdateReorganizationPassSuspensionIC6332(ESoccerTeam Team,FCollectiveReorganizationStateIC633& Sample,bool bMayResume);
    void CancelSuspendedReorganizationIC6332(ECollectiveReorganizationCloseIC6331 Why);
    void ObserveReorganizationPassClearIC6332();
    void ObserveReorganizationPassTouchIC6332(ASoccerCharacterBase* Toucher,
        const ASoccerCharacterBase* RegisteredPasser,const ASoccerCharacterBase* RegisteredReceiver);
    void ClearCollectiveReorganizationIC633(ECollectiveReorganizationCloseIC6331 Why=ECollectiveReorganizationCloseIC6331::Other);
    void CloseCollectiveReorganizationIC633(ESoccerTeam Team,bool bComplete=false,
        ECollectiveReorganizationCloseIC6331 Why=ECollectiveReorganizationCloseIC6331::Other);
    ECollectiveReorganizationCloseIC6331 DiagnoseReorganizationCloseIC6331(ESoccerTeam Team,
        const FCollectiveReorganizationStateIC633& Sample,ECollectiveReorganizationCloseIC6331 Why) const;
    float GetCollectiveReorganizationWindowResidualIC6331(const ASoccerAICharacter* Character,bool bAttack) const;
    bool ShouldLogCollectiveReorganizationDetailIC6331() const;
    void ObserveReorganizationFollowIC6331(bool bForceClose=false);
    void ObserveReorganizationDefenseBypassIC6331(const ASoccerAICharacter* Character,ESoccerAIOrder Order,bool bCompensation) const;
    float GetCollectiveReorganizationResidualIC633(const ASoccerAICharacter* Character,
        ESoccerAIOrder Order,bool bAttack) const;
    FVector ApplyCollectiveDefenseReorganizationIC633(const ASoccerAICharacter* Character,
        ESoccerAIOrder Order,const FVector& Ordinary) const;
    // IC6.4 diagnostics only: no policy may depend on this switch.
    bool ShouldCollectTransitionDiagnosticsIC64() const;
    void ReportCollectiveTransitionDiagnosticsIC64(const TCHAR* Reason,float Now,bool bFinal) const;
    int32 ReadCollectiveBalanceRosterIC72(ESoccerTeam Team,FCollectiveBalanceRosterIC72& Roster) const;
    bool CanObserveCollectiveLineBalanceIC72(ESoccerTeam Team,bool bAttack,int32* OutBlock=nullptr) const;
    bool IsFreeCollectiveLineBalancePlayerIC72(const ASoccerAICharacter* Character,bool bAttack,int32 Line) const;
    bool MatchesCollectiveLineBalanceIC72(ESoccerTeam Team,bool bAttack,const FCollectiveBalanceStateIC72& State,float Now) const;
    void UpdateCollectiveLineBalanceIC72();
    void SampleCollectiveLineBalanceIC72(ESoccerTeam Team,bool bAttack,float Now);
    void ClearCollectiveLineBalanceIC72();
    FVector ApplyCollectiveLineBalanceIC72(const ASoccerAICharacter* Character,ESoccerAIOrder Order,
        const FVector& Ordinary,bool bAttack,bool bProtectedSpace=false) const;
    void FlushCollectiveLineBalanceIC72(const TCHAR* Reason,bool bFinal);
    void UpdateCollectiveShapeDiagnosticsIC71();
    void FlushCollectiveShapeDiagnosticsIC71(const TCHAR* Reason,bool bFinal);
    void SampleCollectiveShapeIC71(ESoccerTeam Team,bool bControlled,ESoccerTeam ControlTeam,
        FCollectiveShapeDiagnosticsIC71& Stats) const;
    bool ShouldLogCollectiveReorganizationIC633() const;
    void RecordCollectiveReorganizationShiftIC633(ESoccerTeam Team,bool bAttack,float Shift) const;

	float GetCollectiveDefensiveBlockDepthOffsetAlpha(ESoccerTeam Team) const;
	float GetCollectiveAttackWidthScale(ESoccerTeam Team) const;
	float GetCollectiveAttackChannelLateralShift(ESoccerTeam Team) const;
	float GetCollectivePassToSpaceLeadDistance(ESoccerTeam Team) const;
	float GetCollectivePassRequiredScoreAdjustment(ESoccerTeam Team) const;

	bool ShouldCollectivePressureEngageBall(
		ESoccerTeam DefendingTeam,
		const ASoccerAICharacter* PressureCharacter
	) const;

	void FindClosestTwoAICharactersToBall(
		ESoccerTeam Team,
		ASoccerAICharacter*& OutClosest,
		ASoccerAICharacter*& OutSecondClosest
	);

	float GetBallRecoveryRankingTime(
		const ASoccerCharacterBase* Candidate
	) const;

	bool ShouldAIYieldBallRecoveryToHuman(
		ESoccerTeam Team,
		const ASoccerAICharacter* CandidateAI
	) const;

	ASoccerAICharacter* FindActiveAIAutoPassRecoveryCharacterForTeam(
		ESoccerTeam Team
	) const;

	bool IsImmediateDefensiveDangerForTeam(ESoccerTeam Team) const;
	bool IsDangerousLooseBallEmergencyForTeam(ESoccerTeam Team) const;
	bool TryGetDangerousLooseBallEmergencyDefendingTeam(
		ESoccerTeam& OutDefendingTeam
	) const;

	ESoccerPossessionTeam ConvertTeamToPossessionTeam(ESoccerTeam Team) const;

	bool DoesTeamHavePossession(ESoccerTeam Team) const;

	void ClearAttackState();
	void ClearFreeBallChaserMemory();

	void UpdateActiveRestartRestrictionSystem(float DeltaTime);

	ESoccerRestartRestrictionShape
	GetActiveRestartRestrictionShape() const;

	FVector GetActiveRestartRestrictionCenter() const;

	float GetActiveRestartRestrictionRadius() const;


	bool IsCharacterIllegalForActiveRestart(
		const ASoccerCharacterBase* Character
	) const;

	bool IsLocationIllegalForActiveRestart(
		const FVector& Location,
		ESoccerTeam CharacterTeam
	) const;

	bool AreActiveRestartOpponentsLegal() const;

	FVector BuildActiveRestartOpponentLegalLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	FVector BuildCircularRestartOpponentMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter,
		const FVector& DesiredTacticalLocation,
		const FVector& RestrictionCenter,
		float RequiredDistance,
		float ExtraDistance
	) const;

	FVector BuildPenaltyAreaRestartOpponentMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter,
		const FVector& DesiredTacticalLocation
	) const;

	float GetActiveRestartRestrictionViolationDepth(
		const FVector& Location
	) const;

	void UpdateActiveRestartHumanRestrictionIndicator();

	bool IsHumanOpponentIllegalForActiveRestart() const;

	bool IsActiveRestartHumanIndicatorEnabled() const;

	void SpawnActiveRestartHumanRestrictionIndicator();

	void DestroyActiveRestartHumanRestrictionIndicator();

	void UpdateActiveRestartIllegalBotRecovery(float DeltaTime);

	FVector BuildRestartEmergencyRecoveryStep(
		const ASoccerAICharacter* SoccerAICharacter,
		const FVector& LegalTargetLocation,
		float DeltaTime
	) const;

	void ResetActiveRestartRestrictionRecovery();

	void BeginRestartContext(
		ESoccerRestartType RestartType,
		ESoccerTeam RestartTeam,
		const FVector& RestartLocation
	);

	void EndRestartContext();

	bool IsRestartContextActive() const;

	FVector BuildActiveRestartMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	void CaptureActiveRestartAITargetLocations(
		bool bLegalPhase
	);

	float GetActiveRestartAcceptanceRadius(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	bool AreAllActiveRestartBotsSettled() const;

	bool AreActiveRestartLegalConditionsSatisfied() const;

	bool UpdateActiveRestartReadiness(
		float SetupStartTime,
		float MinimumSetupTime
	);

	void ResetActiveRestartReadyHold();

	// Live restart positioning starts only after the fixed legal setup is ready.
	// Throw-ins, corners, goal kicks and free kicks share the stable plan runtime
	// while preserving their own geometry, restrictions and execution flow.
	void BeginActiveRestartLivePositioning();
	void ResetActiveRestartLivePositioning();
	void UpdateActiveRestartLivePositioning(float DeltaTime);
	void LockActiveRestartLivePositioning();
	void CommitActiveRestartLivePositioningForAIAction();
	bool IsActiveRestartAILivePositioningWaitComplete() const;
	void InitializeActiveRestartLivePositioningPlans(float CurrentWorldTime);
	void UpdateActiveRestartLiveAttackingPlans(
		float CurrentWorldTime,
		bool bForceDecision
	);
	void UpdateActiveRestartLiveDefensivePlans(
		float CurrentWorldTime,
		bool bForceDecision
	);
	float ScoreActiveRestartLiveAttackingCandidate(
		const ASoccerAICharacter* SoccerAICharacter,
		const FVector& CandidateLocation,
		const FVector& BaseLocation,
		int32 DecisionIndex,
		int32 CandidateIndex
	) const;
	FVector SanitizeActiveRestartLivePositioningTarget(
		const ASoccerAICharacter* SoccerAICharacter,
		const FVector& RequestedLocation
	) const;
	FVector GetActiveRestartLiveThreatLocation(
		const ASoccerCharacterBase* AttackingCharacter
	) const;
	bool IsActiveRestartLiveTaker(
		const ASoccerCharacterBase* Character
	) const;
	int32 BuildActiveRestartLivePositioningSeed(
		const ASoccerCharacterBase* SubjectCharacter,
		int32 DecisionIndex,
		int32 Salt
	) const;
	void CommitBestActiveRestartLiveReceiver();
	void DrawActiveRestartLivePositioningDebug() const;

	bool UpdateNonFreeKickHumanTakerClaimDuringPreparation(
		ESoccerRestartType ExpectedRestartType
	);

	bool IsNonFreeKickHumanTakerClaimedFor(
		ESoccerRestartType ExpectedRestartType
	) const;

	bool ShouldNonFreeKickHumanTakerKeepExecutionClaim(
		ESoccerRestartType ExpectedRestartType
	) const;

	void AuthorizeNonFreeKickHumanTakerExecution(
		ESoccerRestartType ExpectedRestartType
	);

	void ReleaseNonFreeKickHumanTakerClaim();
	void ResetNonFreeKickHumanTakerRuntime();

	FVector BuildNonFreeKickFallbackTakerMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	bool IsTeamCurrentlyAttacking(ESoccerTeam Team) const;

	bool IsTeamCurrentlyDefending(ESoccerTeam Team) const;

	FVector GetAttackReferenceLocation(
		ESoccerTeam AttackingTeam
	) const;

	FVector BuildAttackShapeLocation(
		const ASoccerAICharacter* SoccerAICharacter,
		ESoccerAIOrder AttackOrder,
        bool bUseFutureDestinationsIC2 = false, float ResidualProgressIC633 = 0.0f,
        bool* OutProtectedAttackSpaceIC72 = nullptr
	) const;

	float GetAttackDepthAlphaForLocation(
		const FVector& Location,
		ESoccerTeam Team
	) const;

	int32 CountAdvancedTeammatesForCarrier(
		const ASoccerAICharacter* BallCarrier,
		float MinDepthAlpha
	) const;

	int32 CountCoverTeammatesBehindCarrier(
		const ASoccerAICharacter* BallCarrier,
		float MinBehindDepthAlphaGap
	) const;

	int32 CountOpponentPressureAroundCarrier(
		const ASoccerAICharacter* BallCarrier,
		float PressureRadius
	) const;

	bool HasClearForwardLaneForCarrier(
		const ASoccerAICharacter* BallCarrier,
		float LookAheadDistance,
		float LaneHalfWidth
	) const;

	ASoccerCharacterBase* GetCurrentAttackingBallCarrier(
		ESoccerTeam Team
	) const;

	ASoccerAICharacter* FindBestAttackCompensationAI(
		ESoccerTeam Team
	) const;

	float GetCarrierSoftMaxDepthAlphaForRole(
		ESoccerPlayerRole PlayerRole
	) const;

	FVector BuildAttackCompensationCoverLocation(
		const ASoccerAICharacter* CompensatingCharacter,
		const ASoccerCharacterBase* AdvancedCarrier
	) const;

	FVector AdjustAttackMoveLocationUsingSpace(
		const ASoccerAICharacter* SoccerAICharacter,
		const FVector& BaseLocation,
		ESoccerAIOrder AttackOrder,
        bool bUseFutureDestinationsIC2 = false, bool* OutProtectedAttackSpaceIC72 = nullptr
	) const;

    bool ShouldUseCollectiveSupportRolesIC2(ESoccerTeam Team) const;
    bool IsCollectiveSupportCandidateIC2(const ASoccerAICharacter* Candidate) const;

	float ScoreAttackSpaceCandidate(
		const ASoccerAICharacter* SoccerAICharacter,
		const FVector& CandidateLocation,
		const FVector& BaseLocation,
		ESoccerAIOrder AttackOrder,
        const TArray<const ASoccerCharacterBase*>& Actors,
        FAttackSpaceBreakdownIC44* BreakdownIC44 = nullptr
	) const;

	bool IsOpponentBlockingLaneToLocation(
		const ASoccerAICharacter* SoccerAICharacter,
		const FVector& TargetLocation,
		float LaneHalfWidth,
        const TArray<const ASoccerCharacterBase*>& Actors,
        const ASoccerCharacterBase* MovingRivalIC44 = nullptr,
        const FVector* FutureRivalIC44 = nullptr
	) const;

	bool BuildAttackPassTargetLocation(
		const ASoccerAICharacter* BallCarrier,
		const ASoccerCharacterBase* Receiver,
		ESoccerAIOrder ReceiverOrder,
		ESoccerAttackPassType PassType,
		FVector& OutTargetLocation,
		bool bCheckForwardArrival = true
	) const;

	bool FindBestSpatialAttackPassOption(
		const ASoccerAICharacter* BallCarrier, ASoccerCharacterBase*& OutReceiver,
		FVector& OutTargetLocation, ESoccerAttackPassType& OutPassType, float& OutScore,
		bool bUsePossessionRetentionThreshold, bool* OutAerial, FBotPassPlan5* OutPlan5) const;

	float ScoreAttackPassOption(
		const ASoccerAICharacter* BallCarrier,
		const ASoccerCharacterBase* Receiver,
		const FVector& PassTargetLocation,
		ESoccerAttackPassType PassType, bool* OutLaneBlocked = nullptr
	) const;

	float GetEarliestOpponentArrivalTimeToLocation(
		ESoccerTeam Team,
		const FVector& TargetLocation
	) const;

	// Stage 3: the tactical ReceiverAI remains responsible for preparation.
	// At execution time a bot may instead choose the human as the real pass
	// receiver when that option is safe and competitive with the planned bot.
	float ScoreRestartPassReceiverCandidate(
		ESoccerTeam RestartTeam,
		const ASoccerAICharacter* TakerAI,
		const ASoccerCharacterBase* Receiver,
		const FVector& TargetLocation,
		bool bAerialPass
	) const;

	void SelectActiveRestartExecutionReceiver(
		ESoccerTeam RestartTeam,
		ASoccerAICharacter* TakerAI,
		ASoccerAICharacter* PlannedReceiverAI,
		bool bAerialPass
	);

	FVector GetActiveRestartExecutionTargetLocation(
		const FVector& FallbackLocation
	) const;

	ASoccerCharacterBase* GetActiveRestartExecutionReceiver() const
	{
		return ActiveRestartExecutionReceiver;
	}

	bool IsActiveRestartExecutionReceiverHuman() const
	{
		return bActiveRestartExecutionReceiverIsHuman;
	}

	void ClearActiveRestartExecutionReceiver();

	FVector BuildHumanRequestedPassTargetLocation(
		const ASoccerAICharacter* Passer,
		const AThirdPersonCppCharacter* RequestingHuman,
		ESoccerHumanPassRequestType RequestType,
		FString& OutIntent,
		float& OutIntentSpeed,
		FVector& OutRunDirection,
		FVector& OutSearchDirection,
		float& OutUnclampedLead
	) const;

	FVector ClampHumanRequestedPassTarget(const FVector& Target, const AThirdPersonCppCharacter* RequestingHuman,
		ESoccerHumanPassRequestType RequestType) const;
	bool FindBestHumanRequestedPassTarget(const ASoccerAICharacter* Passer,
		const AThirdPersonCppCharacter* RequestingHuman, ESoccerHumanPassRequestType RequestType,
		FHumanRequestedPassSelection& OutSelection) const;

	bool IsHumanPassRequestIntentWindowOpen() const;

	bool IsHumanRequestedPassSafe(
		const ASoccerAICharacter* Passer,
		const AThirdPersonCppCharacter* RequestingHuman,
		ESoccerHumanPassRequestType RequestType,
		const FVector& PassTargetLocation,
		float& OutSafetyScore,
		FString& OutRejectReason
	) const;

	void ShowHumanPassRequestDebugMessage(
		const FString& Message,
		const FColor& Color
	);

	int32 CountOpponentsAroundLocation(
		ESoccerTeam Team,
		const FVector& Location,
		float Radius
	) const;

	int32 CountTeammatesAroundLocation(
		ESoccerTeam Team,
		const FVector& Location,
		float Radius,
		const ASoccerCharacterBase* IgnoreA,
		const ASoccerCharacterBase* IgnoreB
	) const;

	bool IsOpponentBlockingLaneBetweenLocations(
		ESoccerTeam Team,
		const FVector& StartLocation,
		const FVector& TargetLocation,
		float LaneHalfWidth
	) const;

	ASoccerAICharacter* FindBestAttackingSupportAI(
		ESoccerTeam AttackingTeam,
		const TArray<const ASoccerAICharacter*>& ExcludedCharacters
	) const;

	float ScoreAttackingSupportCandidate(
		ESoccerTeam AttackingTeam,
		const ASoccerAICharacter* Candidate
	) const;

	ASoccerAICharacter* FindBestAttackingSecondaryAI(
		ESoccerTeam AttackingTeam,
		const TArray<const ASoccerAICharacter*>& ExcludedCharacters,
		const ASoccerAICharacter* SelectedSupportAI
	) const;

	float ScoreAttackingSecondaryCandidate(
		ESoccerTeam AttackingTeam,
		const ASoccerAICharacter* Candidate,
		const ASoccerAICharacter* SelectedSupportAI
	) const;

	//defense
	FVector BuildDefendProtectGoalLaneLocation(
		const ASoccerAICharacter* SoccerAICharacter, bool bProjectToNav = true
	) const;

	FVector BuildDefendCoverCenterLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	FVector BuildDefendCompactShapeLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	ASoccerAICharacter* FindGoalkeeperForTeam(
		ESoccerTeam Team
	) const;

	bool TryBuildGoalAreaDefenderCoordinationContext(
		const ASoccerAICharacter* SoccerAICharacter,
		ASoccerAICharacter*& OutGoalkeeper,
		FVector& OutThreatLocation,
		FVector& OutOwnGoalLocation,
		FVector& OutAttackDirection,
		FVector& OutRightDirection
	) const;

	FVector AdjustDefensiveMoveLocationForGoalAreaCoordination(
		const ASoccerAICharacter* SoccerAICharacter,
		ESoccerAIOrder CurrentOrder,
		const FVector& BaseDesiredLocation
	) const;

	FVector BuildGoalAreaFarPostCoverLocation(
		const ASoccerAICharacter* SoccerAICharacter,
		const ASoccerAICharacter* Goalkeeper,
		const FVector& ThreatLocation,
		const FVector& OwnGoalLocation,
		const FVector& AttackDirection,
		const FVector& RightDirection
	) const;

	FVector BuildGoalAreaSecondaryCoverLocation(
		const ASoccerAICharacter* SoccerAICharacter,
		const ASoccerAICharacter* Goalkeeper,
		const FVector& ThreatLocation,
		const FVector& OwnGoalLocation,
		const FVector& AttackDirection,
		const FVector& RightDirection
	) const;

	FVector MoveDefensiveLocationOutsideGoalkeeperCorridor(
		const ASoccerAICharacter* SoccerAICharacter,
		const ASoccerAICharacter* Goalkeeper,
		const FVector& ThreatLocation,
		const FVector& OwnGoalLocation,
		const FVector& AttackDirection,
		const FVector& RightDirection,
		const FVector& DesiredLocation
	) const;

	bool IsLocationInsideGoalkeeperMobilityCorridor2D(
		const FVector& Location,
		const FVector& GoalkeeperLocation,
		const FVector& ThreatLocation,
		float CorridorHalfWidth
	) const;

	bool TryBuildGoalAreaAttackerRespectContext(
		const ASoccerAICharacter* SoccerAICharacter,
		ASoccerAICharacter*& OutGoalkeeper,
		FVector& OutBallLocation,
		FVector& OutOpponentGoalLocation,
		FVector& OutFieldOutwardDirection,
		FVector& OutRightDirection,
		bool& bOutGoalkeeperHoldingBall,
		bool& bOutGoalkeeperActionActive
	) const;

	FVector AdjustAttackMoveLocationForGoalAreaRespect(
		const ASoccerAICharacter* SoccerAICharacter,
		const FVector& DesiredLocation
	) const;

	FVector BuildGoalAreaAttackerHoldingWaitLocation(
		const ASoccerAICharacter* SoccerAICharacter,
		const ASoccerAICharacter* Goalkeeper,
		const FVector& OpponentGoalLocation,
		const FVector& FieldOutwardDirection,
		const FVector& RightDirection
	) const;

	FVector BuildGoalAreaAttackerSideApproachLocation(
		const ASoccerAICharacter* SoccerAICharacter,
		const ASoccerAICharacter* Goalkeeper,
		const FVector& BallLocation,
		const FVector& OpponentGoalLocation,
		const FVector& FieldOutwardDirection,
		const FVector& RightDirection
	) const;

	FVector MoveAttackLocationOutsideGoalkeeperCorridor(
		const ASoccerAICharacter* SoccerAICharacter,
		const ASoccerAICharacter* Goalkeeper,
		const FVector& BallLocation,
		const FVector& OpponentGoalLocation,
		const FVector& FieldOutwardDirection,
		const FVector& RightDirection,
		const FVector& DesiredLocation
	) const;

	FVector GetCurrentDefensiveThreatLocation(
		ESoccerTeam DefendingTeam
	) const;

	ASoccerAICharacter* FindBestDefensivePressureAI(
		ESoccerTeam DefendingTeam
	) const;

	float ScoreDefensivePressureCandidate(
		ESoccerTeam DefendingTeam,
		const ASoccerAICharacter* Candidate,
		const FVector& ThreatLocation
	) const;

	bool HasDefensiveCoverBehindCandidate(
		const ASoccerAICharacter* Candidate,
		float MinBehindDepthAlphaGap
	) const;

    // Shared open-play context for IC5 assignment and IC5.1 execution targets.
    bool TryBuildCollectiveDefenseContextIC5(ESoccerTeam DefendingTeam,
        const ASoccerAICharacter* Pressure, FVector& Threat) const;
    FVector AdjustCollectiveCenterCoverLocationIC51(const ASoccerAICharacter* Cover,
        const FVector& BaseLocation) const;
    FVector AdjustCollectivePassLaneLocationIC53(const ASoccerAICharacter* Cover,
        const FVector& AnchorLocation, const FVector& BaseLocation) const;
    FVector AdjustCollectiveVacatedSpaceIC54(const ASoccerAICharacter* Player,
        const FVector& BaseLocation, FVacancyProbeIC541* Probe = nullptr) const;
    // The current pressure reservation is never changed by IC5.
    bool TryAssignCollectiveDefensiveCoverIC5(ESoccerTeam DefendingTeam,
        ASoccerAICharacter* Pressure, ASoccerAICharacter*& OutLane, ASoccerAICharacter*& OutCenter);
    void UpdateCollectiveDefenseDiagnosticsIC5();
    void FlushCollectiveDefenseDiagnosticsIC5(const TCHAR* Reason, bool bFinal);

	ASoccerAICharacter* FindBestDefensiveGoalLaneAI(
		ESoccerTeam DefendingTeam,
		const TArray<const ASoccerAICharacter*>& ExcludedCharacters,
		const ASoccerAICharacter* CurrentPressureAI
	) const;

	float ScoreDefensiveGoalLaneCandidate(
		ESoccerTeam DefendingTeam,
		const ASoccerAICharacter* Candidate,
		const FVector& ThreatLocation,
		const ASoccerAICharacter* CurrentPressureAI
	) const;

	ASoccerCharacterBase* FindMostDangerousAttackingReceiver(
		ESoccerTeam DefendingTeam,
		const TArray<const ASoccerCharacterBase*>& ExcludedReceivers
	) const;

	float ScoreDangerousAttackingReceiver(
		ESoccerTeam DefendingTeam,
		const ASoccerCharacterBase* CandidateReceiver
	) const;

	ASoccerAICharacter* FindBestDefensiveMarkerAI(
		ESoccerTeam DefendingTeam,
		const ASoccerCharacterBase* ReceiverToMark,
		const TArray<const ASoccerAICharacter*>& ExcludedCharacters
	) const;

	float ScoreDefensiveMarkerCandidate(
		ESoccerTeam DefendingTeam,
		const ASoccerAICharacter* CandidateMarker,
		const ASoccerCharacterBase* ReceiverToMark
	) const;

	FVector BuildDefendMarkReceiverLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	float ScoreDefensiveStealOpportunity(
		const ASoccerAICharacter* PressureCharacter,
		const ASoccerCharacterBase* InPossessingCharacter,
		const ASoccerBall* InSoccerBall
	) const;

	bool HasDefensiveCoverBehindPressureCharacter(
		const ASoccerAICharacter* PressureCharacter,
		float MinBehindDepthAlphaGap
	) const;

	ASoccerAICharacter* FindBestDefensiveCoverCenterAI(
		ESoccerTeam DefendingTeam,
		const TArray<const ASoccerAICharacter*>& ExcludedCharacters
	) const;

	float ScoreDefensiveCoverCenterCandidate(
		ESoccerTeam DefendingTeam,
		const ASoccerAICharacter* Candidate
	) const;

	//offside

	bool ShouldApplyOffsideSafetyToAttackOrder(
		ESoccerAIOrder CurrentOrder
	) const;

	bool TryGetAttackFieldFrame(
		ESoccerTeam AttackingTeam,
		FVector& OutOwnGoalLocation,
		FVector& OutAttackDirection,
		float& OutFieldLength
	) const;

	bool TryGetOffsideDefenderProgress(ESoccerTeam AttackingTeam, const FVector& OwnGoalLocation,
		const FVector& AttackDirection, float PredictionTime, float& OutProgress) const;

	bool TryGetOffsideSafeProgressForTeam(
		ESoccerTeam AttackingTeam,
		float& OutSafeProgress,
		FVector& OutOwnGoalLocation,
		FVector& OutAttackDirection
	) const;

    // Shared with the IC3.2 preview; the original rule/positioning gates stay authoritative.
    bool ShouldConstrainAttackMoveOffsideIC32(const ASoccerAICharacter* SoccerAICharacter,
        ESoccerAIOrder CurrentOrder) const;
    static FVector ClampAttackMoveOffsideIC32(const FVector& DesiredLocation, float SafeProgress,
        const FVector& OwnGoalLocation, const FVector& AttackDirection);

	FVector ApplyOffsideSafetyToAttackMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter,
		const FVector& DesiredLocation,
		ESoccerAIOrder CurrentOrder
	) const;

	void RefreshPendingOffsideSnapshotForTouch(
		ASoccerCharacterBase* TouchingCharacter
	);

	bool TryHandlePendingOffsideTouch(
		ASoccerCharacterBase* TouchingCharacter
	);

	bool IsCharacterInOffsidePositionForCurrentTouch(
		const ASoccerCharacterBase* Candidate,
		ESoccerTeam AttackingTeam,
		float BallProgress,
		float LastFieldDefenderProgress,
		float MidfieldProgress,
		const FVector& OwnGoalLocation,
		const FVector& AttackDirection
	) const;

	bool IsCharacterStillInOffsidePositionAtReception(
		const ASoccerCharacterBase* Candidate,
		ESoccerTeam AttackingTeam
	) const;

	void HandleOffsideOffense(
		ASoccerCharacterBase* OffendingCharacter
	);

	void StartOffsideFreezePresentation(
		ESoccerTeam RestartTeam,
		const FVector& RestartLocation
	);


	void SpawnOffsideFreezeLine(const FVector& RestartLocation);

	void DestroyOffsideFreezeLine();

	void StartDirectFreeKickRestart(
		ESoccerTeam RestartTeam,
		const FVector& RestartLocation
	);






	bool BeginPenaltyFoulDelay(
		ESoccerTeam RestartTeam,
		const FVector& IncidentLocation
	);

	bool StartPenaltyKickRestart(
		ESoccerTeam RestartTeam,
		const FVector& IncidentLocation
	);

	void CancelPenaltyKickRestart();
	FVector BuildPenaltyKickMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;
	AThirdPersonCppCharacter* FindHumanCharacterForTeam(ESoccerTeam Team) const;

	ESoccerAIOrder GetDefaultRestartAttackOrderForCharacter(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	FVector BuildOffsideRestartOpponentMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	// ============================================================
	// THROW IN
	// ============================================================

	void UpdateBallBoundaryTrackingAndDetectOutOfPlay();

	bool TryFindFirstPitchBoundaryCrossing(
		const FVector& PreviousLocation,
		const FVector& CurrentLocation,
		float BallRadius,
		bool& bOutTouchline,
		float& OutBoundarySign,
		FVector& OutCrossingLocation
	) const;

	bool IsPotentialGoalCrossing(
		const FVector& PreviousLocation,
		const FVector& CurrentLocation,
		float GoalLineSign
	) const;

	ESoccerTeam GetDefendingTeamForGoalLine(float GoalLineSign) const;

	bool IsBallOutOfPlayDelayActive() const;

	void BeginBallOutOfPlayDelay(
		ESoccerRestartType RestartType,
		ESoccerTeam RestartTeam,
		const FVector& RestartReferenceLocation,
		const FVector& RequestedThrowInInwardDirection,
		float GoalLineSign
	);

	void CompleteBallOutOfPlayDelay();

	void CancelBallOutOfPlayDelay();

	void StartThrowIn(
		ESoccerTeam RestartTeam,
		const FVector& TouchlineLocation,
		const FVector& InwardDirection
	);

	bool ConfigureThrowInRestart(
		ESoccerTeam RestartTeam,
		const FVector& TouchlineLocation,
		const FVector& InwardDirection
	);

	bool UpdateHumanThrowInTakerClaimDuringPreparation();
	void ResetHumanThrowInTakerRuntime();
	bool PrepareHumanThrowInDirectionAndStartLocation(
		const FVector& RequestedTargetLocation
	);
	bool CompleteHumanThrowInRelease();

	bool StageThrowInDuringBallOutOfPlayDelay(
		ESoccerTeam RestartTeam,
		const FVector& TouchlineLocation,
		const FVector& InwardDirection
	);







	void UpdateThrowInReturnToField(float DeltaTime);


	void FinishThrowInExecution();

	void CancelThrowInRestart();

	ASoccerAICharacter* FindBestThrowInTakerForTeam(
		ESoccerTeam Team,
		const FVector& TouchlineLocation
	) const;

	ASoccerAICharacter* FindBestThrowInReceiverForTeam(
		ESoccerTeam Team,
		const ASoccerAICharacter* Thrower,
		const FVector& TouchlineLocation
	) const;

	FVector BuildThrowInReceiverMoveLocation() const;

	FVector BuildThrowInOpponentMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;

	void RecalculateThrowInGeometry();

	bool EvaluateThrowInLocalDisplacementNormalized(
		float NormalizedTime,
		FVector2D& OutLocalDisplacement
	) const;

	bool ApplyThrowInCurveMotionNormalized(float NormalizedTime);

	// ============================================================
	// GOAL LINE RESTARTS: GOAL KICK / CORNER KICK
	// ============================================================















	void UpdateCornerKickReturnToField(float DeltaTime);

	void CompleteGoalLineRestart();

	void CancelGoalLineRestart();

	bool IsGoalLineRestartDelayPositioningActive() const;

	bool ConfigureGoalLineRestart(
		ESoccerGoalLineRestartType RestartType,
		ESoccerTeam RestartTeam,
		const FVector& CrossingLocation,
		float GoalLineSign
	);

	bool StageGoalLineRestartDuringBallOutOfPlayDelay(
		ESoccerRestartType RestartType,
		ESoccerTeam RestartTeam,
		const FVector& CrossingLocation,
		float GoalLineSign
	);

	void RecalculateGoalLineRestartGeometry();

	ASoccerAICharacter* FindBestGoalLineRestartTakerForTeam(
		ESoccerTeam Team,
		ESoccerGoalLineRestartType RestartType,
		const FVector& RestartLocation
	) const;

	ASoccerAICharacter* FindBestGoalLineRestartReceiverForTeam(
		ESoccerTeam Team,
		ESoccerGoalLineRestartType RestartType,
		const ASoccerAICharacter* Taker,
		const FVector& RestartLocation
	) const;

	FVector BuildGoalKickBallLocation(
		const FVector& CrossingLocation,
		float GoalLineSign
	) const;

	FVector BuildCornerKickBallLocation(
		const FVector& CrossingLocation,
		float GoalLineSign
	) const;

	FVector BuildGoalLineRestartReceiverMoveLocation() const;

	FVector BuildGoalLineRestartOpponentMoveLocation(
		const ASoccerAICharacter* SoccerAICharacter
	) const;


	UPROPERTY()
		ASoccerCharacterBase* NoRetouchRestrictedCharacter = nullptr;

	bool bNoRetouchRestrictionActive = false;



    // ============================================================
    // FOULS - STAGE 5: TACKLE REFEREE EVALUATION
    // ============================================================

    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Tackle")
    bool bEnableTackleFoulEvaluation = true;

    /* Ball-first needs at least this normalized lead to receive the clean-contact benefit. */
    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Tackle", meta = (ClampMin = "0.0", ClampMax = "0.30"))
    float TackleFoulCleanBallFirstLeadNormalized = 0.035f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Tackle", meta = (ClampMin = "0.0"))
    float TackleFoulCarelessRelativeSpeed = 420.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Tackle", meta = (ClampMin = "0.0"))
    float TackleFoulRecklessRelativeSpeed = 650.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Tackle", meta = (ClampMin = "0.0"))
    float TackleFoulExcessiveRelativeSpeed = 900.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Tackle", meta = (ClampMin = "0.0"))
    float TackleFoulHighContactHeight = 30.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Tackle", meta = (ClampMin = "0.0"))
    float TackleFoulVeryHighContactHeight = 45.0f;

    /* Ball-first can remain legal only below this speed unless other danger signals are absent. */
    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Tackle", meta = (ClampMin = "0.0"))
    float TackleFoulBallFirstLegalMaxRelativeSpeed = 720.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Restart")
    bool bEnableFoulMatchStoppage = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Restart")
    bool bEnableDirectFreeKickRestartFromFouls = true;

    // True today: PlayerTeam penalties are taken by the human. Setting this
    // false already enables the future coach-selected AI taker path.
    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Penalty")
    bool bPlayerTeamPenaltyUsesHuman = true;

    // Presentation window after a live-play foul is classified as a penalty.
    // The tackle/fall/ball physics are allowed to finish before the penalty
    // configuration state repositions the ball and the players.
    UPROPERTY(
        EditAnywhere,
        Category = "Soccer|Fouls|Penalty",
        meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "6.0")
    )
    float PenaltyFoulContinuationDuration = 3.5f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Penalty", meta = (ClampMin = "0.0"))
    float PenaltyKickMinimumSetupTime = 0.65f;

    // Safety valve for the setup phase. A penalty must not remain blocked forever
    // because one non-critical bot is a few centimeters outside the generic
    // restart acceptance radius or still has residual movement.
    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Penalty", meta = (ClampMin = "1.0", UIMin = "1.0"))
    float PenaltyKickMaximumSetupWaitTime = 4.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Penalty", meta = (ClampMin = "50.0"))
    float PenaltyKickRunUpDistance = 280.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Penalty", meta = (ClampMin = "10.0"))
    float PenaltyKickRunUpMoveAcceptanceRadius = 55.0f;

    // The defending goalkeeper is a critical participant in a penalty. Unlike
    // generic restart bots, it must be very close to the geometric center of
    // the goal before the kick may be enabled.
    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Penalty|Goalkeeper", meta = (ClampMin = "5.0", UIMin = "5.0", UIMax = "100.0"))
    float PenaltyKickGoalkeeperCenterAcceptanceRadius = 35.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Penalty|Goalkeeper", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "100.0"))
    float PenaltyKickGoalkeeperReadyMaximumSpeed = 20.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Penalty", meta = (ClampMin = "20.0"))
    float PenaltyKickBallContactDistance = 115.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Penalty", meta = (ClampMin = "100.0"))
    float PenaltyKickOtherPlayersExtraDepth = 240.0f;

	// Separación adicional respecto del radio del arco penal. Se aplica a los
	// objetivos de todos los jugadores salvo el pateador y el arquero defensor.
	UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Penalty|Positioning", meta = (ClampMin = "20.0", UIMin = "20.0", UIMax = "300.0"))
	float PenaltyKickOtherPlayersArcClearance = 100.0f;

	// Radio de llegada específico para la formación del penal. El valor global
	// es demasiado amplio para detenerse con precisión del lado legal de la D.
	UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Penalty|Positioning", meta = (ClampMin = "5.0", UIMin = "5.0", UIMax = "150.0"))
	float PenaltyKickOtherPlayersMoveAcceptanceRadius = 60.0f;

    // Separation between the defending and attacking outfield lines during a penalty.
    // Both lines remain outside the penalty area/arc, but they no longer share one target band.
    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Penalty|Positioning", meta = (ClampMin = "50.0"))
    float PenaltyKickTeamLineSeparation = 260.0f;

    // Horizontal distance between adjacent dynamically calculated penalty slots.
    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Penalty|Positioning", meta = (ClampMin = "100.0"))
    float PenaltyKickSlotLateralSpacing = 390.0f;

    // The goalkeeper of the team taking the penalty stays near its own goal instead of
    // joining the outfield players around the opposite penalty area.
    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Penalty|Positioning", meta = (ClampMin = "0.0"))
    float PenaltyKickAttackingGoalkeeperForwardOffset = 180.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Penalty", meta = (ClampMin = "100.0"))
    float PenaltyKickAIShotHorizontalSpeed = 2050.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Fouls|Penalty", meta = (ClampMin = "0.0"))
    float PenaltyKickAITargetSideMargin = 75.0f;

	// Pending data owned only by the presentation delay between a live foul
	// and the actual penalty configuration state.
	ESoccerTeam PendingPenaltyFoulRestartTeam = ESoccerTeam::PlayerTeam;
	FVector PendingPenaltyFoulIncidentLocation = FVector::ZeroVector;

	// Penalty-specific runtime state lives in the extracted restart module.
	FSoccerPenaltyKickRestart PenaltyKickRestart;
	FSoccerFreeKickRestart FreeKickRestart;
	FSoccerGoalLineRestart GoalLineRestart;
	bool bGoalLineRestartStagedDuringBallOutOfPlayDelay = false;

	// ============================================================
	// FORMATION - structural preset + stable assignment + open-play structure (Stage 3)
	// ============================================================

	// Stage 7 (Director Technical integration): the user's saved formation,
	// tactics and lineup become the authoritative PlayerTeam setup at match start.
	UPROPERTY(EditAnywhere, Category = "Soccer|Director Technical|Match Integration")
	bool bUsePersistentDirectorTechnicalSetupForPlayerTeam = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Soccer|Formation", meta = (AllowPrivateAccess = "true"))
	ESoccerFormationSystem PlayerTeamFormationSystem =
		ESoccerFormationSystem::OneThreeTwoOne;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Soccer|Formation", meta = (AllowPrivateAccess = "true"))
	ESoccerFormationSystem OpponentTeamFormationSystem =
		ESoccerFormationSystem::OneThreeTwoOne;

	// Stage 5 created the plans; Stage 9 makes the existing open-play systems
	// consume them without changing restart positioning or emergency rules.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Soccer|Tactics", meta = (AllowPrivateAccess = "true"))
	FSoccerTeamTacticalPlan PlayerTeamTacticalPlan;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Soccer|Tactics", meta = (AllowPrivateAccess = "true"))
	FSoccerTeamTacticalPlan OpponentTeamTacticalPlan;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime")
	bool bUseCollectiveTacticsInOpenPlay = true;

	// Absolute block shift. Low subtracts this alpha; High adds it. Medium is 0.
	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime", meta = (ClampMin = "0.0", ClampMax = "0.25"))
	float CollectiveDefensiveBlockDepthShiftAlpha = 0.10f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime", meta = (ClampMin = "0.5", ClampMax = "8.0"))
	float CollectiveTransitionDuration = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime", meta = (ClampMin = "0.0", ClampMax = "0.20"))
	float CollectiveRegroupExtraDepthShiftAlpha = 0.05f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime", meta = (ClampMin = "0.0", ClampMax = "0.20"))
	float CollectiveCounterPressExtraDepthShiftAlpha = 0.04f;

	// Maximum distance from the coordinated pressure player to the active threat.
	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime", meta = (ClampMin = "100.0"))
	float CollectiveLowPressMaxEngagementDistance = 800.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime", meta = (ClampMin = "100.0"))
	float CollectiveMediumPressMaxEngagementDistance = 3000.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime", meta = (ClampMin = "100.0"))
	float CollectiveHighPressMaxEngagementDistance = 6000.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime", meta = (ClampMin = "100.0"))
	float CollectiveRegroupPressMaxEngagementDistance = 600.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CollectiveLowPressEmergencyThreatDepthAlpha = 0.42f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime", meta = (ClampMin = "0.4", ClampMax = "1.0"))
	float CollectiveNarrowAttackWidthScale = 0.78f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime", meta = (ClampMin = "1.0", ClampMax = "1.8"))
	float CollectiveWideAttackWidthScale = 1.20f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime", meta = (ClampMin = "0.0"))
	float CollectiveAttackChannelShapeShift = 300.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime", meta = (ClampMin = "0.0"))
	float CollectiveAttackChannelCarryLateralOffset = 850.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime", meta = (ClampMin = "200.0"))
	float CollectiveAttackChannelCarryLookAheadDistance = 1500.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime", meta = (ClampMin = "0.0"))
	float CollectivePassStyleScoreStrength = 190.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Collective|Runtime", meta = (ClampMin = "0.0"))
	float CollectiveTransitionPassScoreStrength = 230.0f;

    // IC6.1: only a requested CounterPress may fall back to the existing
    // Regroup policy. Balanced/Regroup, emergencies and free-ball logic remain unchanged.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.1")
    bool bEnableCollectiveCounterPressIC61 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.1", meta = (ClampMin = "0.5", ClampMax = "3.0"))
    float CollectiveCounterPressArrivalBudgetIC61 = 1.6f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.1", meta = (ClampMin = "600.0", ClampMax = "3000.0"))
    float CollectiveCounterPressCoverRadiusIC61 = 2000.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.3.2")
    bool bEnableCollectiveDefenseStabilityIC632 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.3.2", meta = (ClampMin = "0.0", ClampMax = "0.25"))
    float CollectiveCounterPressExitBudgetReliefIC632 = 0.15f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.3.2")
    bool bLogCollectiveDefenseStabilityIC632 = true;

    FCollectiveCounterPressSnapshotIC61 PlayerCounterPressIC61;
    FCollectiveCounterPressSnapshotIC61 OpponentCounterPressIC61;

    // IC6.2 only overrides CounterAttack, never the persistent coach plan.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.2")
    bool bEnableCollectiveCounterAttackIC62 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.2", meta = (ClampMin = "0.5", ClampMax = "3.0"))
    float CollectiveCounterAttackArrivalBudgetIC62 = 1.8f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.2", meta = (ClampMin = "0.05", ClampMax = "0.6"))
    float CollectiveCounterAttackArrivalMarginIC62 = 0.20f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.2", meta = (ClampMin = "1000.0", ClampMax = "3500.0"))
    float CollectiveCounterAttackLocalRadiusIC62 = 2200.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.2", meta = (ClampMin = "200.0", ClampMax = "600.0"))
    float CollectiveCounterAttackLaneRadiusIC62 = 360.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.2", meta = (ClampMin = "350.0", ClampMax = "1200.0"))
    float CollectiveCounterAttackCarryDepthIC62 = 650.0f;

    // IC6.2.1 retains the original IC6.2 policy when disabled.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.2.1")
    bool bEnableCollectiveDynamicCounterAttackIC621 = true;

    // Actual contact/interception radius in world cm, not the broad tactical lane radius.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.2.1", meta = (ClampMin = "80.0", ClampMax = "220.0"))
    float CollectiveCounterAttackPathContactIC621 = 130.0f;

    // Fraction of the original authored carry depth for the short alternatives.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.2.1", meta = (ClampMin = "0.35", ClampMax = "0.85"))
    float CollectiveCounterAttackShortDepthFractionIC621 = 0.55f;

    // IC6.2.2: diagnostics only; requires bLogCollectiveAI5 and IC6.2.1.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.2.2")
    bool bLogCollectiveAttackDetailIC622 = true;

    // IC6.3.1: bounded exit hysteresis, never a forced movement/pass.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.3.1")
    bool bEnableCollectiveAttackStabilityIC631 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.3.1", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float CollectiveAttackWindowGraceIC631 = 0.65f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.3.1", meta = (ClampMin = "0.0", ClampMax = "0.10"))
    float CollectiveAttackExitMarginReliefIC631 = 0.05f;

    // Diagnostic switch only; requires bLogCollectiveAI5 and IC6.3.1.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.3.1.1")
    bool bLogCollectiveAttackContinuityIC6311 = true;

    // IC6.3.3 is a movement-only tail, independent of IC6.1-IC6.3.2 decisions.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.3.3")
    bool bEnableCollectiveReorganizationIC633 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.3.3", meta = (ClampMin = "0.0", ClampMax = "1.5"))
    float CollectiveReorganizationDurationIC633 = 0.75f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.3.3")
    bool bLogCollectiveReorganizationIC633 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.3.3.1")
    bool bLogCollectiveReorganizationDetailIC6331 = true;

    // A pass suspension never authorizes a new attack/pressure action or resets a clock.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.3.3.2")
    bool bEnableCollectiveReorganizationPassContinuityIC6332 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.3.3.2")
    bool bLogCollectiveReorganizationPassContinuityIC6332 = true;

    // 0: no IC6 diagnostics; 1: compact summary; 2: summary + historical detail.
    // Configure before the match. IC5 master and individual log flags still apply.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC6.4", meta = (ClampMin = "0", ClampMax = "2", UIMin = "0", UIMax = "2", ToolTip = "0 Off, 1 Compact, 2 Detailed. Diagnostics only; set before kickoff."))
    int32 CollectiveTransitionLogModeIC64 = 1;

    // Independent, observational IC7 baseline; no changes to movement or orders.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC7.1")
    bool bLogCollectiveShapeIC71 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC7.1", meta = (ClampMin = "0.1", ClampMax = "1.0"))
    float CollectiveShapeSampleIntervalIC71 = 0.25f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC7.1", meta = (ClampMin = "10.0", ClampMax = "120.0"))
    float CollectiveShapeReportIntervalIC71 = 30.0f;

    // Independent IC7.2 control, no dependence on either diagnostic switch.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC7.2")
    bool bEnableCollectiveLineBalanceIC72 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC7.2", meta = (ClampMin = "0.0", ClampMax = "3.0", UIMin = "0.0", UIMax = "3.0"))
    float CollectiveLineBalanceMaxShiftPercentIC72 = 2.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC7.2", meta = (ClampMin = "0.5", ClampMax = "2.0"))
    float CollectiveLineBalancePersistenceIC72 = 0.5f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC7.2")
    bool bLogCollectiveLineBalanceIC72 = true;

    FCollectiveBalanceStateIC72 LineBalanceStateIC72[2];
    mutable FCollectiveBalanceDiagnosticsIC72 LineBalanceStatsIC72[2];
    float NextLineBalanceSampleIC72=0.0f, NextLineBalanceReportIC72=0.0f;
    bool bLineBalanceFinalIC72=false;

    FCollectiveShapeDiagnosticsIC71 PlayerShapeIC71, OpponentShapeIC71;
    float NextShapeSampleIC71=0.0f, NextShapeReportIC71=0.0f;
    bool bShapeFinalIC71=false;
    int32 ShapeTicksIC71=0, ShapeSkipContextIC71=0, ShapeSkipHandsIC71=0, ShapeCallsIC71=0;
    double ShapeTotalMsIC71=0.0, ShapeMaxMsIC71=0.0;

    FCollectiveReorganizationTimingIC64 ReorganizationTimingIC64;
    FCollectiveReorganizationStateIC633 PlayerReorganizationIC633;
    FCollectiveReorganizationStateIC633 OpponentReorganizationIC633;

    FCollectiveCounterAttackSnapshotIC62 PlayerCounterAttackIC62;
    FCollectiveCounterAttackSnapshotIC62 OpponentCounterAttackIC62;

	// Transition state is runtime-only and is updated only when controlled
	// possession actually changes team; a same-team pass through a free ball
	// does not falsely start a new transition.
	bool bHasCollectiveLastControlledPossessionTeam = false;
	ESoccerTeam CollectiveLastControlledPossessionTeam = ESoccerTeam::PlayerTeam;
	float PlayerTeamLastCollectivePossessionGainTime = -1000.0f;
	float OpponentTeamLastCollectivePossessionGainTime = -1000.0f;
	float PlayerTeamLastCollectivePossessionLossTime = -1000.0f;
	float OpponentTeamLastCollectivePossessionLossTime = -1000.0f;

	// Stage 6: instructions belong to formation slots, not permanently to a
	// character. Matching slot IDs are intentionally remembered across formation
	// changes so switching back to a previous shape restores the coach choices.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Soccer|Tactics|Individual", meta = (AllowPrivateAccess = "true"))
	TArray<FSoccerSlotTacticalInstruction> PlayerTeamSlotTacticalInstructions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Soccer|Tactics|Individual", meta = (AllowPrivateAccess = "true"))
	TArray<FSoccerSlotTacticalInstruction> OpponentTeamSlotTacticalInstructions;

	// Stage 7: individual instructions influence the existing open-play roles.
	// They never replace restart logic, possession decisions, emergency coverage
	// or the single-player pressure/cover coordination owned by the team system.
	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Individual|Runtime")
	bool bUseIndividualTacticalInstructionsInOpenPlay = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Individual|Runtime", meta = (ClampMin = "0.0"))
	float IndividualPreferredRoleScoreBonus = 2200.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Individual|Runtime", meta = (ClampMin = "0.0"))
	float IndividualSecondaryRoleScoreBonus = 900.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Individual|Runtime", meta = (ClampMin = "0.0"))
	float IndividualAvoidRoleScorePenalty = 1600.0f;

	// Stage 8: explicit marking instructions are one-to-one team assignments.
	// The pressure player, goal-lane protector and central cover player are
	// selected first and can temporarily override a requested man-marking duty.
	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Individual|Marking")
	bool bUseExplicitIndividualMarking = true;

	// Prevents two same-target candidates from alternating every tactical update.
	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Individual|Marking", meta = (ClampMin = "0.0"))
	float IndividualMarkingCurrentAssignmentBonus = 650.0f;

	// A requested marker may leave its structural slot, but not chase a rival
	// indefinitely across the whole pitch. Zero disables this structural leash.
	UPROPERTY(EditAnywhere, Category = "Soccer|Tactics|Individual|Marking", meta = (ClampMin = "0.0"))
	float IndividualMarkingMaxFollowDistanceFromStructure = 1600.0f;

	// Stage 4: the human can choose the structural system before kickoff and
	// reopen the same screen during the match with M.
	UPROPERTY(EditAnywhere, Category = "Soccer|Formation|Menu")
	bool bShowFormationMenuAtMatchStart = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Formation|Menu")
	bool bPauseGameWhileFormationMenuOpen = true;

	/* Runtime-only, non-owning mapping. Stage 3 uses it as the open-play structural anchor. */
	TMap<ASoccerCharacterBase*, FName> PlayerTeamFormationAssignments;
	TMap<ASoccerCharacterBase*, FName> OpponentTeamFormationAssignments;

	// Stage 8 runtime-only one-to-one explicit man-marking assignments.
	// World ownership keeps the actors alive; every read is still guarded by IsValid.
	TMap<ASoccerAICharacter*, ASoccerCharacterBase*>
		PlayerTeamExplicitIndividualMarkingAssignments;
	TMap<ASoccerAICharacter*, ASoccerCharacterBase*>
		OpponentTeamExplicitIndividualMarkingAssignments;

	// Stage 9 collective man-to-man assignments are kept separate from Stage 8
	// explicit slot instructions so Debug Individual Marking can remain focused
	// only on the user's "Mark Tightly" requests.
	TMap<ASoccerAICharacter*, ASoccerCharacterBase*>
		PlayerTeamCollectiveManMarkingAssignments;
	TMap<ASoccerAICharacter*, ASoccerCharacterBase*>
		OpponentTeamCollectiveManMarkingAssignments;

	// Stage 3: formation slots become structural anchors only during open play.
	// Restarts keep their dedicated positioning logic and special tactical orders
	// (press, marking, goal-lane protection, etc.) remain authoritative.
	UPROPERTY(EditAnywhere, Category = "Soccer|Formation|Runtime Structure")
	bool bUseFormationForOpenPlayStructure = true;

	// Formation lateral identity should remain visible while the whole block can
	// still slide toward the ball side. The legacy HomePositionActor path keeps
	// using DynamicShapeHomeLateralKeepAlpha when formation is disabled.
	UPROPERTY(EditAnywhere, Category = "Soccer|Formation|Runtime Structure", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FormationDynamicShapeLateralKeepAlpha = 0.90f;

	// Existing attacking orders remain dynamic. This value only pulls their
	// destination back toward the assigned formation structure.
	UPROPERTY(EditAnywhere, Category = "Soccer|Formation|Runtime Structure", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FormationAttackShapeInfluence = 0.50f;

	// Rest-defense is the order that most directly protects the base structure,
	// so it intentionally follows the formation more strongly.
	UPROPERTY(EditAnywhere, Category = "Soccer|Formation|Runtime Structure", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FormationAttackRestDefenseInfluence = 0.80f;

	// Live strategy changes do not teleport the structural target from the old
	// shape to the new one. Instead, each field bot receives a moving structural
	// reference that eases from the pre-change target toward the new tactic.
	// Emergency/ball-pressure orders remain authoritative and are not locked.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Soccer|Tactics|Live Transition", meta = (AllowPrivateAccess = "true"))
	bool bUseLiveTacticalShapeTransition = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Soccer|Tactics|Live Transition", meta = (AllowPrivateAccess = "true", ClampMin = "0.10", ClampMax = "10.0"))
	float LiveTacticalShapeTransitionDuration = 3.50f;

	// Runtime-only snapshots. They are deliberately non-owning: world ownership
	// keeps the AI characters alive and every read is guarded with IsValid.
	bool bPlayerTeamLiveTacticalShapeTransitionActive = false;
	bool bOpponentTeamLiveTacticalShapeTransitionActive = false;
	float PlayerTeamLiveTacticalShapeTransitionStartTime = -1000.0f;
	float OpponentTeamLiveTacticalShapeTransitionStartTime = -1000.0f;
	TMap<const ASoccerAICharacter*, FVector> PlayerTeamLiveTacticalShapeStartLocations;
	TMap<const ASoccerAICharacter*, FVector> OpponentTeamLiveTacticalShapeStartLocations;

	UPROPERTY(EditAnywhere, Category = "Soccer|Formation|Debug", meta = (ClampMin = "1.0"))
	float FormationDebugSphereRadius = 48.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Formation|Debug", meta = (ClampMin = "0.0"))
	float FormationDebugHeight = 24.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Match")
		float MatchStateUpdateInterval = 0.15f;

	// Any uncontrolled/opponent-controlled ball this deep toward a team's own
	// goal activates faster defensive reaction. If the ball is specifically
	// loose, it also overrides last-touch tactical phase so a goalkeeper rebound
	// cannot make his own team behave as the attacking side.
	UPROPERTY(EditAnywhere, Category = "Soccer|Defense|Emergency Reaction", meta = (ClampMin = "0.0", ClampMax = "1.0"))
		float DefensiveEmergencyReactionDepthAlpha = 0.42f;

	// Normal tactical role assignment runs at MatchStateUpdateInterval. Close to
	// goal we temporarily use a faster cadence so rebounds and second balls are
	// reacted to without making the whole match-state loop more expensive.
	UPROPERTY(EditAnywhere, Category = "Soccer|Defense|Emergency Reaction", meta = (ClampMin = "0.01"))
		float DefensiveEmergencyReactionUpdateInterval = 0.05f;

	// Todas las reanudaciones esperan que cada bot alcance su destino y
	// reduzca la velocidad antes de autorizar al ejecutor.
	UPROPERTY(EditAnywhere, Category = "Soccer|Restart Preparation", meta = (ClampMin = "1.0"))
		float RestartDefaultBotAcceptanceRadius = 180.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restart Preparation", meta = (ClampMin = "0.0"))
		float RestartReadyMaximumBotSpeed = 35.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restart Preparation", meta = (ClampMin = "0.0"))
		float RestartReadyHoldTime = 0.35f;

	// Si algun bot queda bloqueado, se recalculan los destinos. Esto no
	// autoriza el saque: todos igualmente deben llegar y quedar estables.
	UPROPERTY(EditAnywhere, Category = "Soccer|Restart Preparation", meta = (ClampMin = "0.5"))
		float RestartPositioningRecoveryInterval = 3.0f;

	// Luego de este tiempo, un bot que sigue en una zona ilegal recibe
	// locomocion asistida. El saque continua bloqueado hasta que salga.
	UPROPERTY(EditAnywhere, Category = "Soccer|Restart Restriction|Bot Recovery", meta = (ClampMin = "0.0"))
		float RestartIllegalBotEmergencyDelay = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restart Restriction|Bot Recovery", meta = (ClampMin = "1.0"))
		float RestartIllegalBotEmergencySpeed = 360.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restart Restriction|Bot Recovery", meta = (ClampMin = "5.0", ClampMax = "80.0"))
		float RestartRestrictionEscapeAngleStepDegrees = 35.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restart Restriction|Bot Recovery", meta = (ClampMin = "50.0"))
		float RestartRestrictionEscapeBodyClearance = 180.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restart Restriction|Bot Recovery", meta = (ClampMin = "0.0"))
		float RestartRestrictionFieldInset = 90.0f;

	// Free-kick opponents may improve their position once after completing a
	// mandatory escape, but the new NavMesh route must remain outside the
	// protected circle. These values control that optional second movement.
	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Opponent Positioning")
		bool bAllowFreeKickOpponentLegalReposition = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Opponent Positioning", meta = (ClampMin = "0.0"))
		float FreeKickOpponentLegalRepositionMinDistance = 180.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Opponent Positioning", meta = (ClampMin = "1.0"))
		float FreeKickOpponentEscapeArrivalDistance = 85.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Opponent Positioning", meta = (ClampMin = "0.0"))
		float FreeKickOpponentPathSafetyMargin = 35.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Defensive Wall")
		bool bEnableFreeKickDefensiveWall = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Defensive Wall", meta = (ClampMin = "100.0", UIMin = "100.0"))
		float FreeKickWallMaximumGoalDistance = 3200.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Defensive Wall", meta = (ClampMin = "100.0", UIMin = "100.0"))
		float FreeKickWallMinimumGoalDistanceForMaximumPlayers = 1200.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Defensive Wall", meta = (ClampMin = "0.0", ClampMax = "89.0", UIMin = "0.0", UIMax = "89.0"))
		float FreeKickWallMaximumGoalAngleDegrees = 58.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Defensive Wall", meta = (ClampMin = "1", ClampMax = "6", UIMin = "1", UIMax = "6"))
		int32 FreeKickWallMinimumPlayers = 1;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Defensive Wall", meta = (ClampMin = "1", ClampMax = "6", UIMin = "1", UIMax = "6"))
		int32 FreeKickWallMaximumPlayers = 4;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Defensive Wall", meta = (ClampMin = "0", ClampMax = "5", UIMin = "0", UIMax = "5"))
		int32 FreeKickWallMinimumNonWallOutfieldPlayers = 2;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Defensive Wall", meta = (ClampMin = "40.0", UIMin = "40.0"))
		float FreeKickWallPlayerSpacing = 85.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Defensive Wall", meta = (ClampMin = "0.0", UIMin = "0.0"))
		float FreeKickWallMinimumBodyGap = 8.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Defensive Wall", meta = (ClampMin = "1.0", ClampMax = "50.0", UIMin = "1.0", UIMax = "50.0"))
		float FreeKickWallMoveAcceptanceRadius = 12.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Defensive Wall", meta = (ClampMin = "1.0", ClampMax = "80.0", UIMin = "1.0", UIMax = "80.0"))
		float FreeKickWallReadyAcceptanceRadius = 30.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Defensive Wall", meta = (ClampMin = "0.0", UIMin = "0.0"))
		float FreeKickWallExtraDistanceFromBall = 20.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Defensive Wall", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
		float FreeKickWallProtectedGoalLateralAlpha = 0.45f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Defensive Wall", meta = (ClampMin = "0.0", UIMin = "0.0"))
		float FreeKickWallGoalkeeperOppositeSideOffset = 95.0f;

	// A teammate human inside this radius claims a free kick during Preparation.
	// The AI chosen in Configuration remains available as the fallback taker.
	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Human Taker", meta = (ClampMin = "50.0"))
		float FreeKickHumanTakerClaimRadius = 300.0f;

	// Hysteresis: after claiming the restart, the human must move beyond this
	// larger radius before the fallback AI retakes responsibility.
	UPROPERTY(EditAnywhere, Category = "Soccer|Free Kick|Human Taker", meta = (ClampMin = "50.0"))
		float FreeKickHumanTakerReleaseRadius = 380.0f;

	// Kickoff, goal kick and corner share the same claim/release behavior. The
	// free-kick values above remain separate so Stage 2 tuning is preserved.
	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Human Taker", meta = (ClampMin = "50.0"))
		float RestartHumanTakerClaimRadius = 300.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Human Taker", meta = (ClampMin = "50.0"))
		float RestartHumanTakerReleaseRadius = 380.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restart Restriction|Human Indicator")
		bool bEnableThrowInHumanRestrictionIndicator = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restart Restriction|Human Indicator")
		bool bEnableCornerKickHumanRestrictionIndicator = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restart Restriction|Human Indicator")
		bool bEnableGoalKickHumanPenaltyAreaIndicator = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restart Restriction|Human Indicator", meta = (ClampMin = "1.0"))
		float RestartHumanRestrictionIndicatorThickness = 10.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restart Restriction|Human Indicator")
		float RestartHumanRestrictionIndicatorCenterZ = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restart Restriction|Human Indicator")
		FLinearColor RestartHumanRestrictionIndicatorColor =
			FLinearColor(0.62f, 0.56f, 0.18f, 0.34f);

	UPROPERTY(EditAnywhere, Category = "Soccer|Restart Restriction|Human Indicator")
		TSubclassOf<ASoccerRestartRadiusActor>
			RestartHumanRestrictionIndicatorActorClass;

	// ============================================================
	// RESTART RECEIVER SELECTION - STAGE 3
	// ============================================================

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Receiver Selection")
		bool bEnableRestartHumanReceiverSelection = true;

	// A good human option is not forced every time. This probability is rolled
	// once when the bot commits to the restart execution.
	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Receiver Selection", meta = (ClampMin = "0.0", ClampMax = "1.0"))
		float RestartHumanReceiverSelectionChance = 0.40f;

	// Small preference that lets the human win close comparisons without
	// overriding a clearly safer/better planned AI receiver.
	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Receiver Selection", meta = (ClampMin = "0.0"))
		float RestartHumanReceiverPreferenceBonus = 90.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Receiver Selection", meta = (ClampMin = "0.0"))
		float RestartReceiverMinimumPassDistance = 220.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Receiver Selection", meta = (ClampMin = "1.0"))
		float RestartReceiverMaximumPassDistance = 4200.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Receiver Selection", meta = (ClampMin = "0.0"))
		float RestartReceiverCriticalOpponentRadius = 145.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Receiver Selection", meta = (ClampMin = "0.0"))
		float RestartReceiverOpponentPressureRadius = 360.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Receiver Selection", meta = (ClampMin = "0.0"))
		float RestartReceiverGroundLaneHalfWidth = 245.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Receiver Selection", meta = (ClampMin = "0.0"))
		float RestartReceiverAerialLaneHalfWidth = 140.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Receiver Selection")
		float RestartReceiverMinimumCandidateScore = 420.0f;

	// ============================================================
	// LIVE RESTART POSITIONING - THROW IN, CORNERS, GOAL KICKS AND FREE KICKS
	// ============================================================

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning")
		bool bEnableRestartLivePositioning = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Throw In")
		bool bEnableThrowInLivePositioning = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Corner Kick")
		bool bEnableCornerKickLivePositioning = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Goal Kick")
		bool bEnableGoalKickLivePositioning = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Free Kick")
		bool bEnableOffsideFreeKickLivePositioning = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Free Kick")
		bool bEnableDirectFreeKickLivePositioning = true;

	// AI takers observe a short bounded window before beginning their approach;
	// the contest itself remains live through that approach. Human takers keep it
	// open until their manual target selection.
	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Timing", meta = (ClampMin = "0.0", ClampMax = "6.0"))
		float RestartLiveAIWaitMinTime = 1.80f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Timing", meta = (ClampMin = "0.0", ClampMax = "6.0"))
		float RestartLiveAIWaitMaxTime = 2.60f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Timing", meta = (ClampMin = "0.10", ClampMax = "6.0"))
		float RestartLiveAttackDecisionMinInterval = 0.75f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Timing", meta = (ClampMin = "0.10", ClampMax = "6.0"))
		float RestartLiveAttackDecisionMaxInterval = 1.10f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Timing", meta = (ClampMin = "0.05", ClampMax = "3.0"))
		float RestartLiveDefenseDecisionMinInterval = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Timing", meta = (ClampMin = "0.05", ClampMax = "3.0"))
		float RestartLiveDefenseDecisionMaxInterval = 0.65f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Timing", meta = (ClampMin = "0.10", ClampMax = "5.0"))
		float RestartLiveDefenderMarkMinHoldTime = 1.00f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Timing", meta = (ClampMin = "0.10", ClampMax = "5.0"))
		float RestartLiveDefenderMarkMaxHoldTime = 1.80f;

	// By default attackers may keep making measured offers until the taker really
	// commits the restart. Disable this only to restore the legacy finite cap.
	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Attack")
		bool bRestartLiveContinuousAttackingRepositionsUntilCommit = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Attack", meta = (ClampMin = "0", ClampMax = "8"))
		int32 RestartLiveMaximumAttackingRepositions = 2;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Attack", meta = (ClampMin = "20.0", ClampMax = "800.0"))
		float RestartLiveThrowInInwardSearchStep = 190.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Attack", meta = (ClampMin = "20.0", ClampMax = "1000.0"))
		float RestartLiveThrowInAlongLineSearchStep = 260.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Corner Kick|Attack", meta = (ClampMin = "20.0", ClampMax = "800.0"))
		float RestartLiveCornerDepthSearchStep = 220.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Corner Kick|Attack", meta = (ClampMin = "20.0", ClampMax = "1000.0"))
		float RestartLiveCornerWidthSearchStep = 270.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Corner Kick|Attack", meta = (ClampMin = "100.0", ClampMax = "2000.0"))
		float RestartLiveCornerIdealGoalDistance = 700.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Corner Kick|Attack", meta = (ClampMin = "0.0"))
		float RestartLiveCornerGoalDistancePenaltyWeight = 0.18f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Goal Kick|Attack", meta = (ClampMin = "20.0", ClampMax = "1000.0"))
		float RestartLiveGoalKickDepthSearchStep = 260.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Goal Kick|Attack", meta = (ClampMin = "20.0", ClampMax = "1200.0"))
		float RestartLiveGoalKickWidthSearchStep = 310.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Goal Kick|Attack", meta = (ClampMin = "100.0", ClampMax = "3000.0"))
		float RestartLiveGoalKickIdealPassDistance = 1150.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Goal Kick|Attack", meta = (ClampMin = "0.0"))
		float RestartLiveGoalKickPassDistancePenaltyWeight = 0.14f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Free Kick|Attack", meta = (ClampMin = "20.0", ClampMax = "1000.0"))
		float RestartLiveFreeKickForwardSearchStep = 240.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Free Kick|Attack", meta = (ClampMin = "20.0", ClampMax = "1200.0"))
		float RestartLiveFreeKickLateralSearchStep = 300.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Free Kick|Attack", meta = (ClampMin = "100.0", ClampMax = "3000.0"))
		float RestartLiveFreeKickIdealPassDistance = 1050.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Free Kick|Attack", meta = (ClampMin = "0.0"))
		float RestartLiveFreeKickPassDistancePenaltyWeight = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Attack", meta = (ClampMin = "0.0"))
		float RestartLiveAttackMinimumScoreImprovement = 85.0f;

	// At the start of the live window, a viable non-zero candidate receives a
	// small one-time incentive to make an actual supporting run. It does not
	// override pressure, pass safety or field bounds, and is never applied again.
	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Attack", meta = (ClampMin = "0.0"))
		float RestartLiveAttackInitialOfferMovementBonus = 175.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Attack", meta = (ClampMin = "0.0", ClampMax = "150.0"))
		float RestartLiveAttackDecisionScoreJitter = 25.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Attack", meta = (ClampMin = "0.0"))
		float RestartLiveAttackBaseDistancePenalty = 0.25f;

	// Kept under its original name for Blueprint/default compatibility. It now
	// rewards the opponent's arrival time; own travel has a separate penalty.
	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Attack", meta = (ClampMin = "0.0"))
		float RestartLiveAttackArrivalMarginWeight = 190.0f;

	// Moving a short distance costs much less than remaining in a destination
	// that an opponent can reach immediately. Keeping these as independent
	// weights prevents the already-reached target from winning automatically.
	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Attack", meta = (ClampMin = "0.0"))
		float RestartLiveAttackOwnTravelTimePenaltyWeight = 45.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Attack", meta = (ClampMin = "0.0"))
		float RestartLiveAttackBlockedLanePenalty = 280.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Attack", meta = (ClampMin = "20.0"))
		float RestartLiveAttackTeammateAvoidRadius = 220.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Attack", meta = (ClampMin = "20.0"))
		float RestartLiveAttackReservationRadius = 180.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Attack", meta = (ClampMin = "0.0"))
		float RestartLiveAttackCrowdingPenalty = 360.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Attack", meta = (ClampMin = "0.0"))
		float RestartLiveAttackMinimumRelocationDistance = 100.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Defense", meta = (ClampMin = "20.0", ClampMax = "500.0"))
		float RestartLiveDefenderMarkingDistance = 110.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Corner Kick|Defense", meta = (ClampMin = "20.0", ClampMax = "500.0"))
		float RestartLiveCornerDefenderGoalSideDistance = 105.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Goal Kick|Defense", meta = (ClampMin = "20.0", ClampMax = "500.0"))
		float RestartLiveGoalKickDefenderBallSideDistance = 125.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Free Kick|Defense", meta = (ClampMin = "20.0", ClampMax = "500.0"))
		float RestartLiveFreeKickDefenderBallSideDistance = 120.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Defense", meta = (ClampMin = "0.0", ClampMax = "1.0"))
		float RestartLiveDefensiveShapeRetention = 0.18f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Defense", meta = (ClampMin = "0.0"))
		float RestartLiveDefenderMarkRetentionBonus = 120.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Human", meta = (ClampMin = "0.0", ClampMax = "1.0"))
		float RestartLiveHumanMotionLookAheadTime = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Human", meta = (ClampMin = "20.0", ClampMax = "600.0"))
		float RestartLiveHumanCoverageRadius = 200.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Human", meta = (ClampMin = "0.0", ClampMax = "1.0"))
		float RestartLiveHumanCoverageCredit = 0.75f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning", meta = (ClampMin = "0.0", ClampMax = "500.0"))
		float RestartLiveFieldInset = 150.0f;

	// Independent from the controller's global Move Acceptance Radius. Dynamic
	// offers are short movements, so stopping 80 cm early can hide most of them.
	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning", meta = (ClampMin = "5.0", ClampMax = "150.0"))
		float RestartLiveMoveAcceptanceRadius = 35.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Restarts|Live Positioning|Debug")
		bool bDrawRestartLivePositioningDebug = false;

	bool bRestartContextActive = false;
	ESoccerRestartType ActiveRestartType = ESoccerRestartType::None;
	ESoccerTeam ActiveRestartTeam = ESoccerTeam::PlayerTeam;
	FVector ActiveRestartLocation = FVector::ZeroVector;
	float ActiveRestartAllBotsReadySince = -1000.0f;
	float ActiveRestartLastPositioningRecoveryTime = -1000.0f;
	bool bActiveRestartPreviousLegalConditionsSatisfied = false;
	bool bCapturingActiveRestartAITargetLocations = false;
	TMap<const ASoccerAICharacter*, FVector> ActiveRestartAITargetLocations;
	TMap<ASoccerAICharacter*, float> ActiveRestartIllegalBotSinceTimes;
	TMap<ASoccerAICharacter*, FVector>
		ActiveRestartEmergencyTargetLocations;
	TSet<ASoccerAICharacter*> ActiveRestartEmergencyAssistedBots;

	bool bActiveRestartLivePositioning = false;
	bool bActiveRestartLivePositioningLocked = false;
	float ActiveRestartLivePositioningStartTime = -1000.0f;
	float ActiveRestartLivePositioningAIWaitEndTime = -1000.0f;
	float ActiveRestartLiveNextDefensiveDecisionTime = -1000.0f;
	int32 ActiveRestartLivePositioningSequence = 0;
	int32 ActiveRestartLiveDefensiveDecisionIndex = 0;
	TMap<const ASoccerAICharacter*, FRestartLivePositioningPlan>
		ActiveRestartLiveAttackingPlans;
	TMap<const ASoccerAICharacter*, FRestartLivePositioningPlan>
		ActiveRestartLiveDefensivePlans;

	// Shared human-taker runtime for kickoff, goal kick and corner. The bot
	// selected during Configuration remains the fallback and is never destroyed.
	UPROPERTY()
		AThirdPersonCppCharacter* ActiveNonFreeKickHumanTaker = nullptr;

	ESoccerRestartType ActiveNonFreeKickHumanTakerType = ESoccerRestartType::None;
	bool bActiveNonFreeKickHumanTakerClaimed = false;
	bool bActiveNonFreeKickHumanExecutionAuthorized = false;

	// Real receiver chosen for the execution only. ReceiverAI fields elsewhere
	// remain untouched so bot preparation/positioning keeps its existing plan.
	UPROPERTY()
		ASoccerCharacterBase* ActiveRestartExecutionReceiver = nullptr;

	bool bActiveRestartExecutionReceiverIsHuman = false;

	UPROPERTY()
		ASoccerRestartRadiusActor* ActiveRestartHumanRestrictionActor = nullptr;

	UPROPERTY()
		ASoccerCharacterBase* LastTouchCharacter = nullptr;

	UPROPERTY()
		FVector LastTouchLocation = FVector::ZeroVector;

	UPROPERTY()
		bool bHasLastTouchTeam = false;

	ESoccerTeam LastTouchTeam = ESoccerTeam::PlayerTeam;

	// A passive rebound changes restart ownership, but by itself it does not
	// transfer tactical control. Keep the pre-impact attacking side until the
	// next deliberate touch/controlled possession.
	bool bHasPassiveDeflectionTacticalAttackTeam = false;
	ESoccerTeam PassiveDeflectionTacticalAttackTeam =
		ESoccerTeam::PlayerTeam;

	// Intencion temporal del pase de juego abierto. No representa posesion:
	// solo evita que la IA trate inmediatamente el pase como una pelota
	// neutral y vuelva a mandar al pasador a perseguirla.
    UPROPERTY(EditAnywhere, Category = "Soccer|Pass Intent|Receiver Coordination")
        bool bEnableBotPassReceptionCoordination5 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Pass Intent|Receiver Coordination")
        bool bLogBotPassResults5 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Pass Intent|Receiver Coordination")
        bool bLogBotPassDiagnostics51 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Pass Intent|Receiver Coordination")
        bool bEnableOpenPlayPassContactPreparation52 = true;
    mutable TSet<FName> BotPassHintReasons51;
    FBotPassTrace5 BotPassTrace5;
    int32 NextBotPassTraceId5 = 0;
    mutable int32 LastBotPassChoiceLogId5 = 0;

	bool bOpenPlayPassIntentActive = false;
	bool bOpenPlayPassAwaitingOffsideContact = false;

	UPROPERTY()
		ASoccerCharacterBase* OpenPlayPasser = nullptr;

	UPROPERTY()
		ASoccerCharacterBase* OpenPlayIntendedReceiver = nullptr;

	float OpenPlayPassIntentStartTime = -1000.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Pass Intent", meta = (ClampMin = "0.1"))
		float OpenPlayPassIntentMaxLifetime = 2.25f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Pass Intent", meta = (ClampMin = "0.0"))
		float OpenPlayPassIntentSlowBallGraceTime = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Pass Intent", meta = (ClampMin = "0.0"))
		float OpenPlayPassIntentMinimumBallSpeed = 90.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Pass Intent", meta = (ClampMin = "0.0"))
		float OpenPlayPassIntentAbandonedDistance = 280.0f;


	// ============================================================
	// HUMAN PASS REQUESTS
	// ============================================================

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request")
		bool bEnableHumanPassRequests = true;

	// One-time window per new/switch request; independent of the evaluation cooldown.
	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request", meta = (ClampMin = "0.0", Units = "s"))
		float HumanPassRequestInitialDecisionDelay = 0.35f;

	// Minimum speed (measured or inferred from input) to request a space pass.
	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Target", meta = (ClampMin = "0.0"))
		float HumanPassRequestStationarySpeed = 150.0f;

	// Estimate a developing run even before acceleration has reached its target.
	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Target", meta = (ClampMin = "0.0", ClampMax = "1.0"))
		float HumanPassRequestInputSpeedFraction = 0.65f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Target", meta = (ClampMin = "0.01", ClampMax = "1.0"))
		float HumanPassRequestLongitudinalIntentDot = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Target", meta = (ClampMin = "0.0", ClampMax = "0.5"))
		float HumanPassRequestLongitudinalBias = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Debug")
		bool bLogHumanPassRequestIntent = true;

	// Minimum interval between repeated safety evaluations for the same active request.
	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request", meta = (DisplayName = "Human Pass Request Evaluation Cooldown", ClampMin = "0.0"))
		float HumanPassRequestCooldown = 0.20f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request", meta = (ClampMin = "0.0"))
		float HumanPassRequestAutoCancelTime = 6.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Distance", meta = (ClampMin = "0.0"))
		float HumanPassRequestMinDistance = 250.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Distance", meta = (ClampMin = "0.0"))
		float HumanPassRequestMaxDistance = 1800.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Safety", meta = (ClampMin = "0.0"))
		float HumanPassRequestPasserPressureRadius = 185.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Safety", meta = (ClampMin = "0.0"))
		float HumanPassRequestCriticalReceiverPressureRadius = 135.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Safety", meta = (ClampMin = "0.0"))
		float HumanPassRequestReceiverPressureRadius = 320.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Safety", meta = (ClampMin = "0.0"))
		float HumanPassRequestNormalLaneHalfWidth = 245.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Safety", meta = (ClampMin = "0.0"))
		float HumanPassRequestAerialLaneHalfWidth = 125.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Safety", meta = (ClampMin = "0.0", ClampMax = "1.0"))
		float HumanPassRequestNormalMinimumSafetyScore = 0.58f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Safety", meta = (ClampMin = "0.0", ClampMax = "1.0"))
		float HumanPassRequestAerialMinimumSafetyScore = 0.48f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Target", meta = (ClampMin = "0.0"))
		float HumanPassRequestNormalLeadTime = 0.30f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Target", meta = (ClampMin = "0.0"))
		float HumanPassRequestAerialLeadTime = 0.18f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Target", meta = (ClampMin = "0.0"))
		float HumanPassRequestMaximumLeadDistance = 1500.0f;

	// Five directions and five lead distances; physical feedback can add more targets.
	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Space Search", meta = (ClampMin = "0.0", ClampMax = "60.0", Units = "deg"))
		float HumanPassRequestCandidateHalfAngle = 40.0f;

	// Initial preview budget. Expand only if a desirable running reception was not found.
	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Space Search", meta = (ClampMin = "1", ClampMax = "25"))
		int32 HumanPassRequestMaxTrajectoryCandidates = 6;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Space Search", meta = (ClampMin = "1", ClampMax = "29"))
		int32 HumanPassRequestExpandedTrajectoryBudget = 14;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Space Search", meta = (ClampMin = "0", ClampMax = "4"))
		int32 HumanPassRequestMaxPhysicalRefinements = 4;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Space Search", meta = (ClampMin = "0.0", ClampMax = "1.0"))
		float HumanPassRequestMinimumRunningContinuity = 0.40f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Space Search", meta = (ClampMin = "0.0", ClampMax = "1.0"))
		float HumanPassRequestDesiredRunningContinuity = 0.80f;

	// Low-continuity passes are a last resort only under nearby pressure; safety is not relaxed.
	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Safety")
		bool bHumanPassRequestAllowPressureFallback = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Debug")
		bool bLogHumanPassRequestResults = true;

	// Separate from the physical kick's min/max travel time. Includes preparation in the search horizon.
	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Prediction", meta = (ClampMin = "0.5", ClampMax = "5.0", Units = "s"))
		float HumanPassRequestPredictionHorizon = 3.5f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Prediction", meta = (ClampMin = "0.05", ClampMax = "0.25", Units = "s"))
		float HumanPassRequestPredictionSampleInterval = 0.10f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Prediction", meta = (ClampMin = "50.0", ClampMax = "500.0", Units = "cm"))
		float HumanPassRequestReceptionSearchRadius = 300.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Prediction", meta = (ClampMin = "0.0", ClampMax = "0.5", Units = "s"))
		float HumanPassRequestReceiverArrivalTolerance = 0.20f;

	// A rival predicted to arrive materially before the ball rejects the candidate.
	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Prediction", meta = (ClampMin = "0.0", ClampMax = "0.5", Units = "s"))
		float HumanPassRequestOpponentArrivalTolerance = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Prediction", meta = (ClampMin = "0.0", ClampMax = "2.0"))
		float HumanPassRequestContinuityWeight = 0.95f;

	// Pressure behind/alongside the passer is a risk, not an automatic veto.
	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Safety", meta = (ClampMin = "0.0", ClampMax = "1.0"))
		float HumanPassRequestPasserPressurePenalty = 0.12f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Target", meta = (ClampMin = "100.0", ClampMax = "260.0"))
		float HumanPassRequestAerialArrivalHeight = 205.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Target", meta = (ClampMin = "0.0"))
		float HumanPassRequestFieldInset = 140.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Normal", meta = (ClampMin = "100.0"))
		float HumanPassRequestNormalHorizontalSpeed = 1650.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Normal", meta = (ClampMin = "0.05"))
		float HumanPassRequestNormalMinTravelTime = 0.30f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Normal", meta = (ClampMin = "0.05"))
		float HumanPassRequestNormalMaxTravelTime = 1.15f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Aerial", meta = (ClampMin = "100.0"))
		float HumanPassRequestAerialHorizontalSpeed = 1800.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Aerial", meta = (ClampMin = "0.05"))
		float HumanPassRequestAerialMinTravelTime = 0.75f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|Aerial", meta = (ClampMin = "0.05"))
		float HumanPassRequestAerialMaxTravelTime = 1.65f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|HUD")
		bool bShowHumanPassRequestHUD = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Pass Request|HUD", meta = (ClampMin = "0.1"))
		float HumanPassRequestHUDBriefDuration = 1.8f;


	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Soccer|Human Pass Request", meta = (AllowPrivateAccess = "true"))
		ESoccerHumanPassRequestType ActiveHumanPassRequestType =
			ESoccerHumanPassRequestType::None;

	UPROPERTY()
		AThirdPersonCppCharacter* ActiveHumanPassRequestingHuman = nullptr;

	float LastHumanPassRequestInputTime = -1000.0f;
	float LastHumanPassRequestEvaluationTime = -1000.0f;

	UPROPERTY()
		ASoccerAICharacter* LastHumanPassRequestEvaluatedPasser = nullptr;

	FString HumanPassRequestHUDBriefText;
	FLinearColor HumanPassRequestHUDBriefColor = FLinearColor::White;
	float HumanPassRequestHUDBriefExpireTime = -1000.0f;

	FHumanRequestedPassTrace HumanRequestedPassTrace;
	int32 NextHumanRequestedPassTraceId = 0;

	UPROPERTY()
		ASoccerBall* SoccerBall = nullptr;

	// ============================================================
	// INSTANT REPLAY - STAGE 1: CONTINUOUS RECORDER
	// ============================================================

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Recording")
		bool bEnableInstantReplayRecording = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Recording", meta = (ClampMin = "2.0", UIMin = "2.0"))
		float InstantReplayHistorySeconds = 10.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Recording", meta = (ClampMin = "5.0", ClampMax = "60.0", UIMin = "5.0", UIMax = "60.0"))
		float InstantReplaySamplesPerSecond = 30.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Manual Playback", meta = (ClampMin = "1.0", ClampMax = "10.0", UIMin = "1.0", UIMax = "10.0"))
		float InstantReplayManualPlaybackSeconds = 5.0f;

	// Stage 3: first automatic consumer of the generic instant-replay system.
	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback")
		bool bEnableInstantReplayAfterGoal = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback", meta = (ClampMin = "0.0", ClampMax = "10.0", UIMin = "0.0", UIMax = "10.0", DisplayName = "Goal Seconds Before Event"))
		float InstantReplayGoalPreEventSeconds = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback", meta = (ClampMin = "0.0", ClampMax = "10.0", UIMin = "0.0", UIMax = "10.0", DisplayName = "Goal Seconds After Event"))
		float InstantReplayGoalPostEventSeconds = 1.0f;

	// Stage 4/6: four TV-style goal replay viewpoints. Every take has its
	// own tuning because side/front/behind cameras usually need different
	// framing in a real stadium.
	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback|Camera|Left", meta = (ClampMin = "500.0", UIMin = "500.0"))
		float InstantReplayGoalLeftCameraDistance = 2600.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback|Camera|Left", meta = (ClampMin = "0.0", UIMin = "0.0"))
		float InstantReplayGoalLeftCameraInfieldOffset = 700.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback|Camera|Left", meta = (ClampMin = "200.0", UIMin = "200.0"))
		float InstantReplayGoalLeftCameraHeight = 1100.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback|Camera|Left", meta = (ClampMin = "30.0", ClampMax = "120.0", UIMin = "30.0", UIMax = "120.0"))
		float InstantReplayGoalLeftCameraFOV = 78.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback|Camera|Right", meta = (ClampMin = "500.0", UIMin = "500.0"))
		float InstantReplayGoalRightCameraDistance = 2600.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback|Camera|Right", meta = (ClampMin = "0.0", UIMin = "0.0"))
		float InstantReplayGoalRightCameraInfieldOffset = 700.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback|Camera|Right", meta = (ClampMin = "200.0", UIMin = "200.0"))
		float InstantReplayGoalRightCameraHeight = 1100.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback|Camera|Right", meta = (ClampMin = "30.0", ClampMax = "120.0", UIMin = "30.0", UIMax = "120.0"))
		float InstantReplayGoalRightCameraFOV = 78.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback|Camera|Front", meta = (ClampMin = "500.0", UIMin = "500.0"))
		float InstantReplayGoalFrontCameraDistance = 3200.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback|Camera|Front", meta = (ClampMin = "200.0", UIMin = "200.0"))
		float InstantReplayGoalFrontCameraHeight = 1100.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback|Camera|Front", meta = (ClampMin = "30.0", ClampMax = "120.0", UIMin = "30.0", UIMax = "120.0"))
		float InstantReplayGoalFrontCameraFOV = 78.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback|Camera|Behind", meta = (ClampMin = "500.0", UIMin = "500.0"))
		float InstantReplayGoalBehindCameraDistance = 1800.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback|Camera|Behind", meta = (ClampMin = "200.0", UIMin = "200.0"))
		float InstantReplayGoalBehindCameraHeight = 950.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback|Camera|Behind", meta = (ClampMin = "30.0", ClampMax = "120.0", UIMin = "30.0", UIMax = "120.0"))
		float InstantReplayGoalBehindCameraFOV = 82.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback|Presentation", meta = (ClampMin = "0.0", ClampMax = "0.5", UIMin = "0.0", UIMax = "0.5", DisplayName = "Camera Fade Seconds"))
		float InstantReplayGoalCameraFadeSeconds = 0.12f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Instant Replay|Goal Playback|Presentation", meta = (ClampMin = "0.0", UIMin = "0.0", DisplayName = "Camera Collision Padding"))
		float InstantReplayGoalCameraCollisionPadding = 80.0f;

	UPROPERTY()
		ASoccerInstantReplayManager* InstantReplayManager = nullptr;

	bool bOwnsInstantReplayManager = false;

	UPROPERTY()
		ASoccerField* SoccerField = nullptr;

	// Local goal-line ownership inside ASoccerField. Stage 10C initializes
	// these from the actual starting goalkeeper positions so no goal Target
	// Point is required. Stage 10D will swap these signs at halftime.
	float PlayerTeamOwnGoalLineSign = -1.0f;
	float OpponentTeamOwnGoalLineSign = 1.0f;

	// Immutable baseline captured at BeginPlay. Stage 10D changes only the
	// current signs; these retain how static level references were authored.
	float PlayerTeamInitialOwnGoalLineSign = -1.0f;
	float OpponentTeamInitialOwnGoalLineSign = 1.0f;

	// Human characters do not use HomePositionActor. Preserve their authored
	// first-half kickoff references so halftime can place them at the exact
	// 180-degree equivalent after the teams change ends.
	bool bHasPlayerTeamInitialHumanFieldReference = false;
	FVector PlayerTeamInitialHumanFieldReferenceLocation = FVector::ZeroVector;
	bool bHasOpponentTeamInitialHumanFieldReference = false;
	FVector OpponentTeamInitialHumanFieldReferenceLocation = FVector::ZeroVector;

	UPROPERTY()
		ASoccerCharacterBase* PossessingCharacter = nullptr;

	ESoccerPossessionTeam PossessionTeam = ESoccerPossessionTeam::None;

	UPROPERTY(EditAnywhere, Category = "Soccer|Loose Ball|Defensive Contact", meta = (ClampMin = "0.0", ClampMax = "0.5"))
		float IntentionalLooseBallClaimDelay = 0.12f;

	float IntentionalLooseBallClaimUnlockTime = -1000.0f;

	UPROPERTY()
		ASoccerAICharacter* PlayerTeamPressureAI = nullptr;

	UPROPERTY()
		ASoccerAICharacter* OpponentTeamPressureAI = nullptr;

	UPROPERTY()
		ASoccerAICharacter* LastPlayerTeamFreeBallChaser = nullptr;

	UPROPERTY()
		ASoccerAICharacter* LastOpponentTeamFreeBallChaser = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Interception|Role Selection", meta = (ClampMin = "0.0"))
		float FreeBallChaserSwitchRequiredTimeAdvantage = 0.18f;

	// Once the current free-ball chaser is already this close, do not hand the
	// chase to a slightly better teammate. The commitment releases naturally if
	// the ball moves away and the chaser leaves this radius.
	UPROPERTY(EditAnywhere, Category = "Soccer|Interception|Role Selection", meta = (ClampMin = "0.0"))
		float FreeBallChaserCommitDistance = 220.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Interception|Role Selection", meta = (ClampMin = "0.0"))
		float FreeBallUnreachableCandidatePenalty = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Interception|Role Selection", meta = (ClampMin = "0.0"))
		float FreeBallNoPredictionCandidatePenalty = 8.0f;

	// A click-driven human recovery participates in the same predictive timing
	// comparison as the AI. A teammate keeps chasing only when it reaches the
	// ball by at least the configured advantage.
	UPROPERTY(EditAnywhere, Category = "Soccer|Human Ball Claim")
		bool bEnableHumanBallClaimPriority = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Human Ball Claim", meta = (ClampMin = "0.0"))
		float HumanBallClaimAIRequiredTimeAdvantage = 0.20f;

	// Near the team's own goal, defensive safety remains stronger than the
	// anti-crowding preference and a bot may help even if the human arrives first.
	UPROPERTY(EditAnywhere, Category = "Soccer|Human Ball Claim")
		bool bAllowAIHumanClaimDefensiveEmergencyHelp = true;

	UPROPERTY()
		ASoccerAICharacter* PlayerTeamSupportAI = nullptr;

	UPROPERTY()
		ASoccerAICharacter* OpponentTeamSupportAI = nullptr;

	UPROPERTY()
		ASoccerAICharacter* PlayerTeamCoverAI = nullptr;

	UPROPERTY()
		ASoccerAICharacter* OpponentTeamCoverAI = nullptr;

	UPROPERTY()
		ASoccerAICharacter* PlayerTeamDefensiveMarkerAI = nullptr;

	UPROPERTY()
		ASoccerAICharacter* OpponentTeamDefensiveMarkerAI = nullptr;

	UPROPERTY()
		ASoccerCharacterBase* PlayerTeamDefensiveMarkedReceiver = nullptr;

	UPROPERTY()
		ASoccerCharacterBase* OpponentTeamDefensiveMarkedReceiver = nullptr;


	float MatchStateUpdateAccumulator = 0.0f;

	// Profundidad dinamica del arquero durante el posicionamiento normal.
	// El HomePositionActor sigue siendo la profundidad minima/de reposo.
	// Al alejarse la pelota, el arquero puede adelantarse progresivamente;
	// el factor angular reduce ese adelantamiento cuando la pelota esta abierta.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Positioning")
		bool bUseGoalkeeperDynamicDepth = true;

	// Distancia maxima del centro del arquero a su propia linea de gol.
	// 820 cm lo deja apenas antes del punto penal actual (900 cm).
	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Positioning", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1300.0"))
		float GoalkeeperDynamicMaximumDepthFromGoal = 820.0f;

	// Profundidad de pelota desde la linea de gol a partir de la cual el
	// factor de distancia llega a 1.0. Con 3000 cm alcanza el maximo en
	// mitad de cancha y lo conserva si la pelota esta aun mas lejos.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Positioning", meta = (ClampMin = "1.0", UIMin = "500.0", UIMax = "6000.0"))
		float GoalkeeperDynamicDepthFullBallDistance = 3000.0f;

	// Hard cap for lateral positioning. The geometric post margin below is
	// also enforced, so a larger Blueprint value can never put the goalkeeper
	// almost on top of a post.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Positioning", meta = (ClampMin = "0.0"))
		float GoalkeeperLateralMoveRange = 230.0f;

	// Blend between the exact center of the goal (0) and the geometric
	// ball-to-post angle-bisector solution (1). Kept with its existing name
	// so current Blueprint overrides remain compatible.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Positioning", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
		float GoalkeeperBallFollowAlpha = 0.8f;

	// Minimum lateral clearance between the goalkeeper center target and a
	// goal post. With a 300 cm half-goal and the default 70 cm margin, the
	// geometric target is limited to +/-230 cm even if an old Blueprint still
	// has GoalkeeperLateralMoveRange = 280.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Positioning", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "200.0"))
		float GoalkeeperPostSafetyMargin = 70.0f;

	// Angulo lateral (medido desde la normal del centro del arco) a partir
	// del cual el arquero ya usa todo el rango permitido hacia el primer palo.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Positioning", meta = (ClampMin = "1.0", UIMin = "20.0", UIMax = "85.0"))
		float GoalkeeperFullLateralCoverageAngleDegrees = 55.0f;

	// Curva de respuesta angular. Valores menores que 1 hacen que se desplace
	// mas en angulos intermedios; 1.0 seria una respuesta lineal.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Positioning", meta = (ClampMin = "0.05", UIMin = "0.25", UIMax = "2.0"))
		float GoalkeeperLateralResponseExponent = 0.85f;

	// A esta profundidad o menos el posicionamiento lateral usa seguimiento
	// completo (alpha efectivo 1.0), evitando quedarse centrado cuando la
	// pelota esta abierta y muy cerca del arco.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Positioning", meta = (ClampMin = "0.0"))
		float GoalkeeperNearGoalFullFollowDepth = 700.0f;

	// Desde esta profundidad hacia afuera vuelve gradualmente al
	// GoalkeeperBallFollowAlpha configurado.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goalkeeper|Positioning", meta = (ClampMin = "1.0"))
		float GoalkeeperFarGoalBaseFollowDepth = 2200.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack")
		float AttackFallbackForwardDistance = 500.0f;

	void ResetAfterGoal();

	void ResetBallToCenter();

	void ReleaseAllAIBallPossessions();

	void ReleaseAllHumanBallPossessions();

	void ClearAssignedAI();
    void ClearAssignedAIWithReorganizationReasonIC6331(ECollectiveReorganizationCloseIC6331 ReorganizationWhy);

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackShortSupportBackDistance = 480.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackShortSupportSideOffset = 520.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackForwardSupportDistance = 760.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackForwardSupportSideOffset = 560.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackRunIntoSpaceDistance = 1250.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackRunIntoSpaceSideOffset = 430.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackWideSupportDistance = 850.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackWideSupportSideOffset = 1050.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackRestDefenseMaxDepthAlpha = 0.48f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackShapeHomeLateralKeepAlpha = 0.65f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackShapeMaxLateralOffset = 1150.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackShapeRoleLateralSeparation = 220.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackShapeRoleDepthSeparation = 140.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackShapePersonalLateralSpacing = 120.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackShapePersonalDepthSpacing = 80.0f;
	////
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackNoBallDefenderMaxDepthAlpha = 0.52f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackNoBallMidfielderMaxDepthAlpha = 0.72f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackNoBallForwardMaxDepthAlpha = 0.94f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackNoBallCrowdedFinalThirdAlpha = 0.72f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		int32 AttackNoBallCrowdedFinalThirdCount = 3;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Shape")
		float AttackNoBallRoleDisciplineStrength = 0.90f;

/////

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Carrier")
		float AttackCarrierDefenderSoftMaxDepthAlpha = 0.54f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Carrier")
		float AttackCarrierDefenderHardMaxDepthAlpha = 0.70f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Carrier")
		float AttackCarrierMidfielderSoftMaxDepthAlpha = 0.74f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Carrier")
		float AttackCarrierMidfielderHardMaxDepthAlpha = 0.88f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Carrier")
		float AttackCarrierCrowdedHighDepthAlpha = 0.72f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Carrier")
		int32 AttackCarrierCrowdedHighCount = 3;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Carrier")
		int32 AttackCarrierRequiredCoverBehindCount = 2;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Carrier")
		float AttackCarrierCoverBehindDepthGapAlpha = 0.08f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Carrier")
		float AttackCarrierPressureRadius = 650.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Carrier")
		float AttackCarrierForwardLaneLookAheadDistance = 1400.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Carrier")
		float AttackCarrierForwardLaneHalfWidth = 480.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Carrier")
		float AttackCarrierAdvanceFreedomThreshold = 0.58f;

	//////

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Compensation")
		float AttackCompensationTriggerExtraDepthAlpha = 0.04f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Compensation")
		float AttackCompensationMinCarrierDepthAlpha = 0.55f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Compensation")
		float AttackCompensationCoverBehindGapAlpha = 0.12f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Compensation")
		float AttackCompensationMinCoverDepthAlpha = 0.26f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Compensation")
		float AttackCompensationMaxCoverDepthAlpha = 0.56f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Compensation")
		float AttackCompensationLateralFollowAlpha = 0.55f;

	//////

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Space")
		float AttackSpaceDepthSearchStep = 280.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Space")
		float AttackSpaceLateralSearchStep = 380.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Space")
		float AttackSpaceOpponentAvoidRadius = 650.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Space")
		float AttackSpaceTeammateAvoidRadius = 520.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Space")
		float AttackSpaceLaneBlockHalfWidth = 340.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Space")
		float AttackSpaceBaseLocationPenaltyWeight = 0.10f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Space")
		float AttackSpaceOpponentPenaltyWeight = 1.4f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Space")
		float AttackSpaceTeammatePenaltyWeight = 0.9f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Space")
		float AttackSpaceBlockedLanePenalty = 700.0f;

    // IC2: optional open-play support roles and soft destination spacing.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC2")
    bool bEnableCollectiveSupportRolesIC2 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC2")
    bool bEnableCollectiveFutureSpacingIC2 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC2", meta = (ClampMin = "0.0"))
    float CollectiveFutureSpacingRadiusIC2 = 520.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC2", meta = (ClampMin = "0.0"))
    float CollectiveFutureSpacingMaxPenaltyIC2 = 420.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC2")
    bool bLogCollectiveAI2 = true;

    // IC3: complementary passing lanes, only in the movement space search.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC3")
    bool bEnableCollectiveTrianglesIC3 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC3", meta = (ClampMin = "0.0"))
    float CollectiveTriangleMaxBonusIC3 = 160.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC3", meta = (ClampMin = "0.0"))
    float CollectiveTriangleLaneRadiusIC3 = 340.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC3", meta = (ClampMin = "0.0"))
    float CollectiveTriangleMaxHintAdvanceIC3 = 350.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC3", meta = (ClampMin = "0.0"))
    float CollectiveTriangleMinGainIC3 = 12.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC3")
    bool bLogCollectiveAI3 = true;

    // IC3.2: score the actual offside-clamped destination, not the raw target.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC3")
    bool bEnableCollectiveOffsideProjectionIC32 = true;

    // IC4: exploit a developing space vacated by a teammate and an observed
    // nearby moving rival. No new roles, paths or forced marking.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4")
    bool bEnableCollectiveSpaceReleaseIC4 = true;

    // Disable to restore IC4.1, without disabling its original release scorer.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4")
    bool bEnableCollectiveFutureOccupancyIC42 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float CollectiveSpaceReleaseOccupancyFractionIC42 = 0.75f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4", meta = (ClampMin = "0.0"))
    float CollectiveSpaceReleaseMaxCreditIC42 = 300.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4")
    bool bEnableCollectiveReleaseExtraCandidatesIC42 = true;

    // IC4.3 is optional; false restores the IC4.2 decision path.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4")
    bool bEnableCollectiveAdaptiveReleaseIC43 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4", meta = (ClampMin = "0.0", ClampMax = "900.0"))
    float CollectiveSpaceReleaseExtraReachIC43 = 650.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4", meta = (ClampMin = "1.0", ClampMax = "2.5"))
    float CollectiveSpaceReleaseArrivalWindowIC43 = 2.0f;

    // IC4.5 replaces (does not stack with) the IC4.2 two-actor credit.
    // False restores the IC4.4 selector, including original seed ranking.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4")
    bool bEnableCollectiveDynamicOccupancyIC45 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4", meta = (ClampMin = "0.0"))
    float CollectiveSpaceReleaseMaxBonusIC4 = 240.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4", meta = (ClampMin = "0.0"))
    float CollectiveSpaceReleaseMinGainIC4 = 12.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4", meta = (ClampMin = "100.0"))
    float CollectiveSpaceReleaseTrackingRadiusIC4 = 500.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4", meta = (ClampMin = "100.0"))
    float CollectiveSpaceReleaseRadiusIC4 = 480.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4", meta = (ClampMin = "0.1", ClampMax = "0.8"))
    float CollectiveSpaceReleaseHorizonIC4 = 0.65f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4")
    bool bLogCollectiveAI4 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4|Diagnostics")
    bool bLogCollectiveCausalIC44 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC4|Diagnostics", meta = (ClampMin = "0", ClampMax = "40"))
    int32 CollectiveCausalMaxSamplesPerPlayerIC44 = 12;

    // IC5: coordinate the two covering duties, without changing the presser.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5")
    bool bEnableCollectiveDefensiveCoverIC5 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5", meta = (ClampMin = "0.0"))
    float CollectiveDefensiveCoverMaxLaneLossIC5 = 180.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5", meta = (ClampMin = "0.0"))
    float CollectiveDefensiveCoverMinGainIC5 = 80.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5", meta = (ClampMin = "0.0"))
    float CollectiveDefensiveCoverReadingBonusIC5 = 120.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5|Diagnostics")
    bool bLogCollectiveAI5 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.1")
    bool bEnableCollectiveCoverSpacingIC51 = true;

    // Authored reference-pitch centimetres, scaled to the active pitch.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.1", meta = (ClampMin = "300.0", ClampMax = "1000.0"))
    float CollectiveCoverSeparationIC51 = 700.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.1", meta = (ClampMin = "0.0", ClampMax = "400.0"))
    float CollectiveCoverMaxLateralShiftIC51 = 280.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.2")
    bool bEnableCollectiveMarkExchangeIC52 = true;

    // False restores the IC5.2 instruction filter; explicit targets stay protected.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.2")
    bool bEnableCollectiveMarkInstructionCompatibilityIC521 = true;

    // IC5.2.2: only automatic markers, never the reserved actual press player.
    // Requires IC5.2.1 compatibility; false restores its PressBall protection.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.2")
    bool bEnableCollectiveMarkPressCompatibilityIC522 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.2", meta = (ClampMin = "0.0"))
    float CollectiveMarkExchangeMinGainIC52 = 80.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.2", meta = (ClampMin = "0.0"))
    float CollectiveMarkExchangeMaxIndividualLossIC52 = 350.0f;

    // IC5.3 refines only the central cover target, after IC5.1. False restores IC5.2.2.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.3")
    bool bEnableCollectivePassLaneScreenIC53 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.3", meta = (ClampMin = "0.0", ClampMax = "400.0"))
    float CollectivePassLaneMaxShiftIC53 = 280.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.3", meta = (ClampMin = "150.0", ClampMax = "500.0"))
    float CollectivePassLaneRadiusIC53 = 340.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.3", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float CollectivePassLaneMinGainIC53 = 0.025f;

    // IC5.4: limited compensation by a free compact-shape defender/midfielder.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.4")
    bool bEnableCollectiveVacatedSpaceIC54 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.4", meta = (ClampMin = "0.0", ClampMax = "600.0"))
    float CollectiveVacatedSpaceMaxShiftIC54 = 400.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.4", meta = (ClampMin = "350.0", ClampMax = "1000.0"))
    float CollectiveVacatedSpaceRadiusIC54 = 650.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.4", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float CollectiveVacatedSpaceMinGainIC54 = 0.025f;

    // IC5.4.2: relative pursuit, reachable candidates and tactical election.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.4")
    bool bEnableCollectiveReachableVacancyIC542 = true;

    // IC5.4.3: add reachable-in-time alternatives, preserving IC5.4.2.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.4")
    bool bEnableCollectiveTemporalVacancyIC543 = true;

    // Pure diagnostics, no change to the target selection.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.4|Diagnostics")
    bool bLogCollectiveVacancyIC541 = true;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC5.4|Diagnostics", meta = (ClampMin = "0", ClampMax = "64"))
    int32 CollectiveVacancyMaxSamplesIC541 = 24;

    mutable FCollectiveDefenseDiagnosticsIC5 PlayerCollectiveDefenseIC5;
    mutable FCollectiveDefenseDiagnosticsIC5 OpponentCollectiveDefenseIC5;
    mutable bool bCollectiveDefenseDirtyIC5 = false;
    bool bCollectiveDefenseFinalIC5 = false;
    float NextCollectiveDefenseReportIC5 = 0.0f;

    // IC3.1 only changes diagnostic output; bLogCollectiveAI3 is the master switch.
    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC3|Diagnostics", meta = (ClampMin = "5.0", ClampMax = "120.0"))
    float CollectiveTriangleReportIntervalIC31 = 30.0f;

    UPROPERTY(EditAnywhere, Category = "Soccer|Collective AI|IC3|Diagnostics")
    bool bLogCollectiveTriangleUnchangedSamplesIC31 = false;

    mutable TMap<TWeakObjectPtr<ASoccerAICharacter>, FCollectiveTriangleDiagnosticsIC31> CollectiveTriangleDiagnosticsIC31;
    mutable bool bCollectiveTriangleDiagnosticsDirtyIC31 = false;
    bool bCollectiveTriangleDiagnosticsFinalIC31 = false;
    float NextCollectiveTriangleReportIC31 = 0.0f;
    void UpdateCollectiveTriangleDiagnosticsIC31();
    void FlushCollectiveTriangleDiagnosticsIC31(const TCHAR* Reason, bool bFinal);

    uint32 CollectiveDestinationGenerationIC2 = 0;
    mutable float LastPlayerCollectiveSpaceLogIC2 = -1000.0f;
    mutable float LastOpponentCollectiveSpaceLogIC2 = -1000.0f;


	/////

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision")
		float AttackDecisionMinPassScore = 620.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision")
		float AttackDecisionMinForcedPassScore = 430.0f;

	// Only used after the local dribble grid confirms that every immediate
	// carry direction is unsafe. The pass evaluator itself remains unchanged;
	// this threshold merely allows a safer lateral/back recycle to preserve
	// possession instead of insisting on another dribble.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision")
		float AttackDecisionMinRetentionPassScore = 430.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision")
		float AttackDecisionMinPassDistance = 350.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision")
		float AttackDecisionMaxPassDistance = 2600.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision")
		float AttackDecisionPassToSpaceLeadDistance = 650.0f;

	// A moving receiver can receive ahead even when it is the human player and
	// therefore has no ESoccerAIOrder assigned by the collective AI.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Pass Type")
		bool bEnableAttackForwardSpacePass = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Pass Type")
		float AttackPassForwardRunMinSpeed = 220.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Pass Type")
		float AttackPassForwardRunMinDot = 0.40f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Pass Type")
		float AttackPassForwardLeadTime = 0.45f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Pass Type")
		float AttackPassForwardMinLeadDistance = 220.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Pass Type")
		float AttackPassForwardMaxLeadDistance = 750.0f;

	// Negative values permit a small, deliberately imperfect optimistic pass.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Pass Type")
		float AttackPassForwardMinArrivalMargin = -0.08f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Pass Type")
		float AttackPassToFeetLeadTime = 0.12f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Pass Type")
		float AttackPassToFeetMaxLeadDistance = 160.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Pass Type")
		float AttackPassToFeetCriticalOpponentRadius = 180.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Pass Type")
		float AttackPassToFeetCriticalPressurePenalty = 850.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Pass Type")
		float AttackPassRetentionLeadDistance = 160.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Pass Type")
		float AttackPassRetentionMaxDepthAdvantage = 0.04f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Pass Type")
		float AttackPassRetentionSafetyBonus = 380.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Pass Type")
		float AttackPassTargetFieldInset = 140.0f;

	// Enable prediction for autonomous ground passes with confirmed possession.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass")
		bool bEnableAttackPassSpatialPrediction = true;

	// Opt in to the old simple pass when the predictive planner fails.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass")
		bool bAllowAttackPassSpatialLegacyFallback = false;

	// Total simulated trajectories per decision, across all receivers.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass")
		int32 AttackPassSpatialTrajectoryBudget = 12;

	// PasesBots3: individual tactical profile of the autonomous carrier only.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Player Intelligence")
		bool bEnableAttackPassProfileIntelligence = true;

	// Minimum fraction of the global trajectory budget for zero effective vision.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Player Intelligence", meta = (ClampMin = "0.1", ClampMax = "1.0"))
		float AttackPassProfileMinimumBudgetFraction = 0.33333334f;

	// Maximum relative search-focus loss under pressure, moderated by composure.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Player Intelligence", meta = (ClampMin = "0.0", ClampMax = "0.5"))
		float AttackPassProfilePressureSearchPenalty = 0.35f;

	// Shortlist-only penalty for distant/less obvious receivers with low vision.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Player Intelligence", meta = (ClampMin = "0.0"))
		float AttackPassProfilePerceptionPenalty = 160.0f;

	// PasesBots4: ground and air share the carrier's existing simulation budget.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Aerial")
		bool bEnableAttackPassAerialPrediction = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Aerial", meta = (ClampMin = "0.0", ClampMax = "0.5"))
		float AttackPassAerialBudgetFraction = 0.33333334f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Aerial", meta = (ClampMin = "100.0"))
		float AttackPassAerialMinimumDistance = 650.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Aerial", meta = (ClampMin = "100.0"))
		float AttackPassAerialHorizontalSpeed = 1800.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Aerial", meta = (ClampMin = "0.05"))
		float AttackPassAerialMinTravelTime = 0.75f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Aerial", meta = (ClampMin = "0.05"))
		float AttackPassAerialMaxTravelTime = 1.65f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Aerial", meta = (ClampMin = "100.0", ClampMax = "260.0"))
		float AttackPassAerialArrivalHeight = 205.0f;

	// Prefer a simple ground pass when otherwise comparable.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Aerial", meta = (ClampMin = "0.0"))
		float AttackPassAerialBasePenalty = 100.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Aerial", meta = (ClampMin = "0.0"))
		float AttackPassAerialReceiverPenalty = 180.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Aerial", meta = (ClampMin = "0.0", ClampMax = "0.5"))
		float AttackPassAerialMinOpponentMargin = 0.10f;

	// Maximum lead from receiver, independent of the legacy seed cap.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass")
		float AttackPassSpatialMaxLeadDistance = 1500.0f;

	// Angular spread of the alternative space targets, in degrees.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass")
		float AttackPassSpatialCandidateHalfAngle = 35.0f;

	// Maximum prediction time in seconds.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass")
		float AttackPassSpatialPredictionHorizon = 3.5f;

	// Trajectory sample interval in seconds.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass")
		float AttackPassSpatialSampleInterval = 0.10f;

    // Extra launch checks reuse the first physical trajectory segment, no extra previews.
    UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass")
        bool bEnableAttackPassEarlyInterception51 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Aerial")
        bool bEnableAttackPassAerialPreparation52 = true;
    UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Aerial", meta = (ClampMin = "0.0"))
        float AttackPassAerialPreparationPenalty52 = 180.0f;
    // Use actual contact tracks as bounded soft evidence on existing aerial previews.
    UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass|Aerial")
        bool bEnableAttackPassSharedAerialGeometry53 = true;

	// Maximum horizontal distance of a reception sample from the aim.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass")
		float AttackPassSpatialReceptionRadius = 300.0f;

	// Scale of the shared reception quality on the legacy tactical score.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass")
		float AttackPassSpatialQualityWeight = 300.0f;

	// Minimum sustained-run continuity for a moving forward-space receiver.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass")
		float AttackPassSpatialMinForwardContinuity = 0.35f;

	// Receiver may arrive this many seconds after a moving sample.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass")
		float AttackPassSpatialReceiverTolerance = 0.20f;

	// Required temporal margin over opponents, in seconds.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass")
		float AttackPassSpatialMinOpponentMargin = 0.0f;

	// Minimum interval after a failed smart-pass attempt by the same bot and retention mode.
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass")
		float AttackPassSpatialRetryInterval = 0.18f;

	// Log predictive plan and rejection (not proof of an executed pass).
	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision|Spatial Pass")
		bool bLogAttackPassSpatialEvaluation = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision")
		float AttackDecisionPassTargetOpponentRadius = 650.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision")
		float AttackDecisionPassTargetTeammateRadius = 520.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision")
		float AttackDecisionPassLaneHalfWidth = 320.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision")
		float AttackDecisionShotMinDepthAlpha = 0.78f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Decision")
		float AttackDecisionShotLaneHalfWidth = 430.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Stability")
		float AttackSupportCurrentRoleBonus = 900.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Stability")
		float AttackSecondaryCurrentRoleBonus = 650.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Stability")
		float AttackSupportDistanceWeight = 0.65f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Stability")
		float AttackSecondaryDistanceWeight = 0.55f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Stability")
		float AttackSupportMidfielderBonus = 850.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Stability")
		float AttackSupportForwardBonus = 420.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Stability")
		float AttackSupportDefenderPenalty = 650.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Stability")
		float AttackSecondaryForwardBonus = 620.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Stability")
		float AttackSecondaryMidfielderBonus = 480.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Stability")
		float AttackSecondaryDefenderPenalty = 360.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Stability")
		float AttackSupportMinDistanceToCarrier = 420.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Stability")
		float AttackSupportMaxDistanceToCarrier = 2100.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Stability")
		float AttackSupportTooClosePenalty = 700.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Stability")
		float AttackSupportTooFarPenalty = 420.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Stability")
		float AttackSecondaryMinDistanceFromSupport = 520.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Attack Stability")
		float AttackSecondaryTooCloseToSupportPenalty = 720.0f;

	/////

	UPROPERTY(EditAnywhere, Category = "Soccer|Reset")
		float BallResetHeight = 35.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Reset")
		float GoalResetDelay = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kickoff")
		float KickoffHomeAcceptanceRadius = 120.0f;

	// Distance behind the ball where the taker waits before the final run.
	UPROPERTY(EditAnywhere, Category = "Soccer|Kickoff|Run Up", meta = (ClampMin = "50.0"))
		float KickoffRunUpDistance = 250.0f;

	// Distance beyond the ball used as the navigation target during the run.
	UPROPERTY(EditAnywhere, Category = "Soccer|Kickoff|Run Up", meta = (ClampMin = "50.0"))
		float KickoffRunThroughDistance = 140.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kickoff|Run Up", meta = (ClampMin = "1.0"))
		float KickoffRunUpMoveAcceptanceRadius = 12.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kickoff|Run Up", meta = (ClampMin = "5.0"))
		float KickoffRunUpAcceptanceRadius = 55.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kickoff|Run Up|Contact", meta = (ClampMin = "0.0"))
		float KickoffMaxBallSurfaceGapForKick = 22.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kickoff|Run Up|Contact", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
		float KickoffMinimumFacingDot = 0.72f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kickoff")
		float KickoffReceiverMinDistanceFromCenter = 650.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kickoff")
		float KickoffPassHorizontalSpeed = 850.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kickoff")
		float KickoffPassMinTravelTime = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kickoff")
		float KickoffPassMaxTravelTime = 0.85f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kickoff")
		bool bKickoffRequiresLegalPlayerPositions = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kickoff")
		float KickoffOwnHalfTolerance = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Kickoff")
		float KickoffCenterCircleExtraDistance = 40.0f;

	ESoccerTeam PendingKickoffTeam = ESoccerTeam::PlayerTeam;

	UPROPERTY()
		ASoccerAICharacter* KickoffTakerAI = nullptr;

	UPROPERTY()
		ASoccerAICharacter* KickoffReceiverAI = nullptr;

	bool bKickoffFinalRunActive = false;
	bool bKickoffAIKickMontageStarted = false;
	FVector KickoffPendingAIKickTargetLocation = FVector::ZeroVector;

	FVector KickoffKickDirection = FVector::ForwardVector;

	// Direccion geometrica de la carrera final. Se calcula desde la
	// posicion real del ejecutor hacia la pelota al comenzar la carrera.
	FVector KickoffRunDirection = FVector::ForwardVector;

	FVector KickoffRunUpStartLocation = FVector::ZeroVector;

	FVector KickoffRunThroughLocation = FVector::ZeroVector;

	// Estado comun de contacto para la carrera final. Detecta tanto
	// proximidad instantanea como cruce entre frames.
	FRestartKickContactTracker KickoffKickContactTracker;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soccer|Score", meta = (AllowPrivateAccess = "true"))
		int32 PlayerTeamScore = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soccer|Score", meta = (AllowPrivateAccess = "true"))
		int32 OpponentTeamScore = 0;

	// ============================================================
	// MATCH TIME / PERIODS
	// Stage 10A intentionally does not swap field ends yet. That migration
	// belongs to the SoccerField-driven geometry stages that follow.
	// ============================================================
	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Time")
	bool bEnableMatchClock = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Time", meta = (ClampMin = "1.0", UIMin = "5.0"))
	float HalfDurationSeconds = 300.0f;

	// Time wasted while players prepare or execute a restart can be restored.
	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Time|Added Time")
	bool bEnableAddedTimeForRestarts = true;

	// The first few seconds of each restart are considered normal setup time.
	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Time|Added Time", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float RestartDelayFreeSeconds = 5.0f;

	// How many seconds are credited for each second beyond the free interval.
	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Time|Added Time", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float RestartDelayRecoveryFraction = 1.0f;

	// Official additional time is displayed and awarded in blocks of 10 s.
	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Time|Added Time", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float AddedTimeRoundingSeconds = 10.0f;

	// Upper bounds; both apply. Defaults: at most 120 s in a 300 s half.
	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Time|Added Time", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float MaximumAddedTimeSeconds = 120.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Time|Added Time", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float MaximumAddedTimeFractionOfHalf = 0.40f;

	// When regulation time expires during a dead ball, require this much
	// uninterrupted live play after the restart before blowing the whistle.
	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Time|Added Time", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float MinimumLivePlayAfterLateRestartSeconds = 5.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Time", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float HalfTimeDurationSeconds = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Time")
	bool bShowMatchClockHUD = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Time")
	ESoccerTeam FirstHalfKickoffTeam = ESoccerTeam::PlayerTeam;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soccer|Match|Time", meta = (AllowPrivateAccess = "true"))
	ESoccerMatchPeriod CurrentMatchPeriod = ESoccerMatchPeriod::FirstHalf;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soccer|Match|Time", meta = (AllowPrivateAccess = "true"))
	float CurrentHalfElapsedSeconds = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soccer|Match|Time", meta = (AllowPrivateAccess = "true"))
	float TotalMatchElapsedSeconds = 0.0f;

	// Reset at the start of each half. The clock itself always shows real time.
	float CurrentHalfAddedTimeSeconds = 0.0f;
	float ConsecutiveRestartDelaySeconds = 0.0f;
	float LivePlayAfterLateRestartSeconds = 0.0f;
	float FirstHalfActualElapsedSeconds = 0.0f;
	bool bLateRestartRequiresLivePlay = false;
	// Once regulation time is passed in open play, the award cannot increase.
	// If a restart is already under way, finish measuring it before locking.
	bool bCurrentHalfAddedTimeLocked = false;

	// Enable to keep the statistics on screen until Continue is pressed.
	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Time")
	bool bRequireHalfTimeContinue5F = true;

	bool bHalfTimeContinueRequested5F = false;

	float HalfTimeElapsedSeconds = 0.0f;
	bool bCurrentHalfClockStarted = false;
	bool bMatchPeriodAppliedMoveInputLock = false;

	// ============================================================
	// REFEREE AUDIO. Set the WAVs (imported as Sound Wave assets) on the
	// placed SoccerMatchManager or its Blueprint. Unassigned sounds are silent.
	// ============================================================
	UPROPERTY(EditAnywhere, Category = "Soccer|Audio|Referee")
	bool bEnableRefereeWhistle = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Audio|Referee", meta = (ClampMin = "0.0", ClampMax = "2.0", UIMin = "0.0", UIMax = "1.0"))
	float RefereeWhistleVolume = 0.65f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Audio|Referee")
	USoundBase* RefereeWhistleKickoffSound = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Audio|Referee")
	USoundBase* RefereeWhistleStoppageSound = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Audio|Referee")
	USoundBase* RefereeWhistleHalfTimeSound = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Audio|Referee")
	USoundBase* RefereeWhistleFullTimeSound = nullptr;

	// Extra events. Custom sounds are optional: the original Kickoff/Stoppage
	// sounds are used when the corresponding override is not assigned.
	UPROPERTY(EditAnywhere, Category = "Soccer|Audio|Referee")
	bool bWhistleOnValidatedGoal = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Audio|Referee")
	USoundBase* RefereeWhistleGoalSound = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Audio|Referee")
	bool bWhistleForPenaltyAuthorization = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Audio|Referee")
	USoundBase* RefereeWhistlePenaltyAuthorizationSound = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Audio|Referee")
	bool bWhistleForFreeKickWallAuthorization = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Audio|Referee")
	USoundBase* RefereeWhistleFreeKickWallAuthorizationSound = nullptr;

	// Avoid repeated sounds when the same kickoff temporarily re-enters Execution.
	bool bRefereeKickoffWhistlePlayedForCurrentKickoff = false;

	// ============================================================
	// HALF-TIME FIELD TRANSITION
	// Each team uses a different touchline-side corridor. Bots first fan out on
	// their current half, then cross the halfway line through individual lanes.
	// Normal kickoff positioning only starts after this exchange-of-ends phase.
	// ============================================================
	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Half Time Transition")
	bool bEnableHalfTimeFieldTransition = true;

	// Absolute lateral fraction of the pitch half-width used as the centre of
	// each team's corridor. PlayerTeam uses +width, OpponentTeam uses -width.
	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Half Time Transition", meta = (ClampMin = "0.15", ClampMax = "0.90", UIMin = "0.25", UIMax = "0.80"))
	float HalfTimeFieldTransitionCorridorLateralAlpha = 0.55f;

	// Half-spread around the corridor centre. Players are distributed across it
	// according to their lateral order at the whistle, avoiding a single queue.
	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Half Time Transition", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "800.0"))
	float HalfTimeFieldTransitionLaneHalfSpreadCm = 450.0f;

	// First waypoint remains in the old half so the two teams separate before
	// they actually cross each other. Geometry is local to ASoccerField.
	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Half Time Transition", meta = (ClampMin = "50.0", UIMin = "100.0", UIMax = "1000.0"))
	float HalfTimeFieldTransitionEntryDepthFromHalfwayCm = 450.0f;

	// Exit waypoint lies clearly inside the future own half. Once reached, the
	// bot waits there until the regular second-half kickoff setup takes over.
	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Half Time Transition", meta = (ClampMin = "100.0", UIMin = "200.0", UIMax = "1500.0"))
	float HalfTimeFieldTransitionExitDepthFromHalfwayCm = 800.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Half Time Transition", meta = (ClampMin = "20.0", UIMin = "40.0", UIMax = "250.0"))
	float HalfTimeFieldTransitionAcceptanceRadiusCm = 100.0f;

	// Safety only: the halftime may extend beyond HalfTimeDurationSeconds while
	// bots finish crossing, but it will never wait forever for a blocked pawn.
	UPROPERTY(EditAnywhere, Category = "Soccer|Match|Half Time Transition", meta = (ClampMin = "1.0", UIMin = "3.0", UIMax = "30.0"))
	float HalfTimeFieldTransitionMaximumDurationSeconds = 12.0f;

	bool bHalfTimeFieldTransitionRuntimeActive = false;
	TMap<ASoccerAICharacter*, FVector> HalfTimeFieldTransitionEntryTargets;
	TMap<ASoccerAICharacter*, FVector> HalfTimeFieldTransitionExitTargets;
	TSet<ASoccerAICharacter*> HalfTimeFieldTransitionEntryCompleted;
	TSet<ASoccerAICharacter*> HalfTimeFieldTransitionExitCompleted;

	// ============================================================
	// OPPONENT COACH AI
	// Stage 11 changes only high-level opponent configuration. It reuses the
	// existing formation, collective tactics and slot-instruction systems.
	// ============================================================
	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent")
	bool bEnableOpponentCoachAI = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent")
	bool bOpponentCoachControlsFormation = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent")
	bool bOpponentCoachControlsCollectiveTactics = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent")
	bool bOpponentCoachControlsIndividualInstructions = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent", meta = (ClampMin = "0.10", ClampMax = "5.0"))
	float OpponentCoachDecisionIntervalSeconds = 0.50f;

	// Anti-oscillation gap for time-only changes. A score change may bypass it.
	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float OpponentCoachMinimumProgressBetweenChanges = 0.06f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent|Thresholds", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OpponentCoachProtectLeadProgress = 0.60f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent|Thresholds", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OpponentCoachProtectTwoGoalLeadProgress = 0.40f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent|Thresholds", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OpponentCoachLockDownProgress = 0.85f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent|Thresholds", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OpponentCoachLockDownTwoGoalLeadProgress = 0.70f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent|Thresholds", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OpponentCoachChaseGameProgress = 0.45f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent|Thresholds", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OpponentCoachChaseTwoGoalDeficitProgress = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent|Thresholds", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OpponentCoachAllOutAttackProgress = 0.80f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent|Thresholds", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OpponentCoachAllOutAttackTwoGoalDeficitProgress = 0.60f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soccer|Coach|Opponent", meta = (AllowPrivateAccess = "true"))
	ESoccerOpponentCoachMode CurrentOpponentCoachMode =
		ESoccerOpponentCoachMode::Baseline;

	ESoccerFormationSystem OpponentCoachBaselineFormation =
		ESoccerFormationSystem::OneThreeTwoOne;
	FSoccerTeamTacticalPlan OpponentCoachBaselineTacticalPlan;
	TArray<FSoccerSlotTacticalInstruction> OpponentCoachBaselineSlotInstructions;
	float OpponentCoachDecisionAccumulator = 0.0f;
	float OpponentCoachLastModeChangeProgress = -1.0f;
	int32 OpponentCoachLastObservedPlayerScore = 0;
	int32 OpponentCoachLastObservedOpponentScore = 0;
	bool bOpponentCoachInitialized = false;

	// Stage 9L: the rival coach uses the Stage 9K safe substitution queue.
	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent|Substitutions")
	bool bEnableOpponentCoachAutomaticSubstitutions = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent|Substitutions", meta = (ClampMin = "0.25", ClampMax = "10.0"))
	float OpponentCoachSubstitutionEvaluationIntervalSeconds = 2.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent|Substitutions", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OpponentCoachMinimumProgressBetweenSubstitutions = 0.12f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Coach|Opponent|Substitutions|Debug")
	bool bLogOpponentCoachSubstitutionEvaluations = true;

	float OpponentCoachSubstitutionEvaluationAccumulator = 0.0f;
	float OpponentCoachLastSubstitutionDecisionProgress = -1.0f;
	float OpponentCoachLastSubstitutionDiagnosticProgress = -1.0f;
	bool bForceOpponentCoachSubstitutionEvaluation = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Soccer|Match", meta = (AllowPrivateAccess = "true"))
		ESoccerMatchPlayState MatchPlayState = ESoccerMatchPlayState::KickoffSetup;

	FTimerHandle GoalResetTimerHandle;
	FTimerHandle GoalReplayStartTimerHandle;
	ESoccerTeam PendingGoalReplayScoringTeam = ESoccerTeam::PlayerTeam;

	FVector GetOwnGoalReferenceLocation(ESoccerTeam Team) const;

	FVector GetOpponentGoalReferenceLocation(ESoccerTeam Team) const;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dynamic Shape")
		float DynamicShapeHomeLateralKeepAlpha = 0.45f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dynamic Shape")
		float DynamicShapeBallSideShiftAlpha = 0.55f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dynamic Shape")
		float DynamicShapeMaxLateralShift = 760.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dynamic Shape")
		float DynamicShapeDepthBlend = 0.85f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dynamic Shape")
		float DynamicShapeDefensiveBallDepthInfluence = 0.18f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dynamic Shape")
		float DynamicShapeAttackingBallDepthInfluence = 0.10f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dynamic Shape")
		float DynamicShapeDefendingDefenderDepthAlpha = 0.18f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dynamic Shape")
		float DynamicShapeDefendingMidfielderDepthAlpha = 0.34f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dynamic Shape")
		float DynamicShapeDefendingForwardDepthAlpha = 0.58f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dynamic Shape")
		float DynamicShapeAttackingDefenderDepthAlpha = 0.44f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dynamic Shape")
		float DynamicShapeAttackingMidfielderDepthAlpha = 0.62f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dynamic Shape")
		float DynamicShapeAttackingForwardDepthAlpha = 0.80f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Dynamic Shape")
		float DynamicShapeNeutralHomeToBallAlpha = 0.22f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Navigation")
		float NavigationProjectionExtent = 350.0f;

	//defense
	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Defender Coordination")
		bool bUseGoalAreaDefenderCoordination = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Defender Coordination", meta = (ClampMin = "0.0"))
		float GoalAreaDefenderCoordinationActivationMargin = 120.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Defender Coordination", meta = (ClampMin = "50.0"))
		float GoalAreaDefenderCoordinationParticipationDistance = 1800.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Defender Coordination|Goalkeeper Corridor", meta = (ClampMin = "30.0"))
		float GoalAreaGoalkeeperMobilityCorridorHalfWidth = 165.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Defender Coordination|Goalkeeper Corridor", meta = (ClampMin = "0.0"))
		float GoalAreaGoalkeeperCorridorBackExtension = 70.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Defender Coordination|Goalkeeper Corridor", meta = (ClampMin = "0.0"))
		float GoalAreaGoalkeeperCorridorFrontExtension = 140.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Defender Coordination|Goalkeeper Corridor", meta = (ClampMin = "0.0"))
		float GoalAreaDefenderCorridorClearance = 85.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Defender Coordination|Goalkeeper Corridor", meta = (ClampMin = "0.0"))
		float GoalAreaDefenderMinDistanceFromGoalkeeper = 190.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Defender Coordination|Cover Positions", meta = (ClampMin = "0.0"))
		float GoalAreaFarPostCoverDepth = 95.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Defender Coordination|Cover Positions", meta = (ClampMin = "0.0"))
		float GoalAreaFarPostInsetFromPost = 55.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Defender Coordination|Cover Positions", meta = (ClampMin = "0.0"))
		float GoalAreaSecondaryCoverDepth = 285.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Defender Coordination|Cover Positions", meta = (ClampMin = "0.0"))
		float GoalAreaSecondaryCoverExtraLateralClearance = 55.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Defender Coordination|Cover Positions", meta = (ClampMin = "0.0"))
		float GoalAreaCoordinationMaxLateralBeyondArea = 170.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Attacker Respect")
		bool bUseGoalAreaAttackerRespect = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Attacker Respect", meta = (ClampMin = "0.0"))
		float GoalAreaAttackerRespectActivationMargin = 120.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Attacker Respect", meta = (ClampMin = "50.0"))
		float GoalAreaAttackerRespectParticipationDistance = 1800.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Attacker Respect|Goalkeeper Holding Ball", meta = (ClampMin = "0.0"))
		float GoalAreaAttackerHoldingWaitOutsideDepth = 180.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Attacker Respect|Goalkeeper Holding Ball", meta = (ClampMin = "0.0"))
		float GoalAreaAttackerHoldingMinGoalkeeperDistance = 340.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Attacker Respect|Goalkeeper Holding Ball", meta = (ClampMin = "0.0"))
		float GoalAreaAttackerHoldingLateralSpread = 90.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Attacker Respect|Free Ball Approach", meta = (ClampMin = "0.0"))
		float GoalAreaAttackerDirectContestDistance = 315.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Attacker Respect|Free Ball Approach", meta = (ClampMin = "30.0"))
		float GoalAreaAttackerApproachLateralOffset = 220.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Attacker Respect|Free Ball Approach", meta = (ClampMin = "0.0"))
		float GoalAreaAttackerApproachFieldOffset = 90.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Attacker Respect|Goalkeeper Corridor", meta = (ClampMin = "30.0"))
		float GoalAreaAttackerCorridorHalfWidth = 175.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Attacker Respect|Goalkeeper Corridor", meta = (ClampMin = "0.0"))
		float GoalAreaAttackerCorridorClearance = 75.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Attacker Respect|Goalkeeper Corridor", meta = (ClampMin = "0.0"))
		float GoalAreaAttackerMinDistanceFromGoalkeeper = 190.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Area|Attacker Respect|Goalkeeper Corridor", meta = (ClampMin = "0.0"))
		float GoalAreaAttackerMaxLateralBeyondArea = 220.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense")
		float DefensiveProtectGoalLaneMinDistanceFromGoal = 650.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense")
		float DefensiveProtectGoalLaneMaxDistanceFromGoal = 1800.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense")
		float DefensiveCoverCenterNearGoalDepthAlpha = 0.30f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense")
		float DefensiveCoverCenterMidfieldDepthAlpha = 0.48f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense")
		float DefensiveCoverCenterBallSideShiftAlpha = 0.22f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense")
		float DefensiveCoverCenterMaxLateralOffset = 520.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Pressure")
		float DefensivePressureDistanceWeight = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Pressure")
		float DefensivePressureWrongSidePenalty = 550.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Pressure")
		float DefensivePressureNoCoverPenalty = 750.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Pressure")
		float DefensivePressureCoverBehindDepthGapAlpha = 0.06f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Pressure")
		float DefensivePressureNearOwnGoalDepthAlpha = 0.42f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Pressure")
		float DefensivePressureFarFromOwnGoalDepthAlpha = 0.58f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Pressure")
		float DefensivePressureDeepDefenderPenalty = 520.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Goal Lane")
		float DefensiveGoalLaneDistanceWeight = 0.75f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Goal Lane")
		float DefensiveGoalLaneDefenderBonus = 650.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Goal Lane")
		float DefensiveGoalLaneMidfielderBonus = 350.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Goal Lane")
		float DefensiveGoalLaneForwardPenalty = 550.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Goal Lane")
		float DefensiveGoalLaneWrongSidePenalty = 900.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Goal Lane")
		float DefensiveGoalLaneTooCloseToPressurePenalty = 600.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Goal Lane")
		float DefensiveGoalLaneMinDistanceFromPressure = 420.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Goal Lane")
		float DefensiveGoalLaneBlockDistanceNearGoal = 720.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Goal Lane")
		float DefensiveGoalLaneBlockDistanceMidfield = 1250.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Goal Lane")
		float DefensiveGoalLaneBallSideLateralInfluence = 0.18f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveDangerousReceiverMinScore = 900.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveDangerousReceiverDepthWeight = 1400.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveDangerousReceiverForwardBonus = 500.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveDangerousReceiverMidfielderBonus = 260.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveDangerousReceiverNearGoalDepthAlpha = 0.72f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveDangerousReceiverNearGoalBonus = 650.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveDangerousReceiverDefenderNearPenalty = 280.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveDangerousReceiverFreeRadius = 620.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveDangerousReceiverPassLaneHalfWidth = 300.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveDangerousReceiverPassLaneBlockedPenalty = 650.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveMarkReceiverGoalSideDistance = 320.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveMarkReceiverMinDistanceFromOwnGoal = 420.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveMarkerDistanceWeight = 0.85f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveMarkerDefenderBonus = 520.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveMarkerMidfielderBonus = 340.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveMarkerForwardPenalty = 480.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Marking")
		float DefensiveMarkerWrongSidePenalty = 520.0f;



	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealMinOpportunityScore = 80.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealGoalSideDotThreshold = 0.10f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealGoalSideBonus = 650.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealWrongSidePenalty = 450.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealCoverBehindDepthGapAlpha = 0.07f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealCoverBehindBonus = 420.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealNoCoverPenalty = 300.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealDangerNearGoalDepthAlpha = 0.46f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealDangerNearGoalBonus = 1400.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealFarFromGoalDepthAlpha = 0.58f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealDefenderFarFromGoalPenalty = 520.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealForwardPressureBonus = 320.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealMidfielderPressureBonus = 260.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealDefenderPressureBonus = 180.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealIdealDistance = 95.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealDistanceWeight = 4.5f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealEmergencyDepthAlpha = 0.36f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Steal")
		float DefensiveStealEmergencyBallDistance = 145.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Stability")
		float DefensivePressureCurrentRoleBonus = 650.0f;

	// A designated presser that is already within this distance finishes the
	// pressure instead of turning away because another teammate's tactical score
	// became marginally better on the next role-selection update.
	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Stability", meta = (ClampMin = "0.0"))
		float DefensivePressureCommitDistance = 220.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Stability")
		float DefensiveGoalLaneCurrentRoleBonus = 820.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Stability")
		float DefensiveCoverCenterCurrentRoleBonus = 620.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Stability")
		float DefensiveMarkerCurrentRoleBonus = 520.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Cover Center")
		float DefensiveCoverCenterDistanceWeight = 0.65f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Cover Center")
		float DefensiveCoverCenterDefenderBonus = 320.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Cover Center")
		float DefensiveCoverCenterMidfielderBonus = 520.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Defense Cover Center")
		float DefensiveCoverCenterForwardPenalty = 700.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside")
		bool bEnableOffsideAwareAttackPositioning = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside")
		float OffsideSafetyDistanceBehindLastFieldPlayer = 220.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside")
		float AttackRunReleaseDuration = 1.15f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside")
		bool bEnableOffsideRule = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside")
		float OffsidePositionTolerance = 65.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Pass Intelligence")
		bool bEnableAIPassOffsideAwareness = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Pass Intelligence", meta = (ClampMin = "0.0", ClampMax = "1.0"))
		float AIPassOffsideMaxPredictionTime = 0.50f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Pass Intelligence")
		bool bRestrictAttackRunReleaseToPassReceiver = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Pass Intelligence")
		bool bRefreshDelayedPassOffsideAtContact = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Pass Intelligence")
		bool bLogAIPassOffside = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Receiver Intelligence")
		bool bEnableAIOffsideRecovery = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Receiver Intelligence", meta = (ClampMin = "0.10", ClampMax = "0.40"))
		float AIOffsideRecoverySampleInterval = 0.18f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Receiver Intelligence")
		bool bLogAIOffsideRecovery = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Pass Intelligence", meta = (ClampMin = "0.0", ClampMax = "5.0"))
		float AIPassOffsideRejectLogInterval = 0.75f;

	// Diagnostics only: bounded, per passer/receiver, not a gameplay cache.
	mutable TMap<uint64, float> LastAIPassOffsideRejectLogTime;


	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Freeze")
		bool bEnableOffsideFreezePresentation = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Freeze", meta = (ClampMin = "0.0"))
		float OffsideFreezeDuration = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Freeze", meta = (ClampMin = "1.0"))
		float OffsideFreezeLineThickness = 18.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Freeze", meta = (ClampMin = "1.0"))
		float OffsideFreezeLineHeight = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Freeze")
		float OffsideFreezeLineCenterZ = 5.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Freeze")
		FLinearColor OffsideFreezeLineColor = FLinearColor(1.0f, 0.03f, 0.01f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Freeze")
		TSubclassOf<ASoccerOffsideLineActor> OffsideLineActorClass;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside")
		float OffsideRestartPassHorizontalSpeed = 1350.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside")
		float OffsideRestartPassMinTravelTime = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside")
		float OffsideRestartPassMaxTravelTime = 0.85f;

	//

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside")
		float OffsideRestartMinSetupTime = 1.35f;

	// Conservado para compatibilidad con instancias existentes. Ya no
	// autoriza a ejecutar si algun bot todavia no esta acomodado.
	// Punto de partida de la carrera final, medido detras de la pelota
	// respecto de la direccion elegida para el pase.
	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Run Up", meta = (ClampMin = "50.0"))
		float OffsideRestartRunUpDistance = 250.0f;

	// Destino virtual situado despues de la pelota. Mantiene al bot corriendo
	// hasta alcanzar el punto de contacto, sin frenar sobre el balon.
	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Run Up", meta = (ClampMin = "50.0"))
		float OffsideRestartRunThroughDistance = 140.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Run Up", meta = (ClampMin = "1.0"))
		float OffsideRestartRunUpMoveAcceptanceRadius = 12.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Run Up", meta = (ClampMin = "5.0"))
		float OffsideRestartRunUpAcceptanceRadius = 55.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Run Up|Contact", meta = (ClampMin = "0.0"))
		float OffsideRestartMaxBallSurfaceGapForKick = 22.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Run Up|Contact", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
		float OffsideRestartMinimumFacingDot = 0.72f;

	// Conservado para compatibilidad con Blueprints o instancias existentes.
	// La preparacion nueva usa OffsideRestartRunUpAcceptanceRadius.
	UPROPERTY(EditAnywhere, Category = "Soccer|Offside")
		float OffsideRestartReceiverReadyDistance = 360.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside")
		float OffsideRestartReceiverForwardDistance = 850.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside")
		float OffsideRestartReceiverLateralDistance = 420.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside")
		float OffsideRestartOpponentRequiredDistance = 760.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside")
		float OffsideRestartOpponentMoveExtraDistance = 280.0f;

	// AI-only hysteresis for free-kick positioning. A bot is not considered
	// fully clear the instant it crosses the legal circle; it must leave this
	// extra buffer as well. Human restriction geometry remains unchanged.
	UPROPERTY(EditAnywhere, Category = "Soccer|Offside", meta = (ClampMin = "0.0"))
		float OffsideRestartOpponentLegalBuffer = 90.0f;

	// Mientras un rival siga dentro del radio, el ejecutor espera detrás
	// y a un costado de la pelota para no bloquear su salida.
	UPROPERTY(EditAnywhere, Category = "Soccer|Offside", meta = (ClampMin = "0.0"))
		float OffsideRestartTakerWaitingBackDistance = 280.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside", meta = (ClampMin = "0.0"))
		float OffsideRestartTakerWaitingLateralDistance = 220.0f;

	// Apertura entre las rutas alternativas que prueba un rival para salir
	// del radio cuando otro personaje bloquea el camino radial directo.
	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Restart Radius Reminder")
		bool bEnableOffsideRestartHumanRadiusIndicator = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Restart Radius Reminder", meta = (ClampMin = "1.0", AdvancedDisplay))
		float OffsideRestartHumanRadiusCircleThickness = 10.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Restart Radius Reminder", meta = (AdvancedDisplay))
		float OffsideRestartHumanRadiusCircleCenterZ = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Restart Radius Reminder", meta = (AdvancedDisplay))
		FLinearColor OffsideRestartHumanRadiusCircleColor =
			FLinearColor(0.62f, 0.56f, 0.18f, 0.34f);

	UPROPERTY(EditAnywhere, Category = "Soccer|Offside|Restart Radius Reminder", meta = (AdvancedDisplay))
		TSubclassOf<ASoccerRestartRadiusActor>
			OffsideRestartHumanRadiusActorClass;


	// ============================================================
	// OUT OF PLAY PRESENTATION
	// ============================================================

	// Time during which the ball keeps its real physics after completely
	// crossing a touchline or goal line. Setting this to zero restores the
	// previous immediate teleport behavior. Goals use GoalResetDelay instead.
	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Out Of Play|Presentation",
		meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "6.0")
	)
		float BallOutOfPlayContinuationDuration = 3.5f;


	ESoccerRestartType PendingBallOutOfPlayRestartType =
		ESoccerRestartType::None;

	ESoccerTeam PendingBallOutOfPlayRestartTeam =
		ESoccerTeam::PlayerTeam;

	FVector PendingBallOutOfPlayRestartReferenceLocation =
		FVector::ZeroVector;

	FVector PendingBallOutOfPlayThrowInInwardDirection =
		FVector::ZeroVector;

	float PendingBallOutOfPlayGoalLineSign = 0.0f;


	// ============================================================
	// THROW IN SETTINGS
	// ============================================================

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In")
		bool bEnableThrowInRule = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In")
		float ThrowInMinSetupTime = 1.0f;

	// Conservado para compatibilidad con instancias existentes. Ya no
	// autoriza a ejecutar si algun bot todavia no esta acomodado.
	// Conservado para compatibilidad con Blueprints existentes. La quinta
	// migracion usa las propiedades de Pickup para el ejecutor.
	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In")
		float ThrowInReceiverReadyDistance = 420.0f;

	// Human claim/release uses hysteresis like the foot restarts, but stays
	// throw-in-specific because hand possession has different input rules.
	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Human Taker", meta = (ClampMin = "50.0"))
		float ThrowInHumanTakerClaimRadius = 300.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Human Taker", meta = (ClampMin = "50.0"))
		float ThrowInHumanTakerReleaseRadius = 380.0f;

	// Claiming does not teleport the ball: the human must actually walk up to
	// the pickup staging point before the restart becomes committed.
	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Human Taker", meta = (ClampMin = "10.0"))
		float ThrowInHumanPickupReadyDistance = 90.0f;

	// Conservado para compatibilidad. Ya no define el punto previo.
	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In", meta = (AdvancedDisplay))
		float ThrowInStagingInsideDistance = 90.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Pickup", meta = (ClampMin = "20.0"))
		float ThrowInPickupInsideDistance = 55.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Pickup", meta = (ClampMin = "1.0"))
		float ThrowInPickupMoveAcceptanceRadius = 12.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Pickup", meta = (ClampMin = "1.0"))
		float ThrowInPickupReadyDistance = 28.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In")
		float ThrowInOutsidePositioningSpeed = 430.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In")
		float ThrowInReturnToFieldSpeed = 360.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In")
		float ThrowInDesiredCapsuleOutsideOffsetAtRelease = 30.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In")
		float ThrowInFallbackOutsideDistance = 230.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In")
		float ThrowInMaximumSideAngleDegrees = 60.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In")
		float ThrowInOpponentRequiredDistance = 200.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In")
		float ThrowInOpponentMoveExtraDistance = 100.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Pass")
		float ThrowInPassHorizontalSpeed = 1150.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Pass")
		float ThrowInPassMinTravelTime = 0.45f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Pass")
		float ThrowInPassMaxTravelTime = 1.15f;

	UPROPERTY(
		EditAnywhere,
		Category = "Soccer|Throw In|Animation",
		meta = (ClampMin = "0.0", ClampMax = "1.0")
	)
		float ThrowInReleaseNormalizedTime = 0.84f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Curve Motion")
		bool bUseThrowInCurveMotion = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Curve Motion")
		UCurveTable* ThrowInMotionCurveTable = nullptr;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Curve Motion")
		float ThrowInForwardMotionScale = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Curve Motion")
		float ThrowInLateralMotionScale = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Selection")
		float ThrowInMidfielderRolePenalty = 120.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Selection")
		float ThrowInForwardRolePenalty = 300.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Selection")
		float ThrowInGoalkeeperRolePenalty = 10000.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Throw In|Selection")
		float ThrowInHomeDisruptionWeight = 0.10f;


	bool bBallBoundarySampleInitialized = false;
	bool bBallOutOfPlayLatched = false;
	FVector PreviousBallBoundarySampleLocation = FVector::ZeroVector;

	UPROPERTY()
		ASoccerAICharacter* ThrowInTakerAI = nullptr;

	UPROPERTY()
		ASoccerAICharacter* ThrowInReceiverAI = nullptr;

	// The configured AI remains the fallback taker. The human claim is kept
	// separate so walking away before pickup can hand responsibility back cleanly.
	UPROPERTY()
		AThirdPersonCppCharacter* ThrowInHumanTaker = nullptr;

	bool bThrowInHumanTakerClaimed = false;
	bool bThrowInHumanTakerCommitted = false;
	bool bThrowInHumanExecutionAuthorized = false;
	bool bThrowInHumanTargetSelected = false;
	bool bThrowInHumanRepositioningForTarget = false;
	bool bThrowInHumanMontageStarted = false;
	FVector ThrowInHumanTargetLocation = FVector::ZeroVector;
	bool bThrowInAICommittedTargetSelected = false;
	FVector ThrowInAICommittedTargetLocation = FVector::ZeroVector;

	ESoccerTeam ThrowInTeam = ESoccerTeam::PlayerTeam;
	FVector ThrowInLocation = FVector::ZeroVector;
	FVector ThrowInInwardDirection = FVector::RightVector;
	FVector ThrowInDirection = FVector::ForwardVector;
	FVector ThrowInRightDirection = FVector::RightVector;
	FVector ThrowInStagingLocation = FVector::ZeroVector;
	FVector ThrowInOutsideStartLocation = FVector::ZeroVector;
	FVector ThrowInReceiverMoveLocation = FVector::ZeroVector;
	float ThrowInSetupStartTime = -1000.0f;
	bool bThrowInStagedDuringBallOutOfPlayDelay = false;

	bool bThrowInExecutionActive = false;
	bool bThrowInBallReleased = false;
	bool bThrowInReturningToField = false;
	bool bThrowInCurveMotionInitialized = false;
	FVector ThrowInCurveMotionStartLocation = FVector::ZeroVector;

	// ============================================================
	// GOAL LINE RESTART SETTINGS
	// ============================================================

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart")
		bool bEnableGoalLineRestartRule = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart")
		float GoalLineRestartMinSetupTime = 1.0f;

	// Conservado para compatibilidad con instancias existentes. Ya no
	// autoriza a ejecutar si algun bot todavia no esta acomodado.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart")
		float GoalLineRestartTakerReadyDistance = 145.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart")
		float GoalLineRestartReceiverReadyDistance = 430.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Goal Detection Safety")
		float GoalLinePotentialGoalSideMargin = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Goal Detection Safety")
		float GoalLinePotentialGoalTopMargin = 8.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Goal Detection Safety")
		float GoalLinePotentialGoalBottomMargin = 30.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Goal Kick")
		float GoalKickBallInwardDistance = 280.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Goal Kick")
		float GoalKickBallLateralOffset = 260.0f;

	// Conservado para compatibilidad con instancias existentes.
	// La nueva preparacion usa GoalKickRunUpDistance.
	// Distancia detras de la pelota desde la que comienza la carrera final.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Goal Kick|Run Up", meta = (ClampMin = "50.0"))
		float GoalKickRunUpDistance = 250.0f;

	// Destino virtual situado despues de la pelota para evitar el frenado previo.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Goal Kick|Run Up", meta = (ClampMin = "50.0"))
		float GoalKickRunThroughDistance = 140.0f;

	// Precision de navegacion para llegar al punto inicial de carrera.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Goal Kick|Run Up", meta = (ClampMin = "1.0"))
		float GoalKickRunUpMoveAcceptanceRadius = 12.0f;

	// Tolerancia usada por la preparacion comun para considerar listo al ejecutor.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Goal Kick|Run Up", meta = (ClampMin = "5.0"))
		float GoalKickRunUpAcceptanceRadius = 55.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Goal Kick|Contact", meta = (ClampMin = "0.0"))
		float GoalKickMaxBallSurfaceGapForKick = 22.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Goal Kick|Contact", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
		float GoalKickMinimumFacingDot = 0.80f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Goal Kick")
		float GoalKickOpponentPenaltyAreaExtraDistance = 120.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Goal Kick|Pass")
		float GoalKickPassHorizontalSpeed = 1500.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Goal Kick|Pass")
		float GoalKickPassMinTravelTime = 0.65f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Goal Kick|Pass")
		float GoalKickPassMaxTravelTime = 1.35f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Corner Kick")
		float CornerKickBallInsetFromLines = 42.0f;

	// Conservado para compatibilidad con instancias existentes.
	// La nueva ejecucion usa CornerKickRunUpDistance.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Corner Kick")
		float CornerKickStagingInsideDistance = 105.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Corner Kick")
		float CornerKickOutsidePositioningSpeed = 360.0f;

	// Distancia exterior desde la que empieza la carrera hacia la pelota.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Corner Kick|Run Up", meta = (ClampMin = "50.0"))
		float CornerKickRunUpDistance = 250.0f;

	// Punto virtual posterior a la pelota que evita frenar antes del golpe.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Corner Kick|Run Up", meta = (ClampMin = "50.0"))
		float CornerKickRunThroughDistance = 140.0f;

	// Velocidad constante de la carrera manual fuera del NavMesh.
	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Corner Kick|Run Up", meta = (ClampMin = "1.0"))
		float CornerKickFinalRunSpeed = 600.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Corner Kick|Contact", meta = (ClampMin = "0.0"))
		float CornerKickMaxBallSurfaceGapForKick = 22.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Corner Kick|Contact", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
		float CornerKickMinimumFacingDot = 0.80f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Corner Kick")
		float CornerKickOpponentRequiredDistance = 915.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Corner Kick")
		float CornerKickOpponentMoveExtraDistance = 120.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Corner Kick|Pass")
		float CornerKickPassHorizontalSpeed = 1325.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Corner Kick|Pass")
		float CornerKickPassMinTravelTime = 0.75f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Corner Kick|Pass")
		float CornerKickPassMaxTravelTime = 1.55f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Selection")
		float GoalLineRestartGoalkeeperCornerPenalty = 10000.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Selection")
		float GoalLineRestartGoalkeeperGoalKickBonus = 5000.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Goal Line Restart|Selection")
		float GoalLineRestartHomeDisruptionWeight = 0.08f;


	// Goal-line restart runtime state now lives in FSoccerGoalLineRestart.

	//

	UPROPERTY()
		bool bHasPendingOffsideSnapshot = false;

	UPROPERTY()
		ESoccerTeam PendingOffsideAttackingTeam = ESoccerTeam::PlayerTeam;

	UPROPERTY()
		TArray<ASoccerCharacterBase*> PendingOffsideRestrictedPlayers;











	UPROPERTY()
		ASoccerOffsideLineActor* ActiveOffsideLineActor = nullptr;

	ESoccerTeam PendingOffsideFreezeRestartTeam = ESoccerTeam::PlayerTeam;

	FVector PendingOffsideFreezeRestartLocation = FVector::ZeroVector;

	double OffsideFreezeStartRealTime = -1.0;

	bool bOffsideFreezeAppliedGamePause = false;


	UPROPERTY()
		bool bAttackRunReleaseActive = false;

	UPROPERTY()
		ESoccerTeam AttackRunReleaseTeam = ESoccerTeam::PlayerTeam;

	float AttackRunReleaseStartTime = -1000.0f;

	UPROPERTY(EditAnywhere, Category = "Soccer|Debug")
		bool bDebugFreezeOpponentTeam = false;

	UPROPERTY(EditAnywhere, Category = "Soccer|Debug")
		bool bDebugFreezePlayerTeam = false;

	UPROPERTY(EditAnywhere, Category = "Soccer|Debug")
		bool bDebugFreezeAllFieldPlayers = false;

	UPROPERTY(EditAnywhere, Category = "Soccer|Debug")
		bool bDebugKeepGoalkeepersActiveWhenFreezing = true;

	UPROPERTY(EditAnywhere, Category = "Soccer|Debug")
		bool bDebugFrozenTeamReleaseBall = true;
};
