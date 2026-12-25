#include "AnimNode_SoccerStrideUC75.h"
#include "ThirdPersonCppCharacter.h"
#include "SoccerLegSolveUC75.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"

void FAnimNode_SoccerStrideUC75::Initialize_AnyThread(const FAnimationInitializeContext& Context)
{
    Source.Initialize(Context);
}

void FAnimNode_SoccerStrideUC75::CacheBones_AnyThread(const FAnimationCacheBonesContext& Context)
{
    Source.CacheBones(Context);
    const FBoneContainer& Required75=Context.AnimInstanceProxy->GetRequiredBones();
    static const FName Names75[14]={TEXT("LeftUpLeg"),TEXT("LeftLeg"),TEXT("LeftFoot"),
        TEXT("RightUpLeg"),TEXT("RightLeg"),TEXT("RightFoot"),
        TEXT("LeftArm"),TEXT("LeftForeArm"),TEXT("LeftHand"),
        TEXT("RightArm"),TEXT("RightForeArm"),TEXT("RightHand"),
        TEXT("LeftToeBase"),TEXT("RightToeBase")};
    for (int32 J75=0;J75<14;++J75)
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
    const auto* Capsule752=Player75->GetCapsuleComponent();
    if (!Capsule752) return;
    Up752=Mesh75.InverseTransformVectorNoScale(FVector::UpVector).GetSafeNormal();
    Floor752=Mesh75.InverseTransformPosition(Player75->GetActorLocation()-
        FVector::UpVector*Capsule752->GetScaledCapsuleHalfHeight());
    Speed7521=Player75->GetVelocity().Size2D();
    Cut75=Player75->ReadStrideNodeUC75(bBody752);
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
    // Missing optional bones on a reduced LOD preserve the UC7.5.1 leg path.
    bool Full752=bBody752;
    for (int32 I752=0;I752<14;++I752)
        if (!Bones75[I752].IsValidToEvaluate(Required75))
        {
            if (I752<6) return;
            Full752=false;
        }
    // Solve against the unmodified pose. Do not commit a partial pair.
    const int32 Count752=Full752?12:6;
    FQuat Rot75[12];
    for (int32 K75=0;K75<Count752;K75+=3)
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
        if (Full752)
        {
            const bool Arm752=K75>=6;
            FVector Toe752=Ankle75;
            if (!Arm752)
            {
                const auto Index752=Bones75[12+K75/3].GetCompactPoseIndex(Required75);
                if (Pose75.GetParentBoneIndex(Index752)!=Foot75) return;
                Toe752=(Pose75[Index752]*C75).GetLocation();
            }
            if (!SoccerLegSolveUC75::SolveBody752(H75,Knee75,Ankle75,Toe752,
                Center75,Forward75,Up752,Floor752,Cut75,Arm752,NextKnee75,NextAnkle75,Speed7521,K75==9)) return;
        }
        else if (!SoccerLegSolveUC75::Solve(H75,Knee75,Ankle75,Center75,Forward75,Cut75,NextKnee75,NextAnkle75)) return;
        const FQuat Upper75=FQuat::FindBetweenNormals((Knee75-H75).GetSafeNormal(),(NextKnee75-H75).GetSafeNormal())*A75.GetRotation();
        const FQuat Lower75=FQuat::FindBetweenNormals((Ankle75-Knee75).GetSafeNormal(),(NextAnkle75-NextKnee75).GetSafeNormal())*B75.GetRotation();
        Rot75[K75]=(Parent75.GetRotation().Inverse()*Upper75).GetNormalized();
        Rot75[K75+1]=(Upper75.Inverse()*Lower75).GetNormalized();
        Rot75[K75+2]=(Lower75.Inverse()*C75.GetRotation()).GetNormalized();
    }
    for (int32 J75=0;J75<Count752;++J75) if (Rot75[J75].ContainsNaN()) return;
    for (int32 J75=0;J75<Count752;++J75)
        Pose75[Bones75[J75].GetCompactPoseIndex(Required75)].SetRotation(Rot75[J75]);
}
