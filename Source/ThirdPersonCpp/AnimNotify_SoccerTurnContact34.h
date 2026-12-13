#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AnimNotify_SoccerTurnContact34.generated.h"

class UAnimMontage;

// Place on the Montage itself (not its source animation sequence).
// Native branching points carry the montage instance ID in UE4.27.
UCLASS(meta = (DisplayName = "Soccer Turn Contact 34"))
class THIRDPERSONCPP_API UAnimNotify_SoccerTurnContact34 : public UAnimNotify
{
    GENERATED_BODY()

public:
    UAnimNotify_SoccerTurnContact34(const FObjectInitializer& ObjectInitializer);
    virtual FString GetNotifyName_Implementation() const override;
    // Shared marker lookup for AI and human turns. Delay includes asset RateScale.
    static float ResolveImpactDelay(UAnimMontage* Montage, bool bEnabled, float Legacy,
        bool& bOutNotify, float& OutMarkerTime);
    virtual void BranchingPointNotify(FBranchingPointNotifyPayload& BranchingPointPayload) override;

    // UC1: game-thread, same-world/same-frame deferred dispatch. No forced pose refresh.
    // UC2: adjust only the newly started montage instance, not its shared asset.
    static void CoordinateTurnBlendInUC2(USkeletalMeshComponent* Mesh, UAnimMontage* Montage,
        int32 InstanceId, uint32 TurnId, float MarkerTime, float PlayResult);

    static void StartupUC1();
    static void ShutdownUC1();
    static bool IsDeferredContactEnabledUC1();
    static bool QueueContactUC1(USkeletalMeshComponent* Mesh, UAnimMontage* Montage, int32 InstanceId);
};
