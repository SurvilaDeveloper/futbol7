#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimNodeBase.h"
#include "BoneContainer.h"
#include "AnimNode_SoccerPlantUC7667.generated.h"

USTRUCT(BlueprintInternalUseOnly)
struct THIRDPERSONCPP_API FAnimNode_SoccerPlantUC7667 : public FAnimNode_Base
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
    void EvaluateLeg610(FPoseContext& Output,int32 Side610,bool Striker610);
    int32 Kick610=INDEX_NONE,Instance610=INDEX_NONE,Profile610=INDEX_NONE,Phase610=0,Report610=0;
    float At610=0.f,Dt610=0.f,Radius610=11.f,Before610=-1.f,After610=-1.f;
    bool Apply610=false,Lift7673=false,LiftEnabled7673=false;
    float Peak7673=-1.f;
    FVector Target610=FVector::ZeroVector,Last610=FVector::ZeroVector;
    FBoneReference Chain67[8];
    int32 Support67=INDEX_NONE;
    float Alpha67=0.f;
    bool Apply67=false;
    FVector AnchorCS67=FVector::ZeroVector;
    FVector FloorCS67=FVector::ZeroVector;
    FVector UpCS67=FVector::UpVector;
    // Previous evaluation, consumed on the game thread after the animation task.
    int32 Instance67=INDEX_NONE,Status67=0;
    float Before67=0.f,After67=0.f,Move67=0.f;
};
