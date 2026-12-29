#include "AnimNode_SoccerPlantUC7667.h"
#include "ThirdPersonCppCharacter.h"
#include "SoccerPlantUC7667.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"

void FAnimNode_SoccerPlantUC7667::Initialize_AnyThread(const FAnimationInitializeContext& Context)
{
    Support67=Instance67=INDEX_NONE;
    Status67=0;
    Source.Initialize(Context);
}
void FAnimNode_SoccerPlantUC7667::CacheBones_AnyThread(const FAnimationCacheBonesContext& Context)
{
    Source.CacheBones(Context);
    const FBoneContainer& Required67=Context.AnimInstanceProxy->GetRequiredBones();
    static const FName Names67[]={TEXT("LeftUpLeg"),TEXT("LeftLeg"),TEXT("LeftFoot"),TEXT("LeftToeBase"),
        TEXT("RightUpLeg"),TEXT("RightLeg"),TEXT("RightFoot"),TEXT("RightToeBase")};
    for (int32 I67=0;I67<8;++I67)
    {
        Chain67[I67].BoneName=Names67[I67];
        Chain67[I67].Initialize(Required67);
    }
}
void FAnimNode_SoccerPlantUC7667::Update_AnyThread(const FAnimationUpdateContext& Context)
{
    Source.Update(Context);
}
void FAnimNode_SoccerPlantUC7667::GatherDebugData(FNodeDebugData& DebugData)
{
    Source.GatherDebugData(DebugData);
}
void FAnimNode_SoccerPlantUC7667::PreUpdate(const UAnimInstance* InAnimInstance)
{
    Support67=INDEX_NONE;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    const int32 Previous67=Status67;
    Status67=0;
    if (!InAnimInstance) return;
    auto* Player67=Cast<AThirdPersonCppCharacter>(InAnimInstance->GetOwningActor());
    if (!Player67 || !Player67->GetMesh() || Player67->GetMesh()->GetAnimInstance()!=InAnimInstance ||
        !Player67->GetCapsuleComponent()) return;
    FVector World67=FVector::ZeroVector;
    int32 Side67=INDEX_NONE;
    if (!Player67->ReadPlantUC7667(Instance67,Previous67,Before67,After67,Move67,
        World67,Side67,Alpha67,Apply67)) return;
    const FTransform Mesh67=Player67->GetMesh()->GetComponentTransform();
    if (!Mesh67.GetScale3D().Equals(FVector::OneVector,.001f)) return;
    AnchorCS67=Mesh67.InverseTransformPosition(World67);
    UpCS67=Mesh67.InverseTransformVectorNoScale(FVector::UpVector).GetSafeNormal();
    FloorCS67=Mesh67.InverseTransformPosition(Player67->GetActorLocation()-
        FVector::UpVector*Player67->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    Support67=Side67;
#endif
}
void FAnimNode_SoccerPlantUC7667::Evaluate_AnyThread(FPoseContext& Output)
{
    Source.Evaluate(Output);
    if (Support67!=0 && Support67!=1) return;
    Status67=1;
    Before67=After67=Move67=0.f;
    auto& Pose67=Output.Pose;
    const FBoneContainer& Required67=Pose67.GetBoneContainer();
    const int32 Base67=Support67*4;
    for (int32 J67=Base67;J67<Base67+4;++J67)
        if (!Chain67[J67].IsValidToEvaluate(Required67)) return;
    const auto Thigh67=Chain67[Base67].GetCompactPoseIndex(Required67);
    const auto Shin67=Chain67[Base67+1].GetCompactPoseIndex(Required67);
    const auto Foot67=Chain67[Base67+2].GetCompactPoseIndex(Required67);
    const auto Toe67=Chain67[Base67+3].GetCompactPoseIndex(Required67);
    if (Pose67.GetParentBoneIndex(Shin67)!=Thigh67 || Pose67.GetParentBoneIndex(Foot67)!=Shin67 ||
        Pose67.GetParentBoneIndex(Toe67)!=Foot67) return;
    FTransform Parent67=FTransform::Identity;
    for (auto P67=Pose67.GetParentBoneIndex(Thigh67);P67.GetInt()!=INDEX_NONE;P67=Pose67.GetParentBoneIndex(P67))
        Parent67=Parent67*Pose67[P67];
    const FTransform A67=Pose67[Thigh67]*Parent67;
    const FTransform B67=Pose67[Shin67]*A67;
    const FTransform C67=Pose67[Foot67]*B67;
    const FVector H67=A67.GetLocation(),K67=B67.GetLocation(),F67=C67.GetLocation();
    const FVector T67=(Pose67[Toe67]*C67).GetLocation();
    const FVector Error67=AnchorCS67-T67;
    const FVector Flat67=Error67-UpCS67*FVector::DotProduct(Error67,UpCS67);
    const float Height67=FVector::DotProduct(T67-FloorCS67,UpCS67);
    Before67=After67=Flat67.Size();
    Status67=2;
    const float Shift67=SoccerPlantUC7667::Shift(Before67,Height67,Alpha67);
    if (!(Shift67>.001f)) return;
    FVector NewK67,NewF67;
    Status67=3;
    if (!SoccerPlantUC7667::Solve(H67,K67,F67,Flat67*(Shift67/Before67),NewK67,NewF67)) return;
    const FQuat Upper67=FQuat::FindBetweenNormals((K67-H67).GetSafeNormal(),(NewK67-H67).GetSafeNormal())*A67.GetRotation();
    const FQuat Lower67=FQuat::FindBetweenNormals((F67-K67).GetSafeNormal(),(NewF67-NewK67).GetSafeNormal())*B67.GetRotation();
    const FQuat U67=(Parent67.GetRotation().Inverse()*Upper67).GetNormalized();
    const FQuat L67=(Upper67.Inverse()*Lower67).GetNormalized();
    const FQuat End67=(Lower67.Inverse()*C67.GetRotation()).GetNormalized();
    if (U67.ContainsNaN() || L67.ContainsNaN() || End67.ContainsNaN()) return;
    Move67=(NewF67-F67).Size();
    After67=(Flat67-(NewF67-F67)).Size();
    Status67=4;
    if (!Apply67) return;
    Pose67[Thigh67].SetRotation(U67);
    Pose67[Shin67].SetRotation(L67);
    Pose67[Foot67].SetRotation(End67);
    Status67=5;
}
