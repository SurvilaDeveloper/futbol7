#pragma once

#include "CoreMinimal.h"

class ASoccerAICharacter;

// Diagnostic only. Explicit tactical intent is carried through synchronous
// calls and copied into the existing asynchronous montage runtime.
enum class ESoccerKickIntentDiag1 : uint8
{
    Other, Auto, Pass, Drib, Shot, Clear, Restart, Hand, Deflect
};

inline const TCHAR* SoccerKickIntentNameDiag1(ESoccerKickIntentDiag1 Intent)
{
    switch (Intent)
    {
    case ESoccerKickIntentDiag1::Auto: return TEXT("AUTO");
    case ESoccerKickIntentDiag1::Pass: return TEXT("PASS");
    case ESoccerKickIntentDiag1::Drib: return TEXT("DRIB");
    case ESoccerKickIntentDiag1::Shot: return TEXT("SHOT");
    case ESoccerKickIntentDiag1::Clear: return TEXT("CLEAR");
    case ESoccerKickIntentDiag1::Restart: return TEXT("RESTART");
    case ESoccerKickIntentDiag1::Hand: return TEXT("HAND");
    case ESoccerKickIntentDiag1::Deflect: return TEXT("DEFLECT");
    default: return TEXT("OTHER");
    }
}

// Game-thread-only scope; no retained actor pointer outside the expression.
// The prior scope is restored even if the original call returns early.
class FSoccerKickDiagScope1
{
public:
    FSoccerKickDiagScope1(ASoccerAICharacter* InActor, ESoccerKickIntentDiag1 InIntent,
        bool bInherit = false)
        : Actor(InActor), Intent(bInherit ? Resolve(InActor, InIntent) : InIntent),
          Previous(Current())
    {
        Current() = this;
    }
    ~FSoccerKickDiagScope1() { Current() = Previous; }
    FSoccerKickDiagScope1(const FSoccerKickDiagScope1&) = delete;
    FSoccerKickDiagScope1& operator=(const FSoccerKickDiagScope1&) = delete;

    static const FSoccerKickDiagScope1* Get() { return Current(); }
    static ESoccerKickIntentDiag1 Resolve(const ASoccerAICharacter* InActor,
        ESoccerKickIntentDiag1 Fallback)
    {
        const auto* S = Current();
        return S && S->Actor == InActor ? S->Intent : Fallback;
    }
    ASoccerAICharacter* const Actor;
    const ESoccerKickIntentDiag1 Intent;
private:
    const FSoccerKickDiagScope1* const Previous;
    static const FSoccerKickDiagScope1*& Current()
    {
        // All original gameplay kicks are dispatched on the game thread.
        static const FSoccerKickDiagScope1* Scope = nullptr;
        return Scope;
    }
};
