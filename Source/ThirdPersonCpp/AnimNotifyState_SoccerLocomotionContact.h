#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "AnimNotifyState_SoccerLocomotionContact.generated.h"

UENUM(BlueprintType)
enum class ESoccerLocomotionContactFoot : uint8
{
    Left UMETA(DisplayName = "Left"),
    Right UMETA(DisplayName = "Right")
};

// Shared asset, never stores runtime window state or executes a kick.
UCLASS(meta = (DisplayName = "Soccer Locomotion Contact"))
class THIRDPERSONCPP_API UAnimNotifyState_SoccerLocomotionContact : public UAnimNotifyState
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Soccer|Contact")
    ESoccerLocomotionContactFoot Foot = ESoccerLocomotionContactFoot::Left;

    virtual FString GetNotifyName_Implementation() const override;
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration) override;
    virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation) override;
};
