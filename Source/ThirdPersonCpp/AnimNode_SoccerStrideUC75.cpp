#include "AnimNode_SoccerStrideUC75.h"
#include "ThirdPersonCppCharacter.h"
#include "SoccerLegSolveUC75.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Components/SkeletalMeshComponent.h"

void FAnimNode_SoccerStrideUC75::Initialize_AnyThread(const FAnimationInitializeContext& Context)
{
    Source.Initialize(Context);
}

void FAnimNode_SoccerStrideUC75::CacheBones_AnyThread(const FAnimationCacheBonesContext& Context)
{
    Source.CacheBones(Context);
    const FBoneContainer& Required75=Context.AnimInstanceProxy->GetRequiredBones();
    static const FName Names75[6]={TEXT("LeftUpLeg"),TEXT("LeftLeg"),TEXT("LeftFoot"),
        TEXT("RightUpLeg"),TEXT("RightLeg"),TEXT("RightFoot")};
    for (int32 J75=0;J75<6;++J75)
    {
        Bones75[J75].BoneName=Names75[J75];
        Bones75[J75].Initialize(Required75);
    }
}

void FAnimNode_SoccerStrideUC75::PreUpdate(const UAnimInstance* InAnimInstance)
{
    Cut75=0.f;
    if (!InAnimInstance) return;
    auto* Player75=Cast<AThirdPersonCppCharacter>(InAnimInstance->GetOwningActor());
    if (!Player75 || !Player75->GetMesh() || Player75->GetMesh()->GetAnimInstance()!=InAnimInstance) return;
    // Reject unrelated rigs even when the same AnimBP is reused.
    static const FName Feet75[2]={TEXT("LeftFoot"),TEXT("RightFoot")};
    if (Player75->GetMesh()->GetBoneIndex(Feet75[0])==INDEX_NONE ||
        Player75->GetMesh()->GetBoneIndex(Feet75[1])==INDEX_NONE) return;
    const FTransform Mesh75=Player75->GetMesh()->GetComponentTransform();
    Forward75=Mesh75.InverseTransformVectorNoScale(Player75->GetActorForwardVector()).GetSafeNormal();
    Center75=Mesh75.InverseTransformPosition(Player75->GetActorLocation());
    Cut75=Player75->ReadStrideNodeUC75();
}

void FAnimNode_SoccerStrideUC75::Update_AnyThread(const FAnimationUpdateContext& Context)
{
    Source.Update(Context);
}

void FAnimNode_SoccerStrideUC75::GatherDebugData(FNodeDebugData& DebugData)
{
    Source.GatherDebugData(DebugData);
}

void FAnimNode_SoccerStrideUC75::Evaluate_AnyThread(FPoseContext& Output)
{
    Source.Evaluate(Output);
    if (!(Cut75>0.f) || Forward75.IsNearlyZero()) return;
    auto& Pose75=Output.Pose;
    const FBoneContainer& Required75=Pose75.GetBoneContainer();
    for (const FBoneReference& Bone75:Bones75)
        if (!Bone75.IsValidToEvaluate(Required75)) return;

    // Collect both solves before writing any local rotation. No UObject access
    // here. The parent, hip translations, root and upper body remain untouched.
    FQuat Rot75[6];
    for (int32 K75=0;K75<6;K75+=3)
    {
        const auto Thigh75=Bones75[K75].GetCompactPoseIndex(Required75);
        const auto Shin75=Bones75[K75+1].GetCompactPoseIndex(Required75);
        const auto Foot75=Bones75[K75+2].GetCompactPoseIndex(Required75);
        if (Pose75.GetParentBoneIndex(Foot75)!=Shin75 || Pose75.GetParentBoneIndex(Shin75)!=Thigh75) return;
        FTransform Parent75=FTransform::Identity;
        for (auto P75=Pose75.GetParentBoneIndex(Thigh75);P75.GetInt()!=INDEX_NONE;P75=Pose75.GetParentBoneIndex(P75))
            Parent75=Parent75*Pose75[P75];
        const FTransform A75=Pose75[Thigh75]*Parent75;
        const FTransform B75=Pose75[Shin75]*A75;
        const FTransform C75=Pose75[Foot75]*B75;
        const FVector H75=A75.GetLocation(),Knee75=B75.GetLocation(),Ankle75=C75.GetLocation();
        FVector NextKnee75,NextAnkle75;
        if (!SoccerLegSolveUC75::Solve(H75,Knee75,Ankle75,Center75,Forward75,Cut75,NextKnee75,NextAnkle75)) return;
        const FQuat Upper75=FQuat::FindBetweenNormals((Knee75-H75).GetSafeNormal(),(NextKnee75-H75).GetSafeNormal())*A75.GetRotation();
        const FQuat Lower75=FQuat::FindBetweenNormals((Ankle75-Knee75).GetSafeNormal(),(NextAnkle75-NextKnee75).GetSafeNormal())*B75.GetRotation();
        Rot75[K75]=(Parent75.GetRotation().Inverse()*Upper75).GetNormalized();
        Rot75[K75+1]=(Upper75.Inverse()*Lower75).GetNormalized();
        Rot75[K75+2]=(Lower75.Inverse()*C75.GetRotation()).GetNormalized();
    }
    for (int32 J75=0;J75<6;++J75) if (Rot75[J75].ContainsNaN()) return;
    for (int32 J75=0;J75<6;++J75)
        Pose75[Bones75[J75].GetCompactPoseIndex(Required75)].SetRotation(Rot75[J75]);
}
