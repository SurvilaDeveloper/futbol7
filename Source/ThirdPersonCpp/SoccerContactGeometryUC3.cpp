#include "SoccerContactGeometryUC3.h"
#include "SoccerBall.h"
#include "SoccerMatchManager.h"
#include "SoccerTurnPlanner3422.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"
#include "EngineUtils.h"
#include "HAL/ConsoleManager.h"

namespace SoccerContactGeometryUC3
{
    namespace
    {
        TAutoConsoleVariable<int32> CVarUC3Enabled(TEXT("Soccer.UC3.Enabled"), 1,
            TEXT("1: enforce common foot geometry on match turns; 0: keep UC2 turn gates."));

        bool ReadBone(const USkeletalMeshComponent* Mesh, const TCHAR* const (&Names)[4], FVector& Out)
        {
            for (const TCHAR* Name : Names)
            {
                if (!Name) continue;
                const FName Bone(Name);
                if (Mesh->GetBoneIndex(Bone) == INDEX_NONE) continue;
                Out = Mesh->GetBoneLocation(Bone);
                return !Out.ContainsNaN();
            }
            return false;
        }
    }

    void ReadLiveDistances(const USkeletalMeshComponent* Mesh, const ASoccerBall* Ball,
        float& OutLeft, float& OutRight)
    {
        OutLeft = OutRight = -1.f;
        if (!IsValid(Mesh) || !IsValid(Ball)) return;
        const FVector Center = Ball->GetActorLocation();
        if (Center.ContainsNaN()) return;
        const TCHAR* const Names[4][4] = {
            {TEXT("LeftFoot"), TEXT("foot_l"), TEXT("Foot_L"), nullptr},
            {TEXT("LeftToeBase"), TEXT("ball_l"), TEXT("toe_l"), TEXT("LeftToe")},
            {TEXT("RightFoot"), TEXT("foot_r"), TEXT("Foot_R"), nullptr},
            {TEXT("RightToeBase"), TEXT("ball_r"), TEXT("toe_r"), TEXT("RightToe")}
        };
        for (int32 Side = 0; Side < 2; ++Side)
        {
            FVector Foot, Toe;
            if (!ReadBone(Mesh, Names[2 * Side], Foot) || !ReadBone(Mesh, Names[2 * Side + 1], Toe)) continue;
            if (FVector::DistSquared(Foot, Toe) <= SMALL_NUMBER) continue;
            const float D = SoccerTurnPlanner3422::SegmentDistance(Center, Foot, Toe);
            if (FMath::IsFinite(D) && D >= 0.f) (Side == 0 ? OutLeft : OutRight) = D;
        }
    }

    float ContactLimit(const ASoccerBall* Ball, float FootExtra)
    {
        if (!IsValid(Ball) || !FMath::IsFinite(FootExtra)) return 0.f;
        const float Radius = Ball->GetBallRadiusCm();
        if (!FMath::IsFinite(Radius) || Radius <= 0.f) return 0.f;
        const float Limit = Radius + FMath::Clamp(FootExtra, 0.f, 15.f);
        return FMath::IsFinite(Limit) ? Limit : 0.f;
    }

    bool IsNear(float Distance, float Limit)
    {
        return FMath::IsFinite(Distance) && FMath::IsFinite(Limit) &&
            Limit > 0.f && Distance >= 0.f && Distance <= Limit;
    }

    bool HasContact(float Left, float Right, float Limit)
    {
        return IsNear(Left, Limit) || IsNear(Right, Limit);
    }

    bool ShouldEnforceMatchTurn(const AActor* Owner, const ASoccerBall* Ball)
    {
        if (CVarUC3Enabled.GetValueOnGameThread() == 0 || !IsValid(Owner) ||
            !IsValid(Ball) || !Owner->GetWorld()) return false;
        for (TActorIterator<ASoccerMatchManager> It(Owner->GetWorld()); It; ++It)
        {
            const ASoccerMatchManager* Manager = *It;
            if (!IsValid(Manager) || Manager->GetSoccerBall() != Ball) continue;
            return Manager->GetMatchPlayState() == ESoccerMatchPlayState::Playing &&
                Manager->IsMatchPeriodGameplayActive() && !Manager->IsHalfTimeFieldTransitionActive() &&
                !Manager->IsOffsideRestartActive() && !Manager->IsPenaltyKickRestartActive() &&
                !Manager->IsGoalLineRestartActive() && !Manager->IsThrowInRestartActive();
        }
        return false;
    }
}
