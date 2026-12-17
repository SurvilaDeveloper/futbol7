#pragma once

#include "CoreMinimal.h"
#include <cmath>

// Pure diagnostic counters. No world queries, actor state or movement writes.
// A native NotifyHit and MoveBlockedBy may describe the same physical contact.
namespace SoccerHumanCollisionAuditUC63
{
    struct FNativeCounts
    {
        int32 Notify=0, MoveBlocked=0, Blocking=0, Penetrating=0, Capsule=0, Suppressed=0;

        void Add(bool bMoveBlocked,bool bBlocking,bool bPenetrating,bool bCapsule,bool bSuppressed)
        {
            if (bMoveBlocked) ++MoveBlocked;
            else ++Notify;
            if (bBlocking) ++Blocking;
            if (bPenetrating) ++Penetrating;
            if (bCapsule) ++Capsule;
            if (bSuppressed) ++Suppressed;
        }
    };

    struct FFrameBudget
    {
        uint64 Frame=static_cast<uint64>(-1);
        int32 Notify=0, MoveBlocked=0, Emitted=0, Suppressed=0;

        void Begin(uint64 NewFrame)
        {
            if (Frame==NewFrame) return;
            *this=FFrameBudget();
            Frame=NewFrame;
        }

        // Limits DETAIL lines, not the raw per-turn callback counts.
        bool Record(bool bMoveBlocked,bool bTurn)
        {
            if (bMoveBlocked) ++MoveBlocked;
            else ++Notify;
            const int32 Limit=bTurn?12:8;
            if (Emitted>=Limit) { ++Suppressed; return false; }
            ++Emitted;
            return true;
        }
    };

    struct FStepEvidence
    {
        int32 NotifyDelta=0, MoveBlockedDelta=0, BlockingDelta=0, PenetratingDelta=0, CapsuleDelta=0, SuppressedDelta=0, BodyContestDelta=0;
        float LongError=0.f, LateralDelta=0.f;
        bool bValid=false, bAnomaly=false;
        bool HasNative() const { return NotifyDelta>0 || MoveBlockedDelta>0; }
    };

    struct FTurnEvidence
    {
        FNativeCounts Native, Previous;
        int32 Anomalies=0, StepQueries=0, StepQueryHits=0, BodyContests=0, ReceivedPushes=0, PreviousBodyContests=0;
        float MaxLongError=0.f, MaxLateralDelta=0.f;
        bool bArmQueryValid=false, bArmQueryHit=false;

        // Use the actual-delta replay, not the original forecast clock.
        // Absolute thresholds are observations only, NOT movement vetoes.
        FStepEvidence Observe(float Expected,float Actual,float LateralDelta,bool bLimited)
        {
            FStepEvidence Out;
            Out.NotifyDelta=Native.Notify-Previous.Notify;
            Out.MoveBlockedDelta=Native.MoveBlocked-Previous.MoveBlocked;
            Out.BlockingDelta=Native.Blocking-Previous.Blocking;
            Out.PenetratingDelta=Native.Penetrating-Previous.Penetrating;
            Out.CapsuleDelta=Native.Capsule-Previous.Capsule;
            Out.SuppressedDelta=Native.Suppressed-Previous.Suppressed;
            Previous=Native;
            Out.BodyContestDelta=BodyContests-PreviousBodyContests;
            PreviousBodyContests=BodyContests;
            if (!std::isfinite(Expected) || !std::isfinite(Actual) || !std::isfinite(LateralDelta)) return Out;
            Out.bValid=true;
            Out.LongError=Expected-Actual;
            Out.LateralDelta=LateralDelta;
            const float AbsLong=std::fabs(Out.LongError), AbsLateral=std::fabs(LateralDelta);
            if (AbsLong>MaxLongError) MaxLongError=AbsLong;
            if (AbsLateral>MaxLateralDelta) MaxLateralDelta=AbsLateral;
            Out.bAnomaly=bLimited || AbsLong>=3.f || AbsLateral>=3.f;
            if (Out.bAnomaly) ++Anomalies;
            return Out;
        }
    };
}
