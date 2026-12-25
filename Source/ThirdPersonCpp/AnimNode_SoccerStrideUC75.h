#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimNodeBase.h"
#include "BoneContainer.h"
#include "AnimNode_SoccerStrideUC75.generated.h"

USTRUCT(BlueprintInternalUseOnly)
struct THIRDPERSONCPP_API FAnimNode_SoccerStrideUC75 : public FAnimNode_Base
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category=Links)
    FPoseLink Source;

    virtual void Initialize_AnyThread(const FAnimationInitializeContext& Context) override;
    virtual void CacheBones_AnyThread(const FAnimationCacheBonesContext& Context) override;
    virtual void Update_AnyThread(const FAnimationUpdateContext& Context) override;
    virtual void Evaluate_AnyThread(FPoseContext& Output) override;
    virtual void GatherDebugData(FNodeDebugData& DebugData) override;
    virtual bool HasPreUpdate() const override { return true; }
    virtual void PreUpdate(const UAnimInstance* InAnimInstance) override;
private:
    // Legs, arms, toe bases. All component data is captured on the game thread.
    FBoneReference Bones75[14];
    FVector Up752=FVector::UpVector;
    FVector Floor752=FVector::ZeroVector;
    bool bBody752=false;
    FVector Forward75=FVector::ForwardVector;
    FVector Center75=FVector::ZeroVector;
    float Speed7521=0.f;
    float Cut75=0.f;
};
