#pragma once

#include "CoreMinimal.h"

class AActor;
class ASoccerBall;
class USkeletalMeshComponent;

// Shared, read-only runtime contact geometry. Units: cm, world space.
// Neither the authored pose nor a swept estimate may authorize a kick here.
namespace SoccerContactGeometryUC3
{
    constexpr float DefaultFootExtra = 10.f;
    void ReadLiveDistances(const USkeletalMeshComponent* Mesh, const ASoccerBall* Ball,
        float& OutLeft, float& OutRight);
    float ContactLimit(const ASoccerBall* Ball, float FootExtra);
    bool IsNear(float Distance, float Limit);
    bool HasContact(float Left, float Right, float Limit);
    // UC3 adds gates to open-play match turns only. Existing gates in other
    // actions/modes remain in force, irrespective of this switch.
    bool ShouldEnforceMatchTurn(const AActor* Owner, const ASoccerBall* Ball);
}
